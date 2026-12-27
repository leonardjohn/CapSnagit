#include "desktop/media_edit.hpp"
#include "desktop/captions.hpp"
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>
using namespace capsnag;
static void check(bool value,const char* msg){if(!value)throw std::runtime_error(msg);}
static QByteArray hash(const QString& file){
    QFile f(file);check(f.open(QIODevice::ReadOnly),"read fixture");return QCryptographicHash::hash(f.readAll(),QCryptographicHash::Sha256);
}
static QByteArray command(const QString& tool,const QStringList& args,int maxMs=20000){
    QProcess p;p.start(tool,args,QIODevice::ReadOnly);
    if(!p.waitForStarted(3000)||!p.waitForFinished(maxMs)){p.kill();p.waitForFinished(3000);throw std::runtime_error("Synthetic fixture tool timeout");}
    if(p.exitStatus()!=QProcess::NormalExit||p.exitCode()!=0){std::cerr<<p.readAllStandardError().toStdString();throw std::runtime_error("Synthetic fixture tool failed");}
    return p.readAllStandardOutput();
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    try{
        if(!app.arguments().contains("--integration")){
            QString error;MediaDetails detail;
            const QByteArray fixture=R"({"streams":[{"codec_type":"video","codec_name":"h264","width":320,"height":180,"disposition":{"attached_pic":0}},{"codec_type":"audio","codec_name":"aac","sample_rate":"48000","channels":2}],"format":{"duration":"2.500"}})";
            check(parseMediaProbe(fixture,detail,error)&&detail.input.video&&detail.input.audio&&detail.input.durationMs==2500&&detail.videoCodec=="h264","strict probe good");
            auto bad=fixture;bad.replace("320","999999");check(!parseMediaProbe(bad,detail,error)&&detail.input.width==320,"invalid dimensions preserve details");
            bad=fixture;bad.replace("attached_pic\":0","attached_pic\":1");check(!parseMediaProbe(bad,detail,error),"album art rejected");
            bad=fixture;bad.replace("2.500","3601");check(!parseMediaProbe(bad,detail,error),"duration bound");
            bad=fixture;bad.replace("channels\":2","channels\":99");check(!parseMediaProbe(bad,detail,error),"audio bound");
            check(!parseMediaProbe("{",detail,error),"corrupt probe JSON");
            std::cout<<"PASS: media probe metadata boundaries and state preservation\n";return 0;
        }
        const bool require=app.arguments().contains("--require");
        MediaTools tools{QStandardPaths::findExecutable("ffmpeg"),QStandardPaths::findExecutable("ffprobe")};QString error;
        if(!validateMediaTools(tools,error)){std::cout<<"SKIP: local tools unavailable\n";return require?1:77;}
        const auto enc=command(tools.encoder,{"-hide_banner","-encoders"});
        if(!enc.contains("libx264")||!enc.contains(" aac ")||!enc.contains(" gif ")||!enc.contains(" png ")){
            std::cout<<"SKIP: required FFmpeg encoders unavailable\n";return require?1:77;
        }
        QTemporaryDir dir;check(dir.isValid(),"fixture directory");
        auto a=dir.filePath("clip [a];'test.mp4"),b=dir.filePath("second clip.mp4"),n=dir.filePath("narration.wav");
        QStringList base={"-nostdin","-v","error","-n","-filter_threads","2","-threads","2"};
        command(tools.encoder,base+QStringList{"-f","lavfi","-i","color=red:s=320x180:r=15:d=2","-f","lavfi","-i","sine=frequency=440:sample_rate=48000:duration=2","-c:v","libx264","-pix_fmt","yuv420p","-c:a","aac",a});
        command(tools.encoder,base+QStringList{"-f","lavfi","-i","color=blue:s=320x180:r=15:d=1.5","-an","-c:v","libx264","-pix_fmt","yuv420p",b});
        command(tools.encoder,base+QStringList{"-f","lavfi","-i","sine=frequency=600:sample_rate=48000:duration=2","-c:a","pcm_s16le",n});
        const auto red=dir.filePath("red.png"),blue=dir.filePath("blue.png");QImage img(QSize(320,180),QImage::Format_RGB32);
        img.fill(Qt::red);check(img.save(red),"red still");img.fill(Qt::blue);check(img.save(blue),"blue still");
        const auto original=hash(a),original2=hash(b),originalAudio=hash(n),originalRed=hash(red);
        MediaDetails details;check(inspectLocalMedia(tools,a,false,details,error),qPrintable(error));check(details.input.durationMs==2000,"clip probe duration");
        const auto captionWav=dir.filePath("caption.wav");qint64 captionDuration=0;
        check(prepareCaptionAudio(tools,a,captionWav,captionDuration,error),qPrintable(error));
        check(captionDuration==2000&&inspectLocalMedia(tools,captionWav,true,details,error)&&details.audioCodec=="pcm_s16le"&&details.audioChannels==1&&details.audioSampleRate==16000,"actual caption audio normalization");
        const auto captionHash=hash(captionWav);
        check(!prepareCaptionAudio(tools,a,captionWav,captionDuration,error)&&hash(captionWav)==captionHash,"caption WAV existing output refused");
        check(!prepareCaptionAudio(tools,b,dir.filePath("no-audio.wav"),captionDuration,error)&&!QFileInfo::exists(dir.filePath("no-audio.wav")),"silent clip refused");
        check(!prepareCaptionAudio(tools,a,dir.filePath("canceled-caption.wav"),captionDuration,error,[]{return false;})&&!QFileInfo::exists(dir.filePath("canceled-caption.wav")),"caption audio cancellation");
        const auto fixtureIndex=app.arguments().indexOf("--caption-fixture");
        check(fixtureIndex>=0&&fixtureIndex+1<app.arguments().size(),"caption fixture executable supplied");
        const auto fixture=app.arguments().at(fixtureIndex+1);
#ifdef Q_OS_WIN
        const auto whisper=dir.filePath("whisper-cli.exe");
#else
        const auto whisper=dir.filePath("whisper-cli");
#endif
        check(QFile::copy(fixture,whisper),"stage synthetic caption CLI");
#ifndef Q_OS_WIN
        check(QFile::setPermissions(whisper,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner),"make fixture executable");
#endif
        const auto model=dir.filePath("synthetic model.bin");{QFile f(model);check(f.open(QIODevice::WriteOnly)&&f.write(QByteArray(1024,'x'))==1024,"synthetic model marker");}
        std::vector<CaptionCue> cues;qint64 duration=0;CaptionTools ct{tools,whisper,model,"auto"};
        check(transcribeLocal(ct,a,cues,duration,error),qPrintable(error));
        check(duration==2000&&cues.size()==2&&cues[0].text=="Synthetic fixture first"&&cues[1].endMs==2000,"synthetic adapter argv and SRT review, not actual inference");
        check(!transcribeLocal(ct,a,cues,duration,error,[]{return false;})&&cues.size()==2,"cancellation preserves previous caption review");
        MediaSelection s;s.files={a};auto& r=s.settings;r.width=320;r.height=180;r.fps=15;r.gifSize=320;r.gifFps=8;r.beginMs=500;r.endMs=1500;r.slideMs=1000;
        auto perform=[&](MediaOperation op,const QString& name){
            r.operation=op;const auto target=dir.filePath(name);
            if(!exportLocalMedia(tools,s,target,error)){std::cerr<<error.toStdString()<<"\n";throw std::runtime_error("guarded export failed");}
            const auto h=hash(target);check(!exportLocalMedia(tools,s,target,error)&&hash(target)==h,"no overwrite");
            std::cout<<"PASS: "<<name.toStdString()<<" verified and existing file preserved\n";return target;
        };
        perform(MediaOperation::Trim,"trim.mp4");perform(MediaOperation::Remove,"remove.mp4");perform(MediaOperation::Gif,"loop.gif");
        const auto still=perform(MediaOperation::Still,"frame.png");QImage pic(still);check(!pic.isNull()&&pic.pixelColor(0,0).red()>200&&pic.pixelColor(0,0).blue()<40,"still red pixels");
        perform(MediaOperation::NoiseReduce,"noise.mp4");s.files={a,b};perform(MediaOperation::Combine,"joined.mp4");
        s.files={red,blue};s.narration=n;perform(MediaOperation::Slideshow,"slides.mp4");
        const auto cancelled=dir.filePath("cancelled.mp4");check(!exportLocalMedia(tools,s,cancelled,error,[]{return false;})&&!QFileInfo::exists(cancelled),"cancel leaves no output");
        check(hash(a)==original&&hash(b)==original2&&hash(n)==originalAudio&&hash(red)==originalRed,"originals preserved");
        std::cout<<"PASS: actual Qt local-media adapter for all seven operations\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
