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
#include <QMediaPlayer>
#include <QMediaRecorder>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoFrameInput>
#include <QVideoSink>
#include <iostream>
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    const bool withAudio=!app.arguments().contains(QStringLiteral("--video-only"));
    QMediaFormat format(QMediaFormat::MPEG4);format.setVideoCodec(QMediaFormat::VideoCodec::H264);
    if(withAudio)format.setAudioCodec(QMediaFormat::AudioCodec::AAC);
    if(!format.isSupported(QMediaFormat::Encode)){std::cout<<"SKIP: requested MP4 encoding format unavailable on runner\n";return 77;}
    QString requestedOutput;
    for(int i=1;i<app.arguments().size();++i){
        if(app.arguments().at(i)==QStringLiteral("--output")){
            if(i+1>=app.arguments().size()||!requestedOutput.isEmpty()){
                std::cerr<<"FAIL: --output requires one fresh path\\n";return 2;
            }
            requestedOutput=app.arguments().at(++i);
        }
    }
    QTemporaryDir scratch;if(!scratch.isValid())return 1;
    QString path=scratch.filePath(QStringLiteral("synthetic.mp4"));
    if(!requestedOutput.isEmpty()){
        const QFileInfo output(requestedOutput);
        if(!output.isAbsolute()||output.exists()||output.isSymLink()||!QFileInfo(output.absolutePath()).isDir()){
            std::cerr<<"FAIL: output must be an absolute path to a new file in an existing directory\\n";return 2;
        }
        path=output.absoluteFilePath();
    }
    QAudioFormat af;af.setSampleRate(48000);af.setChannelCount(1);af.setSampleFormat(QAudioFormat::Int16);
    // Match production: negotiate formats from the first submitted input.
    // Supplying valid format hints in Qt 6.8.3 can stall initial readiness.
    QVideoFrameInput video;QAudioBufferInput audio;QMediaRecorder recorder;QMediaCaptureSession session;
    session.setRecorder(&recorder);session.setVideoFrameInput(&video);
    if(withAudio)session.setAudioBufferInput(&audio);
    recorder.setMediaFormat(format);recorder.setVideoResolution(QSize(160,90));recorder.setVideoFrameRate(15);
    if(withAudio){recorder.setAudioSampleRate(48000);recorder.setAudioChannelCount(1);}recorder.setAutoStop(false);
    recorder.setOutputLocation(QUrl::fromLocalFile(path));
    int frames=0,buffers=0,videoReady=0,audioReady=0;bool stopped=false,failed=false,timedOut=false;
    const int expectedAudio=withAudio?40:0;
    QEventLoop loop;QTimer pump,timeout;timeout.setSingleShot(true);
    QObject::connect(&video,&QVideoFrameInput::readyToSendVideoFrame,&loop,[&]{++videoReady;});
    QObject::connect(&audio,&QAudioBufferInput::readyToSendAudioBuffer,&loop,[&]{++audioReady;});
    QObject::connect(&recorder,&QMediaRecorder::errorOccurred,&loop,[&](QMediaRecorder::Error,const QString& error){
        std::cerr<<"Recorder error: "<<error.toStdString()<<"\n";
        failed=true;pump.stop();loop.quit();
    });
    QObject::connect(&recorder,&QMediaRecorder::recorderStateChanged,&loop,[&](QMediaRecorder::RecorderState state){
        if(state==QMediaRecorder::StoppedState&&stopped)loop.quit();
    });
    QObject::connect(&timeout,&QTimer::timeout,&loop,[&]{timedOut=true;loop.quit();});
    QObject::connect(&pump,&QTimer::timeout,&loop,[&]{
        // Submit after record(); accepted input, not a state notification, gates progress.
        if(frames<12){
            QImage image(160,90,QImage::Format_RGBX8888);image.fill(frames<6?Qt::red:Qt::blue);
            QVideoFrame frame(image);frame.setStartTime(frames*1000000LL/15);frame.setEndTime((frames+1)*1000000LL/15);
            if(video.sendVideoFrame(frame))++frames;
        }
        // Only known synthetic silence; never opens a microphone or camera.
        if(buffers<expectedAudio){
            const QAudioBuffer buffer(QByteArray(af.bytesForDuration(20000),char(0)),af,buffers*20000LL);
            if(audio.sendAudioBuffer(buffer))++buffers;
        }
        if(frames==12&&buffers==expectedAudio&&recorder.recorderState()==QMediaRecorder::RecordingState){stopped=true;pump.stop();recorder.stop();if(recorder.recorderState()==QMediaRecorder::StoppedState)loop.quit();}
    });
    recorder.record();pump.start(10);timeout.start(15000);
    if(!failed)loop.exec();pump.stop();timeout.stop();
    if(recorder.recorderState()!=QMediaRecorder::StoppedState)recorder.stop();
    QFile file(path);
    if(failed||timedOut||frames!=12||buffers!=expectedAudio||!file.open(QIODevice::ReadOnly)){
        std::cerr<<"FAIL: synthetic custom-input encode (frames="<<frames<<", audio="<<buffers<<", videoReady="<<videoReady<<", audioReady="<<audioReady<<", state="<<int(recorder.recorderState())<<", timeout="<<timedOut<<")\n";return 1;
    }
    const auto bytes=file.readAll();
    if(bytes.size()<128||!bytes.contains("ftyp")||!bytes.contains("mdat")||!bytes.contains("moov")||!bytes.contains("vide")||(bytes.contains("soun")!=withAudio)){
        std::cerr<<"FAIL: output does not contain expected MP4 container boxes\n";return 1;
    }
    QMediaPlayer player;QVideoSink sink;player.setVideoSink(&sink);
    QEventLoop playbackLoop;QTimer playbackTimeout;playbackTimeout.setSingleShot(true);
    int decodedFrames=0;QSize decodedFrameSize;qint64 decodedDuration=0;bool playbackEnded=false,playbackFailed=false,playbackTimedOut=false;
    QObject::connect(&sink,&QVideoSink::videoFrameChanged,&playbackLoop,[&](const QVideoFrame& frame){
        if(frame.isValid()){++decodedFrames;decodedFrameSize=frame.size();}
    });
    QObject::connect(&player,&QMediaPlayer::durationChanged,&playbackLoop,[&](qint64 duration){decodedDuration=duration;});
    QObject::connect(&player,&QMediaPlayer::mediaStatusChanged,&playbackLoop,[&](QMediaPlayer::MediaStatus status){
        if(status==QMediaPlayer::EndOfMedia){playbackEnded=true;playbackLoop.quit();}
    });
    QObject::connect(&player,&QMediaPlayer::errorOccurred,&playbackLoop,[&](QMediaPlayer::Error,const QString& error){
        std::cerr<<"Playback decode error: "<<error.toStdString()<<"\n";
        playbackFailed=true;playbackLoop.quit();
    });
    QObject::connect(&playbackTimeout,&QTimer::timeout,&playbackLoop,[&]{
        playbackTimedOut=true;playbackLoop.quit();
    });
    player.setSource(QUrl::fromLocalFile(path));player.play();playbackTimeout.start(15000);
    if(!playbackEnded&&!playbackFailed)playbackLoop.exec();
    playbackTimeout.stop();player.stop();
    if(playbackFailed||playbackTimedOut||!playbackEnded||decodedFrames==0||decodedFrameSize!=QSize(160,90)||decodedDuration<=0){
        std::cerr<<"FAIL: synthetic MP4 playback metadata/decode mismatch (frames="<<decodedFrames<<", size="<<decodedFrameSize.width()<<"x"<<decodedFrameSize.height()<<", duration="<<decodedDuration<<", ended="<<playbackEnded<<", timeout="<<playbackTimedOut<<")\n";return 1;
    }
    std::cout<<"PASS: Qt playback decoded "<<decodedFrames<<" synthetic video frames at "<<decodedFrameSize.width()<<"x"<<decodedFrameSize.height()<<" for "<<decodedDuration<<" ms\n";
    std::cout<<"PASS: synthetic "<<(withAudio?"video + silent PCM":"video only")<<" MP4 encoding, container/track markers, accepted buffers; no device opened\n";return 0;
}
