#include "desktop/camera_capture.hpp"
#include "desktop/canvas.hpp"
#include "desktop/image_storage.hpp"
#include <QApplication>
#include <QCamera>
#include <QCameraDevice>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QInputDialog>
#include <QLabel>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QPermissions>
#include <QPushButton>
#include <QStringList>
#include <QTimer>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVBoxLayout>
#include <algorithm>

namespace capsnag {
namespace {
bool requestCameraPermission(QWidget* parent,QString& error){
    const QCameraPermission permission;
    const auto status=qApp->checkPermission(permission);
    if(status==Qt::PermissionStatus::Granted)return true;
    if(status==Qt::PermissionStatus::Denied){
        error=QObject::tr("Camera permission was denied. Check OS privacy settings.");return false;
    }
    QDialog wait(parent);wait.setWindowTitle(QObject::tr("Camera permission"));
    auto* box=new QVBoxLayout(&wait);
    auto* label=new QLabel(QObject::tr("Waiting for the operating system camera permission prompt. Cancelling here starts no capture."));
    label->setWordWrap(true);box->addWidget(label);
    auto* cancel=new QPushButton(QObject::tr("Cancel"));box->addWidget(cancel);
    QObject::connect(cancel,&QPushButton::clicked,&wait,&QDialog::reject);
    QTimer::singleShot(0,&wait,[&]{
        qApp->requestPermission(permission,&wait,[&](const QPermission& result){
            if(result.status()==Qt::PermissionStatus::Granted)wait.accept();else wait.reject();
        });
    });
    if(wait.exec()==QDialog::Accepted)return true;
    error=QObject::tr("Camera permission not granted; nothing started.");return false;
}
bool cameraStillExists(const QCameraDevice& selected){
    const auto devices=QMediaDevices::videoInputs();
    return !selected.isNull()&&std::any_of(devices.begin(),devices.end(),[&](const QCameraDevice& d){return d.id()==selected.id();});
}
}
QImage captureCameraStill(QWidget* parent,QString& error){
    error.clear();
    const auto devices=QMediaDevices::videoInputs();
    if(devices.isEmpty()){error=QObject::tr("No camera available.");return {};}
    QStringList names;
    for(int i=0;i<devices.size();++i)names<<QObject::tr("%1 — %2").arg(i+1).arg(devices[i].description());
    bool ok=false;
    const auto choice=QInputDialog::getItem(parent,QObject::tr("Camera still"),
        QObject::tr("Choose a camera to preview locally"),names,0,false,&ok);
    if(!ok)return {};
    const int index=names.indexOf(choice);
    if(index<0||!cameraStillExists(devices[index])){
        error=QObject::tr("Camera is no longer available.");return {};
    }
    if(!requestCameraPermission(parent,error))return {};
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Camera preview — local only"));dialog.resize(800,570);
    auto* layout=new QVBoxLayout(&dialog);
    auto* info=new QLabel(QObject::tr("Nothing is saved automatically. Choose Use still to copy the displayed camera frame into the image workspace."));
    info->setWordWrap(true);layout->addWidget(info);
    auto* preview=new Canvas(&dialog);layout->addWidget(preview,1);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("Use still"));
    buttons->button(QDialogButtonBox::Ok)->setEnabled(false);layout->addWidget(buttons);
    QCamera camera(devices[index]);QVideoSink sink;QMediaCaptureSession session;
    session.setCamera(&camera);session.setVideoSink(&sink);
    QImage latest,result;QElapsedTimer last;bool closing=false;QTimer watchdog;watchdog.setSingleShot(true);
    QObject::connect(&camera,&QCamera::errorOccurred,&dialog,[&](QCamera::Error,const QString&){
        if(!closing){error=QObject::tr("Camera capture failed or permission was denied.");dialog.reject();}
    });
    QObject::connect(&sink,&QVideoSink::videoFrameChanged,&dialog,[&](const QVideoFrame& frame){
        if(closing||!frame.isValid()||!acceptableDimensions(frame.width(),frame.height()))return;
        if(last.isValid()&&last.elapsed()<150)return;
        auto image=frame.toImage();
        if(image.isNull()||!validRasterStorage(image))return;
        image.setDevicePixelRatio(1);latest=std::move(image);preview->setImage(latest);
        last.start();watchdog.start(10000);buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
    });
    QObject::connect(&watchdog,&QTimer::timeout,&dialog,[&]{
        error=QObject::tr("No recent camera frame; camera stopped.");dialog.reject();
    });
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        if(!latest.isNull()&&last.isValid()&&last.elapsed()<2000){result=latest;dialog.accept();}
    });
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QTimer::singleShot(0,&dialog,[&]{watchdog.start(10000);camera.start();});
    const int accepted=dialog.exec();closing=true;watchdog.stop();camera.stop();
    session.setVideoSink(nullptr);session.setCamera(nullptr);
    return accepted==QDialog::Accepted?result:QImage{};
}
}
