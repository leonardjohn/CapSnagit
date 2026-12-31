#include "desktop/object_capture.hpp"
#include "desktop/capture_backend.hpp"
#include "desktop/capture_support.hpp"
#include "desktop/image_storage.hpp"
#include <ApplicationServices/ApplicationServices.h>
#include <QCursor>
#include <QGuiApplication>
#include <QScreen>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <limits>

namespace capsnag {
namespace {
template<typename T>
class CFRef {
public:
    explicit CFRef(T value=nullptr):value_(value){}
    ~CFRef(){if(value_)CFRelease(value_);}
    CFRef(const CFRef&)=delete;
    CFRef& operator=(const CFRef&)=delete;
    T get()const{return value_;}
    T* out(){if(value_){CFRelease(value_);value_=nullptr;}return &value_;}
private:
    T value_=nullptr;
};
bool copyBounds(AXUIElementRef element,CGRect& bounds,QString& error){
    if(AXUIElementSetMessagingTimeout(element,2.0f)!=kAXErrorSuccess){error=QStringLiteral("Could not bound Accessibility geometry-query time.");return false;}
    CFRef<CFTypeRef> position,size;
    if(AXUIElementCopyAttributeValue(element,kAXPositionAttribute,position.out())!=kAXErrorSuccess||
       AXUIElementCopyAttributeValue(element,kAXSizeAttribute,size.out())!=kAXErrorSuccess||
       !position.get()||!size.get()||
       CFGetTypeID(position.get())!=AXValueGetTypeID()||CFGetTypeID(size.get())!=AXValueGetTypeID()){
        error=QStringLiteral("Accessibility provider did not return valid object geometry.");return false;
    }
    CGPoint origin{};CGSize extent{};
    if(!AXValueGetValue((AXValueRef)position.get(),static_cast<AXValueType>(kAXValueCGPointType),&origin)||
       !AXValueGetValue((AXValueRef)size.get(),static_cast<AXValueType>(kAXValueCGSizeType),&extent)||
       !std::isfinite(origin.x)||!std::isfinite(origin.y)||
       !std::isfinite(extent.width)||!std::isfinite(extent.height)||
       extent.width<2.0||extent.height<2.0){
        error=QStringLiteral("Accessibility provider returned invalid or undersized object geometry.");return false;
    }
    bounds=CGRectMake(origin.x,origin.y,extent.width,extent.height);
    return true;
}
bool isSecureElement(AXUIElementRef element,bool& secure,QString& error){
    if(AXUIElementSetMessagingTimeout(element,2.0f)!=kAXErrorSuccess){error=QStringLiteral("Could not bound Accessibility role-query time.");return false;}
    secure=false;
    CFRef<CFTypeRef> roleValue,subroleValue;
    if(AXUIElementCopyAttributeValue(element,kAXRoleAttribute,roleValue.out())!=kAXErrorSuccess||!roleValue.get()||
       CFGetTypeID(roleValue.get())!=CFStringGetTypeID()){
        error=QStringLiteral("Accessibility provider did not identify the object role.");return false;
    }
    const auto role=(CFStringRef)roleValue.get();
    const bool textField=CFStringCompare(role,kAXTextFieldRole,0)==kCFCompareEqualTo;
    const AXError subroleStatus=AXUIElementCopyAttributeValue(element,kAXSubroleAttribute,subroleValue.out());
    if(subroleStatus==kAXErrorSuccess&&subroleValue.get()&&CFGetTypeID(subroleValue.get())==CFStringGetTypeID()){
        secure=CFStringCompare((CFStringRef)subroleValue.get(),kAXSecureTextFieldSubrole,0)==kCFCompareEqualTo;
    }else if(textField){
        // If a text field cannot identify its subrole, fail closed.
        secure=true;
    }
    return true;
}
QRect logicalBounds(const CGRect& bounds,QString& error){
    const double left=std::floor(bounds.origin.x),top=std::floor(bounds.origin.y);
    const double right=std::ceil(bounds.origin.x+bounds.size.width);
    const double bottom=std::ceil(bounds.origin.y+bounds.size.height);
    if(!std::isfinite(left)||!std::isfinite(top)||!std::isfinite(right)||!std::isfinite(bottom)||
       left<std::numeric_limits<int>::min()||top<std::numeric_limits<int>::min()||
       right>std::numeric_limits<int>::max()||bottom>std::numeric_limits<int>::max()||
       right<=left||bottom<=top||right-left>std::numeric_limits<int>::max()||bottom-top>std::numeric_limits<int>::max()){
        error=QStringLiteral("Accessibility object geometry exceeds supported coordinates.");return {};
    }
    return QRect(int(left),int(top),int(right-left),int(bottom-top));
}
}
bool objectCapturePermission(QString& error){
    error.clear();
    if(AXIsProcessTrusted())return true;
    const void* keys[]={kAXTrustedCheckOptionPrompt};
    const void* values[]={kCFBooleanTrue};
    CFDictionaryRef options=CFDictionaryCreate(kCFAllocatorDefault,keys,values,1,
        &kCFTypeDictionaryKeyCallBacks,&kCFTypeDictionaryValueCallBacks);
    if(options){AXIsProcessTrustedWithOptions(options);CFRelease(options);}
    error=QStringLiteral("Enable Accessibility access for CapSnagit in System Settings. The system permission prompt is asynchronous; grant access and retry.");
    return false;
}
QImage captureAccessibleObject(QString& error){
    error.clear();
    if(!QGuiApplication::instance()||QThread::currentThread()!=QGuiApplication::instance()->thread()){
        error=QStringLiteral("Accessible-object capture must run on the GUI thread.");return {};
    }
    if(!AXIsProcessTrusted()){
        error=QStringLiteral("Accessibility permission is not granted. Open System Settings and enable CapSnagit.");return {};
    }
    const QPoint pointer=QCursor::pos();
    QScreen* screen=QGuiApplication::screenAt(pointer);
    if(!screen){error=QStringLiteral("Pointer is not on an available display.");return {};}
    const QRect screenGeometry=screen->geometry();
    CFRef<AXUIElementRef> system(AXUIElementCreateSystemWide());
    if(!system.get()){error=QStringLiteral("Could not initialize the macOS accessibility provider.");return {};}
    if(AXUIElementSetMessagingTimeout(system.get(),2.0f)!=kAXErrorSuccess){error=QStringLiteral("Could not bound system Accessibility hit-test time.");return {};}
    CFRef<AXUIElementRef> element;
    if(AXUIElementCopyElementAtPosition(system.get(),float(pointer.x()),float(pointer.y()),element.out())!=kAXErrorSuccess||!element.get()){
        error=QStringLiteral("No accessible object is available at the pointer. Use manual region capture.");return {};
    }
    bool password=false;
    if(!isSecureElement(element.get(),password,error))return {};
    if(password){error=QStringLiteral("Password or unclassified text fields are refused.");return {};}
    CGRect bounds{};
    if(!copyBounds(element.get(),bounds,error))return {};
    const QRect logical=logicalBounds(bounds,error);
    if(!logical.isValid()||!screenGeometry.contains(logical)||!logical.contains(pointer)){
        error=QStringLiteral("Object is offscreen, outside the pointer display, or spans displays.");return {};
    }
    auto backend=createCaptureBackend();
    if(!backend){error=QStringLiteral("Native display capture provider is unavailable.");return {};}
    const auto sources=backend->enumerateDisplays();
    const auto it=std::find_if(sources.begin(),sources.end(),[&](const CaptureSource& source){
        return source.logicalGeometry==screenGeometry&&source.logicalGeometry.contains(pointer);
    });
    if(it==sources.end()){error=QStringLiteral("Pointer display identity changed. Use manual region capture.");return {};}
    CaptureRequest request;request.sources.push_back(*it);
    const auto batch=backend->captureDisplays(request);
    if(!batch.ok()||batch.frames.size()!=1){error=batch.message.isEmpty()?QStringLiteral("Display pixels could not be captured."):batch.message;return {};}
    const auto& frame=batch.frames.front();
    const QRect physical=mapLogicalRegionToPixels(logical,frame.logicalGeometry,frame.pixels.size(),error);
    if(!physical.isValid())return {};
    const double sx=double(frame.pixels.width())/double(frame.logicalGeometry.width());
    const double sy=double(frame.pixels.height())/double(frame.logicalGeometry.height());
    const qint64 px=qint64(std::floor(double(pointer.x()-frame.logicalGeometry.x())*sx));
    const qint64 py=qint64(std::floor(double(pointer.y()-frame.logicalGeometry.y())*sy));
    if(px<0||py<0||px>=frame.pixels.width()||py>=frame.pixels.height()){
        error=QStringLiteral("Pointer-to-pixel mapping is outside the captured display.");return {};
    }
    QRect validated;const PhysicalBox elementBox{physical.x(),physical.y(),qint64(physical.x())+physical.width(),qint64(physical.y())+physical.height()};
    const PhysicalBox monitorBox{0,0,frame.pixels.width(),frame.pixels.height()};
    if(!validateObjectBounds(elementBox,monitorBox,QPoint(int(px),int(py)),false,password,validated,error))return {};
    if(QCursor::pos()!=pointer){error=QStringLiteral("Pointer moved during object capture; hold still and retry.");return {};}
    CFRef<AXUIElementRef> current;
    if(AXUIElementCopyElementAtPosition(system.get(),float(pointer.x()),float(pointer.y()),current.out())!=kAXErrorSuccess||
       !current.get()||!CFEqual(element.get(),current.get())){
        error=QStringLiteral("Accessible object changed during capture; hold still and retry.");return {};
    }
    CGRect after{};
    if(!copyBounds(current.get(),after,error)||
       std::abs(after.origin.x-bounds.origin.x)>0.5||std::abs(after.origin.y-bounds.origin.y)>0.5||
       std::abs(after.size.width-bounds.size.width)>0.5||std::abs(after.size.height-bounds.size.height)>0.5){
        error=QStringLiteral("Accessible object geometry changed during capture; retry.");return {};
    }
    return cropExactRegion(frame.pixels,validated,error);
}
}
