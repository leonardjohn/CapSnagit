#include "desktop/capture_presets.hpp"
#include "core/workspace.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <utility>
namespace capsnag {
namespace {
constexpr qint64 maxPresetBytes=64*1024;
bool integer(const QJsonObject& o,const QString& key,int lo,int hi,int& result){
    const auto v=o.value(key);if(!v.isDouble())return false;const double d=v.toDouble();
    if(d<lo||d>hi)return false;result=int(d);return double(result)==d;
}
bool parseKind(const QString& value,PresetKind& kind){
    for(auto k:{PresetKind::Display,PresetKind::Region,PresetKind::FixedRegion,PresetKind::RepeatRegion,PresetKind::AllDisplays,PresetKind::Window})
        if(presetKindName(k)==value){kind=k;return true;}return false;
}
bool parseOutput(const QString& value,PresetOutput& output){
    for(auto o:{PresetOutput::Preview,PresetOutput::ExportPrompt,PresetOutput::LibraryPrompt})
        if(presetOutputName(o)==value){output=o;return true;}return false;
}
}
QString presetKindName(PresetKind kind){
    switch(kind){
    case PresetKind::Display:return QStringLiteral("display");
    case PresetKind::Region:return QStringLiteral("region");
    case PresetKind::FixedRegion:return QStringLiteral("fixed-region");
    case PresetKind::RepeatRegion:return QStringLiteral("repeat-region");
    case PresetKind::AllDisplays:return QStringLiteral("all-displays");
    case PresetKind::Window:return QStringLiteral("window");
    }return {};
}
QString presetOutputName(PresetOutput output){
    switch(output){
    case PresetOutput::Preview:return QStringLiteral("preview");
    case PresetOutput::ExportPrompt:return QStringLiteral("export-prompt");
    case PresetOutput::LibraryPrompt:return QStringLiteral("library-prompt");
    }return {};
}
QString defaultPresetPath(){
    const auto base=QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return base.isEmpty()?QString{}:QDir(base).filePath(QStringLiteral("capture-presets.json"));
}
std::vector<CapturePreset> defaultPresets(){
    return {{QStringLiteral("Display"),PresetKind::Display,0,{},PresetOutput::Preview,0},
            {QStringLiteral("Region"),PresetKind::Region,0,{},PresetOutput::Preview,0}};
}
bool validatePresets(const std::vector<CapturePreset>& presets,QString& error){
    error.clear();
    if(presets.size()>maxCapturePresets){error=QStringLiteral("At most 16 capture presets are supported.");return false;}
    QSet<QString> names;QSet<int> shortcuts;
    for(const auto& p:presets){
        const auto name=p.name.trimmed();
        if(name.isEmpty()||name!=p.name||name.size()>64||name.contains(QChar(u'\0'))||name.contains('\n')||name.contains('\r')||
           names.contains(name.toCaseFolded())||presetKindName(p.kind).isEmpty()||presetOutputName(p.output).isEmpty()||
           p.delay<0||p.delay>30||p.functionKey<0||p.functionKey>11||(p.functionKey&&shortcuts.contains(p.functionKey))){
            error=QStringLiteral("Invalid or duplicate preset name, shortcut, capture mode, delay or output.");return false;
        }
        if(p.kind==PresetKind::FixedRegion){
            if(p.region.x()<0||p.region.y()<0||!acceptableDimensions(p.region.width(),p.region.height())||
               qint64(p.region.x())+p.region.width()>maxImageSide||qint64(p.region.y())+p.region.height()>maxImageSide){
                error=QStringLiteral("Fixed region is outside supported physical pixel bounds.");return false;
            }
        }else if(p.region!=QRect{}){error=QStringLiteral("Only fixed-region presets contain coordinates.");return false;}
        names.insert(name.toCaseFolded());if(p.functionKey)shortcuts.insert(p.functionKey);
    }
    return true;
}
bool loadPresets(const QString& path,std::vector<CapturePreset>& presets,QString& error){
    error.clear();if(path.isEmpty()){error=QStringLiteral("No local configuration path.");return false;}
    const QFileInfo info(path);if(info.isSymLink()||(info.exists()&&(!info.isFile()||info.size()>maxPresetBytes))){
        error=QStringLiteral("Invalid preset file.");return false;
    }
    if(!info.exists()){presets=defaultPresets();return true;}
    QFile file(path);if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    const auto bytes=file.read(maxPresetBytes+1);if(bytes.size()>maxPresetBytes||!file.atEnd()){error=QStringLiteral("Preset file too large.");return false;}
    QJsonParseError pe;const auto doc=QJsonDocument::fromJson(bytes,&pe);
    if(pe.error!=QJsonParseError::NoError||!doc.isObject()){error=QStringLiteral("Malformed preset JSON.");return false;}
    const auto root=doc.object();int schema=0;const auto items=root.value(QStringLiteral("presets"));
    if(root.size()!=2||!integer(root,QStringLiteral("schema"),1,1,schema)||!items.isArray()||items.toArray().size()>maxCapturePresets){
        error=QStringLiteral("Unsupported preset schema or count.");return false;
    }
    std::vector<CapturePreset> candidate;
    for(const auto& v:items.toArray()){
        if(!v.isObject()){error=QStringLiteral("Invalid preset entry.");return false;}
        const auto o=v.toObject();CapturePreset p;
        if(o.size()!=6||!o.value(QStringLiteral("name")).isString()||!o.value(QStringLiteral("kind")).isString()||
           !parseKind(o.value(QStringLiteral("kind")).toString(),p.kind)||!o.value(QStringLiteral("output")).isString()||
           !parseOutput(o.value(QStringLiteral("output")).toString(),p.output)||
           !integer(o,QStringLiteral("delay"),0,30,p.delay)||!integer(o,QStringLiteral("functionKey"),0,11,p.functionKey)||
           !o.value(QStringLiteral("region")).isArray()){
            error=QStringLiteral("Invalid preset fields.");return false;
        }
        p.name=o.value(QStringLiteral("name")).toString();
        const auto coords=o.value(QStringLiteral("region")).toArray();
        if(p.kind==PresetKind::FixedRegion){
            if(coords.size()!=4){error=QStringLiteral("Fixed region must contain four coordinates.");return false;}
            int n[4];for(int i=0;i<4;++i){if(!coords[i].isDouble()){error=QStringLiteral("Invalid fixed region.");return false;}double d=coords[i].toDouble();
                if(d<0||d>maxImageSide||double(int(d))!=d){error=QStringLiteral("Invalid fixed region.");return false;}n[i]=int(d);}
            p.region=QRect(n[0],n[1],n[2],n[3]);
        }else if(!coords.isEmpty()){error=QStringLiteral("Unexpected region coordinates.");return false;}
        candidate.push_back(std::move(p));
    }
    if(!validatePresets(candidate,error))return false;presets=std::move(candidate);return true;
}
bool savePresets(const QString& path,const std::vector<CapturePreset>& presets,QString& error){
    if(!validatePresets(presets,error))return false;
    if(path.isEmpty()){error=QStringLiteral("No local configuration path.");return false;}
    const QFileInfo info(path);
    if(info.isSymLink()||(info.exists()&&!info.isFile())||!QDir().mkpath(info.absolutePath())){
        error=QStringLiteral("Cannot create local preset file.");return false;
    }
    QJsonArray items;for(const auto& p:presets){
        QJsonArray region;if(p.kind==PresetKind::FixedRegion)region={p.region.x(),p.region.y(),p.region.width(),p.region.height()};
        items.append(QJsonObject{{QStringLiteral("name"),p.name},{QStringLiteral("kind"),presetKindName(p.kind)},
            {QStringLiteral("delay"),p.delay},{QStringLiteral("region"),region},{QStringLiteral("output"),presetOutputName(p.output)},
            {QStringLiteral("functionKey"),p.functionKey}});
    }
    const auto data=QJsonDocument(QJsonObject{{QStringLiteral("schema"),1},{QStringLiteral("presets"),items}}).toJson(QJsonDocument::Compact);
    if(data.size()>maxPresetBytes){error=QStringLiteral("Preset file exceeds size limit.");return false;}
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
    file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner);
    if(file.write(data)!=data.size()){file.cancelWriting();error=QStringLiteral("Failed to write preset file.");return false;}
    if(!file.commit()){error=file.errorString();return false;}return true;
}
}
