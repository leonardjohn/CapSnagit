#pragma once
#include "core/media_plan.hpp"
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <functional>
namespace capsnag {
struct MediaTools {QString encoder,probe;};
struct MediaDetails {MediaInput input;QString videoCodec,audioCodec;};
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
bool exportLocalMedia(MediaTools tools,const MediaSelection& selection,const QString& destination,
                      QString& error,const MediaPulse& pulse={});
}
