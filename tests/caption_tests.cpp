#include "desktop/captions.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool value,const char* name){if(!value){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
static QByteArray read(const QString& path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};}
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);QString error;std::vector<CaptionCue> cues;
    const QByteArray raw="1\r\n00:00:00,000 --> 00:00:02,000\r\nFirst & <text>\r\nsecond line\r\n\r\n2\r\n00:01:01,100 --> 00:01:02,500\r\nNext synthetic cue\r\n";
    check(parseSrt(raw,63000,cues,error)&&cues.size()==2&&cues[1].beginMs==61100&&cues[0].text=="First & <text>\nsecond line","strict UTF-8 CRLF cue parse");
    const auto srt=renderCaptions(cues,CaptionFormat::Srt,60,error);
    std::vector<CaptionCue> again;
    check(!srt.isEmpty()&&parseSrt(srt,63000,again,error)&&again[0].text==cues[0].text&&again[1].endMs==62500,"SRT literal roundtrip");
    const auto vtt=renderCaptions(cues,CaptionFormat::Vtt,60,error);
    check(vtt.startsWith("WEBVTT\n\n")&&vtt.contains("00:00:00.000 --> 00:00:02.000")&&vtt.contains("First &amp; &lt;text&gt;"),"WebVTT timestamp and escape");
    const auto chapters=renderCaptions(cues,CaptionFormat::Chapters,60,error);
    check(chapters.contains("00:00:00.000  First & <text> second line")&&chapters.contains("00:01:01.100  Next synthetic cue"),"deterministic extractive chapter groups");
    auto bad=raw;bad.replace("00:01:01,100","00:00:01,100");
    check(!parseSrt(bad,63000,cues,error)&&cues.size()==2&&cues[1].beginMs==61100,"overlap rejected and previous state retained");
    check(!parseSrt(raw,62000,cues,error),"duration bound");
    bad=raw;bad.replace("00:00:02,000","00:60:02,000");check(!parseSrt(bad,63000,cues,error),"invalid minute");
    bad=raw;bad.replace("\r\n2\r\n","\r\n9\r\n");check(!parseSrt(bad,63000,cues,error),"nonsequential cues");
    bad=raw;bad.append(char(0xff));check(!parseSrt(bad,63000,cues,error),"invalid UTF-8");
    bad=raw;bad.append('\0');check(!parseSrt(bad,63000,cues,error),"NUL rejected");
    check(!parseSrt(QByteArray(maxCaptionBytes+1,'x'),63000,cues,error),"byte cap");
    bad="1\n00:00:00,000 --> 00:00:01,000\n"+QByteArray(maxCueChars+1,'x');check(!parseSrt(bad,63000,cues,error),"cue text cap");
    check(renderCaptions(cues,CaptionFormat::Chapters,1,error).isEmpty(),"invalid interval");
    QTemporaryDir dir;check(dir.isValid(),"temporary exports");
    const auto output=dir.filePath("reviewed.srt");
    check(exportCaptionText(output,srt,error)&&read(output)==srt,"fresh export exact bytes");
    check(!exportCaptionText(output,vtt,error)&&read(output)==srt,"existing destination not replaced");
    check(!exportCaptionText(dir.filePath("REVIEWED.SRT"),vtt,error),"case-insensitive collision refused");
    check(!exportCaptionText(dir.filePath("bad.exe"),srt,error),"invalid extension refused");
    check(exportCaptionText(dir.filePath("reviewed.vtt"),vtt,error)&&exportCaptionText(dir.filePath("chapters.txt"),chapters,error),"VTT and chapter text exports");
    return 0;
}
