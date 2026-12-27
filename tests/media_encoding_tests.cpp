#include <QAudioBuffer>
#include <QAudioBufferInput>
#include <QAudioFormat>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QMediaCaptureSession>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <QVideoFrameInput>
#include <iostream>
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    QMediaFormat format(QMediaFormat::MPEG4);format.setVideoCodec(QMediaFormat::VideoCodec::H264);format.setAudioCodec(QMediaFormat::AudioCodec::AAC);
    if(!format.isSupported(QMediaFormat::Encode)){std::cout<<"SKIP: H.264/AAC media format unavailable on runner\n";return 77;}
    QTemporaryDir scratch;if(!scratch.isValid())return 1;
    const auto path=scratch.filePath(QStringLiteral("synthetic.mp4"));
    QVideoFrameFormat vf(QSize(160,90),QVideoFrameFormat::Format_RGBX8888);vf.setFrameRate(15);
    QAudioFormat af;af.setSampleRate(48000);af.setChannelCount(1);af.setSampleFormat(QAudioFormat::Int16);
    QVideoFrameInput video(vf);QAudioBufferInput audio(af);QMediaRecorder recorder;QMediaCaptureSession session;
    session.setVideoFrameInput(&video);session.setAudioBufferInput(&audio);session.setRecorder(&recorder);
    recorder.setMediaFormat(format);recorder.setVideoResolution(QSize(160,90));recorder.setVideoFrameRate(15);
    recorder.setAudioSampleRate(48000);recorder.setAudioChannelCount(1);recorder.setAutoStop(false);
    recorder.setOutputLocation(QUrl::fromLocalFile(path));
    int frames=0,buffers=0;bool stopped=false,failed=false,timedOut=false;
    QEventLoop loop;QTimer pump,timeout;timeout.setSingleShot(true);
    QObject::connect(&recorder,&QMediaRecorder::errorOccurred,&loop,[&](QMediaRecorder::Error,const QString&){
        failed=true;pump.stop();loop.quit();
    });
    QObject::connect(&recorder,&QMediaRecorder::recorderStateChanged,&loop,[&](QMediaRecorder::RecorderState state){
        if(state==QMediaRecorder::StoppedState&&stopped)loop.quit();
    });
    QObject::connect(&timeout,&QTimer::timeout,&loop,[&]{timedOut=true;loop.quit();});
    QObject::connect(&pump,&QTimer::timeout,&loop,[&]{
        // Custom-input backends can defer RecordingState until initial buffers arrive.
        // Try input after record() even before the state notification; return values gate consumption.
        if(frames<12){
            QImage image(160,90,QImage::Format_RGBX8888);image.fill(frames<6?Qt::red:Qt::blue);
            QVideoFrame frame(image);frame.setStartTime(frames*1000000LL/15);frame.setEndTime((frames+1)*1000000LL/15);
            if(video.sendVideoFrame(frame))++frames;
        }
        // Only known synthetic silence; never opens a microphone or camera.
        if(buffers<40){
            const QAudioBuffer buffer(QByteArray(af.bytesForDuration(20000),char(0)),af,buffers*20000LL);
            if(audio.sendAudioBuffer(buffer))++buffers;
        }
        if(frames==12&&buffers==40&&recorder.recorderState()==QMediaRecorder::RecordingState){stopped=true;pump.stop();recorder.stop();if(recorder.recorderState()==QMediaRecorder::StoppedState)loop.quit();}
    });
    recorder.record();pump.start(10);timeout.start(15000);
    if(!failed)loop.exec();pump.stop();timeout.stop();
    if(recorder.recorderState()!=QMediaRecorder::StoppedState)recorder.stop();
    QFile file(path);
    if(failed||timedOut||frames!=12||buffers!=40||!file.open(QIODevice::ReadOnly)){
        std::cerr<<"FAIL: synthetic custom-input encode (frames="<<frames<<", audio="<<buffers<<", timeout="<<timedOut<<")\n";return 1;
    }
    const auto bytes=file.readAll();
    if(bytes.size()<128||!bytes.contains("ftyp")||!bytes.contains("mdat")||!bytes.contains("moov")){
        std::cerr<<"FAIL: output does not contain expected MP4 container boxes\n";return 1;
    }
    std::cout<<"PASS: synthetic custom video + silent PCM MP4 encoding and container structure; no device opened\n";return 0;
}
