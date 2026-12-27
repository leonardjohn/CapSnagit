#pragma once
#include <QColor>
#include <QImage>
#include <QRect>
#include <QStringList>
#include <vector>
namespace capsnag {
enum class InsetShape { Rectangle, Rounded, Oval };
enum class InsetCorner { TopLeft, TopRight, BottomLeft, BottomRight };
struct FrameOptions {
    QSize output{1280,720};
    QRect crop; // Null means entire primary frame.
    bool cameraOnly=false,inset=false,privacyBlur=false;
    InsetShape shape=InsetShape::Rectangle;
    InsetCorner corner=InsetCorner::BottomRight;
    int insetPercent=25;
    QPoint cursor{-1,-1};
};
struct FrameMark { QPoint from,to; QColor color{Qt::red}; int width=4; bool arrow=false; };
QImage composeRecordingFrame(const QImage& primary,const QImage& camera,const FrameOptions& options,
                             const std::vector<FrameMark>& marks,QString& error);
enum class RecordPhase { Idle, Authorizing, Preparing, Recording, Paused, Finalizing, Ready };
class RecordingState {
public:
    RecordPhase phase() const noexcept {return phase_;}
    bool authorize() noexcept;
    bool prepare() noexcept;
    bool begin() noexcept;
    bool pause() noexcept;
    bool resume() noexcept;
    bool finalize() noexcept;
    bool finish(bool retainedFile) noexcept;
    bool reset() noexcept;
    bool busy() const noexcept;
    bool acceptsFrames() const noexcept {return phase_==RecordPhase::Recording;}
private:
    RecordPhase phase_=RecordPhase::Idle;
};
constexpr qint64 maxPendingBytes=8LL*1024*1024*1024;
QString pendingRecordingRoot();
bool preparePendingRecordingRoot(const QString& root,QString& error);
QString newPendingRecordingPath(const QString& root,QString& error);
bool validPendingRecordingPath(const QString& root,const QString& path);
QStringList pendingRecordingPaths(const QString& root);
bool copyPendingRecording(const QString& root,const QString& source,const QString& destination,QString& error);
}
