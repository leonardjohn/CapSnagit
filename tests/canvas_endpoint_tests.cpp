#include "desktop/canvas.hpp"
#include "desktop/editor_tools.hpp"
#include <QApplication>
#include <QMouseEvent>
#include <QKeyEvent>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){if(!ok){std::cerr<<"FAIL: "<<label<<"\n";std::exit(1);}std::cout<<"PASS: "<<label<<"\n";}
static QPointF posFor(const QRect& display,QSize image,QPoint pixel){return QPointF(display.x()+(pixel.x()+0.5)*display.width()/image.width(),display.y()+(pixel.y()+0.5)*display.height()/image.height());}
static void mouse(Canvas& canvas,QEvent::Type type,QPointF pos,Qt::MouseButton button,Qt::MouseButtons buttons){QMouseEvent event(type,pos,button,buttons,Qt::NoModifier);QApplication::sendEvent(&canvas,&event);}
int main(int argc,char** argv){
    QApplication app(argc,argv);
    Canvas canvas;canvas.resize(500,360);canvas.show();
    QImage image(100,80,QImage::Format_ARGB32);image.fill(Qt::white);canvas.setImage(image);
    canvas.setEndpointHandles(true,{20,20},{80,60});
    int endpoint=-1,selections=0;QPoint moved;
    canvas.onEndpointMoved=[&](int index,QPoint point){endpoint=index;moved=point;};
    canvas.onSelection=[&](QPoint,QPoint){++selections;};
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
    canvas.setEndpointHandles(false,{},{});
    mouse(canvas,QEvent::MouseButtonPress,posFor(d,image.size(),{20,20}),Qt::LeftButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseMove,posFor(d,image.size(),{25,25}),Qt::NoButton,Qt::LeftButton);
    mouse(canvas,QEvent::MouseButtonRelease,posFor(d,image.size(),{25,25}),Qt::LeftButton,Qt::NoButton);
    check(selections==1&&endpoint==-1,"disabling handles preserves normal canvas selection");
    return 0;
}
