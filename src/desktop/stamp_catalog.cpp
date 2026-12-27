#include "desktop/stamp_catalog.hpp"
#include "desktop/editor_tools.hpp"
#include "desktop/local_output.hpp"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSet>
#include <QStandardPaths>
#include <QtEndian>
#include <utility>
namespace capsnag {
namespace {
constexpr qsizetype maxCatalogFileBytes=1024*1024;
bool plainStampPng(const QByteArray& png){
    if(png.size()<33||png.size()>maxStampPngBytes||!png.startsWith(QByteArray::fromHex("89504e470d0a1a0a")))return false;
    qsizetype offset=8;
    bool header=false,pixels=false;
    // Accept only pixel framing and small fixed-format rendering fields.
    // Reject text, EXIF, ICC profiles, arbitrary chunks and trailing payload.
    while(offset<=png.size()-12){
        const auto n=qFromBigEndian<quint32>(png.constData()+offset);
        if(n>quint32(png.size()-offset-12))return false;
        const auto type=png.mid(offset+4,4);
        if(!header){if(type!="IHDR"||n!=13)return false;header=true;}
        else if(type=="IDAT"){pixels=true;}
        else if(type=="IEND"){return n==0&&pixels&&offset+12==png.size()&&validStamp(QStringLiteral("custom"),png);}
        else if(pixels||!((type=="pHYs"&&n==9)||(type=="sRGB"&&n==1)||(type=="gAMA"&&n==4)||
                         (type=="cHRM"&&n==32)||(type=="sBIT"&&n>=1&&n<=4)||
                         (type=="PLTE"&&n>=3&&n<=768&&n%3==0)||(type=="tRNS"&&n>=1&&n<=256)))return false;
        offset+=12+qsizetype(n);
    }
    return false;
}
bool readData(const QString& path,QByteArray& data,bool& exists,QString& error){
    const QFileInfo info(path);exists=info.exists();
    if(path.isEmpty()||info.isSymLink()||(exists&&(!info.isFile()||info.size()>maxCatalogFileBytes))){
        error=QStringLiteral("Invalid local stamp catalog path or size.");return false;
    }
    if(!exists){data.clear();return true;}
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    data=file.read(maxCatalogFileBytes+1);
    if(data.isEmpty()||data.size()>maxCatalogFileBytes||!file.atEnd()||file.error()!=QFileDevice::NoError){
        error=QStringLiteral("Could not read complete bounded stamp catalog.");return false;
    }
    return true;
}
QByteArray encode(const std::vector<ReusableStamp>& entries){
    QJsonArray items;
    for(const auto& item:entries)items.append(QJsonObject{{"name",item.name},{"png",QString::fromLatin1(item.png.toBase64())}});
    return QJsonDocument(QJsonObject{{"schema",1},{"stamps",items}}).toJson(QJsonDocument::Compact);
}
}
QString defaultStampCatalogPath(){
    const auto root=QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return root.isEmpty()?QString{}:QDir(root).filePath(QStringLiteral("reusable-stamps.json"));
}
bool validStampCatalog(const std::vector<ReusableStamp>& entries,QString& error){
    error.clear();
    if(entries.size()>maxReusableStamps){error=QStringLiteral("At most 24 reusable stamps.");return false;}
    QSet<QString> names;qsizetype total=0;
    for(const auto& entry:entries){
        const auto& name=entry.name;
        if(name.isEmpty()||name!=name.trimmed()||name.size()>64||names.contains(name.toCaseFolded())){
            error=QStringLiteral("Stamp names must be unique, trimmed and 1–64 characters.");return false;
        }
        for(const auto c:name)if(!c.isPrint()){error=QStringLiteral("Stamp names cannot contain control or format characters.");return false;}
        names.insert(name.toCaseFolded());
        if(!plainStampPng(entry.png)){error=QStringLiteral("Stamp must be a bounded, pixel-only PNG.");return false;}
        total+=entry.png.size();
        if(total>maxStampTotalBytes){error=QStringLiteral("Reusable stamp PNGs exceed 512 KiB total.");return false;}
    }
    return true;
}
bool loadStampCatalog(const QString& path,StampCatalog& catalog,QString& error){
    error.clear();QByteArray data;bool exists=false;
    if(!readData(path,data,exists,error))return false;
    if(!exists){catalog={};return true;}
    QJsonParseError parse;const auto json=QJsonDocument::fromJson(data,&parse);
    const auto root=json.object();
    if(parse.error!=QJsonParseError::NoError||!json.isObject()||root.size()!=2||
       root.value("schema").toDouble(-1)!=1||!root.value("stamps").isArray()){
        error=QStringLiteral("Unsupported or malformed stamp catalog.");return false;
    }
    const auto rows=root.value("stamps").toArray();
    if(rows.size()>maxReusableStamps){error=QStringLiteral("Too many reusable stamps.");return false;}
    StampCatalog candidate;
    for(const auto& row:rows){
        const auto item=row.toObject();
        if(!row.isObject()||item.size()!=2||!item.value("name").isString()||!item.value("png").isString()){
            error=QStringLiteral("Malformed stamp entry.");return false;
        }
        const auto encoded=item.value("png").toString();
        if(encoded.size()>((maxStampPngBytes+2)/3)*4){error=QStringLiteral("Encoded stamp is too large.");return false;}
        const auto latin=encoded.toLatin1(),png=QByteArray::fromBase64(latin);
        if(QString::fromLatin1(latin)!=encoded||png.toBase64()!=latin){
            error=QStringLiteral("Invalid canonical stamp base64.");return false;
        }
        candidate.entries.push_back({item.value("name").toString(),png});
    }
    if(!validStampCatalog(candidate.entries,error))return false;
    candidate.revision=QCryptographicHash::hash(data,QCryptographicHash::Sha256);
    catalog=std::move(candidate);return true;
}
bool saveStampCatalog(const QString& path,StampCatalog& catalog,QString& error){
    if(!validStampCatalog(catalog.entries,error))return false;
    const QFileInfo info(path);
    if(path.isEmpty()||info.isSymLink()||!QDir().mkpath(info.absolutePath())||QFileInfo(path+".lock").isSymLink()){
        error=QStringLiteral("Cannot prepare local stamp catalog directory or lock.");return false;
    }
    QLockFile lock(path+".lock");
    if(!lock.tryLock(0)){error=QStringLiteral("Another instance is editing the catalog; reopen and try again.");return false;}
    StampCatalog current;
    if(!loadStampCatalog(path,current,error))return false;
    if(current.revision!=catalog.revision){
        error=QStringLiteral("Stamp catalog changed since opening. Reopen to avoid overwriting another edit.");return false;
    }
    const auto bytes=encode(catalog.entries);
    if(bytes.size()>maxCatalogFileBytes){error=QStringLiteral("Stamp catalog storage budget exceeded.");return false;}
    if(!writeLocalOutput(path,!current.revision.isEmpty(),[&](QSaveFile& file,QString& failure){
        if(file.write(bytes)!=bytes.size()){failure=file.errorString();return false;}return true;
    },error))return false;
    catalog.revision=QCryptographicHash::hash(bytes,QCryptographicHash::Sha256);
    return true;
}
}
