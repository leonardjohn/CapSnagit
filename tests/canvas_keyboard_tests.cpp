#include "desktop/canvas.hpp"
#include "desktop/edit_operations.hpp"
#include "desktop/editor_tools.hpp"
#include <QApplication>
#include <QDialog>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QPushButton>
#include <QMouseEvent>
#include <QVBoxLayout>
#include <cstdlib>
#include <iostream>
#include <utility>
using namespace capsnag;
static void check(bool pass,const char* name){
    if(!pass){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
static void key(Canvas& canvas,int k,Qt::KeyboardModifiers modifiers=Qt::NoModifier,bool repeat=false){
    QKeyEvent event(QEvent::KeyPress,k,modifiers,QString(),repeat);
    QApplication::sendEvent(&canvas,&event);
}
int main(int argc,char** argv){
    QApplication app(argc,argv);
    QDialog dialog;
    auto* layout=new QVBoxLayout(&dialog);
    auto* canvas=new Canvas(&dialog);layout->addWidget(canvas);
    auto* close=new QPushButton("Confirm",&dialog);close->setDefault(true);layout->addWidget(close);
    int commits=0,defaultClicks=0;QPoint from,to,last;bool active=false;
    QObject::connect(close,&QPushButton::clicked,[&]{++defaultClicks;});
    std::vector<QPoint> path;
    canvas->onSelection=[&](QPoint a,QPoint b){from=a;to=b;++commits;};
    canvas->onStroke=[&](std::vector<QPoint> points){path=std::move(points);++commits;};
    canvas->onKeyboardPosition=[&](QPoint pixel,QPoint,bool started){last=pixel;active=started;};
    int modifierSelections=0,lastModifiers=0;QPoint mouseFrom,mouseTo;
    int anchorDrags=0;bool movedStart=false;QPoint movedAnchor;
    canvas->onAnchorDrag=[&](bool start,QPoint point){++anchorDrags;movedStart=start;movedAnchor=point;};
    canvas->onSelectionWithModifiers=[&](QPoint a,QPoint b,int modifiers){
        mouseFrom=a;mouseTo=b;lastModifiers=modifiers;++modifierSelections;
    };
    QImage image(100,80,QImage::Format_ARGB32);image.fill(Qt::white);
    canvas->setImage(image);canvas->resize(450,300);
    check(canvas->focusPolicy()==Qt::StrongFocus,"keyboard focus");
    key(*canvas,Qt::Key_Home);key(*canvas,Qt::Key_Left);key(*canvas,Qt::Key_Up);
    key(*canvas,Qt::Key_Return);
    check(active&&commits==0&&last==QPoint(0,0),"exact top-left anchor; no premature commit");
    key(*canvas,Qt::Key_Return,Qt::NoModifier,true);
    check(active&&commits==0&&defaultClicks==0,"repeat ignored and dialog not confirmed");
    key(*canvas,Qt::Key_Right,Qt::ShiftModifier);key(*canvas,Qt::Key_Down);
    key(*canvas,Qt::Key_Space);
    check(commits==1&&from==QPoint(0,0)&&to==QPoint(10,1)&&!active,"exact physical pixel rectangle");
    canvas->setZoomPercent(200);
    key(*canvas,Qt::Key_End);key(*canvas,Qt::Key_Right,Qt::ShiftModifier);key(*canvas,Qt::Key_Down);
    key(*canvas,Qt::Key_Enter,Qt::KeypadModifier);key(*canvas,Qt::Key_Space);
    check(commits==2&&from==QPoint(99,79)&&to==from,"clamped pixel click at zoom and keypad");
    key(*canvas,Qt::Key_Return);key(*canvas,Qt::Key_Home);key(*canvas,Qt::Key_Escape);
    check(commits==2&&!active,"escape cancels");
    key(*canvas,Qt::Key_Return);canvas->setZoomPercent(25);
    key(*canvas,Qt::Key_Return);
    check(commits==2,"zoom cancels gesture");
    QFocusEvent focusOut(QEvent::FocusOut,Qt::TabFocusReason);QApplication::sendEvent(canvas,&focusOut);
    key(*canvas,Qt::Key_Return);
    check(commits==2,"focus loss cancels gesture");
    canvas->setZoomPercent(0);
    canvas->setSelectionHandles({10,10},{30,30},true);
    const QRect imageRect=imageDisplayRect(canvas->size(),image.size(),0);
    const auto widgetPoint=[&](QPoint p){return QPoint(qRound(imageRect.x()+(p.x()+0.5)*imageRect.width()/image.width()),
        qRound(imageRect.y()+(p.y()+0.5)*imageRect.height()/image.height()));};
    const QPoint handle=widgetPoint({10,10}),dragTo=handle+QPoint(30,20);
    QMouseEvent anchorPress(QEvent::MouseButtonPress,QPointF(handle),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QMouseEvent anchorMove(QEvent::MouseMove,QPointF(dragTo),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
    QMouseEvent anchorRelease(QEvent::MouseButtonRelease,QPointF(dragTo),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(canvas,&anchorPress);QApplication::sendEvent(canvas,&anchorMove);QApplication::sendEvent(canvas,&anchorRelease);
    check(anchorDrags==1&&movedStart&&movedAnchor==imageCoordinate(imageRect,image.size(),dragTo),
          "dragging a visible start handle reports exact image coordinates");
    canvas->setSelectionHandles({}, {}, false);
    // Mouse selection exposes additive modifiers without changing keyboard selection semantics.
    QMouseEvent press(QEvent::MouseButtonPress,QPointF(80,70),Qt::LeftButton,Qt::LeftButton,Qt::ShiftModifier);
    QMouseEvent release(QEvent::MouseButtonRelease,QPointF(80,70),Qt::LeftButton,Qt::NoButton,Qt::ShiftModifier);
    QApplication::sendEvent(canvas,&press);QApplication::sendEvent(canvas,&release);
    check(modifierSelections==1&&mouseFrom==mouseTo&&lastModifiers==int(Qt::ShiftModifier),
          "mouse selection forwards Shift for additive layer selection");
    canvas->setMultiSelectEnabled(true);
    const QRect marqueeRect=imageDisplayRect(canvas->size(),image.size(),0);
    const auto widgetFor=[&](QPoint p){return QPoint(qRound(marqueeRect.x()+(p.x()+0.5)*marqueeRect.width()/image.width()),qRound(marqueeRect.y()+(p.y()+0.5)*marqueeRect.height()/image.height()));};
    const QPoint marqueeStart=widgetFor({10,12}),marqueeEnd=widgetFor({35,42});
    QMouseEvent marqueePress(QEvent::MouseButtonPress,QPointF(marqueeStart),Qt::LeftButton,Qt::LeftButton,Qt::ShiftModifier);
    QMouseEvent marqueeMove(QEvent::MouseMove,QPointF(marqueeEnd),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
    QMouseEvent marqueeRelease(QEvent::MouseButtonRelease,QPointF(marqueeEnd),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(canvas,&marqueePress);QApplication::sendEvent(canvas,&marqueeMove);QApplication::sendEvent(canvas,&marqueeRelease);
    check(modifierSelections==2&&mouseFrom==QPoint(10,12)&&mouseTo==QPoint(35,42)&&lastModifiers==int(Qt::ShiftModifier),
          "Shift-drag preserves press modifier and reports image-coordinate marquee");
    check(canvas->accessibleDescription().contains("Hold Shift and drag"),"multi-selection gesture is described to accessibility clients");
    canvas->setMultiSelectEnabled(false);
    check(!canvas->accessibleDescription().contains("Hold Shift and drag"),"multi-selection guidance clears outside Select mode");
    canvas->setImage(image);
    key(*canvas,Qt::Key_Return);
    check(commits==2,"image replacement cancels gesture");
    canvas->setStrokeMode(true);key(*canvas,Qt::Key_Home);key(*canvas,Qt::Key_Space);
    key(*canvas,Qt::Key_Right);key(*canvas,Qt::Key_Down,Qt::ShiftModifier);key(*canvas,Qt::Key_Return);
    check(commits==3&&path==std::vector<QPoint>({{0,0},{1,0},{1,10}}),"stroke uses exact image coordinates");
    key(*canvas,Qt::Key_Space);
    for(int i=0;i<maxStrokePoints+20;++i)key(*canvas,i%2?Qt::Key_Left:Qt::Key_Right);
    key(*canvas,Qt::Key_Space);
    check(commits==4&&path.size()==std::size_t(maxStrokePoints)&&path.back()==last,"bounded stroke stops at point cap");
    key(*canvas,Qt::Key_Return);canvas->setStrokeMode(false);key(*canvas,Qt::Key_Return);
    check(commits==4,"tool change cancels stroke");
    key(*canvas,Qt::Key_Escape);
    key(*canvas,Qt::Key_Return,Qt::ControlModifier);
    key(*canvas,Qt::Key_Return);
    check(commits==4,"modified shortcut does not start gesture");
    canvas->setImage(QImage{});key(*canvas,Qt::Key_Space);
    check(commits==4,"empty image cannot commit");
    canvas->onSelection={};canvas->onStroke={};canvas->setImage(image);
    key(*canvas,Qt::Key_Space);key(*canvas,Qt::Key_Space);
    check(commits==4&&canvas->accessibleDescription().contains("Read-only"),"read-only preview cannot commit");
    return 0;
}
