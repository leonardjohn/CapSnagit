#include "desktop/capture_dialogs.hpp"
#include <QApplication>
#include <QDialog>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}std::cout<<"PASS: "<<label<<'\n';}
static QWidget* overlay(){
    for(QWidget* w:QApplication::topLevelWidgets())if(w->objectName()==QStringLiteral("liveRegionOverlay"))return w;
    return nullptr;
}
int main(int argc,char** argv){
    QApplication app(argc,argv);
    QRect selected;QPoint origin;
    QTimer::singleShot(50,[&]{
        auto* w=overlay();check(w!=nullptr,"live overlay opens");
        origin=w->mapToGlobal(QPoint(0,0));
        QMouseEvent press(QEvent::MouseButtonPress,QPointF(10,20),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(w,&press);
        QMouseEvent move(QEvent::MouseMove,QPointF(210,170),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(w,&move);
        QMouseEvent release(QEvent::MouseButtonRelease,QPointF(210,170),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(w,&release);
    });
    const bool accepted=chooseLiveRegion(nullptr,QRect(0,0,800,600),selected);
    check(accepted&&selected==QRect(origin+QPoint(10,20),QSize(201,151)),"live drag returns exact global logical rectangle");

    bool canceled=false;
    QTimer::singleShot(50,[&]{
        auto* w=overlay();check(w!=nullptr,"second live overlay opens");
        QMouseEvent press(QEvent::MouseButtonPress,QPointF(5,5),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(w,&press);
        QMouseEvent release(QEvent::MouseButtonRelease,QPointF(5,5),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(w,&release);
        QKeyEvent escape(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
        QApplication::sendEvent(w,&escape);
    });
    selected={};
    canceled=!chooseLiveRegion(nullptr,QRect(0,0,800,600),selected);
    check(canceled&&selected.isNull(),"undersized drag stays open and Escape cancels without a region");
    return 0;
}
