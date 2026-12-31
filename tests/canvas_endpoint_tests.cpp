#include "desktop/canvas.hpp"
#include "desktop/editor_tools.hpp"
#include <QApplication>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QFocusEvent>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){if(!ok){std::cerr<<"FAIL: "<<label<<"\n";std::exit(1);}std::cout<<"PASS: "<<label<<"\n";}
static QPointF posFor(const QRect& display,QSize image,QPoint pixel){return QPointF(display.x()+(pixel.x()+0.5)*display.width()/image.width(),display.y()+(pixel.y()+0.5)*display.height()/image.height());}
static void mouse(Canvas& canvas,QEvent::Type type,QPointF pos,Qt::MouseButton button,Qt::MouseButtons buttons,Qt::KeyboardModifiers modifiers=Qt::NoModifier){QMouseEvent event(type,pos,button,buttons,modifiers);QApplication::sendEvent(&canvas,&event);}
int main(int argc,char** argv){
    QApplication app(argc,argv);
    Canvas canvas;canvas.resize(500,360);canvas.show();
    QImage image(100,80,QImage::Format_ARGB32);image.fill(Qt::white);canvas.setImage(image);
    canvas.setEndpointHandles(true,{20,20},{80,60});
    int endpoint=-1,selections=0;QPoint moved;
    canvas.onEndpointMoved=[&](int index,QPoint point){endpoint=index;moved=point;};
    canvas.onSelection=[&](QPoint,QPoint){++selections;};
    check(canvas.accessibleDescription().contains("draggable anchor handles"),"selected endpoint handles are described to accessibility clients");
    app.processEvents();const QRect d=imageDisplayRect(canvas.size(),image.size(),0);
    const QPointF start=posFor(d,image.size(),{20,20}),finish=posFor(d,image.size(),{31,37});
    mouse(canvas,QEvent::MouseButtonPress,start,Qt::LeftButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseMove,finish,Qt::NoButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseButtonRelease,finish,Qt::LeftButton,Qt::NoButton);
    check(endpoint==0&&moved==QPoint(31,37)&&selections==0,"first endpoint drag updates exact image-space coordinate");
    endpoint=-1;
    const QPointF second=posFor(d,image.size(),{80,60}),secondFinish=posFor(d,image.size(),{70,45});
    mouse(canvas,QEvent::MouseButtonPress,second,Qt::LeftButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseMove,secondFinish,Qt::NoButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseButtonRelease,secondFinish,Qt::LeftButton,Qt::NoButton);
    check(endpoint==1&&moved==QPoint(70,45),"second endpoint drag updates exact image-space coordinate");
    endpoint=-1;
    mouse(canvas,QEvent::MouseButtonPress,posFor(d,image.size(),{20,20}),Qt::LeftButton,Qt::LeftButton);
    QKeyEvent escape(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);QApplication::sendEvent(&canvas,&escape);
    mouse(canvas,QEvent::MouseButtonRelease,posFor(d,image.size(),{40,40}),Qt::LeftButton,Qt::NoButton);
    check(endpoint==-1,"Escape cancels endpoint drag without committing");
    mouse(canvas,QEvent::MouseButtonPress,posFor(d,image.size(),{20,20}),Qt::LeftButton,Qt::LeftButton);
    QFocusEvent focusOut(QEvent::FocusOut,Qt::OtherFocusReason);QApplication::sendEvent(&canvas,&focusOut);
    mouse(canvas,QEvent::MouseButtonRelease,posFor(d,image.size(),{45,45}),Qt::LeftButton,Qt::NoButton);
    check(endpoint==-1,"focus loss cancels endpoint drag without committing");
    canvas.setZoomPercent(200);canvas.setEndpointHandles(true,{20,20},{80,60});app.processEvents();
    const QRect zoomed=imageDisplayRect(canvas.size(),image.size(),200);
    const QPointF zoomStart=posFor(zoomed,image.size(),{20,20}),zoomFinish=posFor(zoomed,image.size(),{45,50});
    mouse(canvas,QEvent::MouseButtonPress,zoomStart,Qt::LeftButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseMove,zoomFinish,Qt::NoButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseButtonRelease,zoomFinish,Qt::LeftButton,Qt::NoButton);
    check(endpoint==0&&moved==QPoint(45,50),"endpoint mapping remains exact at 200 percent zoom");
    endpoint=-1;
    canvas.setEndpointHandles(false,{},{});canvas.setZoomPercent(0);app.processEvents();
    check(!canvas.accessibleDescription().contains("draggable anchor handles"),"endpoint accessibility description clears when selection ends");
    mouse(canvas,QEvent::MouseButtonPress,posFor(d,image.size(),{20,20}),Qt::LeftButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseMove,posFor(d,image.size(),{25,25}),Qt::NoButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseButtonRelease,posFor(d,image.size(),{25,25}),Qt::LeftButton,Qt::NoButton);
    check(selections==1&&endpoint==-1,"disabling handles preserves normal canvas selection");
    int modifierSelections=0;bool additive=false;QPoint selectedFrom,selectedTo;
    canvas.onSelectionWithModifiers=[&](QPoint from,QPoint to,bool add){++modifierSelections;additive=add;selectedFrom=from;selectedTo=to;};canvas.setMultiSelectEnabled(true);
    const QPointF marqueeStart=posFor(d,image.size(),{10,12}),marqueeEnd=posFor(d,image.size(),{35,42});
    mouse(canvas,QEvent::MouseButtonPress,marqueeStart,Qt::LeftButton,Qt::LeftButton,Qt::ShiftModifier);
    mouse(canvas,QEvent::MouseMove,marqueeEnd,Qt::NoButton,Qt::LeftButton,Qt::ShiftModifier);
    mouse(canvas,QEvent::MouseButtonRelease,marqueeEnd,Qt::LeftButton,Qt::NoButton,Qt::ShiftModifier);
    check(modifierSelections==1&&additive&&selectedFrom==QPoint(10,12)&&selectedTo==QPoint(35,42),"Shift-drag is delivered as an additive image-coordinate marquee");
    check(canvas.accessibleDescription().contains("Hold Shift and drag"),"multi-selection gesture is described to accessibility clients");
    canvas.setMultiSelectEnabled(false);check(!canvas.accessibleDescription().contains("Hold Shift and drag"),"multi-selection guidance clears outside Select mode");
    return 0;
}
