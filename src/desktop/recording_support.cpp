#include "desktop/recording_support.hpp"
#include "core/workspace.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>
#include <cmath>
namespace capsnag {
namespace {
QImage cameraPrivacy(const QImage& image,bool blur){
    if(!blur)return image;
    return image.scaled(QSize(24,24),Qt::KeepAspectRatio,Qt::SmoothTransformation)
                .scaled(image.size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
}
QRect fit(QSize source,QRect target){
    const QSize size=source.scaled(target.size(),Qt::KeepAspectRatio);
    return QRect(QPoint(target.x()+(target.width()-size.width())/2,target.y()+(target.height()-size.height())/2),size);
}
bool validSource(const QImage& image){return !image.isNull()&&acceptableDimensions(image.width(),image.height());}
bool inside(const QPoint& point,QSize size){return point.x()>=0&&point.y()>=0&&point.x()<size.width()&&point.y()<size.height();}
bool validCrop(const QRect& r,QSize size){
    return r.x()>=0&&r.y()>=0&&r.width()>0&&r.height()>0&&r.width()<=size.width()&&r.height()<=size.height()&&
           r.x()<=size.width()-r.width()&&r.y()<=size.height()-r.height();
}
const QRegularExpression pendingName(QStringLiteral("\\A[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}\\.mp4\\z"));
}
QImage composeRecordingFrame(const QImage& primary,const QImage& camera,const FrameOptions& o,
                             const std::vector<FrameMark>& marks,QString& error){
    error.clear();
    if(o.output.width()<16||o.output.height()<16||o.output.width()>1920||o.output.height()>1080||
       (o.output.width()%2)||(o.output.height()%2)||o.insetPercent<15||o.insetPercent>40||marks.size()>32||
       (o.shape!=InsetShape::Rectangle&&o.shape!=InsetShape::Rounded&&o.shape!=InsetShape::Oval)||
       (o.corner!=InsetCorner::TopLeft&&o.corner!=InsetCorner::TopRight&&o.corner!=InsetCorner::BottomLeft&&o.corner!=InsetCorner::BottomRight)||
       (o.cameraOnly?!validSource(camera):!validSource(primary))||
       (o.inset&&!o.cameraOnly&&!validSource(camera))){
        error=QStringLiteral("Invalid or unavailable recording frame/source/settings.");return {};
    }
    QImage source=o.cameraOnly?cameraPrivacy(camera,o.privacyBlur):primary;
    source.setDevicePixelRatio(1);
    const QRect crop=o.cameraOnly||o.crop.isNull()?source.rect():o.crop;
    if(!validCrop(crop,source.size())){error=QStringLiteral("Recording region is outside the current source.");return {};}
    for(const auto& mark:marks)if(!inside(mark.from,o.output)||!inside(mark.to,o.output)||mark.from==mark.to||
        !mark.color.isValid()||mark.width<1||mark.width>32){
        error=QStringLiteral("Invalid recording drawing.");return {};
    }
    QImage result(o.output,QImage::Format_RGBX8888);if(result.isNull()){error=QStringLiteral("Could not allocate video frame.");return {};}
    result.fill(Qt::black);
    QPainter p(&result);p.setRenderHint(QPainter::SmoothPixmapTransform);p.setRenderHint(QPainter::Antialiasing);
    const QRect dest=fit(crop.size(),result.rect());p.drawImage(dest,source,crop);
    if(!o.cameraOnly&&o.cursor!=QPoint(-1,-1)&&crop.contains(o.cursor)){
        const QPointF at(dest.x()+(o.cursor.x()-crop.x()+.5)*dest.width()/crop.width(),
            dest.y()+(o.cursor.y()-crop.y()+.5)*dest.height()/crop.height());
        p.save();p.setClipRect(dest);p.setPen(QPen(QColor(255,200,55,230),4));p.setBrush(QColor(255,200,55,55));p.drawEllipse(at,15,15);p.restore();
    }
    if(o.inset&&!o.cameraOnly){
        auto image=cameraPrivacy(camera,o.privacyBlur);image.setDevicePixelRatio(1);
        const int width=std::min(result.width()-4,std::max(2,result.width()*o.insetPercent/100));
        const int height=std::min(result.height()-4,std::max(2,width*3/4));
        const int margin=std::min({12,(result.width()-width)/2,(result.height()-height)/2});
        const int x=(o.corner==InsetCorner::TopLeft||o.corner==InsetCorner::BottomLeft)?margin:result.width()-width-margin;
        const int y=(o.corner==InsetCorner::TopLeft||o.corner==InsetCorner::TopRight)?margin:result.height()-height-margin;
        const QRect target(x,y,width,height);
        QPainterPath boundary;
        if(o.shape==InsetShape::Oval)boundary.addEllipse(target);
        else if(o.shape==InsetShape::Rounded)boundary.addRoundedRect(target,std::min(18,width/6),std::min(18,height/6));
        else boundary.addRect(target);
        p.save();p.setClipPath(boundary);p.fillRect(target,Qt::black);
        const QSize cover=image.size().scaled(target.size(),Qt::KeepAspectRatioByExpanding);
        const QRect coverRect(target.center().x()-cover.width()/2,target.center().y()-cover.height()/2,cover.width(),cover.height());
        p.drawImage(coverRect,image);p.restore();
        p.setPen(QPen(Qt::white,2));p.setBrush(Qt::NoBrush);p.drawPath(boundary);
    }
    for(const auto& mark:marks){
        p.setPen(QPen(mark.color,mark.width,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.drawLine(mark.from,mark.to);
        if(mark.arrow){
            const QPointF delta=QPointF(mark.to-mark.from);const double len=std::hypot(delta.x(),delta.y());
            const QPointF unit=delta/len,normal(-unit.y(),unit.x());const double head=std::min(len/2.,double(mark.width*3+10));
            p.drawLine(QPointF(mark.to),QPointF(mark.to)-unit*head+normal*head*.5);
            p.drawLine(QPointF(mark.to),QPointF(mark.to)-unit*head-normal*head*.5);
        }
    }
    p.end();return result;
}
bool RecordingState::authorize() noexcept {if(phase_!=RecordPhase::Idle)return false;phase_=RecordPhase::Authorizing;return true;}
bool RecordingState::prepare() noexcept {if(phase_!=RecordPhase::Authorizing)return false;phase_=RecordPhase::Preparing;return true;}
bool RecordingState::begin() noexcept {if(phase_!=RecordPhase::Preparing)return false;phase_=RecordPhase::Recording;return true;}
bool RecordingState::pause() noexcept {if(phase_!=RecordPhase::Recording)return false;phase_=RecordPhase::Paused;return true;}
bool RecordingState::resume() noexcept {if(phase_!=RecordPhase::Paused)return false;phase_=RecordPhase::Recording;return true;}
bool RecordingState::finalize() noexcept {
    if(phase_!=RecordPhase::Authorizing&&phase_!=RecordPhase::Preparing&&phase_!=RecordPhase::Recording&&phase_!=RecordPhase::Paused)return false;
    phase_=RecordPhase::Finalizing;return true;
}
bool RecordingState::finish(bool retainedFile) noexcept {if(phase_!=RecordPhase::Finalizing)return false;phase_=retainedFile?RecordPhase::Ready:RecordPhase::Idle;return true;}
bool RecordingState::reset() noexcept {if(phase_!=RecordPhase::Ready&&phase_!=RecordPhase::Idle)return false;phase_=RecordPhase::Idle;return true;}
bool RecordingState::busy() const noexcept {return phase_!=RecordPhase::Idle&&phase_!=RecordPhase::Ready;}
QString pendingRecordingRoot(){
    const auto base=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return base.isEmpty()?QString{}:QDir(base).filePath(QStringLiteral("pending-recordings"));
}
bool preparePendingRecordingRoot(const QString& root,QString& error){
    error.clear();const QFileInfo info(root);
    if(root.isEmpty()||!QDir::isAbsolutePath(root)||info.isSymLink()||(info.exists()&&!info.isDir())||!QDir().mkpath(root)){
        error=QStringLiteral("Private recording directory unavailable or linked.");return false;
    }
#ifndef Q_OS_WIN
    if(!QFile::setPermissions(root,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner)){
        error=QStringLiteral("Could not restrict recording directory permissions.");return false;
    }
#endif
    return true;
}
QString newPendingRecordingPath(const QString& root,QString& error){
    if(!preparePendingRecordingRoot(root,error))return {};
    const auto path=QDir(root).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces)+QStringLiteral(".mp4"));
    if(QFileInfo::exists(path)||QFileInfo(path).isSymLink()){error=QStringLiteral("Recording scratch name already exists.");return {};}
    return path;
}
bool validPendingRecordingPath(const QString& root,const QString& path){
    const QFileInfo folder(root),file(path);
    return QDir::isAbsolutePath(root)&&folder.isDir()&&!folder.isSymLink()&&QDir::isAbsolutePath(path)&&
        QDir::cleanPath(file.absolutePath())==QDir::cleanPath(folder.absoluteFilePath())&&
        pendingName.match(file.fileName()).hasMatch()&&file.isFile()&&!file.isSymLink()&&file.size()>0&&file.size()<=maxPendingBytes;
}
QStringList pendingRecordingPaths(const QString& root){
    QStringList found;const QFileInfo folder(root);
    if(!folder.isDir()||folder.isSymLink())return found;
    QDir dir(root);for(const auto& info:dir.entryInfoList({QStringLiteral("*.mp4")},QDir::Files|QDir::NoSymLinks,QDir::Time)){
        if(validPendingRecordingPath(root,info.absoluteFilePath()))found<<info.absoluteFilePath();
        if(found.size()>=1000)break;
    }return found;
}
bool copyPendingRecording(const QString& root,const QString& source,const QString& destination,QString& error){
    error.clear();const QFileInfo target(destination);
    if(!validPendingRecordingPath(root,source)||destination.isEmpty()||!target.isAbsolute()||
       target.suffix().compare(QStringLiteral("mp4"),Qt::CaseInsensitive)!=0||target.isSymLink()||target.exists()||
       QDir::cleanPath(target.absolutePath())==QDir::cleanPath(QFileInfo(root).absoluteFilePath())){
        error=QStringLiteral("Choose a new local MP4 outside the pending directory; linked or invalid source/destination refused.");return false;
    }
    QFile input(source);QSaveFile output(destination);output.setDirectWriteFallback(false);
    if(!input.open(QIODevice::ReadOnly)||!output.open(QIODevice::WriteOnly)){error=QStringLiteral("Could not open recording or destination.");return false;}
    const auto expected=input.size();qint64 total=0;
    while(!input.atEnd()){
        const auto bytes=input.read(1024*1024);
        if(bytes.isEmpty()||total+bytes.size()>expected||output.write(bytes)!=bytes.size()){
            output.cancelWriting();error=QStringLiteral("Could not copy complete recording.");return false;
        }
        total+=bytes.size();
    }
    if(total!=expected||input.size()!=expected||QFileInfo::exists(destination)||QFileInfo(destination).isSymLink()){
        output.cancelWriting();error=QStringLiteral("Recording or destination changed during copy.");return false;
    }
    if(!output.commit()){error=output.errorString();return false;}return true;
}
}
