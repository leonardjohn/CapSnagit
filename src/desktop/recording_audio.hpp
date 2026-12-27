#pragma once
#include <QAudioFormat>
#include <QByteArray>
namespace capsnag {
bool validRecordingPcm(const QAudioFormat& format);
int pcmPeakPercent(const QByteArray& bytes,const QAudioFormat& format);
QByteArray mutedPcm(const QByteArray& bytes,const QAudioFormat& format);
class RecordingPcmQueue {
public:
    bool configure(const QAudioFormat& format);
    bool append(const QByteArray& data);
    QByteArray nextChunk() const;
    bool consume(qsizetype bytes);
    void clear() {pending_.clear();}
    qsizetype size() const {return pending_.size();}
    qsizetype capacity() const {return capacity_;}
private:
    QAudioFormat format_;
    QByteArray pending_;
    qsizetype capacity_=0,chunk_=0;
};
}
