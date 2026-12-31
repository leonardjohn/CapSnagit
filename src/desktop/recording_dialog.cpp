#include "desktop/recording_dialog.hpp"
#include "desktop/recording_support.hpp"
#include "desktop/recording_audio.hpp"
#include "desktop/capture_support.hpp"
#include "desktop/image_storage.hpp"
#include "desktop/capture_dialogs.hpp"
#include "desktop/canvas.hpp"
#include <QAudioBuffer>
#include <QAudioBufferInput>
#include <QAudioDevice>
#include <QAudioSource>
#include <QCamera>
#include <QCameraDevice>
#include <QCapturableWindow>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QCursor>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLockFile>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QMessageBox>
#include <QPermissions>
#include <QPixmap>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QScreen>
#include <QScreenCapture>
#include <QSpinBox>
#include <QStorageInfo>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoFrameInput>
#include <QVideoSink>
#include <QWindowCapture>
#include <algorithm>
#include <utility>
namespace capsnag {
namespace {
bool requestPermission(QWidget* parent,const QPermission& permission,QString& error){
    const auto status=qApp->checkPermission(permission);
    if(status==Qt::PermissionStatus::Granted)return true;
    if(status==Qt::PermissionStatus::Denied){error=QObject::tr("The selected camera or audio permission was denied. Check OS privacy settings.");return false;}
    QDialog wait(parent);wait.setWindowTitle(QObject::tr("Device permission"));
    auto* box=new QVBoxLayout(&wait);auto* label=new QLabel(QObject::tr("Waiting for the operating system permission prompt. Cancelling here starts no capture."));label->setWordWrap(true);box->addWidget(label);
    auto* cancel=new QPushButton(QObject::tr("Cancel"));box->addWidget(cancel);
    QObject::connect(cancel,&QPushButton::clicked,&wait,&QDialog::reject);
    QTimer::singleShot(0,&wait,[&]{qApp->requestPermission(permission,&wait,[&](const QPermission& result){
        if(result.status()==Qt::PermissionStatus::Granted)wait.accept();else wait.reject();
    });});
    if(wait.exec()==QDialog::Accepted)return true;
    error=QObject::tr("Device permission not granted; nothing started.");return false;
}
bool cameraExists(const QCameraDevice& selected){
    const auto list=QMediaDevices::videoInputs();return !selected.isNull()&&std::any_of(list.begin(),list.end(),[&](const QCameraDevice& d){return d.id()==selected.id();});
}
bool audioExists(const QAudioDevice& selected){
    const auto list=QMediaDevices::audioInputs();return !selected.isNull()&&std::any_of(list.begin(),list.end(),[&](const QAudioDevice& d){return d.id()==selected.id();});
}
QString chooseOutput(QWidget* parent){
    auto path=QFileDialog::getSaveFileName(parent,QObject::tr("Save local video"),QStringLiteral("capture.mp4"),QObject::tr("MP4 video (*.mp4)"),nullptr,QFileDialog::DontConfirmOverwrite);
    if(!path.isEmpty()&&QFileInfo(path).suffix().isEmpty())path+=QStringLiteral(".mp4");
    return path;
}
void message(QWidget* parent,const QString& text){
    QMessageBox box(QMessageBox::Information,QObject::tr("CapSnagit recording"),text,QMessageBox::Ok,parent);
    box.setTextFormat(Qt::PlainText);box.exec();
}
bool storageOK(const QString& path){
    QStorageInfo space(QFileInfo(path).absolutePath());space.refresh();return space.isValid()&&space.isReady()&&space.bytesAvailable()>=128LL*1024*1024;
}
}
QImage captureCameraStill(QWidget* parent,QString& error){
    error.clear();const auto devices=QMediaDevices::videoInputs();
    if(devices.isEmpty()){error=QObject::tr("No camera available.");return {};}
    QStringList names;for(int i=0;i<devices.size();++i)names<<QObject::tr("%1 — %2").arg(i+1).arg(devices[i].description());
    bool ok=false;const auto choice=QInputDialog::getItem(parent,QObject::tr("Camera still"),QObject::tr("Choose a camera to preview locally"),names,0,false,&ok);
    if(!ok)return {};
    const int index=names.indexOf(choice);if(index<0||!cameraExists(devices[index])){error=QObject::tr("Camera is no longer available.");return {};}
    if(!requestPermission(parent,QCameraPermission{},error))return {};
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Camera preview — local only"));dialog.resize(800,570);
    auto* layout=new QVBoxLayout(&dialog);auto* info=new QLabel(QObject::tr("Nothing is saved automatically. Choose Use still to copy the displayed camera frame into the image workspace."));info->setWordWrap(true);layout->addWidget(info);
    auto* preview=new Canvas(&dialog);layout->addWidget(preview,1);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("Use still"));buttons->button(QDialogButtonBox::Ok)->setEnabled(false);layout->addWidget(buttons);
    QCamera camera(devices[index]);QVideoSink sink;QMediaCaptureSession session;session.setCamera(&camera);session.setVideoSink(&sink);
    QImage latest,result;QElapsedTimer last;bool closing=false;QTimer watchdog;watchdog.setSingleShot(true);
    QObject::connect(&camera,&QCamera::errorOccurred,&dialog,[&](QCamera::Error,const QString&){if(!closing){error=QObject::tr("Camera capture failed or permission was denied.");dialog.reject();}});
    QObject::connect(&sink,&QVideoSink::videoFrameChanged,&dialog,[&](const QVideoFrame& frame){
        if(closing||!frame.isValid()||!acceptableDimensions(frame.width(),frame.height()))return;
        if(last.isValid()&&last.elapsed()<150)return;
        auto image=frame.toImage();if(image.isNull()||!validRasterStorage(image))return;
        image.setDevicePixelRatio(1);latest=std::move(image);preview->setImage(latest);last.start();watchdog.start(10000);buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
    });
    QObject::connect(&watchdog,&QTimer::timeout,&dialog,[&]{error=QObject::tr("No recent camera frame; camera stopped.");dialog.reject();});
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{if(!latest.isNull()&&last.isValid()&&last.elapsed()<2000){result=latest;dialog.accept();}});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QTimer::singleShot(0,&dialog,[&]{watchdog.start(10000);camera.start();});
    const int accepted=dialog.exec();closing=true;watchdog.stop();camera.stop();session.setVideoSink(nullptr);session.setCamera(nullptr);
    return accepted==QDialog::Accepted?result:QImage{};
}
class RecordingDialog::Impl {
public:
    Impl(RecordingDialog* dialog,CaptureAvailability availability):d(dialog){
        d->setWindowTitle(QObject::tr("Local recording studio"));d->resize(850,720);d->setModal(true);
        auto* layout=new QVBoxLayout(d);
        auto* notice=new QLabel(QObject::tr("Start explicitly to record only the selected sources. Controls can appear in screen recordings; move the console to another display if possible. Audio inputs are microphones or OS-exposed loopback devices. No automatic source fallback."));
        notice->setWordWrap(true);layout->addWidget(notice);
        auto* form=new QFormLayout;layout->addLayout(form);
        source=new QComboBox;
        if(availability==CaptureAvailability::Experimental){
            source->addItem(QObject::tr("Display"),0);source->addItem(QObject::tr("Physical region on display"),1);source->addItem(QObject::tr("Window"),2);
        }
        source->addItem(QObject::tr("Camera only"),3);form->addRow(QObject::tr("Video source"),source);
        displays=new QComboBox;
        for(auto* screen:QGuiApplication::screens()){screens.push_back(QPointer<QScreen>(screen));displays->addItem(screen->name());}
        form->addRow(QObject::tr("Display"),displays);
        windowsBox=new QComboBox;
        if(availability==CaptureAvailability::Experimental)windows=QWindowCapture::capturableWindows();
        for(const auto& window:windows)windowsBox->addItem(window.description());
        form->addRow(QObject::tr("Window"),windowsBox);
        cameraBox=new QComboBox;cameras=QMediaDevices::videoInputs();
        for(const auto& camera:cameras)cameraBox->addItem(camera.description());
        form->addRow(QObject::tr("Camera"),cameraBox);
        pip=new QCheckBox(QObject::tr("Add authorized camera inset"));form->addRow(pip);
        audioBox=new QComboBox;audioBox->addItem(QObject::tr("No audio"));audios=QMediaDevices::audioInputs();
        for(const auto& audio:audios)audioBox->addItem(audio.description());
        form->addRow(QObject::tr("Audio input"),audioBox);
        auto* settings=new QHBoxLayout;
        resolution=new QComboBox;resolution->addItem(QStringLiteral("1280 × 720"),QSize(1280,720));resolution->addItem(QStringLiteral("1920 × 1080"),QSize(1920,1080));
        fps=new QComboBox;for(int value:{15,24,30})fps->addItem(QString::number(value)+QStringLiteral(" fps"),value);
        quality=new QComboBox;quality->addItem(QObject::tr("Normal"),int(QMediaRecorder::NormalQuality));quality->addItem(QObject::tr("High"),int(QMediaRecorder::HighQuality));
        settings->addWidget(resolution);settings->addWidget(fps);settings->addWidget(quality);form->addRow(QObject::tr("MP4 / H.264"),settings);
        auto* overlay=new QHBoxLayout;
        switching=new QComboBox;switching->addItem(QObject::tr("Screen + camera"));switching->addItem(QObject::tr("Camera only"));switching->addItem(QObject::tr("Screen only (camera stays active)"));
        corner=new QComboBox;for(const auto* name:{"Top left","Top right","Bottom left","Bottom right"})corner->addItem(QObject::tr(name));corner->setCurrentIndex(3);
        shape=new QComboBox;for(const auto* name:{"Rectangle","Rounded","Oval"})shape->addItem(QObject::tr(name));
        insetSize=new QSpinBox;insetSize->setRange(15,40);insetSize->setValue(25);insetSize->setSuffix(QStringLiteral("%"));insetSize->setAccessibleName(QObject::tr("Camera inset width"));
        overlay->addWidget(switching);overlay->addWidget(corner);overlay->addWidget(shape);overlay->addWidget(insetSize);layout->addLayout(overlay);
        auto* row=new QHBoxLayout;
        privacy=new QCheckBox(QObject::tr("Blur entire camera image"));cursor=new QCheckBox(QObject::tr("Highlight pointer (display/region)"));
        mute=new QCheckBox(QObject::tr("Mute audio"));row->addWidget(privacy);row->addWidget(cursor);row->addWidget(mute);layout->addLayout(row);
        preview=new QLabel(QObject::tr("No live preview until Start"));preview->setAlignment(Qt::AlignCenter);preview->setMinimumHeight(180);layout->addWidget(preview,1);
        level=new QProgressBar;level->setRange(0,100);level->setValue(0);level->setFormat(QObject::tr("Recorded audio peak %p%"));layout->addWidget(level);
        status=new QLabel(QObject::tr("Idle — no devices active"));status->setTextFormat(Qt::PlainText);status->setWordWrap(true);layout->addWidget(status);
        auto* controls=new QHBoxLayout;
        start=new QPushButton(QObject::tr("Start"));pause=new QPushButton(QObject::tr("Pause"));stop=new QPushButton(QObject::tr("Stop"));
        draw=new QPushButton(QObject::tr("Draw arrow…"));clearDraw=new QPushButton(QObject::tr("Clear drawing"));
        save=new QPushButton(QObject::tr("Save MP4…"));discard=new QPushButton(QObject::tr("Discard"));recovery=new QPushButton(QObject::tr("Pending recordings…"));
        for(auto* b:{start,pause,stop,draw,clearDraw,save,discard,recovery})controls->addWidget(b);
        layout->addLayout(controls);
        recordingSession.setRecorder(&recorder);primarySession.setVideoSink(&primarySink);cameraSession.setVideoSink(&cameraSink);
        QObject::connect(source,&QComboBox::currentIndexChanged,d,[this]{update();});
        QObject::connect(pip,&QCheckBox::toggled,d,[this]{update();});
        QObject::connect(audioBox,&QComboBox::currentIndexChanged,d,[this]{update();});
        QObject::connect(start,&QPushButton::clicked,d,[this]{begin();});
        QObject::connect(pause,&QPushButton::clicked,d,[this]{togglePause();});
        QObject::connect(stop,&QPushButton::clicked,d,[this]{finalize({});});
        QObject::connect(save,&QPushButton::clicked,d,[this]{saveCurrent();});
        QObject::connect(discard,&QPushButton::clicked,d,[this]{discardCurrent();});
        QObject::connect(recovery,&QPushButton::clicked,d,[this]{recover();});
        QObject::connect(draw,&QPushButton::clicked,d,[this]{drawMark();});
        QObject::connect(clearDraw,&QPushButton::clicked,d,[this]{marks.clear();});
        QObject::connect(&primarySink,&QVideoSink::videoFrameChanged,d,[this](const QVideoFrame& frame){
            if((state.phase()==RecordPhase::Preparing||state.acceptsFrames())&&frame.isValid()&&acceptableDimensions(frame.width(),frame.height())){
                latestPrimary=frame;primaryAge.start();
            }
        });
        QObject::connect(&cameraSink,&QVideoSink::videoFrameChanged,d,[this](const QVideoFrame& frame){
            if((state.phase()==RecordPhase::Preparing||state.acceptsFrames())&&frame.isValid()&&acceptableDimensions(frame.width(),frame.height())){
                latestCamera=frame;cameraAge.start();
            }
        });
        QObject::connect(&screenCapture,&QScreenCapture::errorOccurred,d,[this](QScreenCapture::Error,const QString&){fail(QObject::tr("Selected display capture failed."));});
        QObject::connect(&windowCapture,&QWindowCapture::errorOccurred,d,[this](QWindowCapture::Error,const QString&){fail(QObject::tr("Selected window capture failed."));});
        QObject::connect(&camera,&QCamera::errorOccurred,d,[this](QCamera::Error,const QString&){fail(QObject::tr("Selected camera failed."));});
        QObject::connect(&recorder,&QMediaRecorder::actualLocationChanged,d,[this](const QUrl& location){
            if(!path.isEmpty()&&!location.isEmpty()&&(!location.isLocalFile()||QFileInfo(location.toLocalFile()).absoluteFilePath()!=QFileInfo(path).absoluteFilePath()))
                fail(QObject::tr("Encoder selected an unexpected output location."));
        });
        QObject::connect(&recorder,&QMediaRecorder::errorOccurred,d,[this](QMediaRecorder::Error,const QString&){fail(QObject::tr("Local encoder reported an error; no automatic fallback."));});
        QObject::connect(&recorder,&QMediaRecorder::recorderStateChanged,d,[this](QMediaRecorder::RecorderState s){
            if(s==QMediaRecorder::StoppedState&&state.phase()==RecordPhase::Finalizing)scheduleFinish();
            else if(s==QMediaRecorder::StoppedState&&state.acceptsFrames()&&recordingObserved)fail(QObject::tr("Encoder stopped unexpectedly."));
            if(s==QMediaRecorder::RecordingState&&state.acceptsFrames())recordingObserved=true;
            update();
        });
        QObject::connect(&devices,&QMediaDevices::audioInputsChanged,d,[this]{if(state.busy()&&!selectedAudio.isNull()&&!audioExists(selectedAudio))fail(QObject::tr("Selected audio input disconnected."));});
        QObject::connect(&devices,&QMediaDevices::videoInputsChanged,d,[this]{if(state.busy()&&useCamera&&!cameraExists(selectedCamera))fail(QObject::tr("Selected camera disconnected."));});
        tick.setTimerType(Qt::PreciseTimer);tick.setInterval(15);
        QObject::connect(&tick,&QTimer::timeout,d,[this]{pump();});
        finishTimer.setSingleShot(true);QObject::connect(&finishTimer,&QTimer::timeout,d,[this]{finish();});
        update();
    }
    ~Impl(){tick.stop();finishTimer.stop();stopSources();if(recorder.recorderState()!=QMediaRecorder::StoppedState)recorder.stop();}
    bool mayClose(){
        if(state.busy()){if(state.phase()!=RecordPhase::Finalizing&&state.phase()!=RecordPhase::Authorizing)finalize({});return false;}
        if(state.phase()!=RecordPhase::Ready)return true;
        const auto answer=QMessageBox::question(d,QObject::tr("Keep pending recording?"),
            QObject::tr("This recording has not been saved. Keep the private pending file for recovery? Choose No to discard it; Cancel stays here."),
            QMessageBox::Yes|QMessageBox::No|QMessageBox::Cancel,QMessageBox::Cancel);
        if(answer==QMessageBox::Cancel)return false;
        if(answer==QMessageBox::No&&!removeCurrent())return false;
        return true;
    }
private:
    RecordingDialog* d;
    RecordingState state;
    QMediaDevices devices;
    QScreenCapture screenCapture;QWindowCapture windowCapture;QCamera camera;
    QVideoSink primarySink,cameraSink;
    QMediaCaptureSession primarySession,cameraSession,recordingSession;
    QMediaRecorder recorder;
    std::unique_ptr<QLockFile> lock;
    std::unique_ptr<QVideoFrameInput> videoInput;
    std::unique_ptr<QAudioBufferInput> audioInput;
    std::unique_ptr<QAudioSource> audioSource;
    QIODevice* audioIo=nullptr;
    QAudioFormat pcmFormat;RecordingPcmQueue pcm;
    std::vector<QPointer<QScreen>> screens;
    QList<QCapturableWindow> windows;QList<QCameraDevice> cameras;QList<QAudioDevice> audios;
    QPointer<QScreen> selectedDisplay;QCapturableWindow selectedWindow;
    QCameraDevice selectedCamera;QAudioDevice selectedAudio;
    QRect screenGeometry,region;QSize expectedRegionFrame,expectedPrimaryFrame; qreal dpr=0;
    int mode=0,rate=15;
    bool useCamera=false,useInset=false,recordingObserved=false,stopping=false;
    QVideoFrame latestPrimary,latestCamera;
    QElapsedTimer primaryAge,cameraAge,prepareAge,clock,previewAge,storageAge,videoAcceptedAge,audioDataAge;
    qint64 accumulatedUs=0,nextVideoUs=0,audioFrames=0,audioOffsetUs=0,accepted=0,dropped=0;
    QTimer tick,finishTimer;
    QImage lastComposed;std::vector<FrameMark> marks;
    QString root=pendingRecordingRoot(),path,failure;
    QComboBox *source,*displays,*windowsBox,*cameraBox,*audioBox,*resolution,*fps,*quality,*switching,*corner,*shape;
    QCheckBox *pip,*privacy,*cursor,*mute;
    QSpinBox* insetSize;
    QLabel *preview,*status;
    QProgressBar* level;
    QPushButton *start,*pause,*stop,*draw,*clearDraw,*save,*discard,*recovery;
    int currentMode()const{return source->currentData().toInt();}
    void update(){
        const auto phase=state.phase();const bool idle=phase==RecordPhase::Idle,active=phase==RecordPhase::Recording,ready=phase==RecordPhase::Ready;
        const int selected=idle?currentMode():mode;
        const bool hasCamera=idle?(selected==3||pip->isChecked()):useCamera;
        const bool canStart=selected==3?cameraBox->count()>0:selected==2?windowsBox->count()>0:displays->count()>0;
        start->setEnabled(idle&&canStart&&(!hasCamera||cameraBox->count()>0));
        source->setEnabled(idle);displays->setEnabled(idle&&selected<=1);windowsBox->setEnabled(idle&&selected==2);
        cameraBox->setEnabled(idle&&hasCamera);pip->setEnabled(idle&&selected!=3&&cameraBox->count()>0);
        audioBox->setEnabled(idle);resolution->setEnabled(idle);fps->setEnabled(idle);quality->setEnabled(idle);
        switching->setEnabled(active&&useInset);corner->setEnabled((idle&&hasCamera&&selected!=3)||(active&&useInset));
        shape->setEnabled(corner->isEnabled());insetSize->setEnabled(corner->isEnabled());
        privacy->setEnabled((idle&&hasCamera)||(active&&useCamera));cursor->setEnabled((idle||active)&&selected<=1);
        mute->setEnabled((idle&&audioBox->currentIndex()>0)||(active&&!selectedAudio.isNull()));
        pause->setEnabled((active&&recorder.recorderState()==QMediaRecorder::RecordingState)||phase==RecordPhase::Paused);pause->setText(phase==RecordPhase::Paused?QObject::tr("Resume"):QObject::tr("Pause"));
        stop->setEnabled(phase==RecordPhase::Preparing||active||phase==RecordPhase::Paused);
        draw->setEnabled(active&&!lastComposed.isNull());clearDraw->setEnabled(active);
        save->setEnabled(ready);discard->setEnabled(ready);recovery->setEnabled(idle);
    }
    void resetSourceFrames(){latestPrimary=QVideoFrame{};latestCamera=QVideoFrame{};primaryAge.invalidate();cameraAge.invalidate();}
    bool sourceStillValid(QString& error){
        if(mode==0||mode==1){
            if(!selectedDisplay||selectedDisplay->geometry()!=screenGeometry||!qFuzzyCompare(selectedDisplay->devicePixelRatio(),dpr)){
                error=QObject::tr("Display geometry or scale changed.");return false;
            }
            if(!screenPermissionStillGranted(error))return false;
        }else if(mode==2){
            if(!selectedWindow.isValid()){error=QObject::tr("Selected window closed.");return false;}
            if(!screenPermissionStillGranted(error))return false;
        }
        if(useCamera&&(!cameraExists(selectedCamera)||qApp->checkPermission(QCameraPermission{})!=Qt::PermissionStatus::Granted)){
            error=QObject::tr("Selected camera unavailable or permission revoked.");return false;
        }
        if(!selectedAudio.isNull()&&(!audioExists(selectedAudio)||qApp->checkPermission(QMicrophonePermission{})!=Qt::PermissionStatus::Granted)){
            error=QObject::tr("Audio input unavailable or permission revoked.");return false;
        }
        return true;
    }
    void begin(){
        if(!state.authorize())return;
        failure.clear();path.clear();mode=currentMode();useInset=mode!=3&&pip->isChecked();useCamera=mode==3||useInset;
        selectedDisplay.clear();selectedWindow=QCapturableWindow{};selectedCamera=QCameraDevice{};selectedAudio=QAudioDevice{};
        region={};expectedRegionFrame={};expectedPrimaryFrame={};recordingObserved=false;
        marks.clear();lastComposed={};accepted=dropped=accumulatedUs=nextVideoUs=audioFrames=audioOffsetUs=0;
        update();
        if(QMessageBox::question(d,QObject::tr("Start local recording?"),
            QObject::tr("Only the chosen devices will activate. Pending media is stored locally for crash recovery until you save or discard it. Review safe screen, audio and camera content. Start?"),
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes){finalize(QObject::tr("Cancelled before capture."));return;}
        QString error;
        if(mode<=1){
            const int index=displays->currentIndex();if(index<0||std::size_t(index)>=screens.size()||!screens[std::size_t(index)]){finalize(QObject::tr("Selected display unavailable."));return;}
            selectedDisplay=screens[std::size_t(index)];screenGeometry=selectedDisplay->geometry();dpr=selectedDisplay->devicePixelRatio();
            if(!screenPermission(error)){finalize(error);return;}
            if(mode==1){
                auto frame=selectedDisplay->grabWindow(0).toImage();frame.setDevicePixelRatio(1);
                if(frame.isNull()||!acceptableDimensions(frame.width(),frame.height())||!chooseRegion(d,frame,region)){
                    finalize(QObject::tr("Region selection cancelled or unavailable."));return;}
                expectedRegionFrame=frame.size();
            }
        }else if(mode==2){
            const int index=windowsBox->currentIndex();if(index<0||index>=windows.size()||!windows[index].isValid()){finalize(QObject::tr("Window unavailable."));return;}
            selectedWindow=windows[index];
            if(!screenPermission(error)){finalize(error);return;}
        }
        if(useCamera){
            const int index=cameraBox->currentIndex();
            if(index<0||index>=cameras.size()||!cameraExists(cameras[index])){finalize(QObject::tr("Camera unavailable."));return;}
            selectedCamera=cameras[index];if(!requestPermission(d,QCameraPermission{},error)){finalize(error);return;}
        }
        if(audioBox->currentIndex()>0){
            const int index=audioBox->currentIndex()-1;
            if(index>=audios.size()||!audioExists(audios[index])){finalize(QObject::tr("Audio input unavailable."));return;}
            selectedAudio=audios[index];
            if(!requestPermission(d,QMicrophonePermission{},error)){finalize(error);return;}
            pcmFormat=selectedAudio.preferredFormat();
            if(!pcm.configure(pcmFormat)||!selectedAudio.isFormatSupported(pcmFormat)){finalize(QObject::tr("Audio format unsupported; select a mono/stereo PCM input or no audio."));return;}
        }
        if(!sourceStillValid(error)){finalize(error);return;}
        QMediaFormat format(QMediaFormat::MPEG4);format.setVideoCodec(QMediaFormat::VideoCodec::H264);
        if(!selectedAudio.isNull())format.setAudioCodec(QMediaFormat::AudioCodec::AAC);
        if(!format.isSupported(QMediaFormat::Encode)){finalize(QObject::tr("Requested MP4/H.264/AAC encoder unavailable; no silent downgrade."));return;}
        path=newPendingRecordingPath(root,error);
        if(path.isEmpty()||!storageOK(path)){finalize(path.isEmpty()?error:QObject::tr("At least 128 MiB free storage is required."));return;}
        lock=std::make_unique<QLockFile>(QDir(root).filePath(QStringLiteral(".recording.lock")));
        lock->setStaleLockTime(0);
        if(!lock->tryLock(0)){lock.reset();finalize(QObject::tr("Another CapSnagit instance is recording or reviewing pending media."));return;}
        const QSize output=resolution->currentData().toSize();rate=fps->currentData().toInt();
        // Qt 6.8.3's FFmpeg encoder begins with custom-input readiness false.
        // Valid format hints can bypass first-buffer negotiation and leave both
        // inputs waiting indefinitely. Let the first real frame/buffer establish
        // its format; explicit encoder resolution/rate and PCM settings remain.
        videoInput=std::make_unique<QVideoFrameInput>();recordingSession.setVideoFrameInput(videoInput.get());
        if(!selectedAudio.isNull()){
            audioInput=std::make_unique<QAudioBufferInput>();recordingSession.setAudioBufferInput(audioInput.get());
            audioSource=std::make_unique<QAudioSource>(selectedAudio,pcmFormat);audioSource->setBufferSize(pcmFormat.bytesForDuration(500000));
        }
        recorder.setMediaFormat(format);recorder.setAutoStop(false);
        if(!selectedAudio.isNull()){recorder.setAudioSampleRate(pcmFormat.sampleRate());recorder.setAudioChannelCount(pcmFormat.channelCount());}
        recorder.setVideoResolution(output);recorder.setVideoFrameRate(rate);recorder.setQuality(static_cast<QMediaRecorder::Quality>(quality->currentData().toInt()));
        recorder.setOutputLocation(QUrl::fromLocalFile(path));
        if(!state.prepare()){finalize(QObject::tr("Recording state changed."));return;}
        switching->setCurrentIndex(0);status->setText(QObject::tr("Preparing explicitly selected video sources…"));update();
        prepareAge.start();storageAge.start();tick.start();startSources();
    }
    void startSources(){
        resetSourceFrames();
        if(mode<=1){screenCapture.setScreen(selectedDisplay.data());primarySession.setScreenCapture(&screenCapture);screenCapture.start();}
        else if(mode==2){windowCapture.setWindow(selectedWindow);primarySession.setWindowCapture(&windowCapture);windowCapture.start();}
        if(useCamera&&(state.phase()==RecordPhase::Preparing||state.acceptsFrames())){
            camera.setCameraDevice(selectedCamera);cameraSession.setCamera(&camera);camera.start();
        }
    }
    void stopSources(){
        stopping=true;audioIo=nullptr;if(audioSource)audioSource->stop();pcm.clear();level->setValue(0);
        screenCapture.stop();windowCapture.stop();camera.stop();
        primarySession.setScreenCapture(nullptr);primarySession.setWindowCapture(nullptr);cameraSession.setCamera(nullptr);
        resetSourceFrames();stopping=false;
    }
    qint64 activeUs()const{return accumulatedUs+(clock.isValid()?clock.nsecsElapsed()/1000:0);}
    bool startAudio(){
        if(!audioSource)return true;
        pcm.clear();audioFrames=0;audioOffsetUs=activeUs();audioDataAge.start();
        audioIo=audioSource->start();
        return audioIo&&audioSource->error()==QtAudio::NoError;
    }
    void pumpAudio(){
        if(!audioSource||!audioIo||!audioInput||!state.acceptsFrames())return;
        if(audioSource->error()!=QtAudio::NoError||audioSource->state()==QtAudio::StoppedState){fail(QObject::tr("Selected audio input stopped."));return;}
        const auto available=audioIo->bytesAvailable();
        if(available>pcm.capacity()-pcm.size()){fail(QObject::tr("Audio encoder backlog exceeded the half-second limit; stopped to avoid silent audio loss."));return;}
        if(available>0){
            const auto data=audioIo->read(available);
            if(!data.isEmpty()){if(!pcm.append(data)){fail(QObject::tr("Audio buffer limit exceeded."));return;}audioDataAge.start();}
        }
        for(int i=0;i<25;++i){
            const auto original=pcm.nextChunk();if(original.isEmpty())break;
            const auto bytes=mute->isChecked()?mutedPcm(original,pcmFormat):original;
            const auto timestamp=audioOffsetUs+audioFrames*1000000LL/pcmFormat.sampleRate();
            const QAudioBuffer buffer(bytes,pcmFormat,timestamp);
            if(!buffer.isValid()){fail(QObject::tr("Invalid audio buffer."));return;}
            if(!audioInput->sendAudioBuffer(buffer))break;
            level->setValue(pcmPeakPercent(bytes,pcmFormat));
            pcm.consume(original.size());audioFrames+=buffer.frameCount();
        }
        if(audioDataAge.isValid()&&audioDataAge.elapsed()>5000)fail(QObject::tr("No audio samples received from selected input."));
    }
    void pump(){
        const auto phase=state.phase();
        if(phase==RecordPhase::Finalizing){if(recorder.recorderState()==QMediaRecorder::StoppedState)scheduleFinish();return;}
        if(phase!=RecordPhase::Preparing&&!state.acceptsFrames())return;
        QString error;
        if(storageAge.elapsed()>=1000){
            storageAge.restart();
            if(!sourceStillValid(error)){fail(error);return;}
            if(!storageOK(path)||QFileInfo(path).size()>=maxPendingBytes-64LL*1024*1024){finalize(QObject::tr("Storage limit reached; review the pending file."));return;}
            if(state.acceptsFrames()&&activeUs()>3600000000LL){finalize(QObject::tr("One-hour recording limit reached."));return;}
        }
        const bool framesReady=(mode==3||latestPrimary.isValid())&&(!useCamera||latestCamera.isValid());
        if(!framesReady){
            if(prepareAge.elapsed()>10000)fail(QObject::tr("Timed out waiting for selected source frames."));
            return;
        }
        if(mode!=3){
            const QSize current=latestPrimary.size();
            if((mode==1&&current!=expectedRegionFrame)||(!expectedPrimaryFrame.isEmpty()&&current!=expectedPrimaryFrame)){
                fail(QObject::tr("Selected source frame dimensions changed; no automatic recrop."));return;}
            expectedPrimaryFrame=current;
        }
        if((mode!=3&&primaryAge.elapsed()>10000)||(useCamera&&cameraAge.elapsed()>10000)){fail(QObject::tr("Selected video source stopped supplying recent frames."));return;}
        if(phase==RecordPhase::Preparing){
            if(!state.begin())return;
            clock.start();prepareAge.restart();nextVideoUs=0;videoAcceptedAge.start();previewAge.invalidate();
            recorder.record();
            if(!state.acceptsFrames())return;
            if(!startAudio()){fail(QObject::tr("Could not start selected audio input."));return;}
            status->setText(QObject::tr("ACTIVE — recording requested"));update();
        }
        if(!state.acceptsFrames())return;
        // Submit authorized input after record() while the encoder negotiates
        // the first-buffer formats. Use send return values for backpressure;
        // a recorder state notification alone does not establish input readiness.
        if(!recordingObserved&&prepareAge.elapsed()>10000){fail(QObject::tr("Recorder did not initialize within ten seconds."));return;}
        pumpAudio();if(!state.acceptsFrames())return;
        const auto now=activeUs();const qint64 period=1000000/rate;
        if(now<nextVideoUs)return;
        if(nextVideoUs>0&&now-nextVideoUs>period)dropped+=(now-nextVideoUs)/period;
        nextVideoUs=now+period;
        FrameOptions options;options.output=resolution->currentData().toSize();options.crop=region;
        options.cameraOnly=mode==3||(useInset&&switching->currentIndex()==1);
        options.inset=useInset&&switching->currentIndex()==0;
        options.privacyBlur=privacy->isChecked();options.corner=static_cast<InsetCorner>(corner->currentIndex());
        options.shape=static_cast<InsetShape>(shape->currentIndex());options.insetPercent=insetSize->value();
        auto primary=mode==3?QImage{}:latestPrimary.toImage();auto cameraImage=useCamera?latestCamera.toImage():QImage{};
        if(mode<=1&&cursor->isChecked()&&selectedDisplay&&screenGeometry.contains(QCursor::pos())&&!primary.isNull()){
            const auto rel=QCursor::pos()-screenGeometry.topLeft();
            options.cursor=QPoint(int(qint64(rel.x())*primary.width()/screenGeometry.width()),int(qint64(rel.y())*primary.height()/screenGeometry.height()));
        }
        auto composed=composeRecordingFrame(primary,cameraImage,options,marks,error);
        if(composed.isNull()){fail(error);return;}
        QVideoFrame frame(composed);frame.setStartTime(now);frame.setEndTime(now+period);
        if(videoInput->sendVideoFrame(frame)){++accepted;videoAcceptedAge.restart();}
        else ++dropped;
        if(videoAcceptedAge.elapsed()>5000){fail(QObject::tr("Encoder refused frames for five seconds."));return;}
        if(!previewAge.isValid()||previewAge.elapsed()>=250){
            lastComposed=composed;preview->setPixmap(QPixmap::fromImage(composed).scaled(QSize(400,220),Qt::KeepAspectRatio,Qt::SmoothTransformation));
            status->setText(QObject::tr("ACTIVE • %1 s • sent %2 • skipped/refused %3 • %4%5").arg(now/1000000).arg(accepted).arg(dropped)
                .arg(useCamera?QObject::tr("camera active"):QObject::tr("camera off")).arg(selectedAudio.isNull()?QObject::tr(" • audio off"):mute->isChecked()?QObject::tr(" • audio muted"):QObject::tr(" • audio active")));
            previewAge.start();draw->setEnabled(true);
        }
    }
    void togglePause(){
        if(state.phase()==RecordPhase::Recording){
            if(recorder.recorderState()!=QMediaRecorder::RecordingState||!state.pause())return;accumulatedUs=activeUs();clock.invalidate();
            recorder.pause();stopSources();lastComposed={};preview->clear();preview->setText(QObject::tr("Paused — sources stopped"));status->setText(QObject::tr("Paused — no new frames or audio submitted."));update();
        }else if(state.phase()==RecordPhase::Paused){
            QString error;if(!sourceStillValid(error)){fail(error);return;}
            if(!state.resume())return;
            prepareAge.start();clock.start();nextVideoUs=accumulatedUs;videoAcceptedAge.start();recordingObserved=false;
            recorder.record();if(!state.acceptsFrames())return;
            startSources();if(!state.acceptsFrames())return;
            if(!startAudio()){fail(QObject::tr("Could not resume selected audio source."));return;}
            status->setText(QObject::tr("ACTIVE — resuming selected sources"));update();
        }
    }
    void fail(const QString& reason){if(!stopping&&(state.phase()==RecordPhase::Preparing||state.acceptsFrames()||state.phase()==RecordPhase::Paused))finalize(reason);}
    void finalize(const QString& reason){
        if(!state.finalize())return;
        if(!reason.isEmpty())failure=reason;
        status->setText(QObject::tr("Stopping and finalizing local media…"));update();
        stopSources();clock.invalidate();recorder.stop();
        if(recorder.recorderState()==QMediaRecorder::StoppedState)scheduleFinish();
        else if(!tick.isActive())tick.start();
    }
    void scheduleFinish(){if(!finishTimer.isActive())finishTimer.start(500);}
    void finish(){
        if(state.phase()!=RecordPhase::Finalizing)return;
        if(recorder.recorderState()!=QMediaRecorder::StoppedState)return;
        tick.stop();recordingSession.setVideoFrameInput(nullptr);recordingSession.setAudioBufferInput(nullptr);
        videoInput.reset();audioInput.reset();audioSource.reset();audioIo=nullptr;
        const QFileInfo actual(recorder.actualLocation().toLocalFile());
        if(recordingObserved&&!path.isEmpty()&&recorder.actualLocation().isLocalFile()&&actual.absoluteFilePath()!=QFileInfo(path).absoluteFilePath())
            failure=QObject::tr("Encoder reported an unexpected output location; review local storage. No automatic copy from another path.");
        bool retained=validPendingRecordingPath(root,path);
#ifndef Q_OS_WIN
        if(retained)QFile::setPermissions(path,QFileDevice::ReadOwner|QFileDevice::WriteOwner);
#endif
        if(!retained&&!path.isEmpty()&&QFileInfo(path).isFile()&&!QFileInfo(path).isSymLink()&&QFileInfo(path).size()==0)QFile::remove(path);
        state.finish(retained);if(!retained)lock.reset();lastComposed={};preview->clear();preview->setText(QObject::tr("Sources stopped"));level->setValue(0);
        if(retained)status->setText(failure.isEmpty()?QObject::tr("Recording stopped — save or discard. Verify playback."):
            QObject::tr("%1 Pending file may be incomplete; save a copy for review or discard.").arg(failure));
        else status->setText(failure.isEmpty()?QObject::tr("No usable pending media."):failure);
        update();
    }
    bool removeCurrent(){
        if(!validPendingRecordingPath(root,path)||!QFile::remove(path)){message(d,QObject::tr("Could not remove the pending file; retained for manual recovery."));return false;}
        path.clear();state.reset();lock.reset();update();return true;
    }
    void saveCurrent(){
        if(state.phase()!=RecordPhase::Ready)return;const auto destination=chooseOutput(d);if(destination.isEmpty())return;
        QString error;if(!copyPendingRecording(root,path,destination,error)){message(d,error);return;}
        if(removeCurrent())status->setText(QObject::tr("Saved local MP4; verify playback and audio. No certification of sync."));
        else status->setText(QObject::tr("MP4 copy saved, pending original retained."));
    }
    void discardCurrent(){
        if(state.phase()!=RecordPhase::Ready)return;
        if(QMessageBox::question(d,QObject::tr("Discard pending media?"),QObject::tr("Delete the private pending recording? This is not secure erasure."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes){
            if(removeCurrent())status->setText(QObject::tr("Pending file removed."));
        }
    }
    void recover(){
        if(state.phase()!=RecordPhase::Idle)return;
        QString error;
        if(!preparePendingRecordingRoot(root,error)){message(d,error);return;}
        QLockFile recoveryLock(QDir(root).filePath(QStringLiteral(".recording.lock")));recoveryLock.setStaleLockTime(0);
        if(!recoveryLock.tryLock(0)){message(d,QObject::tr("Another CapSnagit instance is recording or reviewing pending media."));return;}
        const auto paths=pendingRecordingPaths(root);if(paths.isEmpty()){message(d,QObject::tr("No bounded pending MP4 files found."));return;}
        QStringList names;for(const auto& candidate:paths)names<<QFileInfo(candidate).fileName();
        bool ok=false;const auto name=QInputDialog::getItem(d,QObject::tr("Pending recordings"),QObject::tr("Select a locally retained recording (may be incomplete after interruption)."),names,0,false,&ok);
        const int index=names.indexOf(name);if(!ok||index<0)return;
        const auto file=paths[index];
        QMessageBox next(QMessageBox::Question,QObject::tr("Pending file"),QObject::tr("Save a copy for local playback/recovery, or discard it. CapSnagit does not repair incomplete MP4 containers."),QMessageBox::Cancel,d);
        auto* copy=next.addButton(QObject::tr("Save copy…"),QMessageBox::AcceptRole);auto* remove=next.addButton(QObject::tr("Discard"),QMessageBox::DestructiveRole);
        next.exec();
        if(next.clickedButton()==copy){const auto destination=chooseOutput(d);if(destination.isEmpty())return;QString error;if(!copyPendingRecording(root,file,destination,error))message(d,error);else message(d,QObject::tr("Copy saved. Pending source retained; verify playback."));}
        else if(next.clickedButton()==remove&&QMessageBox::question(d,QObject::tr("Confirm discard"),QObject::tr("Delete the selected pending file?"),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes){
            if(!validPendingRecordingPath(root,file)||!QFile::remove(file))message(d,QObject::tr("Could not discard pending file."));
        }
    }
    void drawMark(){
        if(!state.acceptsFrames()||lastComposed.isNull()||marks.size()>=32)return;
        QDialog drawDialog(d);drawDialog.setWindowTitle(QObject::tr("Overlay arrow on recorded frame"));drawDialog.resize(800,530);
        auto* layout=new QVBoxLayout(&drawDialog);auto* notice=new QLabel(QObject::tr("Drag an arrow on this frozen preview. The recording continues; the arrow will appear in subsequent composed frames. This dialog may appear in screen recordings."));
        notice->setWordWrap(true);layout->addWidget(notice);
        auto* canvas=new Canvas(&drawDialog);canvas->setImage(lastComposed);layout->addWidget(canvas,1);
        auto* cancel=new QPushButton(QObject::tr("Cancel"));layout->addWidget(cancel);FrameMark mark;bool selected=false;
        canvas->onSelection=[&](QPoint from,QPoint to){if(from!=to){mark={from,to,QColor(235,72,45),5,true};selected=true;drawDialog.accept();}};
        QObject::connect(cancel,&QPushButton::clicked,&drawDialog,&QDialog::reject);
        if(drawDialog.exec()==QDialog::Accepted&&selected&&state.acceptsFrames()&&marks.size()<32)marks.push_back(mark);
    }
};
RecordingDialog::RecordingDialog(QWidget* parent,CaptureAvailability availability):QDialog(parent),impl_(std::make_unique<Impl>(this,availability)){}
RecordingDialog::~RecordingDialog()=default;
void RecordingDialog::closeEvent(QCloseEvent* event){if(impl_->mayClose()){event->accept();QDialog::reject();}else event->ignore();}
void RecordingDialog::reject(){if(impl_->mayClose())QDialog::reject();}
}
