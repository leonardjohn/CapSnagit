#include "desktop/global_click_capture.hpp"
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){
    if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<label<<'\n';
}
int main(){
    check(clickCaptureSessionAllowed(QStringLiteral("windows"),{}),"Windows click-only session is permitted");
    check(clickCaptureSessionAllowed(QStringLiteral("cocoa"),{}),"macOS click-only session is permitted subject to Input Monitoring consent");
    check(clickCaptureSessionAllowed(QStringLiteral("xcb"),QStringLiteral("x11")),"X11 click-only session is permitted");
    check(clickCaptureSessionAllowed(QStringLiteral("xcb"),{}),"X11 session with unset session hint is permitted");
    check(!clickCaptureSessionAllowed(QStringLiteral("wayland"),QStringLiteral("wayland")),"Wayland global input observation is refused");
    check(!clickCaptureSessionAllowed(QStringLiteral("xcb"),QStringLiteral("wayland")),"XWayland is not treated as an X11 desktop");
    check(!clickCaptureSessionAllowed(QStringLiteral("offscreen"),{}),"offscreen session is refused");
    check(!clickCaptureSessionAllowed(QStringLiteral(""),{}),"unknown platform is refused");
    check(!clickCaptureSessionAllowed(QStringLiteral("minimal"),{}),"unknown Qt platform plugin is refused");
    const QRect display(0,0,1920,1080),controller(20,20,420,240);
    check(clickCapturePointAllowed(QPoint(800,500),display,controller),"click inside selected display outside controller is accepted");
    check(!clickCapturePointAllowed(QPoint(100,100),display,controller),"controller click is excluded before queuing");
    check(!clickCapturePointAllowed(QPoint(2000,500),display,controller),"click outside selected display is excluded before queuing");
    check(!clickCapturePointAllowed(QPoint(-1,500),display,controller),"negative out-of-display coordinate is excluded");
    check(clickCapturePointAllowed(QPoint(1919,1079),display,controller),"last in-display pixel remains eligible");
    return 0;
}
