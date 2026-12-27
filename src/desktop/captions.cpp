#include "desktop/captions.hpp"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringDecoder>
#include <QTemporaryDir>
#include <QTextStream>
namespace capsnag {
namespace {
QString timestamp(qint64 ms,QChar separator){
    return QStringLiteral("%1:%2:%3%4%5").arg(ms/3600000,2,10,QChar('0')).arg((ms/60000)%60,2,10,QChar('0'))
        .arg((ms/1000)%60,2,10,QChar('0')).arg(separator).arg(ms%1000,3,10,QChar('0'));
}
bool timeValue(const QString& s,qint64& result){
    static const QRegularExpression pattern("\\A([0-9]{2}):([0-5][0-9]):([0-5][0-9]),([0-9]{3})\\z");
    const auto m=pattern.match(s);if(!m.hasMatch())return false;
    result=qint64(m.captured(1).toInt())*3600000+m.captured(2).toInt()*60000+m.captured(3).toInt()*1000+m.captured(4).toInt();
    return result<=maxCaptionDurationMs;
}
bool textOK(const QString& text){
    if(text.trimmed().isEmpty()||text.size()>maxCueChars||text.contains("\n\n")||text.contains("\r")||text.startsWith('\n')||text.endsWith('\n'))return false;
    for(const auto c:text)if(c.unicode()<32&&c!='\n'&&c!='\t')return false;
    return true;
}
bool validCues(const std::vector<CaptionCue>& cues,qint64 duration){
    if(cues.empty()||cues.size()>maxCaptionCues||duration<100||duration>maxCaptionDurationMs)return false;
    qint64 last=0,total=0;
    for(const auto& c:cues){
        if(c.beginMs<last||c.endMs<=c.beginMs||c.endMs>duration||!textOK(c.text))return false;
        total+=c.text.size();if(total>maxCaptionBytes)return false;last=c.endMs;
    }return true;
}
bool localPath(const QString& path){return isAbsoluteMediaPath(path.toUtf8().toStdString());}
bool privateDirectory(QTemporaryDir& d,QString& error){
    if(!d.isValid()){error=QStringLiteral("Could not create private caption staging.");return false;}
#ifndef Q_OS_WIN
    if(!QFile::setPermissions(d.path(),QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner)){
        error=QStringLiteral("Could not protect caption staging.");return false;}
#endif
    return true;
}
bool regular(const QString& p){const QFileInfo info(p);return info.isFile()&&!info.isSymLink()&&info.isReadable();}
}
bool parseSrt(const QByteArray& bytes,qint64 duration,std::vector<CaptionCue>& cues,QString& error){
    error.clear();auto fail=[&]{error=QStringLiteral("Invalid SRT: require bounded UTF-8, sequential cues, plain nonempty text, valid ordered non-overlapping timestamps within duration.");return false;};
    if(bytes.isEmpty()||bytes.size()>maxCaptionBytes)return fail();
    QStringDecoder decoder(QStringDecoder::Utf8);QString data=decoder.decode(bytes);if(decoder.hasError())return fail();
    if(data.startsWith(QChar(0xfeff)))data.remove(0,1);
    data.replace("\r\n","\n");if(data.contains('\r')||data.contains(QChar(u'\0')))return fail();
    const auto blocks=data.trimmed().split(QRegularExpression("\\n[ \\t]*\\n+"),Qt::SkipEmptyParts);
    if(blocks.isEmpty()||blocks.size()>maxCaptionCues)return fail();
    std::vector<CaptionCue> parsed;parsed.reserve(std::size_t(blocks.size()));
    for(const auto& block:blocks){
        const auto lines=block.split('\n');if(lines.size()<3||lines[0]!=QString::number(qulonglong(parsed.size()+1)))return fail();
        const auto times=lines[1].split(" --> ");if(times.size()!=2)return fail();
        CaptionCue c;if(!timeValue(times[0],c.beginMs)||!timeValue(times[1],c.endMs))return fail();
        c.text=lines.mid(2).join('\n');parsed.push_back(std::move(c));
    }
    if(!validCues(parsed,duration))return fail();cues=std::move(parsed);return true;
}
QByteArray renderCaptions(const std::vector<CaptionCue>& cues,CaptionFormat format,int chapterSeconds,QString& error){
    error.clear();if(!validCues(cues,maxCaptionDurationMs)||(format==CaptionFormat::Chapters&&(chapterSeconds<15||chapterSeconds>600))){
        error=QStringLiteral("Invalid reviewed captions or chapter interval.");return {};}
    QString out;if(format==CaptionFormat::Vtt)out="WEBVTT\n\n";qint64 bucket=-1;int index=0;
    for(const auto& cue:cues){
        if(format==CaptionFormat::Chapters){
            const qint64 current=cue.beginMs/(qint64(chapterSeconds)*1000);
            if(current==bucket)continue;bucket=current;
            auto excerpt=cue.text.simplified();if(excerpt.size()>120)excerpt=excerpt.left(117)+"…";
            out+=timestamp(cue.beginMs,'.')+"  "+excerpt+"\n";
        }else{
            const QChar sep=format==CaptionFormat::Srt?QChar(','):QChar('.');
            if(format==CaptionFormat::Srt)out+=QString::number(++index)+"\n";
            out+=timestamp(cue.beginMs,sep)+" --> "+timestamp(cue.endMs,sep)+"\n";
            // WebVTT escapes markup; SRT retains the reviewed literal text.
            out+=(format==CaptionFormat::Vtt?cue.text.toHtmlEscaped():cue.text)+"\n\n";
        }
        if(out.size()>maxCaptionBytes){error=QStringLiteral("Caption export exceeds limit.");return {};}
    }
    auto bytes=out.toUtf8();if(bytes.size()>maxCaptionBytes){error=QStringLiteral("Caption export exceeds byte limit.");return {};}return bytes;
}
bool exportCaptionText(const QString& path,const QByteArray& bytes,QString& error){
    error.clear();const QFileInfo dest(path),parent(dest.absolutePath());
    const auto suffix=dest.suffix().toLower();
    if(bytes.isEmpty()||bytes.size()>maxCaptionBytes||!localPath(path)||dest.exists()||dest.isSymLink()||
       !parent.isDir()||parent.isSymLink()||(suffix!="srt"&&suffix!="vtt"&&suffix!="txt")){
        error=QStringLiteral("Choose a new local SRT, VTT or TXT path; existing files never replaced.");return false;}
    const auto directory=parent.canonicalFilePath(),finalPath=QDir(directory).filePath(dest.fileName());
    if(directory.isEmpty()||!localPath(directory)){error=QStringLiteral("Invalid destination directory.");return false;}
    for(const auto& existing:QDir(directory).entryList(QDir::AllEntries|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot))
        if(existing.compare(dest.fileName(),Qt::CaseInsensitive)==0){error=QStringLiteral("Destination already exists.");return false;}
    QTemporaryDir stage(QDir(directory).filePath(".capsnag-caption-XXXXXX"));if(!privateDirectory(stage,error))return false;
    const auto pending=stage.filePath("caption."+suffix);QSaveFile file(pending);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
#ifndef Q_OS_WIN
    if(!file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)){file.cancelWriting();error=QStringLiteral("Could not protect captions.");return false;}
#endif
    if(file.write(bytes)!=bytes.size()||!file.commit()||QFileInfo::exists(finalPath)||QFileInfo(finalPath).isSymLink()||!QFile::rename(pending,finalPath)){
        error=QStringLiteral("Could not publish new caption file; no existing file replaced.");return false;}
    return true;
}
bool validateCaptionTools(CaptionTools& tools,QString& error){
    if(!validateMediaTools(tools.media,error))return false;
    const QFileInfo exe(tools.whisper),model(tools.model);
    const auto ec=exe.canonicalFilePath(),mc=model.canonicalFilePath();
    static const QRegularExpression lang("\\A(?:auto|[a-z]{2,3})\\z");
    if(!localPath(tools.whisper)||!localPath(ec)||!exe.isFile()||!exe.isExecutable()||exe.isSymLink()||
       exe.completeBaseName().compare("whisper-cli",Qt::CaseInsensitive)!=0||
       !localPath(tools.model)||!localPath(mc)||!regular(tools.model)||model.size()<1024||model.size()>4LL*1024*1024*1024||!lang.match(tools.language).hasMatch()){
        error=QStringLiteral("Choose a trusted local whisper-cli, readable GGML model (1 KiB–4 GiB) and language code.");return false;}
    tools.whisper=ec;tools.model=mc;return true;
}
bool transcribeLocal(CaptionTools tools,const QString& source,std::vector<CaptionCue>& cues,qint64& duration,
                     QString& error,const MediaPulse& pulse){
    error.clear();if(!validateCaptionTools(tools,error))return false;
    QTemporaryDir stage(QDir(QDir::tempPath()).filePath("capsnag-caption-XXXXXX"));if(!privateDirectory(stage,error))return false;
    const auto wav=stage.filePath("audio.wav"),prefix=stage.filePath("captions"),srt=prefix+".srt";qint64 clipDuration=0;
    if(!prepareCaptionAudio(tools.media,source,wav,clipDuration,error,pulse))return false;
    if(pulse&&!pulse()){error=QStringLiteral("Transcription canceled.");return false;}
    QProcess child;child.setWorkingDirectory(stage.path());child.setProgram(tools.whisper);
    child.setArguments({"--model",tools.model,"--file",wav,"--language",tools.language,"--output-srt","--output-file",prefix,"--no-prints","--threads","4"});
    child.start(QIODevice::ReadOnly);if(!child.waitForStarted(3000)){error=QStringLiteral("Local transcription executable could not start.");return false;}
    QElapsedTimer timer;timer.start();qint64 outputBytes=0;
    while(true){
        child.waitForReadyRead(30);outputBytes+=child.readAllStandardOutput().size();outputBytes+=child.readAllStandardError().size();
        if(outputBytes>4LL*1024*1024||QFileInfo(srt).size()>maxCaptionBytes){error=QStringLiteral("Transcription exceeded output limits.");break;}
        if(pulse&&!pulse()){error=QStringLiteral("Transcription canceled.");break;}
        if(timer.elapsed()>20*60*1000){error=QStringLiteral("Transcription exceeded 20 minute deadline.");break;}
        if(child.state()==QProcess::NotRunning){
            if(child.exitStatus()!=QProcess::NormalExit||child.exitCode()!=0){error=QStringLiteral("Local transcription failed. Check model compatibility and the trusted CLI.");return false;}
            const QFileInfo info(srt);QFile f(srt);if(!regular(srt)||info.size()<=0||info.size()>maxCaptionBytes||!f.open(QIODevice::ReadOnly)){
                error=QStringLiteral("No bounded SRT was produced.");return false;}
            std::vector<CaptionCue> result;
            // A model can round the final cue beyond the normalized audio envelope;
            // strict rejection requires review rather than silent retiming.
            if(!parseSrt(f.read(maxCaptionBytes+1),clipDuration,result,error))return false;
            cues=std::move(result);duration=clipDuration;return true;
        }
    }
    child.kill();child.waitForFinished(3000);return false;
}
}
