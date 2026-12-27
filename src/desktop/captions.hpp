#pragma once
#include "desktop/media_edit.hpp"
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <vector>
namespace capsnag {
constexpr qsizetype maxCaptionBytes=2*1024*1024;
constexpr int maxCaptionCues=5000,maxCueChars=2048;
struct CaptionCue {qint64 beginMs=0,endMs=0;QString text;};
enum class CaptionFormat {Srt,Vtt,Chapters};
bool parseSrt(const QByteArray& bytes,qint64 durationMs,std::vector<CaptionCue>& cues,QString& error);
QByteArray renderCaptions(const std::vector<CaptionCue>& cues,CaptionFormat format,int chapterSeconds,QString& error);
bool exportCaptionText(const QString& path,const QByteArray& bytes,QString& error);
struct CaptionTools {MediaTools media;QString whisper,model,language="auto";};
bool validateCaptionTools(CaptionTools& tools,QString& error);
bool transcribeLocal(CaptionTools tools,const QString& source,std::vector<CaptionCue>& cues,qint64& durationMs,
                     QString& error,const MediaPulse& pulse={});
}
