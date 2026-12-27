#include "desktop/media_edit.hpp"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <algorithm>
#include <cmath>
namespace capsnag {
namespace {
constexpr qint64 maxInputBytes=4LL*1024*1024*1024,maxStillBytes=256LL*1024*1024;
constexpr qsizetype maxLogBytes=1024*1024;
std::string utf8(const QString& path){return path.toUtf8().toStdString();}
bool boundedSize(QSize s){return s.width()>0&&s.height()>0&&s.width()<=8192&&s.height()<=8192&&qint64(s.width())*s.height()<=33554432;}
bool privateDir(QTemporaryDir& dir,QString& error){
    if(!dir.isValid()){error=QStringLiteral("Could not create private media workspace.");return false;}
#ifndef Q_OS_WIN
    if(!QFile::setPermissions(dir.path(),QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner)){
        error=QStringLiteral("Could not restrict media workspace permissions.");return false;
    }
#endif
    return true;
}
bool process(const QString& program,const std::vector<std::string>& arguments,const QString& work,
             int deadlineMs,const QString& watched,QByteArray& output,QString& error,const MediaPulse& pulse){
    QProcess child;child.setProgram(program);QStringList args;
    for(const auto& value:arguments)args.push_back(QString::fromUtf8(value.data(),qsizetype(value.size())));
    child.setArguments(args);child.setWorkingDirectory(work);child.setProcessChannelMode(QProcess::SeparateChannels);
    auto env=QProcessEnvironment::systemEnvironment();env.remove(QStringLiteral("FFREPORT"));child.setProcessEnvironment(env);
    child.start(QIODevice::ReadOnly);output.clear();
    if(!child.waitForStarted(3000)){error=QStringLiteral("Local media tool could not start.");return false;}
    QElapsedTimer timer;timer.start();qsizetype stderrBytes=0;
    while(true){
        child.waitForReadyRead(30);
        const auto chunk=child.readAllStandardOutput();const auto log=child.readAllStandardError();
        stderrBytes+=log.size();
        if(chunk.size()>maxLogBytes-output.size()||stderrBytes>maxLogBytes){
            error=QStringLiteral("Media tool output exceeded its limit.");break;
        }
        output+=chunk;
        if(pulse&&!pulse()){error=QStringLiteral("Media operation cancelled.");break;}
        if(!watched.isEmpty()&&QFileInfo(watched).size()>maxMediaOutputBytes){error=QStringLiteral("Media output exceeded the size limit.");break;}
        if(timer.elapsed()>deadlineMs){error=QStringLiteral("Media tool exceeded its time limit.");break;}
        if(child.state()==QProcess::NotRunning){
            if(child.exitStatus()!=QProcess::NormalExit||child.exitCode()!=0){
                error=QStringLiteral("Local media tool failed. Check the trusted installation, encoder/filter availability, and input format.");
                return false;
            }
            return true;
        }
    }
    child.kill();child.waitForFinished(3000);return false;
}
bool fileInput(const QString& selection,bool audioOnly,MediaInput& input,QString& error){
    const QFileInfo f(selection);
    const QString canonical=f.canonicalFilePath();
    if(!f.isFile()||f.isSymLink()||!f.isReadable()||f.size()<=0||f.size()>maxInputBytes||!isAbsoluteMediaPath(utf8(canonical))){
        error=QStringLiteral("Select a readable, non-symlink local file at most 4 GiB.");return false;
    }
    const auto ext=f.suffix().toLower();
    MediaKind kind;
    if(ext=="mp4"||ext=="mov"||ext=="m4v"||(audioOnly&&ext=="m4a"))kind=MediaKind::IsoBmff;
    else if(ext=="mkv"||ext=="webm")kind=MediaKind::Matroska;
    else if(audioOnly&&ext=="wav")kind=MediaKind::Wav;
    else if(audioOnly&&ext=="mp3")kind=MediaKind::Mp3;
    else if(audioOnly&&ext=="flac")kind=MediaKind::Flac;
    else if(audioOnly&&(ext=="ogg"||ext=="opus"))kind=MediaKind::Ogg;
    else{error=QStringLiteral("Unsupported local media extension.");return false;}
    input={utf8(canonical),kind};return true;
}
bool probeIn(const MediaTools& tools,MediaInput input,const QString& work,MediaDetails& result,QString& error,const MediaPulse& pulse){
    std::vector<std::string> args;std::string reason;
    if(!makeProbeArguments(input,args,reason)){error=QString::fromStdString(reason);return false;}
    QByteArray json;
    if(!process(tools.probe,args,work,15000,{},json,error,pulse))return false;
    result={};result.input=std::move(input);return parseMediaProbe(json,result,error);
}
QString extFor(MediaOperation op){
    if(op==MediaOperation::Gif)return QStringLiteral("gif");
    if(op==MediaOperation::Still)return QStringLiteral("png");
    return QStringLiteral("mp4");
}
bool stillToPng(const QString& path,const QString& target,MediaInput& input,QString& error){
    QFileInfo f(path);
    if(!f.isFile()||f.isSymLink()||!f.isReadable()||f.size()<=0||f.size()>maxStillBytes||
       !isAbsoluteMediaPath(utf8(f.canonicalFilePath()))){
        error=QStringLiteral("Choose a local still image at most 256 MiB.");return false;
    }
    QImageReader reader(f.canonicalFilePath());reader.setAutoTransform(true);QImageReader::setAllocationLimit(256);
    const auto format=reader.format().toLower();
    if((format!="png"&&format!="jpeg"&&format!="jpg"&&format!="bmp"&&format!="webp"&&format!="tiff")||
       !boundedSize(reader.size())){error=QStringLiteral("Unsupported still image or dimensions.");return false;}
    const auto source=reader.read();if(source.isNull()||!boundedSize(source.size())){error=QStringLiteral("Could not decode bounded still.");return false;}
    // Normalize and strip source metadata; cap temporary raster to the output envelope.
    const auto scaled=(source.width()>1920||source.height()>1080)?source.scaled(QSize(1920,1080),Qt::KeepAspectRatio,Qt::SmoothTransformation):source;
    QImage fresh(scaled.size(),QImage::Format_RGB32);
    if(fresh.isNull()){error=QStringLiteral("Insufficient image memory.");return false;}
    fresh.fill(Qt::black);QPainter painter(&fresh);painter.drawImage(0,0,scaled);painter.end();
    QImageWriter writer(target,"png");if(!writer.write(fresh)){error=QStringLiteral("Could not prepare private still image.");return false;}
    input={utf8(target),MediaKind::Png,0,fresh.width(),fresh.height(),true,false};return true;
}
}
bool validateMediaTools(MediaTools& tools,QString& error){
    error.clear();
    for(auto* path:{&tools.encoder,&tools.probe}){
        const auto expected=path==&tools.encoder?QStringLiteral("ffmpeg"):QStringLiteral("ffprobe");
        const QFileInfo f(*path);const auto canon=f.canonicalFilePath();
        if(f.completeBaseName().compare(expected,Qt::CaseInsensitive)!=0||!f.isFile()||!f.isExecutable()||!isAbsoluteMediaPath(utf8(*path))||!isAbsoluteMediaPath(utf8(canon))||QFileInfo(canon).completeBaseName().compare(expected,Qt::CaseInsensitive)!=0){
            error=QStringLiteral("Select absolute paths to trusted, installed FFmpeg and FFprobe executables.");return false;
        }
        *path=canon;
    }
    if(tools.encoder==tools.probe){error=QStringLiteral("Encoder and probe must be separate executables.");return false;}
    return true;
}
bool parseMediaProbe(const QByteArray& json,MediaDetails& details,QString& error){
    error.clear();auto fail=[&]{error=QStringLiteral("Invalid media metadata, unsupported stream layout, dimensions, or duration.");return false;};
    if(json.isEmpty()||json.size()>maxLogBytes)return fail();
    QJsonParseError pe;const auto doc=QJsonDocument::fromJson(json,&pe);
    if(pe.error!=QJsonParseError::NoError||!doc.isObject())return fail();
    auto result=details;result.input.video=false;result.input.audio=false;result.input.width=0;result.input.height=0;result.videoCodec.clear();result.audioCodec.clear();result.audioChannels=0;result.audioSampleRate=0;
    const auto root=doc.object();const auto streams=root.value("streams").toArray();
    if(streams.isEmpty()||streams.size()>64)return fail();
    bool ok=false;const auto v=root.value("format").toObject().value("duration");
    const double duration=v.isString()?v.toString().toDouble(&ok):v.toDouble(-1);
    if((v.isString()&&!ok)||!std::isfinite(duration)||duration<0.1||duration>3600.0)return fail();
    result.input.durationMs=std::llround(duration*1000.0);
    for(const auto& stream:streams){
        if(!stream.isObject())return fail();
        const auto s=stream.toObject();const auto type=s.value("codec_type").toString();
        if(type=="video"){
            if(result.input.video||s.value("disposition").toObject().value("attached_pic").toInt()!=0)return fail();
            QSize size(s.value("width").toInt(),s.value("height").toInt());
            if(!boundedSize(size))return fail();
            result.input.video=true;result.input.width=size.width();result.input.height=size.height();result.videoCodec=s.value("codec_name").toString();
            if(result.videoCodec.isEmpty())return fail();
        }else if(type=="audio"){
            if(result.input.audio)return fail();
            const int channels=s.value("channels").toInt();
            const int sampleRate=s.value("sample_rate").toString().toInt();
            if(channels<1||channels>8||sampleRate<8000||sampleRate>192000)return fail();
            result.input.audio=true;result.audioChannels=channels;result.audioSampleRate=sampleRate;result.audioCodec=s.value("codec_name").toString();if(result.audioCodec.isEmpty())return fail();
        }
    }
    if(!result.input.video&&!result.input.audio)return fail();
    details=std::move(result);return true;
}
bool inspectLocalMedia(const MediaTools& chosen,const QString& path,bool audioOnly,MediaDetails& details,
                       QString& error,const MediaPulse& pulse){
    MediaTools tools=chosen;if(!validateMediaTools(tools,error))return false;
    MediaInput in;if(!fileInput(path,audioOnly,in,error))return false;
    QTemporaryDir temp;if(!privateDir(temp,error))return false;
    if(!probeIn(tools,in,temp.path(),details,error,pulse))return false;
    if(audioOnly?(!details.input.audio||details.input.video):!details.input.video){error=QStringLiteral("Selected file has the wrong media stream type.");return false;}
    return true;
}
bool prepareCaptionAudio(MediaTools tools,const QString& source,const QString& wav,qint64& durationMs,QString& error,const MediaPulse& pulse){
    error.clear();durationMs=0;if(!validateMediaTools(tools,error))return false;
    const QFileInfo target(wav),parent(target.absolutePath());
    if(!target.isAbsolute()||target.suffix().toLower()!="wav"||target.exists()||target.isSymLink()||
       !parent.isDir()||parent.isSymLink()||!isAbsoluteMediaPath(utf8(wav))){
        error=QStringLiteral("Choose a fresh private WAV output path.");return false;}
    MediaInput input;if(!fileInput(source,true,input,error))return false;
    if(!QStorageInfo(parent.absoluteFilePath()).isReady()||QStorageInfo(parent.absoluteFilePath()).bytesAvailable()<128LL*1024*1024){
        error=QStringLiteral("At least 128 MiB free storage required for caption audio.");return false;}
    MediaDetails details;if(!probeIn(tools,input,parent.absoluteFilePath(),details,error,pulse))return false;
    std::vector<std::string> args;std::string reason;
    if(!makeCaptionAudioArguments(details.input,utf8(wav),args,reason)){error=QString::fromStdString(reason);return false;}
    QByteArray ignored;if(!process(tools.encoder,args,parent.absoluteFilePath(),180000,wav,ignored,error,pulse)){if(QFileInfo(wav).isFile()&&!QFileInfo(wav).isSymLink())QFile::remove(wav);return false;}
    const QFileInfo output(wav);
    // 30 minutes at 32,000 bytes/sec plus bounded header.
    if(!output.isFile()||output.isSymLink()||output.size()<=44||output.size()>58LL*1024*1024){
        error=QStringLiteral("Caption WAV missing or oversized.");return false;}
#ifndef Q_OS_WIN
    if(!QFile::setPermissions(wav,QFileDevice::ReadOwner|QFileDevice::WriteOwner)){error=QStringLiteral("Could not protect caption WAV.");return false;}
#endif
    MediaDetails check;if(!probeIn(tools,{utf8(wav),MediaKind::Wav},parent.absoluteFilePath(),check,error,pulse))return false;
    if(check.input.video||!check.input.audio||check.audioCodec!="pcm_s16le"||check.audioChannels!=1||check.audioSampleRate!=16000||check.input.durationMs>details.input.durationMs+250){
        error=QStringLiteral("Caption WAV does not match requested audio envelope.");return false;}
    durationMs=details.input.durationMs;return true;
}
bool exportLocalMedia(MediaTools tools,const MediaSelection& sel,const QString& destination,QString& error,const MediaPulse& pulse){
    error.clear();if(!validateMediaTools(tools,error))return false;
    const QFileInfo dest(destination);
    if(!dest.isAbsolute()||dest.exists()||dest.isSymLink()||dest.suffix().toLower()!=extFor(sel.settings.operation)||
       !isAbsoluteMediaPath(utf8(destination))){
        error=QStringLiteral("Choose a new absolute output path with the matching extension. Existing files are never replaced.");return false;
    }
    const QFileInfo dirInfo(dest.absolutePath());
    const auto parent=dirInfo.canonicalFilePath();
    if(!dirInfo.isDir()||!dirInfo.isWritable()||!isAbsoluteMediaPath(utf8(parent))){
        error=QStringLiteral("Output directory is unavailable.");return false;
    }
    if(sel.files.isEmpty()||sel.files.size()+(!sel.narration.isEmpty()?1:0)>qsizetype(maxMediaInputs)){
        error=QStringLiteral("Select 1–12 local inputs, including any narration.");return false;
    }
    QStorageInfo storage(parent);
    if(!storage.isValid()||!storage.isReady()||storage.bytesAvailable()<128LL*1024*1024){
        error=QStringLiteral("At least 128 MiB free storage is required.");return false;
    }
    // Same-volume, restricted temporary directory; publish only a validated fresh file.
    QTemporaryDir temp(QDir(parent).filePath(".capsnag-media-XXXXXX"));if(!privateDir(temp,error))return false;
    MediaRequest request=sel.settings;request.inputs.clear();
    const auto ext=extFor(request.operation);const auto pending=QDir(temp.path()).filePath("result."+ext);
    request.output=utf8(pending);
    const bool slides=request.operation==MediaOperation::Slideshow;
    qint64 totalBytes=0;std::size_t index=0;
    for(const auto& path:sel.files){
        if(pulse&&!pulse()){error=QStringLiteral("Media operation cancelled.");return false;}
        const QFileInfo info(path);const auto bytes=info.size();
        if(bytes<=0||bytes>maxInputBytes||totalBytes>8LL*1024*1024*1024-bytes){error=QStringLiteral("Invalid input or combined input size exceeds 8 GiB.");return false;}
        totalBytes+=bytes;MediaInput input;
        if(slides){
            if(!stillToPng(path,QDir(temp.path()).filePath(QStringLiteral("slide-%1.png").arg(qulonglong(index++))),input,error))return false;
        }else{
            if(!fileInput(path,false,input,error))return false;
            MediaDetails details;if(!probeIn(tools,input,temp.path(),details,error,pulse))return false;
            input=std::move(details.input);
        }
        request.inputs.push_back(std::move(input));
    }
    if(!sel.narration.isEmpty()){
        if(!slides){error=QStringLiteral("Narration applies to image-based videos only.");return false;}
        MediaInput input;if(!fileInput(sel.narration,true,input,error))return false;
        if(totalBytes+QFileInfo(sel.narration).size()>8LL*1024*1024*1024){error=QStringLiteral("Combined input size exceeds 8 GiB.");return false;}
        MediaDetails details;if(!probeIn(tools,input,temp.path(),details,error,pulse))return false;
        if(details.input.video||!details.input.audio){error=QStringLiteral("Narration must be audio-only.");return false;}
        request.inputs.push_back(std::move(details.input));
    }
    MediaPlan plan;std::string reason;
    if(!makeMediaPlan(request,plan,reason)){error=QString::fromStdString(reason);return false;}
    QByteArray ignored;if(!process(tools.encoder,plan.arguments,temp.path(),600000,pending,ignored,error,pulse))return false;
    const QFileInfo rendered(pending);
    if(!rendered.isFile()||rendered.isSymLink()||rendered.size()<=0||rendered.size()>=maxMediaOutputBytes){
        error=QStringLiteral("Renderer did not produce a complete bounded output.");return false;
    }
    if(plan.outputKind==MediaKind::Png){
        QImageReader reader(pending,"png");if(!boundedSize(reader.size())||reader.read().isNull()){
            error=QStringLiteral("Output still did not decode.");return false;
        }
    }else{
        MediaDetails check;if(!probeIn(tools,{utf8(pending),plan.outputKind},temp.path(),check,error,pulse))return false;
        if(!check.input.video||check.input.audio!=plan.audio||std::abs(check.input.durationMs-plan.expectedDurationMs)>250||
           (plan.audio&&check.audioCodec!="aac")||
           (plan.outputKind==MediaKind::IsoBmff&&(check.videoCodec!="h264"||check.input.width!=request.width||check.input.height!=request.height))||
           (plan.outputKind==MediaKind::Gif&&(check.videoCodec!="gif"||check.input.width>request.gifSize||check.input.height>request.gifSize))){
            error=QStringLiteral("Output duration, codec, tracks or dimensions do not match the requested operation; no file published.");return false;
        }
    }
    if(pulse&&!pulse()){error=QStringLiteral("Media operation cancelled.");return false;}
    const auto finalPath=QDir(parent).filePath(dest.fileName());
    if(QFileInfo::exists(finalPath)||QFileInfo(finalPath).isSymLink()){
        error=QStringLiteral("Output path became occupied; original files remain untouched.");return false;
    }
#ifndef Q_OS_WIN
    if(!QFile::setPermissions(pending,QFileDevice::ReadOwner|QFileDevice::WriteOwner)){error=QStringLiteral("Could not protect output permissions.");return false;}
#endif
    if(!QFile::rename(pending,finalPath)){error=QStringLiteral("Could not publish the new local output; no overwrite attempted.");return false;}
    return true;
}
}
