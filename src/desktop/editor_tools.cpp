#include "desktop/editor_tools.hpp"
#include "desktop/image_storage.hpp"
#include "core/workspace.hpp"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPolygon>
#include <QPolygonF>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>
namespace capsnag {
QStringList originalStampIds(){return {"check","cross","warning","star","pointer","cursor-marker"};}
QImage decodeStamp(const QByteArray& bytes){
    if(bytes.isEmpty()||bytes.size()>maxStampPngBytes)return {};
    QBuffer buffer;buffer.setData(bytes);if(!buffer.open(QIODevice::ReadOnly))return {};
    QImageReader reader(&buffer,"png");reader.setAutoDetectImageFormat(false);
    const auto size=reader.size();if(size.width()<1||size.height()<1||size.width()>maxStampSide||size.height()>maxStampSide)return {};
    const auto decoded=reader.read();return decoded.size()==size?decoded:QImage{};
}
bool validStamp(const QString& id,const QByteArray& png){
    return id==QStringLiteral("custom")?!decodeStamp(png).isNull():png.isEmpty()&&originalStampIds().contains(id);
}
bool importStamp(const QString& path,QByteArray& png,QString& error){
    error.clear();const QFileInfo info(path);
    if(!info.isFile()||info.isSymLink()||!info.isReadable()||info.size()<=0||info.size()>16LL*1024*1024){
        error=QStringLiteral("Choose a readable local still image (maximum 16 MiB).");return false;
    }
    QImageReader reader(path);reader.setAutoTransform(true);QImageReader::setAllocationLimit(256);
    const auto size=reader.size();const auto format=reader.format().toLower();
    if(size.width()<1||size.height()<1||size.width()>4096||size.height()>4096||
       (format!="png"&&format!="jpeg"&&format!="jpg"&&format!="bmp"&&format!="webp")){
        error=QStringLiteral("Choose a bounded PNG, JPEG, BMP or WebP still image.");return false;
    }
    const auto image=reader.read();
    if(!validRasterStorage(image)||image.width()>4096||image.height()>4096){error=QStringLiteral("Could not decode stamp image.");return false;}
    const auto scaled=(image.width()>maxStampSide||image.height()>maxStampSide)?image.scaled(maxStampSide,maxStampSide,Qt::KeepAspectRatio,Qt::SmoothTransformation):image;
    QImage clean(scaled.size(),QImage::Format_ARGB32);if(clean.isNull()){error=QStringLiteral("Could not allocate stamp.");return false;}
    clean.fill(Qt::transparent);
    {QPainter p(&clean);
        if(scaled.isNull()||!p.isActive()){error=QStringLiteral("Could not prepare stamp pixels.");return false;}
        p.setCompositionMode(QPainter::CompositionMode_Source);p.drawImage(0,0,scaled);
        if(!p.end()){error=QStringLiteral("Could not finalize stamp pixels.");return false;}
    }
    for(int y=0;y<clean.height();++y){
        auto* pixels=reinterpret_cast<QRgb*>(clean.scanLine(y));
        for(int x=0;x<clean.width();++x)if(!qAlpha(pixels[x]))pixels[x]=0;
    }
    QByteArray encoded;QBuffer out(&encoded);out.open(QIODevice::WriteOnly);QImageWriter writer(&out,"png");
    if(!writer.write(clean)||encoded.size()>maxStampPngBytes||!validStamp("custom",encoded)){
        error=QStringLiteral("Custom stamp exceeds the 48 KiB limit or failed to encode.");return false;
    }
    png=std::move(encoded);return true;
}
QRect imageDisplayRect(QSize view,QSize image,int zoom){
    if(!acceptableDimensions(image.width(),image.height())||view.width()<=24||view.height()<=24)return {};
    QSize size=image;
    if(zoom==0){size.scale(view-QSize(24,24),Qt::KeepAspectRatio);size=size.expandedTo(QSize(1,1));}
    else{
        if(zoom!=25&&zoom!=50&&zoom!=100&&zoom!=150&&zoom!=200)return {};
        size=QSize(std::max(1,int((qint64(image.width())*zoom+50)/100)),std::max(1,int((qint64(image.height())*zoom+50)/100)));
    }
    return QRect(QPoint(std::max(12,(view.width()-size.width())/2),std::max(12,(view.height()-size.height())/2)),size);
}
QPoint imageCoordinate(QRect display,QSize image,QPoint point){
    if(display.isEmpty()||!acceptableDimensions(image.width(),image.height()))return {};
    return {int(std::clamp((qint64(point.x())-display.x())*image.width()/display.width(),qint64(0),qint64(image.width()-1))),
            int(std::clamp((qint64(point.y())-display.y())*image.height()/display.height(),qint64(0),qint64(image.height()-1)))};
}
QRect annotationAnchors(const Annotation& layer){
    QRect r(layer.from,layer.to);r=r.normalized();
    for(const auto p:layer.points)r=r.united(QRect(p,QSize(1,1)));
    return r;
}
QRect annotationHitBounds(const Annotation& layer,QSize canvas){
    auto r=annotationAnchors(layer);int pad=std::max(4,layer.thickness/2);
    if(layer.tool==EditTool::Step)pad=std::max(8,layer.thickness*3);
    else if(layer.tool==EditTool::Arrow||layer.tool==EditTool::ArrowOpen||layer.tool==EditTool::ArrowDouble)pad=std::max(pad,std::max(10,layer.thickness*4));
    else if(layer.tool==EditTool::Marker)pad=std::max(pad,layer.thickness*3/2+2);
    else if(layer.tool==EditTool::Text){
        QFont font;if(!layer.fontFamily.isEmpty())font.setFamily(layer.fontFamily);font.setPixelSize(std::clamp(layer.thickness*5,12,128));font.setBold(layer.bold);font.setItalic(layer.italic);font.setUnderline(layer.underline);
        r=QFontMetrics(font).boundingRect(layer.text).translated(layer.from);
        if(layer.textAlignment==1)r.translate(-r.width()/2,0);else if(layer.textAlignment==2)r.translate(-r.width(),0);
        pad=4;
    }else if(layer.tool==EditTool::Callout){
        // Conservative control-point estimate, not a hit mask of every rendered glyph.
        QFont font;if(!layer.fontFamily.isEmpty())font.setFamily(layer.fontFamily);font.setPixelSize(std::clamp(layer.thickness*3,12,72));font.setBold(layer.bold);font.setItalic(layer.italic);font.setUnderline(layer.underline);
        auto box=QFontMetrics(font).boundingRect(QRect(0,0,std::min(canvas.width(),320),canvas.height()),Qt::TextWordWrap,layer.text);
        box.moveTopLeft(layer.from);r=r.united(box);pad=8;
    }
    return r.adjusted(-pad,-pad,pad,pad).intersected(QRect(QPoint(0,0),canvas));
}
namespace {
double segmentDistanceSquared(QPointF p,QPointF a,QPointF b){
    const double dx=b.x()-a.x(),dy=b.y()-a.y(),length=dx*dx+dy*dy;
    if(length<=0.0){const double x=p.x()-a.x(),y=p.y()-a.y();return x*x+y*y;}
    const double t=std::clamp(((p.x()-a.x())*dx+(p.y()-a.y())*dy)/length,0.0,1.0);
    const double x=p.x()-(a.x()+t*dx),y=p.y()-(a.y()+t*dy);return x*x+y*y;
}
bool nearSegment(QPoint point,QPointF a,QPointF b,double tolerance){
    return segmentDistanceSquared(QPointF(point),a,b)<=tolerance*tolerance;
}
bool nearPolyline(QPoint point,const std::vector<QPoint>& points,double tolerance){
    if(points.size()<2)return false;
    for(std::size_t i=1;i<points.size();++i)
        if(nearSegment(point,points[i-1],points[i],tolerance))return true;
    return false;
}
bool insideEllipse(QPoint point,QRect region,bool filled,double tolerance){
    region=region.normalized();
    const double rx=std::max(0.5,(region.width()-1)/2.0),ry=std::max(0.5,(region.height()-1)/2.0);
    const double cx=region.left()+(region.width()-1)/2.0,cy=region.top()+(region.height()-1)/2.0;
    const double nx=(point.x()-cx)/rx,ny=(point.y()-cy)/ry,value=nx*nx+ny*ny;
    if(filled)return value<=1.0+tolerance/std::max(1.0,std::min(rx,ry));
    return std::abs(value-1.0)<=tolerance*2.0/std::max(1.0,std::min(rx,ry));
}
bool pointInPolygon(QPoint point,const std::vector<QPoint>& points){
    if(points.size()<3)return false;
    QPolygon polygon;polygon.reserve(int(points.size()));for(const auto p:points)polygon.append(p);
    return polygon.containsPoint(point,Qt::OddEvenFill);
}
bool nearPath(QPoint point,const std::vector<QPoint>& points,double tolerance,bool closed=false){
    if(points.size()<2)return false;
    if(nearPolyline(point,points,tolerance))return true;
    return closed&&points.front()!=points.back()&&nearSegment(point,QPointF(points.back()),QPointF(points.front()),tolerance);
}
bool filledShape(const Annotation& layer){
    if(layer.fillStyle==0)return false;
    if(layer.fillStyle>=1)return true;
    return layer.tool==EditTool::FilledRectangle||layer.tool==EditTool::FilledEllipse||layer.tool==EditTool::FilledPolygon;
}
bool hitRectangle(const QRect& bounds,QPoint point,int tolerance,bool filled){
    if(filled)return bounds.contains(point);
    const QRect outer=bounds.adjusted(-tolerance,-tolerance,tolerance,tolerance);
    const QRect inner=bounds.adjusted(tolerance,tolerance,-tolerance,-tolerance);
    return outer.contains(point)&&(inner.width()<=0||inner.height()<=0||!inner.contains(point));
}
bool hitEllipse(const QRect& bounds,QPoint point,int tolerance,bool filled){
    const double rx=std::max(0.5,double(bounds.width()-1)/2.0),ry=std::max(0.5,double(bounds.height()-1)/2.0);
    const double cx=double(bounds.left())+(double(bounds.width())-1.0)/2.0,cy=double(bounds.top())+(double(bounds.height())-1.0)/2.0;
    const auto value=[&](double xRadius,double yRadius){const double x=(double(point.x())-cx)/xRadius,y=(double(point.y())-cy)/yRadius;return x*x+y*y;};
    if(filled)return value(rx,ry)<=1.0;
    const double outer=value(rx+tolerance,ry+tolerance);
    if(rx<=tolerance||ry<=tolerance)return outer<=1.0;
    const double inner=value(rx-tolerance,ry-tolerance);
    return outer<=1.0&&inner>=1.0;
}
bool pointInTriangle(QPoint point,QPoint a,QPoint b,QPoint c){
    const auto cross=[](QPoint x,QPoint y,QPoint z){return double(y.x()-x.x())*double(z.y()-x.y())-double(y.y()-x.y())*double(z.x()-x.x());};
    const double x=cross(a,b,point),y=cross(b,c,point),z=cross(c,a,point);
    const bool negative=x<0.0||y<0.0||z<0.0,positive=x>0.0||y>0.0||z>0.0;
    return !(negative&&positive);
}
bool hitArrowHead(QPoint point,QPoint tip,QPoint other,int tolerance,int thickness,bool filled){
    const double dx=double(tip.x())-other.x(),dy=double(tip.y())-other.y(),length=std::hypot(dx,dy);
    if(length<=0.0)return false;
    double size=double(std::max(10,thickness*4));if(!filled)size=std::min(size,length*0.45);
    const double angle=std::atan2(dy,dx);
    const QPoint left(int(std::lround(tip.x()-size*std::cos(angle-0.5))),int(std::lround(tip.y()-size*std::sin(angle-0.5))));
    const QPoint right(int(std::lround(tip.x()-size*std::cos(angle+0.5))),int(std::lround(tip.y()-size*std::sin(angle+0.5))));
    return filled?pointInTriangle(point,tip,left,right):
        nearSegment(point,QPointF(tip),QPointF(left),tolerance)||nearSegment(point,QPointF(left),QPointF(right),tolerance)||nearSegment(point,QPointF(right),QPointF(tip),tolerance);
}
bool preciseAnnotationHit(const Annotation& layer,QSize canvas,QPoint point){
    const int tolerance=std::max(4,layer.thickness/2+2);
    const QRect bounds=QRect(layer.from,layer.to).normalized();
    switch(layer.tool){
    case EditTool::Rectangle:case EditTool::FilledRectangle:
        return hitRectangle(bounds,point,tolerance,filledShape(layer));
    case EditTool::Ellipse:case EditTool::FilledEllipse:
        return hitEllipse(bounds,point,tolerance,filledShape(layer));
    case EditTool::Polygon:case EditTool::FilledPolygon:
        return (filledShape(layer)&&pointInPolygon(point,layer.points))||nearPath(point,layer.points,tolerance,true);
    case EditTool::Pen:
        return nearPath(point,layer.points,std::max(4.0,double(layer.thickness)/2.0));
    case EditTool::Marker:
        return nearPath(point,layer.points,std::max(4.0,double(layer.thickness)*1.5));
    case EditTool::Line:case EditTool::DashedLine:
        return nearSegment(point,QPointF(layer.from),QPointF(layer.to),tolerance);
    case EditTool::Arrow:
        return nearSegment(point,QPointF(layer.from),QPointF(layer.to),tolerance)||hitArrowHead(point,layer.to,layer.from,tolerance,layer.thickness,true);
    case EditTool::ArrowOpen:case EditTool::ArrowDouble:
        return nearSegment(point,QPointF(layer.from),QPointF(layer.to),tolerance)||
            hitArrowHead(point,layer.to,layer.from,tolerance,layer.thickness,false)||
            (layer.tool==EditTool::ArrowDouble&&hitArrowHead(point,layer.from,layer.to,tolerance,layer.thickness,false));
    default:
        return annotationHitBounds(layer,canvas).contains(point);
    }
}
}
int hitAnnotation(const std::vector<Annotation>& layers,QSize canvas,QPoint point){
    if(!QRect(QPoint(0,0),canvas).contains(point))return -1;
    for(std::size_t i=layers.size();i>0;--i){
        const auto& layer=layers[i-1];
        if(layer.visible&&annotationHitBounds(layer,canvas).contains(point)&&preciseAnnotationHit(layer,canvas,point))return int(i-1);
    }return -1;
}
bool translateAnnotation(Annotation& layer,QSize canvas,QPoint delta,int grid,QString& error){
    if(!validAnnotation(layer,canvas,error))return false;
    auto box=annotationAnchors(layer);const int left=-box.left(),right=canvas.width()-1-box.right(),top=-box.top(),bottom=canvas.height()-1-box.bottom();
    qint64 dx=delta.x(),dy=delta.y();
    if(grid==8||grid==16){
        dx=std::llround(double(qint64(box.left())+dx)/grid)*grid-box.left();
        dy=std::llround(double(qint64(box.top())+dy)/grid)*grid-box.top();
    }else if(grid!=0){error=QStringLiteral("Unsupported snap grid.");return false;}
    QPoint move{int(std::clamp(dx,qint64(left),qint64(right))),int(std::clamp(dy,qint64(top),qint64(bottom)))};
    auto updated=layer;updated.from+=move;updated.to+=move;for(auto& p:updated.points)p+=move;
    if(!validAnnotation(updated,canvas,error))return false;layer=std::move(updated);return true;
}
bool alignAnnotation(Annotation& layer,QSize canvas,LayerAlign align,QString& error){
    if(!validAnnotation(layer,canvas,error))return false;
    const auto b=annotationAnchors(layer);QPoint delta;
    switch(align){
    case LayerAlign::Left:delta.setX(-b.left());break;
    case LayerAlign::HorizontalCenter:delta.setX((canvas.width()-b.width())/2-b.left());break;
    case LayerAlign::Right:delta.setX(canvas.width()-1-b.right());break;
    case LayerAlign::Top:delta.setY(-b.top());break;
    case LayerAlign::VerticalCenter:delta.setY((canvas.height()-b.height())/2-b.top());break;
    case LayerAlign::Bottom:delta.setY(canvas.height()-1-b.bottom());break;
    }
    return translateAnnotation(layer,canvas,delta,0,error);
}
namespace {
bool groupBounds(const std::vector<Annotation>& layers,const std::vector<int>& selection,QSize canvas,QRect& bounds,QString& error){
    error.clear();
    if(selection.size()<2||selection.size()>layers.size()||selection.size()>maxAnnotations){
        error=QStringLiteral("Select at least two distinct visible layers.");return false;
    }
    QSet<int> seen;
    for(int index:selection){
        if(index<0||std::size_t(index)>=layers.size()||seen.contains(index)){
            error=QStringLiteral("Invalid or duplicate layer selection.");return false;
        }
        const auto& layer=layers[std::size_t(index)];
        if(!validAnnotation(layer,canvas,error))return false;
        if(!layer.visible||isPrivacyTool(layer.tool)||layer.tool==EditTool::TextPatch){
            error=QStringLiteral("Hidden layers, privacy effects and text patches cannot be moved or aligned as a group. Review them individually.");return false;
        }
        const auto anchors=annotationAnchors(layer);
        bounds=seen.isEmpty()?anchors:bounds.united(anchors);seen.insert(index);
    }
    return true;
}
}
bool translateAnnotationGroup(std::vector<Annotation>& layers,const std::vector<int>& selection,QSize canvas,QPoint delta,int grid,QString& error){
    QRect bounds;
    if(!groupBounds(layers,selection,canvas,bounds,error))return false;
    if(grid!=0&&grid!=8&&grid!=16){error=QStringLiteral("Unsupported group snap grid.");return false;}
    qint64 dx=delta.x(),dy=delta.y();
    if(grid){
        dx=std::llround(double(qint64(bounds.left())+dx)/grid)*grid-bounds.left();
        dy=std::llround(double(qint64(bounds.top())+dy)/grid)*grid-bounds.top();
    }
    const QPoint move{int(std::clamp(dx,qint64(-bounds.left()),qint64(canvas.width()-1-bounds.right()))),
                      int(std::clamp(dy,qint64(-bounds.top()),qint64(canvas.height()-1-bounds.bottom())))};
    if(move.isNull()){error=QStringLiteral("Group anchors would not move.");return false;}
    auto candidate=layers;
    for(int index:selection)if(!translateAnnotation(candidate[std::size_t(index)],canvas,move,0,error))return false;
    layers=std::move(candidate);return true;
}
bool alignAnnotationGroup(std::vector<Annotation>& layers,const std::vector<int>& selection,QSize canvas,LayerAlign align,QString& error){
    QRect bounds;
    if(!groupBounds(layers,selection,canvas,bounds,error))return false;
    auto candidate=layers;bool changed=false;
    for(int index:selection){
        auto& layer=candidate[std::size_t(index)];const auto b=annotationAnchors(layer);QPoint delta;
        switch(align){
        case LayerAlign::Left:delta.setX(bounds.left()-b.left());break;
        case LayerAlign::HorizontalCenter:delta.setX(bounds.left()+(bounds.width()-b.width())/2-b.left());break;
        case LayerAlign::Right:delta.setX(bounds.right()-b.right());break;
        case LayerAlign::Top:delta.setY(bounds.top()-b.top());break;
        case LayerAlign::VerticalCenter:delta.setY(bounds.top()+(bounds.height()-b.height())/2-b.top());break;
        case LayerAlign::Bottom:delta.setY(bounds.bottom()-b.bottom());break;
        default:error=QStringLiteral("Unsupported group alignment.");return false;
        }
        if(!delta.isNull()){if(!translateAnnotation(layer,canvas,delta,0,error))return false;changed=true;}
    }
    if(!changed){error=QStringLiteral("Selected anchors already align.");return false;}
    layers=std::move(candidate);return true;
}
bool styleable(EditTool t){return usesLineStyleSchema(t)||t==EditTool::Arrow||t==EditTool::Line||t==EditTool::Rectangle||t==EditTool::Ellipse||
    t==EditTool::FilledRectangle||t==EditTool::FilledEllipse||t==EditTool::Pen||t==EditTool::Marker||t==EditTool::Highlight||
    t==EditTool::Text||t==EditTool::Callout||t==EditTool::Step||t==EditTool::Stamp;}
QString defaultStylePath(){const auto root=QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);return root.isEmpty()?QString{}:QDir(root).filePath("editor-styles.json");}
bool validStyles(const std::vector<EditorStyle>& styles,QString& error){
    error.clear();QSet<QString> names;
    if(styles.size()>24){error=QStringLiteral("At most 24 quick styles.");return false;}
    for(const auto& style:styles){
        const auto n=style.name.trimmed();
        if(n.isEmpty()||n!=style.name||n.size()>64||n.contains(QChar(u'\0'))||n.contains('\n')||n.contains('\r')||
           names.contains(n.toCaseFolded())||!style.color.isValid()||style.width<1||style.width>128){
            error=QStringLiteral("Invalid or duplicate quick style.");return false;
        }names.insert(n.toCaseFolded());
    }return true;
}
bool loadStyles(const QString& path,std::vector<EditorStyle>& styles,QString& error){
    error.clear();QFileInfo info(path);
    if(path.isEmpty()||info.isSymLink()||(info.exists()&&(!info.isFile()||info.size()>65536))){
        error=QStringLiteral("Invalid local quick-style file.");return false;
    }
    if(!info.exists()){styles.clear();return true;}
    QFile f(path);if(!f.open(QIODevice::ReadOnly)){error=QStringLiteral("Could not read styles.");return false;}
    auto data=f.read(65537);QJsonParseError pe;auto root=QJsonDocument::fromJson(data,&pe);
    if(data.size()>65536||!f.atEnd()||pe.error!=QJsonParseError::NoError||!root.isObject()||root.object().size()!=2||
       root.object().value("schema").toDouble(-1)!=1||!root.object().value("styles").isArray()){
        error=QStringLiteral("Invalid quick-style schema.");return false;
    }
    const auto rows=root.object().value("styles").toArray();if(rows.size()>24){error=QStringLiteral("Too many quick styles.");return false;}
    std::vector<EditorStyle> candidate;static const QRegularExpression syntax("^#[0-9a-fA-F]{8}$");
    for(const auto& row:rows){
        auto o=row.toObject();auto w=o.value("width").toDouble(-1);auto color=o.value("color").toString();
        if(o.size()!=3||!o.value("name").isString()||!syntax.match(color).hasMatch()||w<1||w>128||w!=int(w)){
            error=QStringLiteral("Invalid quick-style entry.");return false;
        }candidate.push_back({o.value("name").toString(),QColor(color),int(w)});
    }
    if(!validStyles(candidate,error))return false;styles=std::move(candidate);return true;
}
bool saveStyles(const QString& path,const std::vector<EditorStyle>& styles,QString& error){
    if(!validStyles(styles,error))return false;QFileInfo info(path);
    if(path.isEmpty()||info.isSymLink()||(info.exists()&&!info.isFile())||!QDir().mkpath(info.absolutePath())){
        error=QStringLiteral("Invalid quick-style destination.");return false;
    }
    QJsonArray rows;for(const auto& style:styles)rows.append(QJsonObject{{"name",style.name},{"width",style.width},{"color",style.color.name(QColor::HexArgb)}});
    const auto bytes=QJsonDocument(QJsonObject{{"schema",1},{"styles",rows}}).toJson(QJsonDocument::Compact);
    QSaveFile f(path);f.setDirectWriteFallback(false);
    if(!f.open(QIODevice::WriteOnly)){error=QStringLiteral("Could not write quick styles.");return false;}
#ifndef Q_OS_WIN
    if(!f.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)){f.cancelWriting();error=QStringLiteral("Could not protect quick-style settings.");return false;}
#endif
    if(f.write(bytes)!=bytes.size()||!f.commit()){error=QStringLiteral("Could not commit quick styles.");return false;}
    return true;
}
}
