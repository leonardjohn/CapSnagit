#include "desktop/capture_backend.hpp"
#include "desktop/image_storage.hpp"
#include <QGuiApplication>
#include <QScreen>
#include <QPixmap>
#include <QThread>
#include <QUuid>
#include <QEventLoop>
#include <QTimer>
#ifdef CAPSNAGIT_QT_SCREEN_CAPTURE
#include <QMediaCaptureSession>
#include <QScreenCapture>
#include <QVideoFrame>
#include <QVideoSink>
#endif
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

#ifdef CAPSNAGIT_QT_SCREEN_CAPTURE
QImage captureWithQtMultimedia(QScreen* screen,QString& error) {
    error.clear();
    QMediaCaptureSession session;
    QScreenCapture capture;
    QVideoSink sink;
    session.setScreenCapture(&capture);
    session.setVideoSink(&sink);
    if(screen)capture.setScreen(screen);
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QImage result;
    bool finished=false;
    QObject::connect(&sink,&QVideoSink::videoFrameChanged,&loop,[&](const QVideoFrame& frame){
        if(finished||!frame.isValid())return;
        const QSize size=frame.size();
        if(!acceptableDimensions(size.width(),size.height())||
           quint64(size.width())*quint64(size.height())>64ULL*1024ULL*1024ULL){
            error=QStringLiteral("Native screen capture exceeded the supported dimensions or pixel budget.");
            finished=true;loop.quit();return;
        }
        QImage image=frame.toImage();
        if(image.isNull()||!validRasterStorage(image)){
            error=QStringLiteral("Native screen capture did not provide a valid bounded image frame.");
            finished=true;loop.quit();return;
        }
        result=std::move(image);
        result.setDevicePixelRatio(1.0);
        finished=true;loop.quit();
    });
    QObject::connect(&capture,&QScreenCapture::errorOccurred,&loop,
        [&](QScreenCapture::Error,const QString& message){
            if(finished)return;
            error=message.isEmpty()?QStringLiteral("The native screen-capture backend reported an error."):message;
            finished=true;loop.quit();
        });
    QObject::connect(&timeout,&QTimer::timeout,&loop,[&]{
        if(finished)return;
        error=QStringLiteral("Timed out waiting for a native screen-capture frame. Check the system capture permission and portal service.");
        finished=true;loop.quit();
    });
    timeout.start(12000);
    capture.start();
    if(!finished)loop.exec();
    timeout.stop();
    capture.stop();
    session.setVideoSink(nullptr);
    session.setScreenCapture(nullptr);
    return result;
}
#endif
class QtScreenCaptureBackend final : public CaptureBackend {
public:
    CaptureCapabilities capabilities() const override {
        CaptureCapabilities result;
        if (waylandSession()) {
#ifdef CAPSNAGIT_QT_SCREEN_CAPTURE
            result.displayStill=true;
            result.regionSelection=true;
            result.allDisplays=false;
            result.periodicStill=false;
            result.stableDisplayIdentity=false;
            result.unavailableReason=QStringLiteral("Wayland capture is authorized and selected by the system ScreenCast portal. The portal controls source selection; repeated fixed-display sessions and all-display composition are not available.");
#else
            result.unavailableReason=QStringLiteral("Wayland capture requires the Qt Multimedia FFmpeg screen-capture backend and an XDG Desktop Portal ScreenCast service with PipeWire.");
#endif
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
        if (waylandSession()) {
#ifdef CAPSNAGIT_QT_SCREEN_CAPTURE
            CaptureSource source;
            source.id=QStringLiteral("portal-selected:%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
            source.name=QStringLiteral("System ScreenCast portal selection");
            source.logicalGeometry=QRect(0,0,1,1);
            source.devicePixelRatio=1.0;
            source.primary=true;
            result.push_back(std::move(source));
#endif
            return result;
        }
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
        if (request.sources.empty()||request.sources.size()>16||request.maxPixels==0||
            request.maxPixels>64ULL*1024ULL*1024ULL)
            return fail(CaptureStatus::InvalidRequest,QStringLiteral("Capture request has an invalid source count or pixel budget."));
        if (waylandSession()) {
#ifdef CAPSNAGIT_QT_SCREEN_CAPTURE
            if(request.sources.size()!=1||!request.sources.front().id.startsWith(QStringLiteral("portal-selected:")))
                return fail(CaptureStatus::InvalidRequest,QStringLiteral("Wayland capture requires one fresh system-portal source selection."));
            QString error;
            auto pixels=captureWithQtMultimedia(nullptr,error);
            if(pixels.isNull())return fail(CaptureStatus::BackendFailure,error);
            const quint64 count=quint64(pixels.width())*quint64(pixels.height());
            if(count>request.maxPixels)return fail(CaptureStatus::ResourceLimit,QStringLiteral("Portal frame exceeds the configured pixel budget."));
            CaptureBatch result;result.status=CaptureStatus::Success;
            result.frames.push_back({QRect(0,0,pixels.width(),pixels.height()),std::move(pixels)});
            return result;
#else
            return fail(CaptureStatus::Unsupported,QStringLiteral("Wayland capture requires Qt Multimedia FFmpeg, XDG Desktop Portal ScreenCast and PipeWire."));
#endif
        }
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
            QImage pixels;
#ifdef Q_OS_WIN
#ifdef CAPSNAGIT_QT_SCREEN_CAPTURE
            QString nativeError;
            pixels=captureWithQtMultimedia(screen,nativeError);
            if(pixels.isNull())return fail(CaptureStatus::BackendFailure,nativeError);
#else
            pixels=screen->grabWindow(0).toImage();
#endif
#else
            pixels=screen->grabWindow(0).toImage();
#endif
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
