#include "desktop/annotation.hpp"
#include "core/workspace.hpp"
#include <QRect>
#include <algorithm>
namespace capsnag {
QString annotationName(EditTool tool){
    switch(tool){
    case EditTool::Arrow:return QStringLiteral("arrow");
    case EditTool::Rectangle:return QStringLiteral("rectangle");
    case EditTool::Ellipse:return QStringLiteral("ellipse");
    case EditTool::Line:return QStringLiteral("line");
    case EditTool::Highlight:return QStringLiteral("highlight");
    case EditTool::Text:return QStringLiteral("text");
    case EditTool::Pixelate:return QStringLiteral("pixelate");
    case EditTool::Redact:return QStringLiteral("solid-cover");
    case EditTool::Crop:return {};
    }
    return {};
}
bool parseAnnotationName(const QString& name,EditTool& tool){
    for(auto candidate:{EditTool::Arrow,EditTool::Rectangle,EditTool::Ellipse,EditTool::Line,EditTool::Highlight,EditTool::Text,EditTool::Pixelate,EditTool::Redact}){
        if(name==annotationName(candidate)){tool=candidate;return true;}
    }
    return false;
}
bool validAnnotation(const Annotation& layer,QSize canvas,QString& error){
    error.clear();
    const QRect bounds(QPoint(0,0),canvas);
    if(annotationName(layer.tool).isEmpty()||!bounds.contains(layer.from)||!bounds.contains(layer.to)||
       !layer.color.isValid()||layer.thickness<1||layer.thickness>128||layer.text.size()>maxAnnotationText||
       (layer.tool==EditTool::Text?layer.text.trimmed().isEmpty():(layer.from==layer.to||!layer.text.isEmpty()))){
        error=QStringLiteral("Invalid annotation type, coordinates, color, width or text.");return false;
    }
    return true;
}
QImage renderAnnotations(const QImage& base,const std::vector<Annotation>& layers,QString& error){
    error.clear();
    if(base.isNull()||!acceptableDimensions(base.width(),base.height())||layers.size()>maxAnnotations){
        error=QStringLiteral("Invalid base image or too many layers (maximum 100).");return {};
    }
    for(const auto& layer:layers)if(!validAnnotation(layer,base.size(),error))return {};
    if(std::none_of(layers.begin(),layers.end(),[](const Annotation& layer){return layer.visible;}))return base;
    auto result=base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if(result.isNull()){error=QStringLiteral("Could not allocate annotation canvas.");return {};}
    for(const auto& layer:layers){
        if(layer.visible&&!paintAnnotation(result,layer.tool,layer.from,layer.to,layer.color,layer.thickness,layer.text)){
            error=QStringLiteral("Could not render annotation.");return {};
        }
    }
    return result;
}
}
