#include "desktop/recording_audio.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace capsnag {
bool validRecordingPcm(const QAudioFormat& f){
    return f.isValid()&&f.sampleRate()>=8000&&f.sampleRate()<=192000&&f.channelCount()>=1&&f.channelCount()<=2&&
        (f.sampleFormat()==QAudioFormat::UInt8||f.sampleFormat()==QAudioFormat::Int16||
         f.sampleFormat()==QAudioFormat::Int32||f.sampleFormat()==QAudioFormat::Float);
}
int pcmPeakPercent(const QByteArray& bytes,const QAudioFormat& f){
    if(!validRecordingPcm(f)||bytes.size()%f.bytesPerFrame())return 0;
    double peak=0;const int stride=f.bytesPerSample();
    for(qsizetype i=0;i<bytes.size();i+=stride){
        alignas(float) char sample[4]={};std::memcpy(sample,bytes.constData()+i,stride);
        const auto value=double(f.normalizedSampleValue(sample));
        if(std::isfinite(value))peak=std::max(peak,std::min(1.,std::abs(value)));
    }
    return int(std::round(peak*100));
}
QByteArray mutedPcm(const QByteArray& bytes,const QAudioFormat& f){
    if(!validRecordingPcm(f)||bytes.size()%f.bytesPerFrame())return {};
    return QByteArray(bytes.size(),f.sampleFormat()==QAudioFormat::UInt8?char(128):char(0));
}
bool RecordingPcmQueue::configure(const QAudioFormat& f){
    if(!validRecordingPcm(f))return false;
    format_=f;pending_.clear();capacity_=f.bytesForDuration(500000);chunk_=f.bytesForDuration(20000);
    return capacity_>0&&chunk_>0;
}
bool RecordingPcmQueue::append(const QByteArray& data){
    if(!capacity_||data.size()>capacity_-pending_.size())return false;
    pending_+=data;return true;
}
QByteArray RecordingPcmQueue::nextChunk() const {
    if(!capacity_||pending_.size()<chunk_)return {};
    return pending_.left(chunk_);
}
bool RecordingPcmQueue::consume(qsizetype bytes){
    if(!capacity_||bytes<=0||bytes>pending_.size()||bytes%format_.bytesPerFrame())return false;
    pending_.remove(0,bytes);return true;
}
}
