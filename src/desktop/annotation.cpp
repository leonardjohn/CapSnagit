#include "desktop/annotation.hpp"
#include "desktop/image_storage.hpp"
#include "desktop/editor_tools.hpp"
#include "core/workspace.hpp"
#include <QRect>
#include <QPainter>
#include <algorithm>
#include <cstdint>
namespace capsnag {
QString annotationName(EditTool tool){
    switch(tool){
    case EditTool::Arrow:return QStringLiteral("arrow");
    case EditTool::ArrowOpen:return QStringLiteral("arrow-open");
    case EditTool::ArrowDouble:return QStringLiteral("arrow-double");
    case EditTool::DashedLine:return QStringLiteral("line-dashed");
    case EditTool::Rectangle:return QStringLiteral("rectangle");
    case EditTool::Ellipse:return QStringLiteral("ellipse");
    case EditTool::Line:return QStringLiteral("line");
    case EditTool::Highlight:return QStringLiteral("highlight");
    case EditTool::Text:return QStringLiteral("text");
    case EditTool::Pixelate:return QStringLiteral("pixelate");
    case EditTool::Redact:return QStringLiteral("solid-cover");
    case EditTool::Pen:return QStringLiteral("pen");
    case EditTool::Marker:return QStringLiteral("marker");
    case EditTool::Callout:return QStringLiteral("callout");
    case EditTool::Step:return QStringLiteral("step");
    case EditTool::Spotlight:return QStringLiteral("spotlight");
    case EditTool::Magnify:return QStringLiteral("magnify");
    case EditTool::Blur:return QStringLiteral("blur");
    case EditTool::FilledRectangle:return QStringLiteral("filled-rectangle");
    case EditTool::FilledEllipse:return QStringLiteral("filled-ellipse");
    case EditTool::Polygon:return QStringLiteral("polygon");
    case EditTool::FilledPolygon:return QStringLiteral("filled-polygon");
    case EditTool::TextPatch:return QStringLiteral("text-patch");
    case EditTool::Stamp:return QStringLiteral("stamp");
    case EditTool::Select:return {};
    case EditTool::Crop:case EditTool::CutRows:case EditTool::CutColumns:return {};
    }
    return {};
}
bool parseAnnotationName(const QString& name,EditTool& tool){
    for(auto candidate:{EditTool::Arrow,EditTool::Rectangle,EditTool::Ellipse,EditTool::Line,EditTool::Highlight,EditTool::Text,EditTool::Pixelate,EditTool::Redact,
        EditTool::Pen,EditTool::Marker,EditTool::Callout,EditTool::Step,EditTool::Spotlight,
        EditTool::Magnify,EditTool::Blur,EditTool::FilledRectangle,EditTool::FilledEllipse,EditTool::Polygon,EditTool::FilledPolygon,EditTool::TextPatch,EditTool::Stamp,
        EditTool::ArrowOpen,EditTool::ArrowDouble,EditTool::DashedLine}){
        if(name==annotationName(candidate)){tool=candidate;return true;}
    }
    return false;
}
bool usesLegacyAnnotationSchema(EditTool tool){
    return tool==EditTool::Arrow||tool==EditTool::Rectangle||tool==EditTool::Ellipse||
           tool==EditTool::Line||tool==EditTool::Highlight||tool==EditTool::Text||
           tool==EditTool::Pixelate||tool==EditTool::Redact;
}
bool usesLineStyleSchema(EditTool tool){
    return tool==EditTool::ArrowOpen||tool==EditTool::ArrowDouble||tool==EditTool::DashedLine;
}
bool usesTextStyleSchema(EditTool tool){
    return tool==EditTool::Text||tool==EditTool::Callout||tool==EditTool::TextPatch;
}
bool validAnnotation(const Annotation& layer,QSize canvas,QString& error){
    error.clear();
    const QRect bounds(QPoint(0,0),canvas);
    const auto bad=[&]{error=QStringLiteral("Invalid annotation type, coordinates, color, width, text or stroke.");return false;};
    if(annotationName(layer.tool).isEmpty()||!bounds.contains(layer.from)||!bounds.contains(layer.to)||
       !layer.color.isValid()||layer.thickness<1||layer.thickness>128||layer.text.size()>maxAnnotationText)
        return bad();
    if(layer.tool!=EditTool::Stamp&&!layer.asset.isEmpty())return bad();
    if(layer.fontFamily.size()>128||layer.fontFamily.contains(QChar(0))||
       layer.textAlignment<0||layer.textAlignment>2||
       (!usesTextStyleSchema(layer.tool)&&(!layer.fontFamily.isEmpty()||layer.textAlignment!=0||!layer.bold||layer.italic||layer.underline)))return bad();
    const bool fillTool=layer.tool==EditTool::Rectangle||layer.tool==EditTool::Ellipse||layer.tool==EditTool::FilledRectangle||layer.tool==EditTool::FilledEllipse||isPolygonTool(layer.tool);
    if((fillTool&&(layer.fillStyle< -1||layer.fillStyle>3||(layer.fillStyle==2?!layer.fillColor2.isValid():layer.fillColor2.isValid())))||
       (!fillTool&&(layer.fillStyle!=-1||layer.fillColor2.isValid())))return bad();
    if(isStrokeTool(layer.tool)){
        if(!layer.text.isEmpty()||layer.points.size()<2||layer.points.size()>maxStrokePoints||
           layer.points.front()!=layer.from||layer.points.back()!=layer.to||
           !std::all_of(layer.points.begin(),layer.points.end(),[&](QPoint p){return bounds.contains(p);})||
           std::all_of(layer.points.begin(),layer.points.end(),[&](QPoint p){return p==layer.from;}))return bad();
        return true;
    }
    if(isPolygonTool(layer.tool)){
        if(!layer.text.isEmpty()||layer.from!=layer.to||layer.points.size()<4||layer.points.size()>maxStrokePoints||
           layer.points.front()!=layer.from||layer.points.back()!=layer.from||
           !std::all_of(layer.points.begin(),layer.points.end(),[&](QPoint p){return bounds.contains(p);}))return bad();
        std::int64_t area2=0;
        for(std::size_t i=1;i<layer.points.size();++i){
            const auto a=layer.points[i-1],b=layer.points[i];
            if(a==b)return bad();
            area2+=std::int64_t(a.x())*b.y()-std::int64_t(b.x())*a.y();
        }
        if(area2==0)return bad();
        const auto orient=[](QPoint a,QPoint b,QPoint d){
            return std::int64_t(b.x()-a.x())*(d.y()-a.y())-std::int64_t(b.y()-a.y())*(d.x()-a.x());
        };
        const auto onSegment=[](QPoint a,QPoint b,QPoint p){
            return p.x()>=std::min(a.x(),b.x())&&p.x()<=std::max(a.x(),b.x())&&
                   p.y()>=std::min(a.y(),b.y())&&p.y()<=std::max(a.y(),b.y());
        };
        const auto intersects=[&](QPoint a,QPoint b,QPoint d,QPoint e){
            const auto o1=orient(a,b,d),o2=orient(a,b,e),o3=orient(d,e,a),o4=orient(d,e,b);
            if(((o1>0&&o2<0)||(o1<0&&o2>0))&&((o3>0&&o4<0)||(o3<0&&o4>0)))return true;
            return (o1==0&&onSegment(a,b,d))||(o2==0&&onSegment(a,b,e))||
                   (o3==0&&onSegment(d,e,a))||(o4==0&&onSegment(d,e,b));
        };
        const std::size_t edges=layer.points.size()-1;
        for(std::size_t i=0;i<edges;++i){
            for(std::size_t j=i+1;j<edges;++j){
                if(j==i+1||(i==0&&j==edges-1))continue;
                if(intersects(layer.points[i],layer.points[i+1],layer.points[j],layer.points[j+1]))return bad();
            }
        }
        return true;
    }
    if(!layer.points.empty())return bad();
    if(layer.tool==EditTool::Step){
        bool ok=false;const int n=layer.text.toInt(&ok);
        if(!ok||n<1||n>999||QString::number(n)!=layer.text||layer.from!=layer.to)return bad();
    }else if(layer.tool==EditTool::Text||layer.tool==EditTool::Callout){
        if(layer.text.trimmed().isEmpty()||(layer.tool==EditTool::Callout&&layer.from==layer.to))return bad();
    }else if(layer.tool==EditTool::Stamp){
        if(layer.from==layer.to||!validStamp(layer.text,layer.asset))return bad();
    }else if(layer.tool==EditTool::TextPatch){
        if(layer.from==layer.to||layer.color.alpha()!=255)return bad();
    }else if(layer.from==layer.to||!layer.text.isEmpty())return bad();
    return true;
}
QImage renderAnnotations(const QImage& base,const std::vector<Annotation>& layers,QString& error){
    error.clear();
    if(!validRasterStorage(base)||layers.size()>maxAnnotations){
        error=QStringLiteral("Invalid base image or too many layers (maximum 100).");return {};
    }
    qsizetype assetBytes=0;
    for(const auto& layer:layers){if(!validAnnotation(layer,base.size(),error))return {};assetBytes+=layer.asset.size();}
    if(assetBytes>maxStampTotalBytes){error=QStringLiteral("Custom stamps exceed the combined project asset limit.");return {};}
    if(std::none_of(layers.begin(),layers.end(),[](const Annotation& layer){return layer.visible;}))return base;
    auto result=base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if(result.isNull()){error=QStringLiteral("Could not allocate annotation canvas.");return {};}
    for(const auto& layer:layers){
        if(layer.visible&&!paintAnnotation(result,layer.tool,layer.from,layer.to,layer.color,layer.thickness,layer.text,layer.points,layer.asset,layer.fontFamily,layer.textAlignment,layer.bold,layer.italic,layer.underline,layer.fillStyle,layer.fillColor2)){
            error=QStringLiteral("Could not render annotation.");return {};
        }
    }
    return result;
}
QImage renderSecureRedaction(const QImage& base,const std::vector<Annotation>& layers,QString& error){
    error.clear();
    if(!validRasterStorage(base)||layers.size()>maxAnnotations){
        error=QStringLiteral("No valid document to redact.");return {};
    }
    bool hasCover=false;
    for(const auto& layer:layers){
        if(!validAnnotation(layer,base.size(),error))return {};
        if(!layer.visible&&isPrivacyTool(layer.tool)){
            error=QStringLiteral("Show or remove every hidden privacy effect before secure export.");return {};
        }
        if(layer.visible&&layer.tool==EditTool::Redact)hasCover=true;
    }
    if(!hasCover){error=QStringLiteral("Add at least one visible solid cover. Blur and pixelation are not secure redaction.");return {};}
    // New pixel buffer, never inherited metadata, and blacken before any sampling tool.
    QImage sanitized(base.size(),QImage::Format_ARGB32_Premultiplied);
    if(sanitized.isNull()){error=QStringLiteral("Not enough image memory.");return {};}
    sanitized.fill(Qt::transparent);
    {QPainter painter(&sanitized);
     if(!painter.isActive()){error=QStringLiteral("Could not prepare redaction buffer.");return {};}
     painter.setCompositionMode(QPainter::CompositionMode_Source);painter.drawImage(QPoint(0,0),base);
     if(!painter.end()){error=QStringLiteral("Could not finalize redaction buffer.");return {};}}
    const auto applyCovers=[&](QImage& target){
        for(const auto& layer:layers)if(layer.visible&&layer.tool==EditTool::Redact)
            if(!paintAnnotation(target,layer.tool,layer.from,layer.to,layer.color,layer.thickness,layer.text))return false;
        return true;
    };
    if(!applyCovers(sanitized)){error=QStringLiteral("Could not apply solid covers.");return {};}
    auto result=renderAnnotations(sanitized,layers,error);
    if(result.isNull())return {};
    if(!applyCovers(result)){error=QStringLiteral("Could not finalize solid covers.");return {};}
    return result;
}
}
