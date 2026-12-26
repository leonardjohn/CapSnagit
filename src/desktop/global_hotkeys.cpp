#include "desktop/global_hotkeys.hpp"
#include "core/workspace.hpp"
#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QSet>
#include <QSocketNotifier>
#include <algorithm>
#include <cstdlib>
#include <map>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(Q_OS_MACOS)
#include <Carbon/Carbon.h>
#elif defined(CAPSNAGIT_XCB_HOTKEYS)
#include <xcb/xcb.h>
#endif
namespace capsnag {
struct GlobalHotkeys::Impl
#ifdef Q_OS_WIN
    : QAbstractNativeEventFilter
#endif
{
    explicit Impl(GlobalHotkeys* owner):owner(owner){}
    GlobalHotkeys* owner;
    QSet<int> keys;
    QElapsedTimer lastActivation;
    int lastKey=0;
    // A fresh generation invalidates callbacks queued before registration changed.
    quint64 generation=0;
    void activate(int f){
        if(!keys.contains(f))return;
        if(lastKey==f&&lastActivation.isValid()&&lastActivation.elapsed()<1000)return;
        lastKey=f;lastActivation.start();
        const auto epoch=generation;
        QMetaObject::invokeMethod(owner,[this,f,epoch]{
            if(generation==epoch&&keys.contains(f)&&owner->onActivated)owner->onActivated(f);
        },Qt::QueuedConnection);
    }
#ifdef Q_OS_WIN
    static constexpr int baseId=0x4c00;
    bool filterInstalled=false;
    bool nativeEventFilter(const QByteArray& type,void* message,qintptr*) override{
        if((type!="windows_generic_MSG"&&type!="windows_dispatcher_MSG")||!message)return false;
        const auto* msg=static_cast<MSG*>(message);
        if(msg->message!=WM_HOTKEY)return false;
        const auto id=static_cast<int>(msg->wParam);
        if(!keys.contains(id-baseId))return false;
        activate(id-baseId);return true;
    }
#elif defined(Q_OS_MACOS)
    static constexpr OSType signature=0x43534e47u;
    EventHandlerRef handler=nullptr;
    std::vector<EventHotKeyRef> refs;
    static OSStatus handle(EventHandlerCallRef,EventRef event,void* context){
        EventHotKeyID id{};
        if(GetEventParameter(event,kEventParamDirectObject,typeEventHotKeyID,nullptr,sizeof(id),nullptr,&id)!=noErr||id.signature!=signature)
            return eventNotHandledErr;
        static_cast<Impl*>(context)->activate(int(id.id));return noErr;
    }
#elif defined(CAPSNAGIT_XCB_HOTKEYS)
    xcb_connection_t* connection=nullptr;
    std::unique_ptr<QSocketNotifier> notifier;
    std::map<xcb_keycode_t,int> keycodes;
    uint16_t lockMask=0;
    bool registerXcb(const std::vector<int>& requested,QString& error){
        connection=xcb_connect(nullptr,nullptr);
        if(!connection||xcb_connection_has_error(connection)){error=QStringLiteral("Could not connect to the X11 display.");return false;}
        const auto* setup=xcb_get_setup(connection);
        const auto first=setup->min_keycode,last=setup->max_keycode;
        if(last<first||int(last)-int(first)+1>255){error=QStringLiteral("Unsupported X11 keyboard mapping.");return false;}
        auto* mapping=xcb_get_keyboard_mapping_reply(connection,xcb_get_keyboard_mapping(connection,first,uint8_t(last-first+1)),nullptr);
        if(!mapping){error=QStringLiteral("Could not read X11 key mapping.");return false;}
        const int per=mapping->keysyms_per_keycode;
        auto* symbols=xcb_get_keyboard_mapping_keysyms(mapping);
        const int length=xcb_get_keyboard_mapping_keysyms_length(mapping);
        auto hasSymbol=[&](int code,xcb_keysym_t symbol){
            if(code<first||code>last||per<=0)return false;
            for(int i=0;i<per;++i){const int offset=(code-first)*per+i;if(offset<length&&symbols[offset]==symbol)return true;}return false;
        };
        // X11 function keysyms are contiguous from 0xffbe (F1).
        constexpr xcb_keysym_t firstFunctionKeysym = 0xffbe;
        for(int f:requested){
            xcb_keycode_t found=0;
            for(int code=first;code<=last;++code)if(hasSymbol(code,xcb_keysym_t(firstFunctionKeysym + f - 1))){found=xcb_keycode_t(code);break;}
            if(!found||keycodes.count(found)){std::free(mapping);error=QStringLiteral("Could not map a requested function key.");return false;}
            keycodes.emplace(found,f);
        }
        auto* modifiers=xcb_get_modifier_mapping_reply(connection,xcb_get_modifier_mapping(connection),nullptr);
        if(!modifiers){std::free(mapping);error=QStringLiteral("Could not read X11 modifier mapping.");return false;}
        lockMask=XCB_MOD_MASK_LOCK;
        const auto* modcodes=xcb_get_modifier_mapping_keycodes(modifiers);
        for(int m=0;m<8;++m)for(int k=0;k<modifiers->keycodes_per_modifier;++k){
            const auto code=modcodes[m*modifiers->keycodes_per_modifier+k];
            if(hasSymbol(code,0xff7f)||hasSymbol(code,0xff14))lockMask|=uint16_t(1u<<m);
        }
        std::free(modifiers);std::free(mapping);
        constexpr uint16_t chord=XCB_MOD_MASK_CONTROL|XCB_MOD_MASK_SHIFT;
        lockMask&=uint16_t(~chord);
        std::vector<uint16_t> variants{0};
        for(int bit=0;bit<8;++bit)if(lockMask&(1u<<bit)){const auto n=variants.size();for(std::size_t i=0;i<n;++i)variants.push_back(uint16_t(variants[i]|(1u<<bit)));}
        // Grab only the requested exact chords. A checked request catches conflicts.
        for(auto it=xcb_setup_roots_iterator(setup);it.rem;xcb_screen_next(&it))
            for(const auto& pair:keycodes)for(uint16_t variant:variants){
                const auto cookie=xcb_grab_key_checked(connection,0,it.data->root,uint16_t(chord|variant),pair.first,XCB_GRAB_MODE_ASYNC,XCB_GRAB_MODE_ASYNC);
                if(auto* failure=xcb_request_check(connection,cookie)){std::free(failure);error=QStringLiteral("A shortcut is already registered or rejected by X11.");return false;}
            }
        xcb_flush(connection);
        notifier=std::make_unique<QSocketNotifier>(xcb_get_file_descriptor(connection),QSocketNotifier::Read);
        QObject::connect(notifier.get(),&QSocketNotifier::activated,owner,[this]{
            if(!connection)return;
            while(auto* e=xcb_poll_for_event(connection)){
                const auto type=e->response_type&0x7f;
                if(type==XCB_KEY_PRESS){
                    const auto* key=reinterpret_cast<xcb_key_press_event_t*>(e);
                    const auto it=keycodes.find(key->detail);
                    const auto mods=key->state&0xff&~lockMask;
                    if(it!=keycodes.end()&&mods==(XCB_MOD_MASK_SHIFT|XCB_MOD_MASK_CONTROL))activate(it->second);
                }
                std::free(e);
            }
            if(xcb_connection_has_error(connection)){
                notifier->setEnabled(false);keys.clear();auto epoch=generation;
                QMetaObject::invokeMethod(owner,[this,epoch]{if(epoch==generation&&owner->onUnavailable)owner->onUnavailable();},Qt::QueuedConnection);
            }
        });
        return true;
    }
#endif
};
GlobalHotkeys::GlobalHotkeys(QObject* parent):QObject(parent),impl_(std::make_unique<Impl>(this)){}
GlobalHotkeys::~GlobalHotkeys(){stop();}
bool GlobalHotkeys::active() const{return !impl_->keys.isEmpty();}
void GlobalHotkeys::stop(){
    auto& p=*impl_;++p.generation;
#ifdef Q_OS_WIN
    for(int f:p.keys)UnregisterHotKey(nullptr,Impl::baseId+f);
    if(p.filterInstalled){QCoreApplication::instance()->removeNativeEventFilter(&p);p.filterInstalled=false;}
#elif defined(Q_OS_MACOS)
    for(auto ref:p.refs)UnregisterEventHotKey(ref);p.refs.clear();
    if(p.handler){RemoveEventHandler(p.handler);p.handler=nullptr;}
#elif defined(CAPSNAGIT_XCB_HOTKEYS)
    p.notifier.reset();if(p.connection){xcb_disconnect(p.connection);p.connection=nullptr;}p.keycodes.clear();
#endif
    p.keys.clear();p.lastKey=0;p.lastActivation.invalidate();
}
bool GlobalHotkeys::start(const std::vector<int>& functionKeys,QString& error){
    stop();error.clear();auto& p=*impl_;
    QSet<int> unique;for(int f:functionKeys)if(f<1||f>11||unique.contains(f)){error=QStringLiteral("Invalid or duplicate global shortcut.");return false;}else unique.insert(f);
    if(unique.isEmpty()){error=QStringLiteral("Assign a function key to at least one preset first.");return false;}
    if(primaryCaptureAvailability(QGuiApplication::platformName().toStdString(),qEnvironmentVariable("XDG_SESSION_TYPE").toStdString())!=CaptureAvailability::Experimental){
        error=QStringLiteral("Global capture shortcuts are unsupported in this session (including Wayland/offscreen).");return false;
    }
#ifdef Q_OS_WIN
    QCoreApplication::instance()->installNativeEventFilter(&p);p.filterInstalled=true;
    for(int f:functionKeys){
        if(!RegisterHotKey(nullptr,Impl::baseId+f,MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,VK_F1+f-1)){
            error=QStringLiteral("Could not register Ctrl+Shift+F%1 (Windows error %2).").arg(f).arg(GetLastError());stop();return false;
        }
        p.keys.insert(f);
    }
#elif defined(Q_OS_MACOS)
    const EventTypeSpec eventType={kEventClassKeyboard,kEventHotKeyPressed};
    if(InstallApplicationEventHandler(&Impl::handle,1,&eventType,&p,&p.handler)!=noErr){error=QStringLiteral("Could not install macOS hotkey handler.");stop();return false;}
    const UInt32 codes[]={kVK_F1,kVK_F2,kVK_F3,kVK_F4,kVK_F5,kVK_F6,kVK_F7,kVK_F8,kVK_F9,kVK_F10,kVK_F11};
    for(int f:functionKeys){
        EventHotKeyRef ref=nullptr;const EventHotKeyID id={Impl::signature,UInt32(f)};
        const auto status=RegisterEventHotKey(codes[f-1],cmdKey|shiftKey,id,GetApplicationEventTarget(),0,&ref);
        if(status!=noErr||!ref){error=QStringLiteral("Could not register Command+Shift+F%1 (macOS status %2).").arg(f).arg(status);stop();return false;}
        p.refs.push_back(ref);p.keys.insert(f);
    }
#elif defined(CAPSNAGIT_XCB_HOTKEYS)
    if(!p.registerXcb(functionKeys,error)){stop();return false;}p.keys=unique;
#else
    error=QStringLiteral("This build has no native global shortcut backend.");return false;
#endif
    return true;
}
}
