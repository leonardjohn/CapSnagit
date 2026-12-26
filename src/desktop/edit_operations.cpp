#include "desktop/edit_operations.hpp"
#include "core/stitch.hpp"
#include "core/workspace.hpp"
#include <QPainter>
#include <QFont>
#include <QPen>
#include <QPolygonF>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
namespace capsnag {
QImage editImage(const QImage& source, EditTool tool, QPoint from, QPoint to,
                 const QColor& color, int thickness, const QString& text) {
    if (source.isNull()) return {};
    const QRect bounds = source.rect();
    from = QPoint(std::clamp(from.x(),0,source.width()-1), std::clamp(from.y(),0,source.height()-1));
    to = QPoint(std::clamp(to.x(),0,source.width()-1), std::clamp(to.y(),0,source.height()-1));
    QRect region = QRect(from,to).normalized().intersected(bounds);
    if (tool == EditTool::Crop) {
        if (region.width()<2 || region.height()<2) return {};
        return source.copy(region);
    }
    QImage result = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (result.isNull()||!paintAnnotation(result,tool,from,to,color,thickness,text)) return {};
    return result;
}
bool paintAnnotation(QImage& result,EditTool tool,QPoint from,QPoint to,
                     const QColor& color,int thickness,const QString& text){
    if(result.isNull()||tool==EditTool::Crop||!result.rect().contains(from)||!result.rect().contains(to)||
       ((from==to)&&tool!=EditTool::Text)||(tool==EditTool::Text&&text.trimmed().isEmpty()))return false;
    const QRect region=QRect(from,to).normalized().intersected(result.rect());
    QImage part;
    if(tool==EditTool::Pixelate){part=result.copy(region);if(part.isNull())return false;}
    QPainter painter(&result);
    if(!painter.isActive())return false;
    painter.setRenderHint(QPainter::Antialiasing);
    auto ink=color.isValid()?color:QColor(Qt::red);
    thickness=std::clamp(thickness,1,128);
    painter.setPen(QPen(ink, thickness, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (tool) {
    case EditTool::Rectangle: painter.drawRect(region); break;
    case EditTool::Ellipse: painter.drawEllipse(region); break;
    case EditTool::Line: painter.drawLine(from,to); break;
    case EditTool::Arrow: {
        painter.drawLine(from,to);
        const auto angle=std::atan2(double(to.y()-from.y()),double(to.x()-from.x()));
        const double size=std::max(10, thickness*4);
        const QPointF a(to.x()-size*std::cos(angle-0.5), to.y()-size*std::sin(angle-0.5));
        const QPointF b(to.x()-size*std::cos(angle+0.5), to.y()-size*std::sin(angle+0.5));
        painter.setBrush(ink);
        QPolygonF head; head << QPointF(to) << a << b;
        painter.drawPolygon(head);
        break;
    }
    case EditTool::Highlight:
        ink.setAlpha(85); painter.fillRect(region,ink); break;
    case EditTool::Text: {
        QFont font=painter.font(); font.setPixelSize(std::clamp(thickness*5,12,128)); font.setBold(true);
        painter.setFont(font); painter.drawText(from,text.left(2048)); break;
    }
    case EditTool::Pixelate: {
        const int size=std::max(4, thickness*3);
        const auto small=part.scaled(std::max(1,region.width()/size),std::max(1,region.height()/size),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        if(small.isNull()){painter.end();return false;}
        painter.setRenderHint(QPainter::SmoothPixmapTransform,false);
        painter.drawImage(region,small);
        break;
    }
    case EditTool::Redact:
        painter.fillRect(region, Qt::black); break;
    case EditTool::Crop: break;
    }
    painter.end();
    return true;
}
static std::vector<std::uint64_t> lineHashes(const QImage& image,StitchAxis axis) {
    constexpr std::uint64_t basis=14695981039346656037ULL,prime=1099511628211ULL;
    const bool vertical=axis==StitchAxis::Vertical;
    std::vector<std::uint64_t> hashes(std::size_t(vertical?image.height():image.width()),basis);
    for(int y=0;y<image.height();++y){
        const auto* data=image.constScanLine(y);
        if(vertical){auto& h=hashes[std::size_t(y)];for(int i=0;i<image.width()*4;++i){h^=data[i];h*=prime;}}
        else for(int x=0;x<image.width();++x){auto& h=hashes[std::size_t(x)];for(int b=0;b<4;++b){h^=data[x*4+b];h*=prime;}}
    }
    return hashes;
}
QImage appendScrollFrame(const QImage& base,const QImage& frame,QString& error,StitchAxis axis) {
    error.clear();
    const bool vertical=axis==StitchAxis::Vertical;
    if(base.isNull()||frame.isNull()||(vertical?base.width()!=frame.width():base.height()!=frame.height())||
       !acceptableDimensions(base.width(),base.height())||!acceptableDimensions(frame.width(),frame.height())){
        error=vertical?QStringLiteral("Vertical frames require equal widths."):QStringLiteral("Horizontal frames require equal heights.");return {};
    }
    const auto a=base.convertToFormat(QImage::Format_ARGB32),b=frame.convertToFormat(QImage::Format_ARGB32);
    if(a.isNull()||b.isNull()){error=QStringLiteral("Not enough image memory.");return {};}
    const auto overlap=uniqueVerticalOverlap(lineHashes(a,axis),lineHashes(b,axis),16);
    if(!overlap){error=QStringLiteral("No unique exact overlap of at least 16 pixels along the scrolling axis. Use static frames, avoid sticky content and scroll less.");return {};}
    if(vertical){
        for(std::size_t y=0;y<overlap;++y)if(std::memcmp(a.constScanLine(a.height()-int(overlap)+int(y)),b.constScanLine(int(y)),std::size_t(a.width())*4)){
            error=QStringLiteral("Overlap pixel comparison failed.");return {};
        }
    }else{
        for(int y=0;y<a.height();++y)if(std::memcmp(a.constScanLine(y)+(a.width()-int(overlap))*4,b.constScanLine(y),overlap*4)){
            error=QStringLiteral("Overlap pixel comparison failed.");return {};
        }
    }
    const int outW=vertical?a.width():a.width()+b.width()-int(overlap);
    const int outH=vertical?a.height()+b.height()-int(overlap):a.height();
    if(!acceptableDimensions(outW,outH)){error=QStringLiteral("Merged image exceeds pixel bounds.");return {};}
    QImage merged(outW,outH,QImage::Format_ARGB32);
    if(merged.isNull()){error=QStringLiteral("Not enough image memory.");return {};}
    if(vertical){
        for(int y=0;y<a.height();++y)std::memcpy(merged.scanLine(y),a.constScanLine(y),std::size_t(outW)*4);
        for(int y=int(overlap);y<b.height();++y)std::memcpy(merged.scanLine(a.height()+y-int(overlap)),b.constScanLine(y),std::size_t(outW)*4);
    }else{
        for(int y=0;y<outH;++y){std::memcpy(merged.scanLine(y),a.constScanLine(y),std::size_t(a.width())*4);
            std::memcpy(merged.scanLine(y)+a.width()*4,b.constScanLine(y)+overlap*4,std::size_t(b.width()-int(overlap))*4);}
    }
    return merged;
}
}
