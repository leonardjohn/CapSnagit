#include "desktop/project_file.hpp"
#include "desktop/image_storage.hpp"
#include "desktop/local_output.hpp"
#include "desktop/editor_tools.hpp"
#include "core/workspace.hpp"
#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <utility>
#include <algorithm>
namespace capsnag {
namespace {
constexpr qint64 maxProjectBytes=256LL*1024*1024;
constexpr quint32 maxManifestBytes=1024*1024;
constexpr qint64 headerBytes=20; // Eight-byte magic and three big-endian u32 lengths.
const QByteArray magic("CAPSNAP1",8);
bool validPath(const QString& path,bool writing,bool replace,QString& error){
    const QFileInfo info(path);
    if(path.isEmpty()||info.suffix().compare(QStringLiteral("capsnap"),Qt::CaseInsensitive)!=0||
       info.isSymLink()||(info.exists()&&!info.isFile())||
       (!writing&&(!info.isReadable()||!info.isFile()))){
        error=QStringLiteral("Choose a readable/writable local .capsnap file, not a symbolic link.");return false;
    }
    if(writing&&info.exists()&&!replace){error=QStringLiteral("Project destination already exists.");return false;}
    return true;
}
bool validImages(QSize original,QSize base,bool shared,QString& error){
    const auto pixels=[](QSize s){return quint64(s.width())*quint64(s.height());};
    if(!acceptableDimensions(original.width(),original.height())||!acceptableDimensions(base.width(),base.height())||
       pixels(original)+(shared?0:pixels(base))>maxImagePixels){
        error=QStringLiteral("Original and working image exceed the combined project pixel limit.");return false;
    }
    return true;
}
bool validProjectStorage(const QImage& original,const QImage& base,bool shared,QString& error){
    if(!validRasterStorage(original)||!validRasterStorage(base)||
        std::uint64_t(original.sizeInBytes())+(shared?0:std::uint64_t(base.sizeInBytes()))>maxRasterBytes){
        error=QStringLiteral("Original and working image exceed the combined 256 MiB decoded storage limit.");return false;
    }
    return true;
}
bool encodePng(const QImage& image,QByteArray& bytes,QString& error){
    QBuffer buffer(&bytes);if(!buffer.open(QIODevice::WriteOnly)){error=QStringLiteral("Could not create project image buffer.");return false;}
    QImageWriter writer(&buffer,"png");
    if(!writer.write(image)){error=writer.errorString();return false;}
    if(bytes.size()>maxProjectBytes){error=QStringLiteral("Encoded image exceeds project limit.");return false;}
    return true;
}
bool intField(const QJsonObject& o,const QString& key,int min,int max,int& value){
    auto v=o.value(key);if(!v.isDouble())return false;const auto d=v.toDouble();
    if(d<min||d>max)return false;
    value=int(d);return double(value)==d;
}
bool decodeLayer(const QJsonValue& v,QSize canvas,int schema,Annotation& out,QString& error){
    if(!v.isObject()){error=QStringLiteral("Annotation is not an object.");return false;}
    auto o=v.toObject();int x1=0,y1=0,x2=0,y2=0,w=0;
    static const QRegularExpression colorSyntax(QStringLiteral("^#[0-9a-fA-F]{8}$"));
    const auto text=o.value(QStringLiteral("text")),color=o.value(QStringLiteral("color")),visible=o.value(QStringLiteral("visible"));
    if(o.size()!=(schema==1?9:schema==2?10:schema>=8?18:schema==7?16:schema==6?14:schema==5?12:11)||!o.value(QStringLiteral("tool")).isString()||
       !parseAnnotationName(o.value(QStringLiteral("tool")).toString(),out.tool)||
       (schema==1&&!usesLegacyAnnotationSchema(out.tool))||
       (schema<3&&out.tool==EditTool::Stamp)||
       (schema<4&&usesLineStyleSchema(out.tool))||
       !intField(o,QStringLiteral("x1"),0,canvas.width()-1,x1)||!intField(o,QStringLiteral("y1"),0,canvas.height()-1,y1)||
       !intField(o,QStringLiteral("x2"),0,canvas.width()-1,x2)||!intField(o,QStringLiteral("y2"),0,canvas.height()-1,y2)||
       !intField(o,QStringLiteral("width"),1,128,w)||!text.isString()||!color.isString()||
       !colorSyntax.match(color.toString()).hasMatch()||!visible.isBool()){
        error=QStringLiteral("Invalid project annotation fields.");return false;
    }
    out.from=QPoint(x1,y1);out.to=QPoint(x2,y2);out.thickness=w;
    out.text=text.toString();out.color=QColor(color.toString());out.visible=visible.toBool();
    if(schema>=2){
        const auto points=o.value(QStringLiteral("points"));
        if(!points.isArray()||points.toArray().size()>maxStrokePoints){error=QStringLiteral("Invalid project stroke array.");return false;}
        for(const auto& v:points.toArray()){
            if(!v.isObject()){error=QStringLiteral("Invalid project stroke point.");return false;}
            const auto point=v.toObject();int x=0,y=0;
            if(point.size()!=2||!intField(point,QStringLiteral("x"),0,canvas.width()-1,x)||
               !intField(point,QStringLiteral("y"),0,canvas.height()-1,y)){error=QStringLiteral("Invalid project stroke coordinates.");return false;}
            out.points.emplace_back(x,y);
        }
    }
    if(schema>=5){
        int alignment=-1;
        if(!intField(o,QStringLiteral("textAlignment"),-1,2,alignment)){error=QStringLiteral("Invalid project text alignment.");return false;}
        out.textAlignment=alignment;
    }
    if(schema>=6){
        const auto family=o.value(QStringLiteral("fontFamily"));int weight=-1;
        if(!family.isString()||family.toString().size()>128||!intField(o,QStringLiteral("fontWeight"),-1,1,weight)){error=QStringLiteral("Invalid project font metadata.");return false;}
        out.fontFamily=family.toString();out.fontWeight=weight;
    }
    if(schema>=7){
        const auto italic=o.value(QStringLiteral("fontItalic")),underline=o.value(QStringLiteral("fontUnderline"));
        if(!italic.isBool()||!underline.isBool()){error=QStringLiteral("Invalid project font style metadata.");return false;}
        out.fontItalic=italic.toBool();out.fontUnderline=underline.toBool();
    }
    if(schema>=8){
        int fillStyle=-1;const auto fillColor=o.value(QStringLiteral("fillColor2"));
        if(!intField(o,QStringLiteral("fillStyle"),-1,3,fillStyle)||!fillColor.isString()){error=QStringLiteral("Invalid project fill metadata.");return false;}
        out.fillStyle=fillStyle;const auto colorText=fillColor.toString();out.fillColor2=colorText.isEmpty()?QColor():QColor(colorText);
        if(!colorText.isEmpty()&&!out.fillColor2.isValid()){error=QStringLiteral("Invalid secondary fill color.");return false;}
    }
    if(schema>=3){
        const auto value=o.value(QStringLiteral("stampPng"));
        if(!value.isString()||value.toString().size()>((maxStampPngBytes+2)/3)*4){
            error=QStringLiteral("Invalid project stamp payload.");return false;
        }
        const auto encoded=value.toString().toLatin1();out.asset=QByteArray::fromBase64(encoded);
        if(out.asset.toBase64()!=encoded||out.asset.size()>maxStampPngBytes){error=QStringLiteral("Invalid project stamp encoding.");return false;}
    }
    return validAnnotation(out,canvas,error);
}
QJsonObject encodeLayer(const Annotation& a,int schema){
    QJsonObject object {{QStringLiteral("tool"),annotationName(a.tool)},{QStringLiteral("x1"),a.from.x()},
      {QStringLiteral("y1"),a.from.y()},{QStringLiteral("x2"),a.to.x()},{QStringLiteral("y2"),a.to.y()},
      {QStringLiteral("width"),a.thickness},{QStringLiteral("color"),a.color.name(QColor::HexArgb)},
      {QStringLiteral("text"),a.text.isNull()?QStringLiteral(""):a.text},{QStringLiteral("visible"),a.visible}};
    if(schema>=2){QJsonArray points;for(auto p:a.points)points.append(QJsonObject{{QStringLiteral("x"),p.x()},{QStringLiteral("y"),p.y()}});
        object.insert(QStringLiteral("points"),points);}
    if(schema>=3)object.insert(QStringLiteral("stampPng"),QString::fromLatin1(a.asset.toBase64()));
    if(schema>=5)object.insert(QStringLiteral("textAlignment"),a.textAlignment);
    if(schema>=6){object.insert(QStringLiteral("fontFamily"),a.fontFamily);object.insert(QStringLiteral("fontWeight"),a.fontWeight);}
    if(schema>=7){object.insert(QStringLiteral("fontItalic"),a.fontItalic);object.insert(QStringLiteral("fontUnderline"),a.fontUnderline);}
    if(schema>=8){object.insert(QStringLiteral("fillStyle"),a.fillStyle);object.insert(QStringLiteral("fillColor2"),a.fillColor2.isValid()?a.fillColor2.name(QColor::HexArgb):QString());}
    return object;
}
}
bool writeProjectFile(const QString& path,const ProjectData& p,bool replace,QString& error){
    error.clear();
    if(!validPath(path,true,replace,error))return false;
    if(p.original.isNull()||p.base.isNull()||p.layers.size()>maxAnnotations){error=QStringLiteral("Invalid or empty project.");return false;}
    const bool shared=p.original.cacheKey()==p.base.cacheKey();
    if(!validImages(p.original.size(),p.base.size(),shared,error)||!validProjectStorage(p.original,p.base,shared,error))return false;
    const int schema=std::any_of(p.layers.begin(),p.layers.end(),[](const Annotation& a){return a.fillStyle!=-1||a.fillColor2.isValid();})?8:
        std::any_of(p.layers.begin(),p.layers.end(),[](const Annotation& a){return a.fontItalic||a.fontUnderline;})?7:
        std::any_of(p.layers.begin(),p.layers.end(),[](const Annotation& a){return !a.fontFamily.isEmpty()||a.fontWeight!=-1;})?6:
        std::any_of(p.layers.begin(),p.layers.end(),[](const Annotation& a){return a.textAlignment!=-1;})?5:
        std::any_of(p.layers.begin(),p.layers.end(),[](const Annotation& a){return usesLineStyleSchema(a.tool);})?4:
        std::any_of(p.layers.begin(),p.layers.end(),[](const Annotation& a){return a.tool==EditTool::Stamp;})?3:
        std::all_of(p.layers.begin(),p.layers.end(),[](const Annotation& a){return usesLegacyAnnotationSchema(a.tool);})?1:2;
    QJsonArray layers;qsizetype assetBytes=0;for(const auto& a:p.layers){
        if(!validAnnotation(a,p.base.size(),error))return false;
        assetBytes+=a.asset.size();if(assetBytes>maxStampTotalBytes){error=QStringLiteral("Custom stamps exceed project asset limit.");return false;}
        layers.append(encodeLayer(a,schema));
    }
    const auto manifest=QJsonDocument(QJsonObject{{QStringLiteral("schema"),schema},{QStringLiteral("layers"),layers}}).toJson(QJsonDocument::Compact);
    if(manifest.size()>maxManifestBytes){error=QStringLiteral("Project metadata exceeds limit.");return false;}
    QByteArray original,base;
    if(!encodePng(p.original,original,error)||(!shared&&!encodePng(p.base,base,error)))return false;
    if(headerBytes+manifest.size()+original.size()+base.size()>maxProjectBytes){error=QStringLiteral("Project exceeds 256 MiB file limit.");return false;}
    return writeLocalOutput(path,replace,[&](QSaveFile& file,QString& failure){
        QDataStream stream(&file);stream.setByteOrder(QDataStream::BigEndian);
        if(file.write(magic)!=magic.size()){failure=file.errorString();return false;}
        stream<<quint32(manifest.size())<<quint32(original.size())<<quint32(base.size());
        if(stream.status()!=QDataStream::Ok||file.write(manifest)!=manifest.size()||file.write(original)!=original.size()||
           file.write(base)!=base.size()){
            failure=QStringLiteral("Could not write complete project.");return false;
        }
        return true;
    },error);
}
bool readProjectFile(const QString& path,ProjectData& project,QString& error){
    error.clear();if(!validPath(path,false,false,error))return false;
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    if(file.size()<headerBytes||file.size()>maxProjectBytes||file.read(8)!=magic){
        error=QStringLiteral("Unknown project format or invalid file size.");return false;
    }
    quint32 manifestLen=0,originalLen=0,baseLen=0;
    QDataStream stream(&file);stream.setByteOrder(QDataStream::BigEndian);
    stream>>manifestLen>>originalLen>>baseLen;
    if(stream.status()!=QDataStream::Ok||manifestLen==0||manifestLen>maxManifestBytes||originalLen==0||
       headerBytes+qint64(manifestLen)+qint64(originalLen)+qint64(baseLen)!=file.size()){
        error=QStringLiteral("Invalid project chunk lengths.");return false;
    }
    const auto manifest=file.read(manifestLen);
    QJsonParseError parseError;
    auto json=QJsonDocument::fromJson(manifest,&parseError);
    if(manifest.size()!=manifestLen||parseError.error!=QJsonParseError::NoError||!json.isObject()){
        error=QStringLiteral("Invalid project metadata.");return false;
    }
    auto meta=json.object();int schema=0;
    auto layers=meta.value(QStringLiteral("layers"));
    if(meta.size()!=2||!intField(meta,QStringLiteral("schema"),1,8,schema)||!layers.isArray()||layers.toArray().size()>maxAnnotations){
        error=QStringLiteral("Unsupported project schema or too many annotations.");return false;
    }
    QByteArray originalBytes=file.read(originalLen),baseBytes=file.read(baseLen);
    if(originalBytes.size()!=originalLen||baseBytes.size()!=baseLen||!file.atEnd()){
        error=QStringLiteral("Truncated project.");return false;
    }
    QBuffer originalBuffer(&originalBytes),baseBuffer(&baseBytes);
    originalBuffer.open(QIODevice::ReadOnly);baseBuffer.open(QIODevice::ReadOnly);
    QImageReader::setAllocationLimit(256);
    QImageReader originalReader(&originalBuffer,"png"),baseReader(&baseBuffer,"png");
    originalReader.setAutoDetectImageFormat(false);baseReader.setAutoDetectImageFormat(false);
    const bool shared=baseLen==0;
    const auto originalSize=originalReader.size(),baseSize=shared?originalSize:baseReader.size();
    if(!validImages(originalSize,baseSize,shared,error))return false;
    ProjectData candidate;qsizetype assetBytes=0;
    for(const auto& v:layers.toArray()){
        Annotation layer;if(!decodeLayer(v,baseSize,schema,layer,error))return false;
        assetBytes+=layer.asset.size();if(assetBytes>maxStampTotalBytes){error=QStringLiteral("Custom stamps exceed project asset limit.");return false;}
        candidate.layers.push_back(std::move(layer));
    }
    candidate.original=originalReader.read();
    candidate.base=shared?candidate.original:baseReader.read();
    if(candidate.original.isNull()||candidate.base.isNull()||candidate.original.size()!=originalSize||candidate.base.size()!=baseSize){
        error=QStringLiteral("Invalid project image data.");return false;
    }
    if(!validProjectStorage(candidate.original,candidate.base,shared,error))return false;
    candidate.original.setDevicePixelRatio(1);
    if(shared)candidate.base=candidate.original;else candidate.base.setDevicePixelRatio(1);
    project=std::move(candidate);return true;
}
}
