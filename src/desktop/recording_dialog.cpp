#include "desktop/recording_dialog.hpp"
#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaFormat>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
namespace capsnag {
RecordingDialog::RecordingDialog(QWidget* parent):QDialog(parent) {
    setWindowTitle(tr("Record display — CapSnagit"));
    resize(460,240);
    setModal(true);
    auto* layout=new QVBoxLayout(this);
    auto* info=new QLabel(tr("Record a selected display locally as video-only MP4. The recording controls may appear in the recorded screen. No microphone or system audio is captured."));info->setWordWrap(true);layout->addWidget(info);
    screens_=new QComboBox;for(auto* screen:QGuiApplication::screens())screens_->addItem(screen->name());layout->addWidget(screens_);
    status_=new QLabel(tr("Idle — no recording"));status_->setWordWrap(true);layout->addWidget(status_);
    auto* buttons=new QHBoxLayout;
    start_=new QPushButton(tr("Start"));pause_=new QPushButton(tr("Pause"));stop_=new QPushButton(tr("Stop"));save_=new QPushButton(tr("Save video…"));
    for(auto* b:{start_,pause_,stop_,save_})buttons->addWidget(b);
    layout->addLayout(buttons);
    session_.setScreenCapture(&screenCapture_);session_.setRecorder(&recorder_);
    connect(start_,&QPushButton::clicked,this,&RecordingDialog::startCapture);
    connect(pause_,&QPushButton::clicked,this,&RecordingDialog::togglePause);
    connect(stop_,&QPushButton::clicked,this,&RecordingDialog::stopCapture);
    connect(save_,&QPushButton::clicked,this,&RecordingDialog::saveCapture);
    connect(&screenCapture_,&QScreenCapture::errorOccurred,this,[this](QScreenCapture::Error,const QString& e){fail(e);});
    connect(&recorder_,&QMediaRecorder::errorOccurred,this,[this](QMediaRecorder::Error,const QString& e){fail(e);});
    connect(&recorder_,&QMediaRecorder::recorderStateChanged,this,[this](QMediaRecorder::RecorderState state){
        if(state==QMediaRecorder::StoppedState && active_ && !finalizing_){
            finalizing_=true;
            screenCapture_.stop();
            QTimer::singleShot(300,this,[this]{
                active_=false;finalizing_=false;
                const QFileInfo info(recordingPath_);
                saved_=failed_||!info.isFile()||info.size()==0;
                status_->setText(saved_?tr("Recording unavailable or incomplete."):tr("Recording stopped — save the local MP4 or discard."));
                updateControls();
            });
        }
        updateControls();
    });
    updateControls();
}
void RecordingDialog::updateControls(){
    start_->setEnabled(!active_&&!finalizing_&&saved_&&screens_->count()>0);
    screens_->setEnabled(!active_&&!finalizing_);
    pause_->setEnabled(active_&&!finalizing_&&recorder_.recorderState()!=QMediaRecorder::StoppedState);
    pause_->setText(recorder_.recorderState()==QMediaRecorder::PausedState?tr("Resume"):tr("Pause"));
    stop_->setEnabled(active_&&!finalizing_);
    save_->setEnabled(!active_&&!finalizing_&&!saved_);
}
void RecordingDialog::startCapture(){
    if(active_||finalizing_||!saved_)return;
    if(!temporary_.isValid()){status_->setText(tr("Local temporary directory is unavailable."));return;}
    const auto screens=QGuiApplication::screens();
    const int index=screens_->currentIndex();
    if(index<0||index>=screens.size()||screens[index]->name()!=screens_->currentText()){
        status_->setText(tr("Display topology changed. Close and reopen the recording console."));return;
    }
    QMediaFormat format(QMediaFormat::MPEG4);format.setVideoCodec(QMediaFormat::VideoCodec::H264);
    if(!format.isSupported(QMediaFormat::Encode)){status_->setText(tr("MP4/H.264 encoder is unavailable on this system."));return;}
    recordingPath_=temporary_.filePath(QStringLiteral("capture.mp4"));
    if(QFileInfo::exists(recordingPath_)&&!QFile::remove(recordingPath_)){status_->setText(tr("Cannot clear previous temporary recording."));return;}
    screenCapture_.setScreen(screens[index]);recorder_.setMediaFormat(format);recorder_.setQuality(QMediaRecorder::NormalQuality);
    recorder_.setOutputLocation(QUrl::fromLocalFile(recordingPath_));
    failed_=false;active_=true;saved_=false;
    status_->setText(tr("● Recording requested — stop to end capture"));updateControls();
    screenCapture_.start();
    if(!failed_)recorder_.record();
    if(!failed_&&recorder_.recorderState()==QMediaRecorder::StoppedState)fail(tr("Recorder did not enter recording state."));
    updateControls();
}
void RecordingDialog::togglePause(){
    if(!active_||failed_)return;
    if(recorder_.recorderState()==QMediaRecorder::PausedState){recorder_.record();status_->setText(tr("● Recording"));}
    else if(recorder_.recorderState()==QMediaRecorder::RecordingState){recorder_.pause();status_->setText(tr("Paused"));}
    updateControls();
}
void RecordingDialog::stopCapture(){
    if(!active_)return;
    status_->setText(tr("Stopping and finalizing…"));
    recorder_.stop();
    screenCapture_.stop();
    if(!finalizing_&&recorder_.recorderState()==QMediaRecorder::StoppedState){
        finalizing_=true;
        QTimer::singleShot(300,this,[this]{
            active_=false;finalizing_=false;
            const QFileInfo info(recordingPath_);
            saved_=failed_||!info.isFile()||info.size()==0;
            status_->setText(saved_?tr("Recording unavailable or incomplete."):tr("Recording stopped — save the local MP4 or discard."));
            updateControls();
        });
    }
    updateControls();
}
void RecordingDialog::fail(const QString& message){
    if(failed_)return;
    failed_=true;
    stopCapture();
    status_->setText(tr("Recording failed: %1").arg(message));
}
void RecordingDialog::saveCapture(){
    if(active_||finalizing_||saved_)return;
    auto path=QFileDialog::getSaveFileName(this,tr("Save video"),QStringLiteral("capture.mp4"),tr("MP4 video (*.mp4)"));
    if(path.isEmpty())return;
    if(QFileInfo(path).suffix().isEmpty())path+=".mp4";
    if(QFileInfo(path).suffix().compare(QStringLiteral("mp4"),Qt::CaseInsensitive)!=0||QFileInfo::exists(path)||QFileInfo(path).isSymLink()){
        status_->setText(tr("Choose a new MP4 filename (replacement not supported)."));return;
    }
    if(!QFile::copy(recordingPath_,path)){status_->setText(tr("Could not save video. Temporary recording retained while this dialog is open."));return;}
    saved_=true;status_->setText(tr("Local video saved. Verify playback before sharing."));updateControls();
}
void RecordingDialog::closeEvent(QCloseEvent* event){
    if(active_||finalizing_){if(active_&&!finalizing_)stopCapture();event->ignore();return;}
    if(!saved_&&QMessageBox::question(this,tr("Discard recording?"),tr("Close and discard the temporary recording?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes){event->ignore();return;}
    saved_=true; QDialog::closeEvent(event);
}
void RecordingDialog::reject(){
    if(active_||finalizing_){if(active_&&!finalizing_)stopCapture();return;}
    if(!saved_&&QMessageBox::question(this,tr("Discard recording?"),tr("Discard temporary recording?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    QDialog::reject();
}
}
