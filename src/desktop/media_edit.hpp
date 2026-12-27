#pragma once
#include "core/media_plan.hpp"
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <functional>
namespace capsnag {
struct MediaTools {QString encoder,probe;};
struct MediaDetails {MediaInput input;QString videoCodec,audioCodec;int audioChannels=0,audioSampleRate=0;};
using MediaPulse=std::function<bool()>; // return false to cancel
bool validateMediaTools(MediaTools& tools,QString& error);
bool parseMediaProbe(const QByteArray& json,MediaDetails& details,QString& error);
bool inspectLocalMedia(const MediaTools& tools,const QString& path,bool audioOnly,MediaDetails& details,
                       QString& error,const MediaPulse& pulse={});
struct MediaSelection {
    MediaRequest settings; // input and output paths are produced by the guarded adapter
    QStringList files;
    QString narration;
};
// Prepare a private mono 16-bit PCM WAV in a fresh caller-owned directory.
bool prepareCaptionAudio(MediaTools tools,const QString& source,const QString& wav,qint64& durationMs,
                         QString& error,const MediaPulse& pulse={});
bool exportLocalMedia(MediaTools tools,const MediaSelection& selection,const QString& destination,
                      QString& error,const MediaPulse& pulse={});
}
