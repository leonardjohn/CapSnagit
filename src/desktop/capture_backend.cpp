#include "desktop/capture_backend.hpp"
#include "desktop/image_storage.hpp"
#include <QGuiApplication>
#include <QScreen>
#include <QPixmap>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <utility>

namespace capsnag {
#ifdef Q_OS_MACOS
std::unique_ptr<CaptureBackend> createMacCaptureBackend();
#endif
namespace {
bool waylandSession() {
    const auto platform=QGuiApplication::platformName().toLower();
    const auto session=qEnvironmentVariable("XDG_SESSION_TYPE").toLower();
    return platform.contains("wayland") || session=="wayland";
}
class QtScreenCaptureBackend final : public CaptureBackend {
public:
    CaptureCapabilities capabilities() const override {
        CaptureCapabilities result;
        if (waylandSession()) {
            result.unavailableReason=QStringLiteral("Direct display capture is unavailable in a Wayland session. Use the compositor-mediated portal capture workflow when it is implemented; XWayland is not treated as an X11 desktop.");
            return result;
        }
        if (QGuiApplication::screens().isEmpty()) {
            result.unavailableReason=QStringLiteral("The current Qt session exposes no capturable displays.");
            return result;
        }
        result.displayStill=true;
        result.allDisplays=true;
        result.regionSelection=true;
        return result;
    }
    std::vector<CaptureSource> enumerateDisplays() const override {
        std::vector<CaptureSource> result;
        if (waylandSession()) return result;
        const auto screens=QGuiApplication::screens();
        result.reserve(std::size_t(screens.size()));
        for (int i=0;i<screens.size();++i) {
            auto* screen=screens[i];
            if (!screen) continue;
            CaptureSource source;
            source.id=QStringLiteral("qt-screen:%1:%2").arg(i).arg(screen->name());
            source.name=screen->name().isEmpty()?QStringLiteral("Display %1").arg(i+1):screen->name();
            source.logicalGeometry=screen->geometry();
            source.devicePixelRatio=screen->devicePixelRatio();
            source.primary=screen==QGuiApplication::primaryScreen();
            result.push_back(std::move(source));
        }
        return result;
    }
    CaptureBatch captureDisplays(const CaptureRequest& request,const std::atomic_bool* cancelled) override {
        auto fail=[](CaptureStatus status,const QString& message) {
            CaptureBatch result;result.status=status;result.message=message;return result;
        };
        if (cancelled&&cancelled->load(std::memory_order_relaxed))
            return fail(CaptureStatus::Cancelled,QStringLiteral("Capture canceled."));
        if (QThread::currentThread()!=QGuiApplication::instance()->thread())
            return fail(CaptureStatus::BackendFailure,QStringLiteral("Display capture must run on the GUI thread."));
        if (waylandSession())
            return fail(CaptureStatus::Unsupported,QStringLiteral("Direct display capture is unavailable in a Wayland session."));
        if (request.sources.empty()||request.sources.size()>16||request.maxPixels==0||
            request.maxPixels>64ULL*1024ULL*1024ULL)
            return fail(CaptureStatus::InvalidRequest,QStringLiteral("Capture request has an invalid source count or pixel budget."));
        const auto screens=QGuiApplication::screens();
        if (screens.isEmpty())
            return fail(CaptureStatus::SourceUnavailable,QStringLiteral("No display is currently available."));
        const auto current=enumerateDisplays();
        std::vector<QScreen*> selectedScreens;selectedScreens.reserve(request.sources.size());
        for (const auto& expected:request.sources) {
            if (cancelled&&cancelled->load(std::memory_order_relaxed))
                return fail(CaptureStatus::Cancelled,QStringLiteral("Capture canceled."));
            const auto found=std::find_if(current.begin(),current.end(),[&](const CaptureSource& item){return item.id==expected.id;});
            if (found==current.end())
                return fail(CaptureStatus::SourceUnavailable,QStringLiteral("A selected display is no longer available."));
            if (found->logicalGeometry!=expected.logicalGeometry||
                !qFuzzyCompare(found->devicePixelRatio,expected.devicePixelRatio))
                return fail(CaptureStatus::TopologyChanged,QStringLiteral("Display geometry or scale changed. Select the display again."));
            const auto index=std::distance(current.begin(),found);
            if (index<0||index>=screens.size()||!screens[int(index)])
                return fail(CaptureStatus::SourceUnavailable,QStringLiteral("A selected display disappeared before capture."));
            auto* screen=screens[int(index)];
            if (screen->geometry()!=expected.logicalGeometry||
                !qFuzzyCompare(screen->devicePixelRatio(),expected.devicePixelRatio))
                return fail(CaptureStatus::TopologyChanged,QStringLiteral("Display geometry or scale changed during capture."));
            selectedScreens.push_back(screen);
        }
        QString permissionError;
        if (!screenPermissionStillGranted(permissionError))
            return fail(CaptureStatus::PermissionDenied,permissionError);
        std::vector<DisplayFrame> frames;frames.reserve(request.sources.size());
        quint64 totalPixels=0;
        for (std::size_t i=0;i<request.sources.size();++i) {
            if (cancelled&&cancelled->load(std::memory_order_relaxed))
                return fail(CaptureStatus::Cancelled,QStringLiteral("Capture canceled."));
            const auto& expected=request.sources[i];
            auto* screen=selectedScreens[i];
            if (!screen||screen->geometry()!=expected.logicalGeometry||
                !qFuzzyCompare(screen->devicePixelRatio(),expected.devicePixelRatio))
                return fail(CaptureStatus::TopologyChanged,QStringLiteral("Display geometry changed during capture."));
            const auto pixels=screen->grabWindow(0).toImage();
            if (pixels.isNull()||!validRasterStorage(pixels)||
                !acceptableDimensions(pixels.width(),pixels.height()))
                return fail(CaptureStatus::BackendFailure,QStringLiteral("Display capture returned an empty or unsupported image. Check OS screen-recording permission."));
            const quint64 count=quint64(pixels.width())*quint64(pixels.height());
            if (count>request.maxPixels-totalPixels)
                return fail(CaptureStatus::ResourceLimit,QStringLiteral("Combined captured displays exceed the configured pixel budget."));
            totalPixels+=count;
            auto normalized=pixels;normalized.setDevicePixelRatio(1);
            frames.push_back({expected.logicalGeometry,std::move(normalized)});
        }
        if (cancelled&&cancelled->load(std::memory_order_relaxed))
            return fail(CaptureStatus::Cancelled,QStringLiteral("Capture canceled."));
        CaptureBatch result;result.status=CaptureStatus::Success;result.frames=std::move(frames);
        return result;
    }
};
}
std::unique_ptr<CaptureBackend> createCaptureBackend() {
#ifdef Q_OS_MACOS
    return createMacCaptureBackend();
#else
    return std::make_unique<QtScreenCaptureBackend>();
#endif
}
}
