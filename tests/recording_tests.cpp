#include "desktop/recording_support.hpp"
#include "desktop/recording_audio.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <cstdlib>
#include <cstring>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
static bool write(const QString& path,const QByteArray& bytes){QFile f(path);return f.open(QIODevice::WriteOnly)&&f.write(bytes)==bytes.size();}
static QByteArray read(const QString& path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QString error;
    RecordingState state;
    check(!state.acceptsFrames()&&!state.begin()&&!state.pause()&&!state.finalize(),"idle refuses frame and invalid transitions");
    check(state.authorize()&&!state.authorize()&&state.prepare()&&state.begin()&&state.acceptsFrames(),"explicit authorized preparing and running state");
    check(state.pause()&&!state.acceptsFrames()&&!state.begin()&&state.resume()&&state.acceptsFrames(),"pause gate and explicit resume");
    check(state.finalize()&&!state.acceptsFrames()&&!state.resume()&&state.finish(true)&&state.phase()==RecordPhase::Ready&&!state.authorize(),"finalization blocks frames and preserves pending media");
    check(state.reset()&&state.phase()==RecordPhase::Idle&&state.authorize()&&state.finalize()&&state.finish(false),"cancel authorization resets to idle");
    QImage desktop(100,100,QImage::Format_ARGB32);desktop.fill(Qt::red);desktop.setText(QStringLiteral("fixture"),QStringLiteral("synthetic metadata sentinel"));
    for(int y=20;y<80;++y)for(int x=10;x<90;++x)desktop.setPixelColor(x,y,Qt::blue);
    QImage camera(60,40,QImage::Format_RGB32);camera.fill(Qt::green);
    FrameOptions o;o.output=QSize(160,90);o.crop=QRect(10,20,80,60);
    auto frame=composeRecordingFrame(desktop,{},o,{},error);
    check(!frame.isNull()&&frame.size()==o.output&&frame.pixelColor(80,45)==QColor(Qt::blue),"fixed-size exact region composition");
    check(frame.pixelColor(0,45)==QColor(Qt::black)&&frame.textKeys().isEmpty(),"letterbox excludes source outside region and metadata");
    o.crop=QRect(90,0,20,20);check(composeRecordingFrame(desktop,{},o,{},error).isNull(),"out-of-bounds region refused");
    o.crop=QRect(10,20,80,60);o.inset=true;o.insetPercent=40;o.corner=InsetCorner::BottomRight;
    frame=composeRecordingFrame(desktop,camera,o,{},error);
    check(!frame.isNull()&&frame.pixelColor(120,50)==QColor(Qt::green)&&frame.pixelColor(75,15)==QColor(Qt::blue),"camera inset composition");
    o.shape=InsetShape::Oval;auto oval=composeRecordingFrame(desktop,camera,o,{},error);
    check(!oval.isNull()&&oval.pixelColor(120,50)==QColor(Qt::green)&&oval.pixelColor(84,30)!=QColor(Qt::green),"oval clips inset corners");
    o.cameraOnly=true;auto only=composeRecordingFrame({},camera,o,{},error);
    check(!only.isNull()&&only.pixelColor(80,45)==QColor(Qt::green),"explicit camera-only switch");
    check(composeRecordingFrame({},QImage{},o,{},error).isNull(),"camera absent cannot silently substitute desktop");
    o.cameraOnly=false;o.inset=false;o.shape=InsetShape::Rectangle;o.cursor=QPoint(50,50);
    auto marked=composeRecordingFrame(desktop,{},o,{{QPoint(30,10),QPoint(60,10),Qt::yellow,5,true}},error);
    check(!marked.isNull()&&marked.pixelColor(40,10)==QColor(Qt::yellow)&&marked.pixelColor(95,45)!=QColor(Qt::blue),"arrow and opt-in pointer overlay");
    check(composeRecordingFrame(desktop,{},o,{{QPoint(-1,0),QPoint(60,10),Qt::yellow,5,false}},error).isNull(),"invalid recording drawing refused");
    o.output=QSize(161,90);check(composeRecordingFrame(desktop,{},o,{},error).isNull(),"odd encoder output refused");

    QAudioFormat pcm;pcm.setSampleRate(48000);pcm.setChannelCount(2);pcm.setSampleFormat(QAudioFormat::Int16);
    check(validRecordingPcm(pcm),"stereo PCM format supported");
    qint16 samples[]={0,16384,-16384,32767};QByteArray bytes(reinterpret_cast<const char*>(samples),sizeof(samples));
    check(pcmPeakPercent(bytes,pcm)>=99&&pcmPeakPercent(mutedPcm(bytes,pcm),pcm)==0,"PCM peak and software mute");
    check(mutedPcm(bytes.left(3),pcm).isEmpty(),"partial sample frame rejected without encoding");
    QAudioFormat unsigned8;unsigned8.setSampleRate(8000);unsigned8.setChannelCount(1);unsigned8.setSampleFormat(QAudioFormat::UInt8);
    check(mutedPcm(QByteArray(4,char(255)),unsigned8)==QByteArray(4,char(128)),"unsigned PCM silence midpoint");
    RecordingPcmQueue queue;check(queue.configure(pcm)&&queue.capacity()==96000,"bounded half-second PCM queue");
    const auto chunk=pcm.bytesForDuration(20000);
    check(queue.append(QByteArray(chunk-1,'a'))&&queue.nextChunk().isEmpty()&&queue.append(QByteArray(1,'b')),"partial audio retained until complete chunk");
    check(queue.nextChunk().size()==chunk&&queue.size()==chunk&&!queue.consume(1),"encoder refusal leaves queued audio");
    check(queue.consume(chunk)&&queue.size()==0&&queue.nextChunk().isEmpty(),"accepted chunk consumed");
    check(!queue.append(QByteArray(queue.capacity()+1,'x'))&&queue.size()==0,"audio backlog fails closed");
    QAudioFormat invalid;check(!validRecordingPcm(invalid),"invalid PCM rejected");

    QTemporaryDir directory;check(directory.isValid(),"temporary storage fixture");
    const auto root=directory.filePath(QStringLiteral("pending"));const auto path=newPendingRecordingPath(root,error);
    check(!path.isEmpty()&&!QFileInfo::exists(path)&&pendingRecordingPaths(root).isEmpty(),"pending path reserved without capture/file");
    const QByteArray fixture("synthetic media bytes, not real MP4");
    check(write(path,fixture)&&validPendingRecordingPath(root,path)&&pendingRecordingPaths(root)==QStringList{path},"recognized private pending media");
    const auto unrelated=QDir(root).filePath(QStringLiteral("unrelated.mp4"));
    check(write(unrelated,fixture)&&!validPendingRecordingPath(root,unrelated)&&pendingRecordingPaths(root).size()==1,"unrelated file never listed");
    const auto outside=directory.filePath(QFileInfo(path).fileName());
    check(write(outside,fixture)&&!validPendingRecordingPath(root,outside),"external path refused");
    const auto destination=directory.filePath(QStringLiteral("saved.mp4"));
    check(copyPendingRecording(root,path,destination,error)&&read(destination)==fixture&&read(path)==fixture,"atomic save copy and preserved pending original");
    check(!copyPendingRecording(root,path,destination,error)&&read(destination)==fixture,"no existing destination replacement");
    check(!copyPendingRecording(root,path,QDir(root).filePath(QStringLiteral("new.mp4")),error),"can't copy back into pending folder");
    check(!copyPendingRecording(root,outside,directory.filePath(QStringLiteral("outside.mp4")),error),"invalid source rejected");
}
