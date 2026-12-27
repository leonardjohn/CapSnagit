#include "desktop/cursor_overlay.hpp"
#include "desktop/image_document.hpp"
#include "desktop/editor_tools.hpp"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
static QImage fixture(QSize size){QImage image(size,QImage::Format_ARGB32);image.fill(Qt::white);return image;}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    const QImage physical=fixture({400,300});
    const std::vector<DisplayFrame> one{{QRect(-200,10,200,150),physical}};
    const QPoint point(-170,30);
    const auto full=sampledPointerMarker(point,point,one,false,{},physical.size());
    check(full&&full->from==QPoint(60,40)&&full->to==QPoint(115,95)&&full->text=="cursor-marker","negative-origin 2x physical mapping and bounded marker");
    check(!sampledPointerMarker(point,point+QPoint(1,0),one,false,{},physical.size()),"moved sample rejected");
    check(!sampledPointerMarker(QPoint(0,30),QPoint(0,30),one,false,{},physical.size()),"pointer outside selected display");
    const auto fractional=sampledPointerMarker({-180,30},{-180,30},{{QRect(-200,10,200,150),fixture({250,188})}},false,{},QSize(250,188));
    check(fractional&&fractional->from==QPoint(25,25),"fractional scale uses physical ratio");
    const auto crop=sampledPointerMarker(point,point,one,false,{QRect(40,20,100,100)},QSize(100,100));
    check(crop&&crop->from==QPoint(20,20)&&crop->to==QPoint(75,75),"crop origin translation");
    check(!sampledPointerMarker(point,point,one,false,{QRect(61,20,100,100)},QSize(100,100)),"outside approved crop omitted");
    const std::vector<QRect> regions{QRect(40,20,100,100),QRect(180,140,100,80)};
    const auto composite=sampledPointerMarker(point,point,one,false,regions,QSize(240,200));
    check(composite&&composite->from==QPoint(20,20)&&composite->to==QPoint(75,75),"multi-region physical union marker");
    check(!sampledPointerMarker({-120,50},{-120,50},one,false,regions,QSize(240,200)),"transparent gap omitted");
    check(!sampledPointerMarker(point,point,one,false,{regions[0],QRect(45,25,100,100)},QSize(105,105)),"overlap rejected");
    check(!sampledPointerMarker(point,point,one,false,{QRect(0,0,401,300)},physical.size()),"invalid region bounds");
    const auto edge=sampledPointerMarker(point,point,one,false,{QRect(40,20,40,40)},QSize(40,40));
    check(edge&&edge->from==QPoint(20,20)&&edge->to==QPoint(39,39),"edge marker shrinks without moving hotspot");
    check(!sampledPointerMarker(point,point,one,false,{QRect(40,20,22,22)},QSize(22,22)),"too-small remaining selection omitted");
    const std::vector<DisplayFrame> multi{one.front(),{QRect(20,-20,160,100),fixture({160,100})}};
    const auto all=sampledPointerMarker({25,-10},{25,-10},multi,true,{},QSize(380,180));
    check(all&&all->from==QPoint(225,10)&&all->to==QPoint(252,37),"all-displays composition in logical coordinates");
    check(!sampledPointerMarker({10,40},{10,40},multi,true,{},QSize(380,180)),"desktop gap omitted");
    check(!sampledPointerMarker(point,point,multi,true,{},QSize(379,180)),"output geometry mismatch rejected");
    check(!sampledPointerMarker(point,point,{one.front(),one.front()},true,{},QSize(200,150)),"mirrored overlap rejected");
    QString error;ImageDocument doc;check(doc.setImage(physical,error)&&doc.addAnnotation(*full,error),"editable marker added");
    check(doc.image()!=physical&&doc.original()==physical,"rendered marker preserves original");
    auto layer=doc.annotations().front();layer.visible=false;check(doc.updateAnnotation(0,layer,error)&&doc.image()==physical,"hide marker restores unmodified pixels");
    layer.visible=true;check(translateAnnotation(layer,physical.size(),QPoint(20,10),0,error)&&doc.updateAnnotation(0,layer,error)&&doc.annotations().front().from==QPoint(80,50),"move marker independently");
    QTemporaryDir dir;check(dir.isValid(),"temporary project");const auto project=dir.filePath("cursor.capsnap");
    check(doc.saveProject(project,false,error),"save marker project");
    ImageDocument reopened;check(reopened.openProject(project,error)&&reopened.annotations().size()==1&&reopened.annotations().front().text=="cursor-marker"&&reopened.original().convertToFormat(QImage::Format_ARGB32)==physical,"marker and original reopen");
    check(reopened.removeAnnotation(0,error)&&reopened.image().convertToFormat(QImage::Format_ARGB32)==physical&&reopened.undo()&&reopened.annotations().size()==1,"remove/undo marker");
    return 0;
}
