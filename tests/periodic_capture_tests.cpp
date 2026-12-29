#include "desktop/capture_dialogs.hpp"
#include "desktop/capture_backend.hpp"
#include <QApplication>
#include <QDialog>
#include <QPushButton>
#include <QTimer>
#include <QWidget>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}std::cout<<"PASS: "<<label<<'\n';}
class FakeBackend final:public CaptureBackend{
public:
    QWidget* owner=nullptr;int calls=0;bool hiddenDuringCapture=false;
    CaptureSource source{QStringLiteral("fixture-display"),QStringLiteral("Fixture"),QRect(0,0,8,8),1.0,true};
    CaptureCapabilities capabilities()const override{return {true,true,true,{}};}
    std::vector<CaptureSource> enumerateDisplays()const override{return {source};}
    CaptureBatch captureDisplays(const CaptureRequest& request,const std::atomic_bool*)override{
        ++calls;hiddenDuringCapture=owner&&!owner->isVisible();
        if(request.sources.size()!=1||request.sources.front().id!=source.id)return {CaptureStatus::InvalidRequest,{},QStringLiteral("wrong source")};
        QImage image(8,8,QImage::Format_ARGB32);image.fill(qRgb(17,34,51));
        return {CaptureStatus::Success,{{source.logicalGeometry,image}},{}};
    }
};
static QDialog* periodicDialog(){
    for(QWidget* w:QApplication::topLevelWidgets())if(auto* d=qobject_cast<QDialog*>(w))if(d->objectName()==QStringLiteral("periodicCaptureDialog"))return d;
    return nullptr;
}
int main(int argc,char** argv){
    QApplication app(argc,argv);
    QWidget parent;parent.show();
    FakeBackend backend;backend.owner=&parent;
    QTimer::singleShot(50,[](){auto* d=periodicDialog();check(d!=nullptr,"periodic dialog opens");auto* b=d->findChild<QPushButton*>(QStringLiteral("periodicStart"));check(b&&b->isEnabled(),"explicit Start is available");b->click();});
    QTimer::singleShot(3100,[](){auto* d=periodicDialog();check(d!=nullptr,"dialog returns after repeated timed captures");auto* stop=d->findChild<QPushButton*>(QStringLiteral("periodicStop"));check(stop&&stop->isEnabled(),"explicit Stop is available");stop->click();auto* use=d->findChild<QPushButton*>(QStringLiteral("periodicUse"));check(use&&use->isEnabled(),"captured frame requires explicit acceptance");use->click();});
    QString error;
    const auto selected=periodicCapture(&parent,&parent,backend,backend.source,2,error);
    check(!selected.isNull()&&selected.size()==QSize(8,8),"accepted frame returned");
    check(selected.pixel(0,0)==qRgb(17,34,51),"captured pixels preserved");
    check(backend.calls==2,"first frame is immediate and the next frame follows the configured interval");
    check(backend.hiddenDuringCapture,"application hidden during capture");
    check(parent.isVisible(),"application restored after capture");
    const int before=backend.calls;
    const auto invalid=periodicCapture(&parent,&parent,backend,backend.source,1,error);
    check(invalid.isNull()&&!error.isEmpty(),"interval below two seconds refused");
    check(backend.calls==before,"invalid interval never calls backend");
    const auto tooLong=periodicCapture(&parent,&parent,backend,backend.source,61,error);
    check(tooLong.isNull()&&!error.isEmpty(),"interval above sixty seconds refused");
    check(backend.calls==before,"out-of-range interval never calls backend");
    QTimer::singleShot(50,[](){auto* d=periodicDialog();check(d!=nullptr,"cancel dialog opens");auto* b=d->findChild<QPushButton*>(QStringLiteral("periodicCancel"));check(b!=nullptr,"cancel control exists");b->click();});
    error.clear();
    const auto canceled=periodicCapture(&parent,&parent,backend,backend.source,2,error);
    check(canceled.isNull()&&error.isEmpty(),"user cancellation is not reported as capture failure");
    check(parent.isVisible(),"application remains visible after cancellation");
    return 0;
}
