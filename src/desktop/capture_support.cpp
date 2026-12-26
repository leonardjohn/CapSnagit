#include "desktop/capture_support.hpp"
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
    if(image.isNull() || !region.isValid() || !image.rect().contains(region) ||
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
    quint64 total=0;
    for(std::size_t i=0;i<frames.size();++i){
        const auto& f=frames[i];
        if(f.pixels.isNull()||!acceptableDimensions(f.pixels.width(),f.pixels.height())||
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
        if(total>maxImagePixels){error=QStringLiteral("Combined source frames exceed the memory limit.");return {};}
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
