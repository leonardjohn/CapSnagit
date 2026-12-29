#include "desktop/capture_backend.hpp"
#include <QGuiApplication>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label) {
    if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<label<<'\n';
}
int main(int argc,char** argv) {
    QGuiApplication app(argc,argv);
    auto backend=createCaptureBackend();
    check(bool(backend),"backend factory");
    const auto capabilities=backend->capabilities();
    const auto displays=backend->enumerateDisplays();
    check(displays.size()<=16,"display enumeration is bounded");
#ifdef Q_OS_MACOS
    for (const auto& display : displays) check(display.id.startsWith(QStringLiteral("cg-display:")), "macOS uses native CoreGraphics display identities");
    if (!displays.empty()) check(capabilities.displayStill, "native macOS display capture is available");
#endif
    for(std::size_t i=0;i<displays.size();++i) {
        check(!displays[i].id.isEmpty(),"display identity is nonempty");
        check(displays[i].logicalGeometry.isValid(),"display geometry is valid");
        check(displays[i].devicePixelRatio>0.0&&displays[i].devicePixelRatio<=8.0,"display scale is bounded");
        for(std::size_t j=0;j<i;++j)check(displays[i].id!=displays[j].id,"display identities are unique");
    }
    if(displays.empty())check(!capabilities.displayStill,"no sources means still capture is unavailable");
    if(QGuiApplication::platformName().toLower().contains("wayland")||
       qEnvironmentVariable("XDG_SESSION_TYPE").toLower()=="wayland") {
#ifdef CAPSNAGIT_QT_SCREEN_CAPTURE
        check(capabilities.displayStill,"Wayland portal capture is advertised when Qt Multimedia is built");
        check(!capabilities.allDisplays,"Wayland portal does not claim all-display composition");
        check(!capabilities.periodicStill,"Wayland portal source is not advertised as a persistent periodic source");
        check(!capabilities.stableDisplayIdentity,"Wayland portal source identity is not claimed to be stable");
        check(displays.size()==1&&displays.front().id.startsWith(QStringLiteral("portal-selected:")),"Wayland exposes one ephemeral portal source token");
        CaptureRequest wrongPortal;wrongPortal.sources.push_back(CaptureSource{QStringLiteral("not-a-portal-source"),QStringLiteral("fixture"),QRect(0,0,1,1),1.0,false});
        const auto wrongResult=backend->captureDisplays(wrongPortal);
        check(wrongResult.status==CaptureStatus::InvalidRequest,"Wayland refuses non-portal source identities");
#else
        check(!capabilities.displayStill,"Wayland portal capture is disabled without Qt Multimedia");
        check(displays.empty(),"Wayland does not expose direct QScreen sources");
#endif
    }
    CaptureRequest empty;
    auto result=backend->captureDisplays(empty);
    check(result.status==CaptureStatus::InvalidRequest&&!result.ok(),"empty request refused");
    CaptureRequest excessive;excessive.maxPixels=0;
    if(!displays.empty())excessive.sources.push_back(displays.front());
    result=backend->captureDisplays(excessive);
    check(result.status==CaptureStatus::InvalidRequest&&!result.ok(),"zero pixel budget refused");
    CaptureRequest tooMany;tooMany.maxPixels=64ULL*1024ULL*1024ULL;
    for(int i=0;i<17;++i)tooMany.sources.push_back(CaptureSource{QString::number(i),QStringLiteral("fixture"),QRect(0,0,1,1),1.0,false});
    result=backend->captureDisplays(tooMany);
    check(result.status==CaptureStatus::InvalidRequest&&!result.ok(),"more than sixteen sources refused");
    std::atomic_bool cancelled{true};
    CaptureRequest canceled;
    canceled.sources.push_back(CaptureSource{QStringLiteral("fixture"),QStringLiteral("fixture"),QRect(0,0,1,1),1.0,false});
    result=backend->captureDisplays(canceled,&cancelled);
    check(result.status==CaptureStatus::Cancelled&&!result.ok(),"pre-canceled request does not capture");
    CaptureRequest unknown;
#ifdef Q_OS_MACOS
    unknown.sources.push_back(CaptureSource{QStringLiteral("cg-display:4294967295"),QStringLiteral("fixture"),QRect(0,0,1,1),1.0,false});
#else
    unknown.sources.push_back(CaptureSource{QStringLiteral("not-a-live-display"),QStringLiteral("fixture"),QRect(0,0,1,1),1.0,false});
#endif
    result=backend->captureDisplays(unknown);
    const bool isWayland=QGuiApplication::platformName().toLower().contains("wayland")||
        qEnvironmentVariable("XDG_SESSION_TYPE").toLower()=="wayland";
    if(isWayland)check(result.status==CaptureStatus::InvalidRequest&&!result.ok(),"untrusted Wayland portal identity refused");
    else if(!displays.empty())check(result.status==CaptureStatus::SourceUnavailable&&!result.ok(),"unknown display identity refused");
    else check(!result.ok(),"no-display session cannot capture");
    return 0;
}
