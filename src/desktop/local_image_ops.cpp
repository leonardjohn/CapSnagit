#include "desktop/local_image_ops.hpp"
#include "core/workspace.hpp"
#include <QPainter>
#include <algorithm>
#include <cstdlib>
namespace capsnag {
namespace {
bool validRegion(const QImage& image,QRect region,QString& error){
    error.clear();
    if(image.isNull()||!acceptableDimensions(image.width(),image.height())||!region.isValid()||
       !image.rect().contains(region)||qint64(region.width())*region.height()>maxMaskPixels){
        error=QStringLiteral("Choose an in-bounds region of at most 4 Mi pixels.");return false;
    }return true;
}
bool similar(QRgb a,QRgb b,int tolerance){
    if(qAlpha(a)==0&&qAlpha(b)==0)return true;
    return std::max({std::abs(qRed(a)-qRed(b)),std::abs(qGreen(a)-qGreen(b)),std::abs(qBlue(a)-qBlue(b)),std::abs(qAlpha(a)-qAlpha(b))})<=tolerance;
}
QRect boundFor(int xmin,int ymin,int xmax,int ymax){return QRect(QPoint(xmin,ymin),QPoint(xmax,ymax));}
template<class Append> void neighbors(int index,int width,int height,Append append){
    if(index%width>0)append(index-1);
    if(index%width+1<width)append(index+1);
    if(index>=width)append(index-width);
    if(index<(height-1)*width)append(index+width);
}
bool validateMask(const QImage& image,const PixelMask& mask,QString& error){
    if(!validRegion(image,mask.region,error))return false;
    const int w=mask.region.width(),h=mask.region.height();
    if(mask.bits.size()!=w*h||mask.count<=0||mask.count>w*h||!mask.region.contains(mask.bounds)){
        error=QStringLiteral("Invalid pixel mask.");return false;
    }
    int count=0,xmin=w,ymin=h,xmax=-1,ymax=-1;
    for(int i=0;i<w*h;++i){
        if(mask.bits.at(i)==0)continue;
        if(mask.bits.at(i)!=1){error=QStringLiteral("Invalid mask value.");return false;}
        ++count;const int x=i%w,y=i/w;xmin=std::min(xmin,x);ymin=std::min(ymin,y);xmax=std::max(xmax,x);ymax=std::max(ymax,y);
    }
    if(count!=mask.count||boundFor(xmin,ymin,xmax,ymax).translated(mask.region.topLeft())!=mask.bounds){
        error=QStringLiteral("Invalid mask count or bounds.");return false;
    }return true;
}
QRgb repairPixel(QColor color){return color.alpha()==0?qRgba(0,0,0,0):color.rgba();}
void setMask(QImage& image,const PixelMask& mask,QRgb color){
    const int w=mask.region.width(),h=mask.region.height();
    for(int y=0;y<h;++y){
        auto* row=reinterpret_cast<QRgb*>(image.scanLine(mask.region.y()+y))+mask.region.x();
        for(int x=0;x<w;++x)if(mask.bits.at(y*w+x)==1)row[x]=color;
    }
}
}
bool connectedColorMask(const QImage& source,QRect region,QPoint seed,int tolerance,PixelMask& mask,QString& error){
    if(!validRegion(source,region,error))return false;
    if(!region.contains(seed)||tolerance<0||tolerance>64){error=QStringLiteral("Choose a seed inside the region and tolerance 0–64.");return false;}
    const auto local=source.copy(region).convertToFormat(QImage::Format_ARGB32);
    if(local.isNull()){error=QStringLiteral("Could not allocate mask input.");return false;}
    const int w=local.width(),h=local.height();const auto localSeed=seed-region.topLeft();
    const auto target=local.pixel(localSeed);PixelMask m;m.region=region;m.bits=QByteArray(w*h,'\0');
    std::vector<int> queue;queue.reserve(std::size_t(w*h));const int first=localSeed.y()*w+localSeed.x();queue.push_back(first);m.bits[first]=1;
    int xmin=w,ymin=h,xmax=-1,ymax=-1;
    for(std::size_t n=0;n<queue.size();++n){
        const int i=queue[n],x=i%w,y=i/w;
        xmin=std::min(xmin,x);xmax=std::max(xmax,x);ymin=std::min(ymin,y);ymax=std::max(ymax,y);
        neighbors(i,w,h,[&](int j){if(!m.bits.at(j)&&similar(local.pixel(j%w,j/w),target,tolerance)){m.bits[j]=1;queue.push_back(j);}});
    }
    m.count=int(queue.size());m.bounds=boundFor(xmin,ymin,xmax,ymax).translated(region.topLeft());mask=std::move(m);return true;
}
QImage maskPreview(const QImage& source,const PixelMask& mask,QString& error){
    if(!validateMask(source,mask,error))return {};
    auto result=source.convertToFormat(QImage::Format_ARGB32);if(result.isNull()){error=QStringLiteral("Could not allocate preview.");return {};}
    setMask(result,mask,qRgba(255,70,175,255));return result;
}
QImage replaceMaskedPixels(const QImage& source,const PixelMask& mask,const QColor& repair,QString& error){
    if(!validateMask(source,mask,error))return {};
    if(!repair.isValid()||(repair.alpha()!=0&&repair.alpha()!=255)){error=QStringLiteral("Repair must be transparent or opaque.");return {};}
    auto result=source.convertToFormat(QImage::Format_ARGB32);if(result.isNull()){error=QStringLiteral("Could not allocate output.");return {};}
    setMask(result,mask,repairPixel(repair));return result;
}
QImage moveMaskedPixels(const QImage& source,const PixelMask& mask,QPoint delta,const QColor& repair,QString& error){
    if(!validateMask(source,mask,error))return {};
    if(delta.isNull()||qint64(mask.bounds.left())+delta.x()<0||qint64(mask.bounds.top())+delta.y()<0||
       qint64(mask.bounds.right())+delta.x()>=source.width()||qint64(mask.bounds.bottom())+delta.y()>=source.height()){
        error=QStringLiteral("Move must be nonzero and keep the selected pixels inside the image.");return {};
    }
    auto out=replaceMaskedPixels(source,mask,repair,error);if(out.isNull())return {};
    const auto patch=source.copy(mask.region).convertToFormat(QImage::Format_ARGB32);
    if(patch.isNull()){error=QStringLiteral("Could not allocate selected pixels.");return {};}
    QImage overlay(mask.bounds.size(),QImage::Format_ARGB32);if(overlay.isNull()){error=QStringLiteral("Could not allocate moved pixels.");return {};}
    overlay.fill(Qt::transparent);const auto origin=mask.bounds.topLeft()-mask.region.topLeft();
    const int w=mask.region.width();
    for(int y=0;y<overlay.height();++y){
        auto* row=reinterpret_cast<QRgb*>(overlay.scanLine(y));
        const auto* pixels=reinterpret_cast<const QRgb*>(patch.constScanLine(origin.y()+y))+origin.x();
        for(int x=0;x<overlay.width();++x)if(mask.bits.at((origin.y()+y)*w+origin.x()+x)==1)row[x]=qAlpha(pixels[x])?pixels[x]:qRgba(0,0,0,0);
    }
    QPainter painter(&out);if(!painter.isActive()){error=QStringLiteral("Could not compose moved pixels.");return {};}
    painter.drawImage(mask.bounds.topLeft()+delta,overlay);painter.end();return out;
}
bool simplifyCandidates(const QImage& source,QRect region,QPoint seed,int tolerance,int quantum,int minimum,
                        std::vector<GeometryCandidate>& candidates,QString& error){
    if(!validRegion(source,region,error))return false;
    if(!region.contains(seed)||tolerance<0||tolerance>64||quantum<8||quantum>64||minimum<4||minimum>maxMaskPixels){
        error=QStringLiteral("Invalid simplification settings.");return false;
    }
    const auto local=source.copy(region).convertToFormat(QImage::Format_ARGB32);
    if(local.isNull()){error=QStringLiteral("Could not allocate simplification input.");return false;}
    const int w=local.width(),h=local.height();const auto background=local.pixel(seed-region.topLeft());
    const auto eligible=[&](QRgb p){return qAlpha(p)>=128&&!similar(p,background,tolerance);};
    const auto bin=[&](QRgb p){return ((qRed(p)/quantum)*32+qGreen(p)/quantum)*32+qBlue(p)/quantum;};
    QByteArray visited(w*h,'\0');std::vector<int> queue;queue.reserve(std::size_t(w*h));
    std::vector<GeometryCandidate> found;found.reserve(maxSimplifiedCandidates+1);
    const auto less=[](const GeometryCandidate& a,const GeometryCandidate& b){
        if(a.pixels!=b.pixels)return a.pixels>b.pixels;
        if(a.bounds.y()!=b.bounds.y())return a.bounds.y()<b.bounds.y();
        return a.bounds.x()<b.bounds.x();
    };
    for(int first=0;first<w*h;++first){
        if(visited.at(first))continue;
        visited[first]=1;const QRgb pixel=local.pixel(first%w,first/w);if(!eligible(pixel))continue;
        const int key=bin(pixel);queue.clear();queue.push_back(first);
        int xmin=w,ymin=h,xmax=-1,ymax=-1;qint64 red=0,green=0,blue=0;
        for(std::size_t n=0;n<queue.size();++n){
            const int i=queue[n],x=i%w,y=i/w;const auto p=local.pixel(x,y);
            xmin=std::min(xmin,x);xmax=std::max(xmax,x);ymin=std::min(ymin,y);ymax=std::max(ymax,y);
            red+=qRed(p);green+=qGreen(p);blue+=qBlue(p);
            neighbors(i,w,h,[&](int j){if(visited.at(j))return;const QRgb candidate=local.pixel(j%w,j/w);
                if(eligible(candidate)&&bin(candidate)==key){visited[j]=1;queue.push_back(j);}});
        }
        const int area=int(queue.size());const QRect bounds=boundFor(xmin,ymin,xmax,ymax);
        if(area<minimum||bounds.width()<2||bounds.height()<2||qint64(area)*10<qint64(bounds.width())*bounds.height()*7)continue;
        const GeometryCandidate c{bounds.translated(region.topLeft()),QColor(int(red/area),int(green/area),int(blue/area)),area};
        auto pos=std::lower_bound(found.begin(),found.end(),c,less);
        if(found.size()<maxSimplifiedCandidates||pos!=found.end()){found.insert(pos,c);if(found.size()>maxSimplifiedCandidates)found.pop_back();}
    }
    candidates=std::move(found);return true;
}
std::vector<Annotation> simplificationLayers(QRect region,const QColor& background,const std::vector<GeometryCandidate>& candidates,QString& error){
    error.clear();
    if(!region.isValid()||region.width()<2||region.height()<2||!background.isValid()||background.alpha()!=255||
       candidates.empty()||candidates.size()>maxSimplifiedCandidates){
        error=QStringLiteral("Choose an opaque background and at least one candidate.");return {};
    }
    std::vector<Annotation> layers;layers.push_back({EditTool::FilledRectangle,region.topLeft(),region.bottomRight(),background,1,{},true});
    for(const auto& c:candidates){
        if(c.bounds.width()<2||c.bounds.height()<2||!region.contains(c.bounds)||!c.color.isValid()||c.color.alpha()!=255||c.pixels<=0||
           qint64(c.pixels)>qint64(c.bounds.width())*c.bounds.height()){error=QStringLiteral("Invalid simplification candidate.");return {};}
        layers.push_back({EditTool::FilledRectangle,c.bounds.topLeft(),c.bounds.bottomRight(),c.color,1,{},true});
    }return layers;
}
}
