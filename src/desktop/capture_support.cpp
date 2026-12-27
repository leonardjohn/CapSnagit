#include "desktop/capture_support.hpp"
#include "desktop/image_storage.hpp"
#include "core/workspace.hpp"
#include <QPainter>
#include <algorithm>
#include <limits>
#ifdef Q_OS_MACOS
#include <CoreGraphics/CoreGraphics.h>
#endif
namespace capsnag {
QImage cropExactRegion(const QImage& image,const QRect& region,QString& error) {
    error.clear();
    if(!validRasterStorage(image) || !region.isValid() || !image.rect().contains(region) ||
       !acceptableDimensions(region.width(),region.height())) {
        error=QStringLiteral("Requested region is outside the captured image."); return {};
    }
    auto result=image.copy(region);
    if(result.isNull())error=QStringLiteral("Could not allocate region image.");
    result.setDevicePixelRatio(1);
    return result;
}
QImage composeLogicalDisplays(const std::vector<DisplayFrame>& frames,QString& error) {
    error.clear();
    if(frames.empty()||frames.size()>16) {error=QStringLiteral("Unsupported display count.");return {};}
    qint64 left=std::numeric_limits<qint64>::max(),top=left,right=std::numeric_limits<qint64>::min(),bottom=right;
    quint64 total=0, storage=0;
    for(std::size_t i=0;i<frames.size();++i){
        const auto& f=frames[i];
        if(!validRasterStorage(f.pixels)||
           !acceptableDimensions(f.logicalGeometry.width(),f.logicalGeometry.height())){
            error=QStringLiteral("A display could not be captured.");return {};
        }
        // Reject pathological positions and integer overflow before QRect operations.
        const auto x=qint64(f.logicalGeometry.x()),y=qint64(f.logicalGeometry.y());
        if(x < -1000000 || x > 1000000 || y < -1000000 || y > 1000000){
            error=QStringLiteral("Display position exceeds supported bounds.");return {};
        }
        for(std::size_t j=0;j<i;++j)if(f.logicalGeometry.intersects(frames[j].logicalGeometry)){
            error=QStringLiteral("Overlapping or mirrored display geometry: capture one display instead.");return {};
        }
        left=std::min(left,x);top=std::min(top,y);right=std::max(right,x+f.logicalGeometry.width());bottom=std::max(bottom,y+f.logicalGeometry.height());
        total+=quint64(f.pixels.width())*quint64(f.pixels.height());
        storage+=std::uint64_t(f.pixels.sizeInBytes());
        if(total>maxImagePixels||storage>maxRasterBytes){error=QStringLiteral("Combined source frames exceed the pixel or raster-storage limit.");return {};}
    }
    if(!acceptableDimensions(int(right-left),int(bottom-top))){
        error=QStringLiteral("Combined display geometry exceeds image limits.");return {};
    }
    QImage combined(int(right-left),int(bottom-top),QImage::Format_ARGB32_Premultiplied);
    if(combined.isNull()){error=QStringLiteral("Could not allocate composite image.");return {};}
    combined.fill(Qt::transparent);
    QPainter painter(&combined);painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    for(const auto& f:frames){
        QImage pixels=f.pixels;pixels.setDevicePixelRatio(1);
        painter.drawImage(QRect(int(qint64(f.logicalGeometry.x())-left),int(qint64(f.logicalGeometry.y())-top),
                                f.logicalGeometry.width(),f.logicalGeometry.height()),pixels);
    }
    painter.end();return combined;
}
QImage composeSelectedRegions(const QImage& source,const std::vector<QRect>& regions,QString& error){
    error.clear();
    if(!validRasterStorage(source)||regions.size()<2||regions.size()>16){
        error=QStringLiteral("Select 2–16 disjoint regions on one frozen display.");return {};
    }
    QRect bounds;
    for(std::size_t i=0;i<regions.size();++i){
        const auto r=regions[i];
        if(r.x()<0||r.y()<0||r.width()<1||r.height()<1||r.width()>source.width()||r.height()>source.height()||
           r.x()>source.width()-r.width()||r.y()>source.height()-r.height()){
            error=QStringLiteral("Region exceeds captured bounds.");return {};
        }
        for(std::size_t j=0;j<i;++j)if(r.intersects(regions[j])){
            error=QStringLiteral("Selected regions must not overlap.");return {};
        }
        bounds=i?bounds.united(r):r;
    }
    QImage result(bounds.size(),QImage::Format_ARGB32);
    if(result.isNull()){error=QStringLiteral("Could not allocate region composition.");return {};}
    result.fill(Qt::transparent);
    // Exact pixel copy, not a resampled draw. Fresh raster does not inherit source metadata.
    const auto pixels=source.convertToFormat(QImage::Format_ARGB32);
    if(pixels.isNull()){error=QStringLiteral("Could not convert source pixels.");return {};}
    for(const auto& r:regions)for(int y=0;y<r.height();++y){
        const auto* from=reinterpret_cast<const QRgb*>(pixels.constScanLine(r.y()+y))+r.x();
        auto* to=reinterpret_cast<QRgb*>(result.scanLine(r.y()-bounds.y()+y))+r.x()-bounds.x();
        std::copy_n(from,r.width(),to);
    }
    return result;
}
bool screenPermissionStillGranted(QString& error){
    error.clear();
#ifdef Q_OS_MACOS
    if(!CGPreflightScreenCaptureAccess()){
        error=QStringLiteral("Screen Recording permission is no longer granted.");return false;
    }
#endif
    return true;
}
bool screenPermission(QString& error) {
    error.clear();
#ifdef Q_OS_MACOS
    if(!CGPreflightScreenCaptureAccess()&&!CGRequestScreenCaptureAccess()){
        error=QStringLiteral("Screen Recording permission is required. Enable CapSnagit in System Settings > Privacy & Security > Screen Recording, then relaunch if requested.");
        return false;
    }
#endif
    return true;
}
}
