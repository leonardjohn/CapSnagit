#include "desktop/object_capture.hpp"
#include "core/workspace.hpp"
namespace capsnag {
bool validateObjectBounds(PhysicalBox element,PhysicalBox monitor,QPoint pointer,bool offscreen,bool password,QRect& result,QString& error){
    result={};error.clear();
    const auto valid=[](PhysicalBox b){
        constexpr qint64 limit=1000000;
        return b.left>=-limit&&b.top>=-limit&&b.right<=limit&&b.bottom<=limit&&b.right>b.left&&b.bottom>b.top;
    };
    if(offscreen||password){error=QStringLiteral("Offscreen, password or protected element is not eligible.");return false;}
    if(!valid(element)||!valid(monitor)||element.left<monitor.left||element.top<monitor.top||element.right>monitor.right||element.bottom>monitor.bottom||
       pointer.x()<element.left||pointer.x()>=element.right||pointer.y()<element.top||pointer.y()>=element.bottom){
        error=QStringLiteral("Object bounds are invalid, outside the sampled point, or span displays.");return false;
    }
    const auto width=element.right-element.left,height=element.bottom-element.top;
    if(width>maxImageSide||height>maxImageSide||quint64(width)*quint64(height)>maxObjectPixels||
       !acceptableDimensions(int(width),int(height))){
        error=QStringLiteral("Object capture exceeds the physical pixel limit.");return false;
    }
    result=QRect(int(element.left),int(element.top),int(width),int(height));return true;
}
}
