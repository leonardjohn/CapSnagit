#include "desktop/global_click_capture.hpp"
#include <QGuiApplication>
#include <QMetaObject>
#include <QTimer>
#include <cmath>
#include <cstdlib>
#include <limits>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(Q_OS_MACOS)
#include <ApplicationServices/ApplicationServices.h>
#elif defined(CAPSNAGIT_XCB_HOTKEYS)
#include <xcb/xcb.h>
#endif

namespace capsnag {
bool clickCaptureSessionAllowed(const QString& platform,const QString& session){
    const auto p=platform.trimmed().toLower(),s=session.trimmed().toLower();
    if(p.contains(QStringLiteral("wayland"))||s==QStringLiteral("wayland")||
       p==QStringLiteral("offscreen")||p.isEmpty())return false;
    if(p==QStringLiteral("windows")||p==QStringLiteral("cocoa"))return true;
    return p==QStringLiteral("xcb")&&(s.isEmpty()||s==QStringLiteral("x11"));
}
bool clickCapturePointAllowed(QPoint point,const QRect& selectedDisplay,const QRect& controllerBounds){
    return selectedDisplay.contains(point)&&!controllerBounds.contains(point);
}
struct GlobalClickCapture::Impl {
    explicit Impl(GlobalClickCapture* owner):owner(owner){}
    GlobalClickCapture* owner;
    bool running=false;
    quint64 generation=0;
    void deliver(QPoint point){
        if(!running||(owner->acceptsPoint&&!owner->acceptsPoint(point)))return;
        const auto epoch=generation;
        QMetaObject::invokeMethod(owner,[this,point,epoch]{
            if(running&&generation==epoch&&owner->onClick)owner->onClick(point);
        },Qt::QueuedConnection);
    }
#ifdef Q_OS_WIN
    HHOOK hook=nullptr;
    static Impl* activeImpl;
    static LRESULT CALLBACK mouseProc(int code,WPARAM message,LPARAM data){
        if(code>=0&&message==WM_LBUTTONDOWN&&activeImpl){
            const auto* info=reinterpret_cast<const MSLLHOOKSTRUCT*>(data);
            if(info)activeImpl->deliver(QPoint(info->pt.x,info->pt.y));
        }
        return CallNextHookEx(activeImpl?activeImpl->hook:nullptr,code,message,data);
    }
#elif defined(Q_OS_MACOS)
    CFMachPortRef tap=nullptr;
    CFRunLoopSourceRef source=nullptr;
    static CGEventRef eventTap(CGEventTapProxy,CGEventType type,CGEventRef event,void* context){
        auto* self=static_cast<Impl*>(context);
        if(type==kCGEventTapDisabledByTimeout){
            if(self&&self->tap)CGEventTapEnable(self->tap,true);
            return event;
        }
        if(type==kCGEventTapDisabledByUserInput){
            if(self){
                self->running=false;const auto epoch=self->generation;
                QMetaObject::invokeMethod(self->owner,[self,epoch]{
                    if(self->generation==epoch&&self->owner->onUnavailable)self->owner->onUnavailable();
                },Qt::QueuedConnection);
            }
            return event;
        }
        if(self&&type==kCGEventLeftMouseDown&&event){
            const CGPoint point=CGEventGetLocation(event);
            if(std::isfinite(point.x)&&std::isfinite(point.y)&&
               point.x>=std::numeric_limits<int>::min()&&point.x<=std::numeric_limits<int>::max()&&
               point.y>=std::numeric_limits<int>::min()&&point.y<=std::numeric_limits<int>::max())
                self->deliver(QPoint(int(std::lround(point.x)),int(std::lround(point.y))));
        }
        return event;
    }
#elif defined(CAPSNAGIT_XCB_HOTKEYS)
    xcb_connection_t* connection=nullptr;
    xcb_window_t root=XCB_WINDOW_NONE;
    std::unique_ptr<QTimer> poll;
    bool buttonWasDown=false;
#endif
};
#ifdef Q_OS_WIN
GlobalClickCapture::Impl* GlobalClickCapture::Impl::activeImpl=nullptr;
#endif
GlobalClickCapture::GlobalClickCapture(QObject* parent):QObject(parent),impl_(std::make_unique<Impl>(this)){}
GlobalClickCapture::~GlobalClickCapture(){stop();}
bool GlobalClickCapture::active()const{return impl_->running;}
void GlobalClickCapture::stop(){
    auto& p=*impl_;++p.generation;
#ifdef Q_OS_WIN
    if(p.hook){UnhookWindowsHookEx(p.hook);p.hook=nullptr;}
    if(Impl::activeImpl==&p)Impl::activeImpl=nullptr;
#elif defined(Q_OS_MACOS)
    if(p.tap)CGEventTapEnable(p.tap,false);
    if(p.source){CFRunLoopRemoveSource(CFRunLoopGetMain(),p.source,kCFRunLoopCommonModes);CFRelease(p.source);p.source=nullptr;}
    if(p.tap){CFRelease(p.tap);p.tap=nullptr;}
#elif defined(CAPSNAGIT_XCB_HOTKEYS)
    p.poll.reset();
    if(p.connection){xcb_disconnect(p.connection);p.connection=nullptr;}
    p.root=XCB_WINDOW_NONE;p.buttonWasDown=false;
#endif
    p.running=false;
}
bool GlobalClickCapture::start(QString& error){
    stop();error.clear();
    const auto platform=QGuiApplication::platformName();
    const auto session=qEnvironmentVariable("XDG_SESSION_TYPE");
    if(!clickCaptureSessionAllowed(platform,session)){
        error=QStringLiteral("Click-triggered steps are unavailable in this session. Use manual/timed capture; Wayland does not expose global pointer events.");
        return false;
    }
    auto& p=*impl_;
#ifdef Q_OS_WIN
    if(platform.compare(QStringLiteral("windows"),Qt::CaseInsensitive)!=0){
        error=QStringLiteral("This build has no click-event backend for the current desktop.");return false;
    }
    if(Impl::activeImpl&&Impl::activeImpl!=&p){
        error=QStringLiteral("Another click-capture session is already active.");return false;
    }
    Impl::activeImpl=&p;
    p.hook=SetWindowsHookExW(WH_MOUSE_LL,&Impl::mouseProc,GetModuleHandleW(nullptr),0);
    if(!p.hook){Impl::activeImpl=nullptr;error=QStringLiteral("Windows refused the temporary left-click listener (error %1).").arg(GetLastError());return false;}
#elif defined(Q_OS_MACOS)
    if(platform.compare(QStringLiteral("cocoa"),Qt::CaseInsensitive)!=0){
        error=QStringLiteral("This build has no click-event backend for the current desktop.");return false;
    }
    if(!CGPreflightListenEventAccess()){
        CGRequestListenEventAccess();
        if(!CGPreflightListenEventAccess()){
            error=QStringLiteral("Enable Input Monitoring for CapSnagit in System Settings, then retry the click-triggered session. Only left-click coordinates are observed.");
            return false;
        }
    }
    const CGEventMask mask=CGEventMaskBit(kCGEventLeftMouseDown);
    p.tap=CGEventTapCreate(kCGSessionEventTap,kCGHeadInsertEventTap,kCGEventTapOptionListenOnly,mask,&Impl::eventTap,&p);
    if(!p.tap){error=QStringLiteral("macOS could not create the temporary left-click listener. Check Input Monitoring permission and retry.");return false;}
    p.source=CFMachPortCreateRunLoopSource(kCFAllocatorDefault,p.tap,0);
    if(!p.source){CFRelease(p.tap);p.tap=nullptr;error=QStringLiteral("Could not create the macOS click-listener run-loop source.");return false;}
    CFRunLoopAddSource(CFRunLoopGetMain(),p.source,kCFRunLoopCommonModes);
    CGEventTapEnable(p.tap,true);
#elif defined(CAPSNAGIT_XCB_HOTKEYS)
    if(platform.compare(QStringLiteral("xcb"),Qt::CaseInsensitive)!=0){
        error=QStringLiteral("This build has no click-event backend for the current desktop.");return false;
    }
    p.connection=xcb_connect(nullptr,nullptr);
    if(!p.connection||xcb_connection_has_error(p.connection)){
        if(p.connection){xcb_disconnect(p.connection);p.connection=nullptr;}
        error=QStringLiteral("Could not connect to the X11 display for click-triggered capture.");return false;
    }
    const auto* setup=xcb_get_setup(p.connection);
    auto iterator=xcb_setup_roots_iterator(setup);
    if(!iterator.rem){xcb_disconnect(p.connection);p.connection=nullptr;error=QStringLiteral("X11 did not expose a root window.");return false;}
    p.root=iterator.data->root;
    const auto initialCookie=xcb_query_pointer(p.connection,p.root);
    auto* initialReply=xcb_query_pointer_reply(p.connection,initialCookie,nullptr);
    if(!initialReply){
        xcb_disconnect(p.connection);p.connection=nullptr;p.root=XCB_WINDOW_NONE;
        error=QStringLiteral("Could not read the initial X11 pointer state.");return false;
    }
    p.buttonWasDown=(initialReply->mask&XCB_BUTTON_MASK_1)!=0;
    std::free(initialReply);
    p.poll=std::make_unique<QTimer>(this);
    p.poll->setInterval(12);
    QObject::connect(p.poll.get(),&QTimer::timeout,this,[&p]{
        if(!p.running||!p.connection)return;
        const auto notifyUnavailable=[&]{
            p.poll->stop();p.running=false;const auto epoch=p.generation;
            QMetaObject::invokeMethod(p.owner,[&p,epoch]{
                if(p.generation==epoch&&p.owner->onUnavailable)p.owner->onUnavailable();
            },Qt::QueuedConnection);
        };
        const auto cookie=xcb_query_pointer(p.connection,p.root);
        auto* reply=xcb_query_pointer_reply(p.connection,cookie,nullptr);
        if(!reply){if(xcb_connection_has_error(p.connection))notifyUnavailable();return;}
        const bool down=(reply->mask&XCB_BUTTON_MASK_1)!=0;
        if(down&&!p.buttonWasDown)p.deliver(QPoint(reply->root_x,reply->root_y));
        p.buttonWasDown=down;
        std::free(reply);
        if(xcb_connection_has_error(p.connection))notifyUnavailable();
    });
    p.poll->start();
#else
    error=QStringLiteral("This build has no native click-event backend.");return false;
#endif
    p.running=true;
    return true;
}
}
