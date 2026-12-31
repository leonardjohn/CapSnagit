#include "desktop/edit_operations.hpp"
#include "desktop/editor_tools.hpp"
#include "desktop/image_storage.hpp"
#include "core/stitch.hpp"
#include "core/workspace.hpp"
#include <QPainter>
#include <QLinearGradient>
#include <QFont>
#include <QPen>
#include <QPolygonF>
#include <QPolygon>
#include <QFontMetrics>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include <utility>
namespace capsnag {
bool isStrokeTool(EditTool tool){return tool==EditTool::Pen||tool==EditTool::Marker;}
bool isPolygonTool(EditTool tool){return tool==EditTool::Polygon||tool==EditTool::FilledPolygon;}
bool isGeometryTool(EditTool tool){return tool==EditTool::Crop||tool==EditTool::CutRows||tool==EditTool::CutColumns;}
bool isPrivacyTool(EditTool tool){return tool==EditTool::Redact||tool==EditTool::Pixelate||tool==EditTool::Blur;}
static QImage cutBand(const QImage& source,QRect region,bool rows){
    const int removed=rows?region.height():region.width();
    const int first=rows?region.top():region.left(),last=first+removed;
    const int width=source.width()-(rows?0:removed),height=source.height()-(rows?removed:0);
    if(removed<=0||!acceptableDimensions(width,height))return {};
    const auto input=source.convertToFormat(QImage::Format_ARGB32);
    QImage output(width,height,QImage::Format_ARGB32);
    if(input.isNull()||output.isNull())return {};
    if(rows){
        for(int y=0;y<height;++y)std::memcpy(output.scanLine(y),input.constScanLine(y<first?y:y+removed),std::size_t(width)*4);
    }else{
        for(int y=0;y<height;++y){
            if(first>0)std::memcpy(output.scanLine(y),input.constScanLine(y),std::size_t(first)*4);
            if(last<source.width())std::memcpy(output.scanLine(y)+first*4,input.constScanLine(y)+last*4,std::size_t(source.width()-last)*4);
        }
    }
    return output;
}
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
    if(tool==EditTool::CutRows||tool==EditTool::CutColumns)return cutBand(source,region,tool==EditTool::CutRows);
    QImage result = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (result.isNull()||!paintAnnotation(result,tool,from,to,color,thickness,text)) return {};
    return result;
}
bool paintAnnotation(QImage& result,EditTool tool,QPoint from,QPoint to,
                     const QColor& color,int thickness,const QString& text,const std::vector<QPoint>& points,const QByteArray& asset,
                     const QString& fontFamily,int textAlignment,bool bold,bool italic,bool underline,int fillStyle,const QColor& fillColor2){
    if(result.isNull()||isGeometryTool(tool)||tool==EditTool::Select||!result.rect().contains(from)||!result.rect().contains(to)||
       (from==to&&tool!=EditTool::Text&&tool!=EditTool::Step&&!isStrokeTool(tool)&&!isPolygonTool(tool))||
       ((tool==EditTool::Text||tool==EditTool::Callout||tool==EditTool::Step)&&text.trimmed().isEmpty()))return false;
    if(isStrokeTool(tool)&&(points.size()<2||points.size()>maxStrokePoints||
       !std::all_of(points.begin(),points.end(),[&](QPoint p){return result.rect().contains(p); })))return false;
    if(isPolygonTool(tool)&&(points.size()<4||points.size()>maxStrokePoints||points.front()!=from||points.back()!=from||
       !std::all_of(points.begin(),points.end(),[&](QPoint p){return result.rect().contains(p); })))return false;
    const QRect region=QRect(from,to).normalized().intersected(result.rect());
    QImage part;
    if(tool==EditTool::Pixelate||tool==EditTool::Blur||tool==EditTool::Magnify){
        QRect sample=region;
        if(tool==EditTool::Magnify){
            const int w=std::max(1,region.width()/2),h=std::max(1,region.height()/2);
            sample=QRect(region.left()+(region.width()-w)/2,region.top()+(region.height()-h)/2,w,h);
        }
        part=result.copy(sample);if(part.isNull())return false;
    }
    QPainter painter(&result);
    if(!painter.isActive())return false;
    painter.setRenderHint(QPainter::Antialiasing);
    auto ink=color.isValid()?color:QColor(Qt::red);
    thickness=std::clamp(thickness,1,128);
    painter.setPen(QPen(ink, thickness, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const bool fillTool=tool==EditTool::Rectangle||tool==EditTool::Ellipse||tool==EditTool::FilledRectangle||tool==EditTool::FilledEllipse||isPolygonTool(tool);
    if((fillTool&&(fillStyle< -1||fillStyle>3||(fillStyle==2?!fillColor2.isValid():fillColor2.isValid())))||
       (!fillTool&&(fillStyle!=-1||fillColor2.isValid())))return false;
    const auto fillBrush=[&](const QRect& area){
        const int style=fillStyle==-1?((tool==EditTool::FilledRectangle||tool==EditTool::FilledEllipse||tool==EditTool::FilledPolygon)?1:0):fillStyle;
        if(style==0)return QBrush(Qt::NoBrush);
        if(style==1)return QBrush(ink);
        if(style==2){QLinearGradient gradient(area.topLeft(),area.bottomRight());gradient.setColorAt(0.0,ink);gradient.setColorAt(1.0,fillColor2);return QBrush(gradient);}
        return QBrush(ink,Qt::Dense4Pattern);
    };
    switch (tool) {
    case EditTool::Rectangle:case EditTool::FilledRectangle:painter.setBrush(fillBrush(region));painter.drawRect(region);break;
    case EditTool::Ellipse:case EditTool::FilledEllipse:painter.setBrush(fillBrush(region));painter.drawEllipse(region);break;
    case EditTool::Polygon:case EditTool::FilledPolygon:{
        if(points.size()<4)return false;
        QPolygon shape;shape.reserve(int(points.size()));QRect bounds;
        for(const auto point:points){shape.append(point);bounds=bounds.isNull()?QRect(point,QSize(1,1)):bounds.united(QRect(point,QSize(1,1)));}
        painter.setBrush(fillBrush(bounds));painter.drawPolygon(shape);break;
    }
    case EditTool::Pen:case EditTool::Marker:{
        if(tool==EditTool::Marker){ink.setAlpha(std::min(ink.alpha(),105));painter.setPen(QPen(ink,std::min(128,thickness*3),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));}
        QPolygon polygon;polygon.reserve(int(points.size()));for(auto p:points)polygon.append(p);
        painter.drawPolyline(polygon);break;
    }
    case EditTool::Line: painter.drawLine(from,to); break;
    case EditTool::DashedLine:{
        // Flat caps preserve gaps even with thicker dashed strokes.
        painter.setPen(QPen(ink,thickness,Qt::DashLine,Qt::FlatCap,Qt::RoundJoin));
        painter.drawLine(from,to);break;
    }
    case EditTool::ArrowOpen:case EditTool::ArrowDouble:{
        const double dx=double(to.x())-from.x(),dy=double(to.y())-from.y();
        const double length=std::hypot(dx,dy);
        // Heads stay proportional for short segments and do not consume the middle.
        const double size=std::min(double(std::max(10,thickness*4)),length*0.45);
        const double angle=std::atan2(dy,dx);
        painter.drawLine(from,to);
        const auto head=[&](QPoint tip,double direction){
            const QPointF a(tip.x()-size*std::cos(direction-0.5),tip.y()-size*std::sin(direction-0.5));
            const QPointF b(tip.x()-size*std::cos(direction+0.5),tip.y()-size*std::sin(direction+0.5));
            QPolygonF shape;shape<<a<<QPointF(tip)<<b;
            if(tool==EditTool::ArrowOpen){painter.setBrush(Qt::NoBrush);painter.drawPolyline(shape);}
            else{painter.setBrush(ink);painter.drawPolygon(shape);}
        };
        head(to,angle);
        if(tool==EditTool::ArrowDouble)head(from,angle+3.141592653589793);
        break;
    }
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
        QFont font=painter.font();if(!fontFamily.isEmpty())font.setFamily(fontFamily);
        font.setPixelSize(std::clamp(thickness*5,12,128));font.setBold(bold);font.setItalic(italic);font.setUnderline(underline);
        painter.setFont(font);
        const auto value=text.left(2048);const int width=QFontMetrics(font).horizontalAdvance(value);
        QPoint origin=from;if(textAlignment==1)origin.rx()-=width/2;else if(textAlignment==2)origin.rx()-=width;
        painter.drawText(origin,value);break;
    }
    case EditTool::TextPatch:{
        ink.setAlpha(255);painter.fillRect(region,ink);
        if(!text.isEmpty()){
            painter.setClipRect(region);
            QFont font=painter.font();if(!fontFamily.isEmpty())font.setFamily(fontFamily);
            font.setPixelSize(std::clamp(thickness*4,6,128));font.setBold(bold&&!fontFamily.isEmpty());font.setItalic(italic);font.setUnderline(underline);painter.setFont(font);
            const int brightness=(ink.red()*299+ink.green()*587+ink.blue()*114)/1000;
            painter.setPen(brightness>=150?Qt::black:Qt::white);
            const Qt::Alignment alignment=textAlignment==1?Qt::AlignHCenter:textAlignment==2?Qt::AlignRight:Qt::AlignLeft;
            painter.drawText(region,Qt::TextWordWrap|alignment|Qt::AlignVCenter,text);
        }
        break;
    }
    case EditTool::Callout:{
        QFont font=painter.font();if(!fontFamily.isEmpty())font.setFamily(fontFamily);
        font.setPixelSize(std::clamp(thickness*3,12,72));font.setBold(bold);font.setItalic(italic);font.setUnderline(underline);painter.setFont(font);
        const int maxW=std::max(1,std::min(result.width(),320)),maxH=result.height();
        const int padding=std::min(8,std::max(0,(maxW-1)/4));
        const QRect measure(0,0,std::max(1,maxW-2*padding),maxH);
        const QRect measured=QFontMetrics(font).boundingRect(measure,Qt::TextWordWrap|Qt::AlignLeft,text);
        const int boxW=std::clamp(measured.width()+2*padding,1,maxW),boxH=std::clamp(measured.height()+2*padding,1,maxH);
        QRect box(std::clamp(from.x(),0,result.width()-boxW),std::clamp(from.y(),0,result.height()-boxH),boxW,boxH);
        painter.drawLine(box.center(),to);painter.setBrush(Qt::white);painter.drawRoundedRect(box,5,5);
        painter.setPen(Qt::black);
        const Qt::Alignment alignment=textAlignment==1?Qt::AlignHCenter:textAlignment==2?Qt::AlignRight:Qt::AlignLeft;
        painter.drawText(box.adjusted(padding,padding,-padding,-padding),Qt::TextWordWrap|alignment|Qt::AlignVCenter,text);
        break;
    }
    case EditTool::Step:{
        bool ok=false;const int n=text.toInt(&ok);if(!ok||n<1||n>999){painter.end();return false;}
        const int radius=std::max(8,thickness*3);
        ink.setAlpha(255);painter.setBrush(ink);painter.setPen(QPen(Qt::white,1));
        const QRect circle(from.x()-radius,from.y()-radius,2*radius,2*radius);painter.drawEllipse(circle);
        QFont font=painter.font();font.setPixelSize(std::max(8,radius*(n<100?1:2)/ (n<100?1:3)));font.setBold(true);painter.setFont(font);
        const int brightness=(ink.red()*299+ink.green()*587+ink.blue()*114)/1000;
        painter.setPen(brightness>=150?Qt::black:Qt::white);painter.drawText(circle,Qt::AlignCenter,text);
        break;
    }
    case EditTool::Spotlight:{
        const QColor dim(0,0,0,std::min(230,thickness*8));
        painter.fillRect(QRect(0,0,result.width(),region.top()),dim);
        painter.fillRect(QRect(0,region.bottom()+1,result.width(),result.height()-region.bottom()-1),dim);
        painter.fillRect(QRect(0,region.top(),region.left(),region.height()),dim);
        painter.fillRect(QRect(region.right()+1,region.top(),result.width()-region.right()-1,region.height()),dim);
        break;
    }
    case EditTool::Magnify:
        painter.setRenderHint(QPainter::SmoothPixmapTransform,true);painter.drawImage(region,part);
        painter.setBrush(Qt::NoBrush);painter.drawRect(region);break;
    case EditTool::Blur:case EditTool::Pixelate: {
        const int size=std::max(4, thickness*3);
        const auto small=part.scaled(std::max(1,region.width()/size),std::max(1,region.height()/size),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        if(small.isNull()){painter.end();return false;}
        painter.setRenderHint(QPainter::SmoothPixmapTransform,tool==EditTool::Blur);
        painter.drawImage(region,small);
        break;
    }
    case EditTool::Stamp:{
        if(!validStamp(text,asset)){painter.end();return false;}
        const QRectF rect(region);const auto xy=[&](double x,double y){return QPointF(rect.left()+x*(rect.width()-1),rect.top()+y*(rect.height()-1));};
        if(text=="custom"){
            const auto image=decodeStamp(asset);QSize size=image.size();size.scale(region.size(),Qt::KeepAspectRatio);
            painter.setRenderHint(QPainter::SmoothPixmapTransform,true);
            size=size.expandedTo(QSize(1,1));
            painter.save();painter.setClipRect(region);
            painter.drawImage(QRect(QPoint(region.x()+(region.width()-size.width())/2,region.y()+(region.height()-size.height())/2),size),image);painter.restore();
        }else{
            painter.save();painter.setClipRect(region);
            painter.setPen(QPen(ink,std::clamp(double(thickness),1.0,std::max(1.0,std::min(rect.width(),rect.height())/4)),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            if(text=="check"){QPolygonF p;p<<xy(.16,.53)<<xy(.40,.78)<<xy(.86,.21);painter.drawPolyline(p);}
            else if(text=="cross"){painter.drawLine(xy(.20,.20),xy(.80,.80));painter.drawLine(xy(.80,.20),xy(.20,.80));}
            else if(text=="warning"){QPolygonF p;p<<xy(.50,.10)<<xy(.91,.88)<<xy(.09,.88);painter.drawPolygon(p);painter.drawLine(xy(.5,.36),xy(.5,.61));painter.drawPoint(xy(.5,.73));}
            else if(text=="star"){QPolygonF p;for(int n=0;n<10;++n){const double a=n*3.141592653589793/5-3.141592653589793/2,rad=n%2?.20:.43;p<<xy(.5+std::cos(a)*rad,.5+std::sin(a)*rad);}painter.setBrush(ink);painter.drawPolygon(p);}
            else if(text=="pointer"){QPolygonF p;p<<xy(.18,.08)<<xy(.84,.56)<<xy(.52,.61)<<xy(.61,.91)<<xy(.42,.94)<<xy(.33,.66)<<xy(.14,.81);painter.setBrush(ink);painter.drawPolygon(p);}
            else if(text=="cursor-marker"){
                // Original high-contrast marker; its top-left anchor denotes the sampled position.
                // No native cursor imagery is extracted or reconstructed.
                QPolygonF p;p<<xy(0,0)<<xy(.90,.52)<<xy(.56,.58)<<xy(.74,.89)<<xy(.53,.98)<<xy(.35,.65)<<xy(.12,.84);
                painter.setPen(QPen(Qt::white,std::clamp(double(thickness),1.0,std::max(1.0,std::min(rect.width(),rect.height())/4)),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                painter.setBrush(ink);painter.drawPolygon(p);
            }
            painter.restore();
        }
        break;
    }
    case EditTool::Redact:
        painter.fillRect(region, Qt::black); break;
    case EditTool::Crop:case EditTool::CutRows:case EditTool::CutColumns:case EditTool::Select:break;
    }
    painter.end();
    return true;
}
QImage addImageFrame(const QImage& source,int border,int shadow,const QColor& color,QString& error){
    error.clear();
    if(source.isNull()||border<0||border>128||shadow<0||shadow>64||(border==0&&shadow==0)||!color.isValid()||
       !acceptableDimensions(source.width(),source.height())){
        error=QStringLiteral("Invalid border or shadow size.");return {};
    }
    const int pad=border+shadow,w=source.width()+2*pad,h=source.height()+2*pad;
    if(!acceptableDimensions(w,h)){error=QStringLiteral("Framed image exceeds the pixel limit.");return {};}
    QImage out(w,h,QImage::Format_ARGB32);if(out.isNull()){error=QStringLiteral("Not enough image memory.");return {};}
    out.fill(Qt::transparent);
    const QRect frame(shadow,shadow,source.width()+2*border,source.height()+2*border);
    QPainter painter(&out);if(!painter.isActive()){error=QStringLiteral("Could not render frame.");return {};}
    // Feathered shadow, bounded to the new canvas; then paint a solid outer frame.
    for(int i=shadow;i>=1;--i)painter.fillRect(frame.adjusted(-i,-i,i,i),QColor(0,0,0,4));
    if(border>0)painter.fillRect(frame,color);
    painter.end();
    const auto pixels=source.convertToFormat(QImage::Format_ARGB32);if(pixels.isNull()){error=QStringLiteral("Not enough image memory.");return {};}
    for(int y=0;y<source.height();++y)std::memcpy(out.scanLine(y+pad)+pad*4,pixels.constScanLine(y),std::size_t(source.width())*4);
    return out;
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
static std::size_t confidentApproximateOverlap(const QImage& a,const QImage& b,StitchAxis axis){
    const bool vertical=axis==StitchAxis::Vertical;
    const int crossSize=vertical?a.width():a.height();
    const int maxOverlap=std::min(vertical? a.height():a.width(),vertical?b.height():b.width())-1;
    if(crossSize<1||maxOverlap<16)return 0;
    try{
        std::vector<double> scores(std::size_t(maxOverlap-15),1.0);
        for(int overlap=16;overlap<=maxOverlap;++overlap){
            const int alongSamples=std::min(24,overlap),crossSamples=std::min(48,crossSize);
            double total=0.0;std::uint64_t count=0;
            for(int i=0;i<alongSamples;++i){
                const int along=alongSamples==1?0:i*(overlap-1)/(alongSamples-1);
                for(int j=0;j<crossSamples;++j){
                    const int across=crossSamples==1?0:j*(crossSize-1)/(crossSamples-1);
                    const int ax=vertical?across:a.width()-overlap+along;
                    const int ay=vertical?a.height()-overlap+along:across;
                    const int bx=vertical?across:along;
                    const int by=vertical?along:across;
                    const auto* rowA=reinterpret_cast<const QRgb*>(a.constScanLine(ay));
                    const auto* rowB=reinterpret_cast<const QRgb*>(b.constScanLine(by));
                    const QRgb pa=rowA[ax],pb=rowB[bx];
                    total+=double(std::abs(qRed(pa)-qRed(pb))+std::abs(qGreen(pa)-qGreen(pb))+std::abs(qBlue(pa)-qBlue(pb))+std::abs(qAlpha(pa)-qAlpha(pb)))/(4.0*255.0);
                    ++count;
                }
            }
            scores[std::size_t(overlap-16)]=count?total/double(count):1.0;
        }
        const auto bestIt=std::min_element(scores.begin(),scores.end());
        if(bestIt==scores.end())return 0;
        const int bestOverlap=16+int(bestIt-scores.begin());
        const int frameExtent=vertical?b.height():b.width();
        // Tolerant matching needs a meaningful amount of newly revealed content;
        // otherwise a nearly identical full-frame repeat could look like a tiny scroll.
        if(frameExtent-bestOverlap<16)return 0;
        const double best=*bestIt;
        double second=1.0;
        for(std::size_t i=0;i<scores.size();++i){
            const int candidate=16+int(i);
            if(std::abs(candidate-bestOverlap)<=2)continue;
            second=std::min(second,scores[i]);
        }
        // Require a clear, low-error local optimum. Repeated patterns and
        // low-information frames remain ambiguous and are refused.
        if(best>0.025||second-best<0.0025)return 0;
        double fullError=0.0;std::uint64_t pixels=0,different=0;
        for(int along=0;along<bestOverlap;++along){
            for(int across=0;across<crossSize;++across){
                const int ax=vertical?across:a.width()-bestOverlap+along;
                const int ay=vertical?a.height()-bestOverlap+along:across;
                const int bx=vertical?across:along;
                const int by=vertical?along:across;
                const auto* rowA=reinterpret_cast<const QRgb*>(a.constScanLine(ay));
                const auto* rowB=reinterpret_cast<const QRgb*>(b.constScanLine(by));
                const QRgb pa=rowA[ax],pb=rowB[bx];
                const int delta=std::abs(qRed(pa)-qRed(pb))+std::abs(qGreen(pa)-qGreen(pb))+std::abs(qBlue(pa)-qBlue(pb))+std::abs(qAlpha(pa)-qAlpha(pb));
                fullError+=double(delta)/(4.0*255.0);if(delta>120)++different;++pixels;
            }
        }
        if(!pixels||fullError/double(pixels)>0.025||different*100>pixels*2)return 0;
        return std::size_t(bestOverlap);
    }catch(...){return 0;}
}
QImage appendScrollFrame(const QImage& base,const QImage& frame,QString& error,StitchAxis axis,bool allowTolerantMatch,bool* tolerantMatchUsed) {
    error.clear();if(tolerantMatchUsed)*tolerantMatchUsed=false;
    const bool vertical=axis==StitchAxis::Vertical;
    if(!validRasterStorage(base)||!validRasterStorage(frame)||(vertical?base.width()!=frame.width():base.height()!=frame.height())){
        error=vertical?QStringLiteral("Vertical frames require equal widths."):QStringLiteral("Horizontal frames require equal heights.");return {};
    }
    const auto a=base.convertToFormat(QImage::Format_ARGB32),b=frame.convertToFormat(QImage::Format_ARGB32);
    if(a.isNull()||b.isNull()){error=QStringLiteral("Not enough image memory.");return {};}
    if(a==b){error=QStringLiteral("The next frame is identical to the current frame; no new content can be appended.");return {};}
    auto overlap=uniqueVerticalOverlap(lineHashes(a,axis),lineHashes(b,axis),16);
    bool tolerantMatch=false;
    if(!overlap&&allowTolerantMatch){overlap=confidentApproximateOverlap(a,b,axis);tolerantMatch=overlap>0;}
    if(tolerantMatchUsed)*tolerantMatchUsed=tolerantMatch;
    if(!overlap){error=allowTolerantMatch?QStringLiteral("No unique high-confidence overlap of at least 16 pixels along the scrolling axis. Avoid repeated patterns, sticky content and large changes in the overlap."):QStringLiteral("No unique exact overlap of at least 16 pixels along the scrolling axis.");return {};}
    if(vertical){
        if(!tolerantMatch)for(std::size_t y=0;y<overlap;++y)if(std::memcmp(a.constScanLine(a.height()-int(overlap)+int(y)),b.constScanLine(int(y)),std::size_t(a.width())*4)){
            error=QStringLiteral("Overlap pixel comparison failed.");return {};
        }
    }else{
        if(!tolerantMatch)for(int y=0;y<a.height();++y)if(std::memcmp(a.constScanLine(y)+(a.width()-int(overlap))*4,b.constScanLine(y),overlap*4)){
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

bool addTileGridInputCost(const QImage& tile,std::uint64_t& cost,QString& error){
    error.clear();
    if(!validRasterStorage(tile)){
        error=QStringLiteral("Invalid tile dimensions or raster storage.");return false;
    }
    const auto normalized=std::uint64_t(tile.width())*std::uint64_t(tile.height())*4;
    const auto needed=std::uint64_t(tile.sizeInBytes())+3*normalized;
    if(cost>maxRasterBytes||needed>maxRasterBytes-cost){
        error=QStringLiteral("Tile grid exceeds the 256 MiB estimated working-raster budget. Use fewer or smaller tiles.");return false;
    }
    cost+=needed;
    return true;
}
bool composeManualSeam(const QImage& base,const QImage& frame,StitchAxis axis,int overlap,int seam,ManualSeamResult& result,QString& error){
    error.clear();
    if(axis!=StitchAxis::Vertical&&axis!=StitchAxis::Horizontal){
        error=QStringLiteral("Invalid seam axis.");return false;
    }
    const bool vertical=axis==StitchAxis::Vertical;
    if(!validRasterStorage(base)||!validRasterStorage(frame)||(vertical?base.width()!=frame.width():base.height()!=frame.height())){
        error=QStringLiteral("Manual joins require valid inputs with equal cross-axis dimensions.");return false;
    }
    const int aLength=vertical?base.height():base.width(),bLength=vertical?frame.height():frame.width();
    if(overlap<0||overlap>=std::min(aLength,bLength)||seam<0||seam>overlap){
        error=QStringLiteral("Choose an overlap smaller than both frames and a seam within that overlap.");return false;
    }
    const int outW=vertical?base.width():aLength+bLength-overlap,outH=vertical?aLength+bLength-overlap:base.height();
    if(!acceptableDimensions(outW,outH)){error=QStringLiteral("Manual join exceeds output bounds.");return false;}
    std::uint64_t cost=0;
    if(!addTileGridInputCost(base,cost,error)||!addTileGridInputCost(frame,cost,error)){
        error=QStringLiteral("Manual join exceeds the estimated 256 MiB working-raster budget.");return false;
    }
    const auto a=base.convertToFormat(QImage::Format_ARGB32),b=frame.convertToFormat(QImage::Format_ARGB32);
    if(a.isNull()||b.isNull()){error=QStringLiteral("Could not normalize seam pixels.");return false;}
    ManualSeamResult candidate;
    candidate.image=QImage(outW,outH,QImage::Format_ARGB32);
    if(candidate.image.isNull()){error=QStringLiteral("Could not allocate seam preview.");return false;}
    const int keep=aLength-overlap+seam;
    if(vertical){
        candidate.comparedPixels=std::uint64_t(overlap)*a.width();
        for(int y=0;y<overlap;++y){
            const auto* from=reinterpret_cast<const QRgb*>(a.constScanLine(aLength-overlap+y));
            const auto* to=reinterpret_cast<const QRgb*>(b.constScanLine(y));
            for(int x=0;x<a.width();++x)candidate.differentPixels+=from[x]!=to[x];
        }
        for(int y=0;y<keep;++y)std::memcpy(candidate.image.scanLine(y),a.constScanLine(y),std::size_t(outW)*4);
        for(int y=seam;y<bLength;++y)std::memcpy(candidate.image.scanLine(keep+y-seam),b.constScanLine(y),std::size_t(outW)*4);
    }else{
        candidate.comparedPixels=std::uint64_t(overlap)*a.height();
        for(int y=0;y<a.height();++y){
            const auto* from=reinterpret_cast<const QRgb*>(a.constScanLine(y));
            const auto* to=reinterpret_cast<const QRgb*>(b.constScanLine(y));
            for(int x=0;x<overlap;++x)candidate.differentPixels+=from[aLength-overlap+x]!=to[x];
            std::memcpy(candidate.image.scanLine(y),from,std::size_t(keep)*4);
            std::memcpy(candidate.image.scanLine(y)+std::size_t(keep)*4,to+seam,std::size_t(bLength-seam)*4);
        }
    }
    result=std::move(candidate);return true;
}
QImage assembleScrollGrid(const std::vector<QImage>& tiles,int rows,int columns,QString& error){
    error.clear();
    if(rows<2||rows>4||columns<2||columns>4||tiles.size()!=std::size_t(rows*columns)){
        error=QStringLiteral("A tile grid needs exactly 2–4 rows and 2–4 columns.");return {};
    }
    std::uint64_t cost=0;
    for(std::size_t i=0;i<tiles.size();++i)if(!addTileGridInputCost(tiles[i],cost,error)){
        error=QStringLiteral("Tile %1: %2").arg(i+1).arg(error);return {};
    }
    // Stitch the rows first, then join complete strips vertically. Every seam
    // must be unique and pixel-exact; no gaps, guessed offsets or resampling.
    QImage result;
    for(int r=0;r<rows;++r){
        QImage strip=tiles[std::size_t(r*columns)];
        for(int c=1;c<columns;++c){
            auto next=appendScrollFrame(strip,tiles[std::size_t(r*columns+c)],error,StitchAxis::Horizontal,false);
            if(next.isNull()){
                error=QStringLiteral("Row %1, column %2: %3").arg(r+1).arg(c+1).arg(error);return {};
            }
            strip=std::move(next);
        }
        if(r==0){result=std::move(strip);continue;}
        auto next=appendScrollFrame(result,strip,error,StitchAxis::Vertical,false);
        if(next.isNull()){
            error=QStringLiteral("Between rows %1 and %2: %3").arg(r).arg(r+1).arg(error);return {};
        }
        result=std::move(next);
    }
    return result;
}
}
