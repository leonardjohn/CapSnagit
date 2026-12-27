#include "desktop/capture_library.hpp"
#include "core/workspace.hpp"
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>
#include <QVariant>
#include <algorithm>
#include <vector>
namespace capsnag {
namespace {
constexpr qint64 maxCatalogBytes=1024LL*1024*1024,maxManifestBytes=4LL*1024*1024;
struct BackupRow {QString path; qint64 bytes=0; QByteArray digest;};
using Progress=std::function<bool(qint64,qint64)>;
const QString manifestName="manifest.json",catalogName="catalog.sqlite";
bool protect(const QString& path,bool directory){
#ifndef Q_OS_WIN
    auto flags=QFileDevice::ReadOwner|QFileDevice::WriteOwner;if(directory)flags|=QFileDevice::ExeOwner;
    return QFile::setPermissions(path,flags);
#else
    Q_UNUSED(path);Q_UNUSED(directory);return true;
#endif
}
bool regular(const QString& path){const QFileInfo f(path);return f.isFile()&&!f.isSymLink()&&f.isReadable();}
QString canonicalDir(const QString& path){
    const QFileInfo info(path);return info.isDir()&&!info.isSymLink()?info.canonicalFilePath():QString{};
}
bool validRelative(const QString& value){
    static const QRegularExpression pattern("\\Amedia/[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\\.(png|capsnap|mp4)\\z");
    return value==catalogName||pattern.match(value).hasMatch();
}
qint64 fileLimit(const QString& relative){
    return relative==catalogName?maxCatalogBytes:relative.endsWith(".mp4")?8LL*1024*1024*1024:256LL*1024*1024;
}
bool isWithin(QString path,QString root){
    path=QDir::cleanPath(path).toCaseFolded();root=QDir::cleanPath(root).toCaseFolded();
    if(!root.endsWith('/'))root+='/';
    return path+'/'==root||path.startsWith(root);
}
bool newTarget(const QString& requested,const QString& excluded,QString& target,QString& error){
    const QFileInfo info(requested);const auto parent=canonicalDir(info.absolutePath());const auto leaf=info.fileName();
    if(requested.isEmpty()||!info.isAbsolute()||parent.isEmpty()||leaf.isEmpty()||leaf=="."||leaf==".."||
       leaf.contains('\r')||leaf.contains('\n')||leaf.contains(QChar(u'\0'))||leaf.endsWith('.')||leaf.endsWith(' ')||leaf.size()>128){
        error=QStringLiteral("Choose a new directory name under an existing local directory.");return false;
    }
    target=QDir(parent).filePath(leaf);
    if(isWithin(target,excluded)||QFileInfo::exists(target)||QFileInfo(target).isSymLink()){
        error=QStringLiteral("Destination is inside the source or already exists.");return false;
    }
    QDirIterator it(parent,QDir::AllEntries|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot);
    int count=0;while(it.hasNext()){it.next();if(++count>100000||it.fileName().compare(leaf,Qt::CaseInsensitive)==0){
        error=QStringLiteral("Destination name collides with an existing or ambiguous entry.");return false;}}
    return true;
}
bool exactDirectory(const QString& directory,const QSet<QString>& expected,QString& error){
    if(canonicalDir(directory).isEmpty()){error=QStringLiteral("Backup directory missing or linked.");return false;}
    QSet<QString> seen;QDirIterator it(directory,QDir::AllEntries|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot);
    while(it.hasNext()){
        it.next();const auto info=it.fileInfo();const auto name=info.fileName();
        if(info.isSymLink()||!expected.contains(name)||seen.contains(name)||((name=="media"||name=="pending-purge")?!info.isDir():!info.isFile())){
            error=QStringLiteral("Backup contains missing, unexpected or linked files.");return false;
        }seen.insert(name);
    }
    if(seen!=expected){error=QStringLiteral("Backup file set does not match its manifest.");return false;}return true;
}
bool stream(const QString& source,const QString& destination,qint64 expected,QByteArray& digest,QString& error,
            const Progress& progress={},qint64 base=0,qint64 total=0){
    const QFileInfo info(source);
    if(!regular(source)||info.size()!=expected||expected<=0){error=QStringLiteral("Backup source file changed or is invalid.");return false;}
    QFile in(source);if(!in.open(QIODevice::ReadOnly)){error=in.errorString();return false;}
    QSaveFile out(destination);out.setDirectWriteFallback(false);const bool writing=!destination.isEmpty();
    if(writing){
        if(QFileInfo(destination).isSymLink()||QFileInfo::exists(destination)||!out.open(QIODevice::WriteOnly)){
            error=QStringLiteral("Cannot create new staged backup file.");return false;}
#ifndef Q_OS_WIN
        if(!out.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)){out.cancelWriting();error=QStringLiteral("Could not protect staged backup file.");return false;}
#endif
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);qint64 read=0;
    while(!in.atEnd()){
        if(progress&&!progress(base+read,total)){if(writing)out.cancelWriting();error=QStringLiteral("Backup or restore canceled.");return false;}
        const auto chunk=in.read(1024*1024);
        if(chunk.isEmpty()||read+chunk.size()>expected||(writing&&out.write(chunk)!=chunk.size())){
            if(writing)out.cancelWriting();error=QStringLiteral("Backup file read or write failed.");return false;}
        hash.addData(chunk);read+=chunk.size();
    }
    if(read!=expected||in.size()!=expected||(progress&&!progress(base+read,total))){
        if(writing)out.cancelWriting();error=QStringLiteral("Backup source changed or operation canceled.");return false;
    }
    if(writing&&!out.commit()){error=QStringLiteral("Could not commit staged file.");return false;}
    digest=hash.result().toHex();return true;
}
bool writeManifest(const QString& root,const std::vector<BackupRow>& rows,QString& error){
    QJsonArray files;for(const auto& row:rows)files.append(QJsonObject{{"path",row.path},{"bytes",double(row.bytes)},{"sha256",QString::fromLatin1(row.digest)}});
    const auto bytes=QJsonDocument(QJsonObject{{"schema",1},{"files",files}}).toJson(QJsonDocument::Compact);
    QSaveFile f(QDir(root).filePath(manifestName));f.setDirectWriteFallback(false);
    if(bytes.size()>maxManifestBytes||!f.open(QIODevice::WriteOnly)){error=QStringLiteral("Could not create backup manifest.");return false;}
#ifndef Q_OS_WIN
    if(!f.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)){f.cancelWriting();error=QStringLiteral("Could not protect manifest.");return false;}
#endif
    if(f.write(bytes)!=bytes.size()||!f.commit()){error=QStringLiteral("Could not save backup manifest.");return false;}return true;
}
bool readManifest(const QString& root,std::vector<BackupRow>& rows,qint64& total,QString& error){
    if(!exactDirectory(root,{manifestName,catalogName,"media"},error))return false;
    QFile f(QDir(root).filePath(manifestName));if(!f.open(QIODevice::ReadOnly)||f.size()<=0||f.size()>maxManifestBytes){error=QStringLiteral("Invalid backup manifest size.");return false;}
    const auto data=f.read(maxManifestBytes+1);QJsonParseError parse;const auto doc=QJsonDocument::fromJson(data,&parse);const auto o=doc.object();
    if(parse.error!=QJsonParseError::NoError||!doc.isObject()||o.size()!=2||o.value("schema").toDouble(-1)!=1||!o.value("files").isArray()){
        error=QStringLiteral("Unsupported or malformed backup manifest.");return false;
    }
    const auto files=o.value("files").toArray();if(files.isEmpty()||files.size()>libraryFileLimit+1){error=QStringLiteral("Backup manifest file count exceeds limit.");return false;}
    std::vector<BackupRow> candidate;QSet<QString> paths,media;static const QRegularExpression sha("\\A[0-9a-f]{64}\\z");qint64 sum=0,mediaBytes=0;
    for(const auto& value:files){
        const auto row=value.toObject();const auto path=row.value("path").toString(),digest=row.value("sha256").toString();const auto size=row.value("bytes").toDouble(-1);
        if(row.size()!=3||!validRelative(path)||paths.contains(path)||!sha.match(digest).hasMatch()||size<1||size>fileLimit(path)||size!=qint64(size)){
            error=QStringLiteral("Invalid backup path, hash, size or duplicate.");return false;}
        const auto bytes=qint64(size);const auto absolute=QDir(root).filePath(path);
        if(!regular(absolute)||QFileInfo(absolute).size()!=bytes){error=QStringLiteral("Backup file missing, linked or wrong size.");return false;}
        paths.insert(path);sum+=bytes;if(path!=catalogName){media.insert(path.mid(6));mediaBytes+=bytes;}
        if(mediaBytes>libraryByteLimit||sum>libraryByteLimit+maxCatalogBytes){error=QStringLiteral("Backup exceeds storage limit.");return false;}
        candidate.push_back({path,bytes,digest.toLatin1()});
    }
    if(!paths.contains(catalogName)||!exactDirectory(QDir(root).filePath("media"),media,error)){if(error.isEmpty())error=QStringLiteral("Missing catalog snapshot.");return false;}
    rows=std::move(candidate);total=sum;return true;
}
bool catalogMatches(const QString& path,const std::vector<BackupRow>& rows,QString& error){
    const auto connection=QUuid::createUuid().toString(QUuid::WithoutBraces);
    bool ok=false;
    {
        auto db=QSqlDatabase::addDatabase("QSQLITE",connection);db.setConnectOptions("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=5000");db.setDatabaseName(path);
        if(db.open()){
            QSqlQuery q(db);QSet<QString> expected;for(const auto& row:rows)if(row.path!=catalogName)expected.insert(row.path);
            auto check=[&]{
                if(!q.exec("PRAGMA query_only=ON")||!q.exec("PRAGMA trusted_schema=OFF")||!q.exec("PRAGMA user_version")||!q.next()||q.value(0).toInt()!=3)return false;
                q.finish();if(!q.exec("PRAGMA quick_check(1)")||!q.next()||q.value(0).toString()!="ok")return false;
                q.finish();if(!q.exec("SELECT type,name,tbl_name,sql FROM sqlite_master") )return false;
                int tables=0,indexes=0;
                while(q.next()){
                    const auto type=q.value(0).toString(),name=q.value(1).toString(),table=q.value(2).toString(),sql=q.value(3).toString();
                    if(type=="table"&&name=="captures"&&table=="captures"&&sql.startsWith("CREATE TABLE ",Qt::CaseInsensitive)&&!sql.contains("GENERATED",Qt::CaseInsensitive))++tables;
                    else if(type=="index"&&name=="sqlite_autoindex_captures_1"&&table=="captures"&&q.value(3).isNull())++indexes;
                    else return false;
                }
                if(tables!=1||indexes!=1)return false;
                q.finish();if(!q.exec("SELECT id,kind,title,tags,created_utc,width,height,favorite,trashed,ocr_text,source_label,collection FROM captures"))return false;
                QSet<QString> seen;int count=0;
                while(q.next()){
                    bool kindOk=false;const auto kind=q.value(1).toInt(&kindOk);
                    if(!kindOk||kind<0||kind>2||++count>libraryFileLimit)return false;
                    for(int i=0;i<12;++i)if(q.value(i).isNull())return false;
                    const auto w=q.value(5).toInt(),h=q.value(6).toInt();
                    if((kind==2&&(w!=0||h!=0))||(q.value(7).toString()!="0"&&q.value(7).toString()!="1")||
                       (q.value(8).toString()!="0"&&q.value(8).toString()!="1"))return false;
                    const auto relative="media/"+q.value(0).toString()+(kind==0?".png":kind==1?".capsnap":".mp4");
                    if(!validRelative(relative)||!expected.contains(relative)||seen.contains(relative))return false;
                    const auto title=q.value(2).toString();
                    if(title.trimmed().isEmpty()||title.size()>160||q.value(3).toString().size()>512||q.value(4).toString().size()>64||
                       q.value(9).toString().size()>65536||q.value(10).toString().size()>160||q.value(11).toString().size()>100||
                       (kind!=2&&!acceptableDimensions(q.value(5).toInt(),q.value(6).toInt())))return false;
                    seen.insert(relative);
                }
                return seen==expected;
            };
            ok=check();q.finish();db.close();
        }
    }
    QSqlDatabase::removeDatabase(connection);
    if(!ok){error=QStringLiteral("Catalog integrity, schema or media mapping did not validate.");return false;}return true;
}
bool publish(QTemporaryDir& stage,const QString& target,const QString& excluded,QString& error){
    QString checked;if(!newTarget(target,excluded,checked,error))return false;
    if(!QDir().rename(stage.path(),checked)){error=QStringLiteral("Could not publish complete backup directory; no existing directory replaced.");return false;}
    stage.setAutoRemove(false);return true;
}
}
bool CaptureLibrary::verifyBackup(const QString& backup,QString& error){
    error.clear();const auto root=canonicalDir(backup);
    if(root.isEmpty()){error=QStringLiteral("Backup directory is missing or linked.");return false;}
    std::vector<BackupRow> rows;qint64 total=0;if(!readManifest(root,rows,total,error))return false;
    for(const auto& row:rows){QByteArray digest;if(!stream(QDir(root).filePath(row.path),{},row.bytes,digest,error)||digest!=row.digest){
        if(error.isEmpty())error=QStringLiteral("Backup checksum mismatch: ")+row.path;return false;}}
    return catalogMatches(QDir(root).filePath(catalogName),rows,error)&&exactDirectory(root,{manifestName,catalogName,"media"},error);
}
bool CaptureLibrary::exportBackup(const QString& destination,QString& error,const Progress& progress) const{
    error.clear();LibraryUsage u;if(!usage(u,error))return false;
    if(u.missing||u.orphans||u.pending||u.unrecognized||u.bytes>libraryByteLimit||u.files>libraryFileLimit||u.catalogRows!=u.files){
        error=QStringLiteral("Resolve missing, orphan, staged or unrecognized files before backup; nothing is omitted automatically.");return false;
    }
    const auto root=canonicalDir(root_);QString target;
    if(root.isEmpty()){error=QStringLiteral("Library directory missing or linked.");return false;}
    if(!newTarget(destination,root,target,error))return false;
    QTemporaryDir stage(QDir(QFileInfo(target).absolutePath()).filePath(".capsnag-backup-XXXXXX"));
    if(!stage.isValid()||!protect(stage.path(),true)||!QDir(stage.path()).mkdir("media")||!protect(QDir(stage.path()).filePath("media"),true)){
        error=QStringLiteral("Could not create protected backup staging.");return false;}
    const auto snapshot=QDir(stage.path()).filePath(catalogName);
    QSqlQuery q(db_);if(!q.prepare("VACUUM INTO ?")){error=q.lastError().text();return false;}q.addBindValue(snapshot);
    if(!q.exec()){error=QStringLiteral("Could not snapshot SQLite catalog: ")+q.lastError().text();return false;}q.finish();
    const auto catalogBytes=QFileInfo(snapshot).size();
    if(catalogBytes<=0||catalogBytes>maxCatalogBytes||!protect(snapshot,false)){error=QStringLiteral("Catalog snapshot exceeds limit or cannot be protected.");return false;}
    std::vector<BackupRow> rows;QByteArray digest;
    if(!stream(snapshot,{},catalogBytes,digest,error))return false;rows.push_back({catalogName,catalogBytes,digest});
    qint64 copied=0;const auto media=QDir(root).filePath("media");
    const auto names=QDir(media).entryList(QDir::Files|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot,QDir::Name);
    if(names.size()!=u.files){error=QStringLiteral("Library file set changed during backup.");return false;}
    for(const auto& name:names){
        const auto relative="media/"+name;const auto path=QDir(root).filePath(relative);const auto size=QFileInfo(path).size();
        if(!validRelative(relative)||size<=0||size>fileLimit(relative)||!stream(path,QDir(stage.path()).filePath(relative),size,digest,error,progress,copied,u.bytes)){
            if(error.isEmpty())error=QStringLiteral("Invalid library media file.");return false;}
        copied+=size;rows.push_back({relative,size,digest});
    }
    if(copied!=u.bytes){error=QStringLiteral("Library size changed during backup.");return false;}
    if(!writeManifest(stage.path(),rows,error)||!verifyBackup(stage.path(),error))return false;
    if(progress&&!progress(u.bytes,u.bytes)){error=QStringLiteral("Backup canceled.");return false;}
    return publish(stage,target,root,error);
}
bool CaptureLibrary::restoreBackup(const QString& backup,const QString& destination,QString& error,const Progress& progress){
    error.clear();const auto root=canonicalDir(backup);QString target;
    if(root.isEmpty()){error=QStringLiteral("Backup directory missing or linked.");return false;}
    if(!newTarget(destination,root,target,error))return false;
    std::vector<BackupRow> rows;qint64 total=0;if(!readManifest(root,rows,total,error))return false;
    QTemporaryDir stage(QDir(QFileInfo(target).absolutePath()).filePath(".capsnag-restore-XXXXXX"));
    if(!stage.isValid()||!protect(stage.path(),true)||!QDir(stage.path()).mkdir("media")||!protect(QDir(stage.path()).filePath("media"),true)||
       !QDir(stage.path()).mkdir("pending-purge")||!protect(QDir(stage.path()).filePath("pending-purge"),true)){
        error=QStringLiteral("Could not create protected restore staging.");return false;}
    qint64 copied=0;for(const auto& row:rows){
        QByteArray digest;if(!stream(QDir(root).filePath(row.path),QDir(stage.path()).filePath(row.path),row.bytes,digest,error,progress,copied,total)||digest!=row.digest){
            if(error.isEmpty())error=QStringLiteral("Backup checksum mismatch: ")+row.path;return false;}copied+=row.bytes;
    }
    if(copied!=total){error=QStringLiteral("Restored size mismatch.");return false;}
    if(!catalogMatches(QDir(stage.path()).filePath(catalogName),rows,error)||!exactDirectory(stage.path(),{catalogName,"media","pending-purge"},error))return false;
    if(progress&&!progress(total,total)){error=QStringLiteral("Restore canceled.");return false;}
    return publish(stage,target,root,error);
}
}
