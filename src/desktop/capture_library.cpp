#include "desktop/capture_library.hpp"
#include "desktop/image_document.hpp"
#include "desktop/image_storage.hpp"
#include <algorithm>
#include <limits>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>
#include <QtEndian>
#include <utility>
namespace capsnag {
namespace {
QString extension(LibraryKind kind){
    switch(kind){case LibraryKind::Image:return ".png";case LibraryKind::Project:return ".capsnap";case LibraryKind::Recording:return ".mp4";}return {};
}
bool validKind(int kind){return kind>=0&&kind<=2;}
bool regular(const QString& path){const QFileInfo info(path);return info.isFile()&&!info.isSymLink()&&info.isReadable();}
bool protect(const QString& path,bool directory){
#ifndef Q_OS_WIN
    auto flags=QFileDevice::ReadOwner|QFileDevice::WriteOwner;if(directory)flags|=QFileDevice::ExeOwner;
    return QFile::setPermissions(path,flags);
#else
    Q_UNUSED(path);Q_UNUSED(directory);return true;
#endif
}
bool boundedText(const QString& text,int limit){return text.size()<=limit&&!text.contains(QChar(u'\0'))&&!text.contains('\r')&&!text.contains('\n');}
}
CaptureLibrary::CaptureLibrary(QString root):root_(std::move(root)),connection_(QUuid::createUuid().toString(QUuid::WithoutBraces)){}
CaptureLibrary::~CaptureLibrary(){
    if(db_.isValid()){db_.close();db_=QSqlDatabase();QSqlDatabase::removeDatabase(connection_);}
}
bool CaptureLibrary::validId(const QString& id) const {
    static const QRegularExpression re(QStringLiteral("^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$"));
    return re.match(id).hasMatch();
}
bool CaptureLibrary::metadataValid(const QString& title,const QString& tags,QString& error) const{
    if(title.trimmed().isEmpty()||!boundedText(title,160)||!boundedText(tags,512)){error=QStringLiteral("Title must be 1–160 characters; tags at most 512 single-line characters.");return false;}
    return true;
}
bool CaptureLibrary::verifyDirectories(QString& error) const{
    QDir root(root_);
    for(const auto& path:{root_,root.filePath("media"),root.filePath("pending-purge")}){
        const QFileInfo info(path);
        if(!info.isDir()||info.isSymLink()){error=QStringLiteral("Library directory missing or linked.");return false;}
    }
    return true;
}
bool CaptureLibrary::open(QString& error){
    error.clear();if(db_.isOpen())return true;
    if(root_.isEmpty()||!QDir::isAbsolutePath(root_)){error=QStringLiteral("No absolute local library directory.");return false;}
    QDir root(root_);const auto media=root.filePath("media"),pending=root.filePath("pending-purge"),file=root.filePath("catalog.sqlite"),lockPath=root.filePath("catalog.lock");
    for(const auto& path:{root_,media,pending,file,lockPath})if(QFileInfo(path).isSymLink()){error=QStringLiteral("Library links are not supported.");return false;}
    if((QFileInfo(file).exists()&&!QFileInfo(file).isFile())||(QFileInfo(lockPath).exists()&&!QFileInfo(lockPath).isFile())||
       !root.mkpath("media")||!root.mkpath("pending-purge")||!verifyDirectories(error)){
        if(error.isEmpty())error=QStringLiteral("Cannot create library directories.");return false;
    }
    if(!protect(root_,true)||!protect(media,true)||!protect(pending,true)){error=QStringLiteral("Could not protect local library directories.");return false;}
    auto candidateLock=std::make_unique<QLockFile>(lockPath);candidateLock->setStaleLockTime(0);
    if(!candidateLock->tryLock(0)){error=QStringLiteral("Library is open in another CapSnagit instance, or its lock is unavailable.");return false;}
    if(!QSqlDatabase::isDriverAvailable("QSQLITE")){error=QStringLiteral("SQLite driver missing from this build.");return false;}
    db_=QSqlDatabase::addDatabase("QSQLITE",connection_);db_.setDatabaseName(file);db_.setConnectOptions("QSQLITE_BUSY_TIMEOUT=5000");
    if(!db_.open()){error=db_.lastError().text();return false;}
    if(!protect(file,false)){error=QStringLiteral("Could not protect local catalog.");db_.close();return false;}
    QSqlQuery version(db_);
    if(!version.exec("PRAGMA user_version")||!version.next()){error=version.lastError().text();db_.close();return false;}
    const int v=version.value(0).toInt();version.finish();
    if(v<0||v>3){error=QStringLiteral("Unsupported library schema version.");db_.close();return false;}
    if(v<3){
        if(!db_.transaction()){error=db_.lastError().text();db_.close();return false;}
        QSqlQuery q(db_);bool ok=true;
        if(v==0)ok=q.exec("CREATE TABLE captures(id TEXT PRIMARY KEY,title TEXT NOT NULL,tags TEXT NOT NULL,created_utc TEXT NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,favorite INTEGER NOT NULL DEFAULT 0,trashed INTEGER NOT NULL DEFAULT 0,ocr_text TEXT NOT NULL DEFAULT '',kind INTEGER NOT NULL DEFAULT 0,source_label TEXT NOT NULL DEFAULT '',collection TEXT NOT NULL DEFAULT '')");
        else{
            if(v==1)ok=q.exec("ALTER TABLE captures ADD COLUMN ocr_text TEXT NOT NULL DEFAULT ''");
            ok=ok&&q.exec("ALTER TABLE captures ADD COLUMN kind INTEGER NOT NULL DEFAULT 0")&&
                q.exec("ALTER TABLE captures ADD COLUMN source_label TEXT NOT NULL DEFAULT ''")&&q.exec("ALTER TABLE captures ADD COLUMN collection TEXT NOT NULL DEFAULT ''");
        }
        if(!ok||!q.exec("PRAGMA user_version=3")||!db_.commit()){
            error=q.lastError().text();if(error.isEmpty())error=db_.lastError().text();db_.rollback();db_.close();return false;
        }
    }
    QSqlQuery check(db_);
    if(!check.exec("SELECT id,title,tags,created_utc,width,height,favorite,trashed,ocr_text,kind,source_label,collection FROM captures LIMIT 0")){
        error=QStringLiteral("Invalid local library schema.");db_.close();return false;
    }
    lock_=std::move(candidateLock);return true;
}
QString CaptureLibrary::ownedPath(const QString& id,LibraryKind kind,bool pending) const{
    return QDir(root_).filePath((pending?QStringLiteral("pending-purge/"):QStringLiteral("media/"))+id+extension(kind));
}
bool CaptureLibrary::usage(LibraryUsage& usageResult,QString& error) const{
    error.clear();if(!db_.isOpen()||!verifyDirectories(error)){if(error.isEmpty())error=QStringLiteral("Library not open.");return false;}
    QSqlQuery q(db_);if(!q.exec("SELECT id,kind FROM captures")){error=q.lastError().text();return false;}
    QSet<QString> owned;LibraryUsage result;
    while(q.next()){
        const auto id=q.value(0).toString();const int kind=q.value(1).toInt();
        if(!validId(id)||!validKind(kind)||owned.size()>=libraryFileLimit){error=QStringLiteral("Invalid or excessive catalog entries.");return false;}
        const auto name=id+extension(LibraryKind(kind));owned.insert(name);++result.catalogRows;
        if(!regular(ownedPath(id,LibraryKind(kind))))++result.missing;
    }
    for(bool pending:{false,true}){
        QDirIterator it(QDir(root_).filePath(pending?"pending-purge":"media"),QDir::AllEntries|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot);
        int scanned=0;
        while(it.hasNext()){
            it.next();if(++scanned>libraryFileLimit){error=QStringLiteral("Library directory exceeds file-count scan limit.");return false;}
            const auto info=it.fileInfo();const QString name=info.fileName();const auto id=info.completeBaseName();const auto ext=info.suffix();
            if(!info.isFile()||info.isSymLink()||!validId(id)||(ext!="png"&&ext!="capsnap"&&ext!="mp4")){++result.unrecognized;continue;}
            if(info.size()<0||info.size()>std::numeric_limits<qint64>::max()-result.bytes){error=QStringLiteral("Invalid media storage size.");return false;}
            ++result.files;result.bytes+=info.size();
            if(pending)++result.pending;
            else if(!owned.contains(name))++result.orphans;
        }
    }
    usageResult=result;return true;
}
bool CaptureLibrary::canAdd(qint64 extra,QString& error) const{
    LibraryUsage u;if(!usage(u,error))return false;
    if(extra<0||u.unrecognized||u.files>=libraryFileLimit||u.catalogRows>=libraryFileLimit||u.bytes>libraryByteLimit||extra>libraryByteLimit-u.bytes){
        error=QStringLiteral("Library storage limit reached or unrecognized entries present. Review storage and trash; nothing was automatically removed.");return false;
    }return true;
}
bool CaptureLibrary::insertMedia(const QString& id,LibraryKind kind,const QString& title,const QString& tags,QSize size,const QString& text,QString& error){
    const auto path=ownedPath(id,kind);
    LibraryUsage u;
    if(!regular(path)||!protect(path,false)||!usage(u,error)||u.bytes>libraryByteLimit||u.files>libraryFileLimit||u.unrecognized){
        if(error.isEmpty())error=QStringLiteral("New media could not be protected or exceeds library limits.");
        if(regular(path)&&!QFile::remove(path))error+=QStringLiteral(" New orphan file retained for review.");
        return false;
    }
    QSqlQuery q(db_);q.prepare("INSERT INTO captures(id,title,tags,created_utc,width,height,ocr_text,kind) VALUES(?,?,?,?,?,?,?,?)");
    q.addBindValue(id);q.addBindValue(title.trimmed());q.addBindValue(tags.trimmed().isEmpty()?QStringLiteral(""):tags.trimmed());q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    q.addBindValue(size.width());q.addBindValue(size.height());q.addBindValue(text.trimmed().isEmpty()?QStringLiteral(""):text);q.addBindValue(int(kind));
    if(!q.exec()){error=QStringLiteral("Could not insert local capture metadata.");if(regular(path)&&!QFile::remove(path))error+=QStringLiteral(" New orphan file retained for review.");return false;}
    return true;
}
bool CaptureLibrary::add(const QImage& image,const QString& title,const QString& tags,QString& id,QString& error,const QString& reviewedOcrText){
    error.clear();id.clear();
    if(!metadataValid(title,tags,error)||image.isNull()||!acceptableDimensions(image.width(),image.height())){if(error.isEmpty())error=QStringLiteral("Invalid image.");return false;}
    if(reviewedOcrText.size()>65536||reviewedOcrText.contains(QChar(u'\0'))){error=QStringLiteral("Invalid or excessive reviewed OCR index.");return false;}
    if(!canAdd(0,error))return false;
    const auto newId=QUuid::createUuid().toString(QUuid::WithoutBraces);const auto path=ownedPath(newId,LibraryKind::Image);
    ImageDocument doc;if(!doc.setImage(image,error)||!doc.exportPng(path,false,error))return false;
    if(QFileInfo(path).size()>256LL*1024*1024){QFile::remove(path);error=QStringLiteral("Encoded image exceeds library size limit.");return false;}
    if(!insertMedia(newId,LibraryKind::Image,title,tags,image.size(),reviewedOcrText,error))return false;
    id=newId;return true;
}
bool CaptureLibrary::addProject(const ImageDocument& document,const QString& title,const QString& tags,QString& id,QString& error){
    error.clear();id.clear();
    if(!metadataValid(title,tags,error)||!canAdd(0,error))return false;
    const auto next=QUuid::createUuid().toString(QUuid::WithoutBraces);
    if(!document.saveProject(ownedPath(next,LibraryKind::Project),false,error)||!insertMedia(next,LibraryKind::Project,title,tags,document.image().size(),{},error))return false;
    id=next;return true;
}
bool CaptureLibrary::addRecording(const QString& source,const QString& title,const QString& tags,QString& id,QString& error,const std::function<bool(qint64,qint64)>& progress){
    error.clear();id.clear();if(!metadataValid(title,tags,error))return false;
    const QFileInfo info(source);
    constexpr qint64 maxRecording=8LL*1024*1024*1024;
    if(!regular(source)||info.suffix().compare("mp4",Qt::CaseInsensitive)!=0||info.size()<16||info.size()>maxRecording){
        error=QStringLiteral("Choose a readable local MP4 file up to 8 GiB.");return false;
    }
    if(!canAdd(info.size(),error))return false;
    QFile in(source);if(!in.open(QIODevice::ReadOnly)){error=in.errorString();return false;}
    const auto header=in.read(16);
    if(header.size()!=16||header.mid(4,4)!="ftyp"||qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(header.constData()))<16||
       qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(header.constData()))>quint64(info.size())||!in.seek(0)){
        error=QStringLiteral("MP4 file-type header is missing or malformed; playback is not certified.");return false;
    }
    const auto next=QUuid::createUuid().toString(QUuid::WithoutBraces);const auto path=ownedPath(next,LibraryKind::Recording);
    if(QFileInfo::exists(path)||QFileInfo(path).isSymLink()){error=QStringLiteral("Media identifier collision.");return false;}
    QSaveFile out(path);out.setDirectWriteFallback(false);if(!out.open(QIODevice::WriteOnly)){error=out.errorString();return false;}
#ifndef Q_OS_WIN
    if(!out.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)){out.cancelWriting();error=QStringLiteral("Could not protect recording copy.");return false;}
#endif
    qint64 total=0;while(!in.atEnd()){
        if(progress&&!progress(total,info.size())){out.cancelWriting();error=QStringLiteral("Recording import canceled; no catalog entry added.");return false;}
        const auto chunk=in.read(1024*1024);if(chunk.isEmpty()||total+chunk.size()>info.size()||out.write(chunk)!=chunk.size()){
            out.cancelWriting();error=QStringLiteral("Recording changed or copy failed.");return false;}
        total+=chunk.size();
    }
    if(progress&&!progress(total,info.size())){out.cancelWriting();error=QStringLiteral("Recording import canceled.");return false;}
    if(total!=info.size()||in.size()!=info.size()||!out.commit()){error=QStringLiteral("Recording changed or copy could not be committed.");return false;}
    if(!insertMedia(next,LibraryKind::Recording,title,tags,QSize(0,0),{},error))return false;id=next;return true;
}
QList<LibraryEntry> CaptureLibrary::entries(const QString& search,bool favoritesOnly,bool trash,QString& error,bool searchOcr,LibrarySort sort,LibraryGroup group) const{
    error.clear();QList<LibraryEntry> result;if(!db_.isOpen()){error=QStringLiteral("Library not open.");return result;}
    QString order;
    switch(sort){case LibrarySort::Newest:order="created_utc DESC,id DESC";break;case LibrarySort::Oldest:order="created_utc ASC,id ASC";break;
        case LibrarySort::Title:order="title COLLATE NOCASE ASC,id ASC";break;case LibrarySort::Pixels:order="(width*height) DESC,id DESC";break;}
    switch(group){
        case LibraryGroup::None:case LibraryGroup::Collection:case LibraryGroup::Source:break;
        default:error=QStringLiteral("Unknown library grouping.");return {};
    }
    if(order.isEmpty()){error=QStringLiteral("Unknown sort order.");return {};}
    QSqlQuery q(db_);
    q.prepare("SELECT id,title,tags,created_utc,width,height,favorite,trashed,length(ocr_text)>0,CASE WHEN ?=1 THEN ocr_text ELSE '' END,kind,source_label,collection FROM captures WHERE trashed=? AND (?=0 OR favorite=1) ORDER BY "+order+" LIMIT 10001");
    q.addBindValue(searchOcr?1:0);q.addBindValue(trash?1:0);q.addBindValue(favoritesOnly?1:0);
    if(!q.exec()){error=q.lastError().text();return result;}
    const auto term=search.trimmed();int scanned=0;
    while(q.next()){
        LibraryEntry e{q.value(0).toString(),q.value(1).toString(),q.value(2).toString(),q.value(3).toString(),q.value(4).toInt(),q.value(5).toInt(),q.value(6).toBool(),q.value(7).toBool(),q.value(8).toBool()};
        const auto kind=q.value(10).toInt();e.kind=LibraryKind(kind);e.sourceLabel=q.value(11).toString();e.collection=q.value(12).toString();
        if(!validId(e.id)||!validKind(kind)||++scanned>libraryFileLimit){error=QStringLiteral("Invalid or excessive catalog entries.");return {};}
        if(term.isEmpty()||(e.title+" "+e.tags+" "+e.createdUtc+" "+e.sourceLabel+" "+e.collection).contains(term,Qt::CaseInsensitive)||
           (searchOcr&&q.value(9).toString().contains(term,Qt::CaseInsensitive)))result<<e;
        if(result.size()>=1000)break;
    }
    if(group!=LibraryGroup::None){
        const auto label=[&](const LibraryEntry& entry)->const QString&{
            return group==LibraryGroup::Collection?entry.collection:entry.sourceLabel;
        };
        std::stable_sort(result.begin(),result.end(),[&](const LibraryEntry& left,const LibraryEntry& right){
            const auto& a=label(left);const auto& b=label(right);
            if(a.isEmpty()!=b.isEmpty())return !a.isEmpty();
            return QString::compare(a,b,Qt::CaseInsensitive)<0;
        });
    }
    return result;
}
bool CaptureLibrary::update(const QString& id,const QString& title,const QString& tags,bool favorite,QString& error){
    error.clear();if(!db_.isOpen()||!validId(id)){error=QStringLiteral("Invalid catalog entry.");return false;}
    if(!metadataValid(title,tags,error))return false;
    QSqlQuery q(db_);q.prepare("UPDATE captures SET title=?,tags=?,favorite=? WHERE id=?");
    q.addBindValue(title.trimmed());q.addBindValue(tags.trimmed().isEmpty()?QStringLiteral(""):tags.trimmed());q.addBindValue(favorite?1:0);q.addBindValue(id);
    if(!q.exec()||q.numRowsAffected()!=1){error=QStringLiteral("Could not update catalog entry.");return false;}return true;
}
bool CaptureLibrary::setGrouping(const QString& id,const QString& sourceLabel,const QString& collection,QString& error){
    error.clear();if(!db_.isOpen()||!validId(id)||!boundedText(sourceLabel,160)||!boundedText(collection,100)){error=QStringLiteral("Invalid source label or collection.");return false;}
    QSqlQuery q(db_);q.prepare("UPDATE captures SET source_label=?,collection=? WHERE id=?");
    q.addBindValue(sourceLabel.trimmed().isEmpty()?QStringLiteral(""):sourceLabel.trimmed());q.addBindValue(collection.trimmed().isEmpty()?QStringLiteral(""):collection.trimmed());q.addBindValue(id);
    if(!q.exec()||q.numRowsAffected()!=1){error=QStringLiteral("Could not update collection.");return false;}return true;
}
bool CaptureLibrary::clearOcrText(const QString& id,QString& error){
    error.clear();if(!db_.isOpen()||!validId(id)){error=QStringLiteral("Invalid catalog entry.");return false;}
    QSqlQuery q(db_);q.prepare("UPDATE captures SET ocr_text='' WHERE id=?");q.addBindValue(id);
    if(!q.exec()||q.numRowsAffected()!=1){error=QStringLiteral("Could not clear OCR index.");return false;}return true;
}
bool CaptureLibrary::clearAllOcrText(QString& error){
    error.clear();if(!db_.isOpen()){error=QStringLiteral("Library not open.");return false;}
    QSqlQuery q(db_);if(!q.exec("UPDATE captures SET ocr_text='' WHERE length(ocr_text)>0")){error=QStringLiteral("Could not clear OCR index.");return false;}return true;
}
bool CaptureLibrary::setTrashed(const QString& id,bool trash,QString& error){
    error.clear();if(!db_.isOpen()||!validId(id)){error=QStringLiteral("Invalid catalog entry.");return false;}
    QSqlQuery q(db_);q.prepare("UPDATE captures SET trashed=? WHERE id=?");q.addBindValue(trash?1:0);q.addBindValue(id);
    if(!q.exec()||q.numRowsAffected()!=1){error=QStringLiteral("Could not update trash state.");return false;}return true;
}
bool CaptureLibrary::entryKind(const QString& id,LibraryKind& kind,bool& trashed,QString& error) const{
    error.clear();if(!db_.isOpen()||!validId(id)||!verifyDirectories(error)){if(error.isEmpty())error=QStringLiteral("Invalid media identifier.");return false;}
    QSqlQuery q(db_);q.prepare("SELECT kind,trashed FROM captures WHERE id=?");q.addBindValue(id);
    if(!q.exec()||!q.next()||!validKind(q.value(0).toInt())){error=QStringLiteral("Catalog entry missing or invalid.");return false;}
    kind=LibraryKind(q.value(0).toInt());trashed=q.value(1).toBool();return true;
}
QString CaptureLibrary::mediaPath(const QString& id,QString& error) const{
    LibraryKind kind;bool trash;if(!entryKind(id,kind,trash,error))return {};
    if(trash){error=QStringLiteral("Capture is in trash.");return {};}
    const auto path=ownedPath(id,kind);
    if(!regular(path)){error=QStringLiteral("Local media file missing or linked.");return {};}
    return path;
}
QString CaptureLibrary::imagePath(const QString& id,QString& error) const{
    const auto path=mediaPath(id,error);
    if(!path.isEmpty()&&QFileInfo(path).suffix()!="png"){error=QStringLiteral("Entry is not an image snapshot.");return {};}
    return path;
}
QImage CaptureLibrary::thumbnail(const QString& id,QString& error) const{
    const auto path=imagePath(id,error);if(path.isEmpty())return {};
    QImageReader::setAllocationLimit(256);QImageReader reader(path,"png");reader.setAutoDetectImageFormat(false);const auto size=reader.size();
    if(!acceptableDimensions(size.width(),size.height())){error=QStringLiteral("Invalid thumbnail image dimensions.");return {};}
    auto scaled=size;scaled.scale(240,160,Qt::KeepAspectRatio);reader.setScaledSize(scaled.expandedTo(QSize(1,1)));auto thumbnail=reader.read();
    if(thumbnail.isNull()||thumbnail.width()>240||thumbnail.height()>160){error=QStringLiteral("Could not read preview.");return {};}
    return thumbnail;
}
QImage CaptureLibrary::projectPreview(const QString& id,QString& error) const{
    LibraryKind kind;bool trash;
    if(!entryKind(id,kind,trash,error))return {};
    if(kind!=LibraryKind::Project||trash){
        error=QStringLiteral("Choose an active editable project to preview.");return {};
    }
    const auto path=ownedPath(id,kind);
    const QFileInfo info(path);
    // Preview has a narrower encoded-size limit than ordinary explicit project open.
    constexpr qint64 previewFileLimit=64LL*1024*1024;
    if(!regular(path)||info.size()<=0||info.size()>previewFileLimit){
        error=QStringLiteral("Project preview unavailable: missing, linked or larger than 64 MiB. Use Open capture for a large trusted project.");return {};
    }
    ImageDocument isolated;
    if(!isolated.openProject(path,error))return {};
    const auto& rendered=isolated.image();
    if(!validRasterStorage(rendered)){error=QStringLiteral("Invalid rendered project preview.");return {};}
    auto size=rendered.size();
    if(size.width()>240||size.height()>160)size.scale(240,160,Qt::KeepAspectRatio);
    size=size.expandedTo(QSize(1,1));
    QImage preview(size,QImage::Format_ARGB32_Premultiplied);
    if(preview.isNull()){error=QStringLiteral("Could not allocate project preview.");return {};}
    preview.fill(Qt::transparent);
    QPainter painter(&preview);
    if(!painter.isActive()){error=QStringLiteral("Could not prepare project preview.");return {};}
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.setRenderHint(QPainter::SmoothPixmapTransform,true);
    painter.drawImage(preview.rect(),rendered,rendered.rect());
    if(!painter.end()){error=QStringLiteral("Could not finalize project preview.");return {};}
    return preview;
}
bool CaptureLibrary::purgeTrashed(const QString& id,QString& error){
    LibraryKind kind;bool trash;if(!entryKind(id,kind,trash,error))return false;
    if(!trash){error=QStringLiteral("Only entries in trash may be purged.");return false;}
    const auto path=ownedPath(id,kind),pending=ownedPath(id,kind,true);
    if(!regular(path)||QFileInfo::exists(pending)||QFileInfo(pending).isSymLink()||!QFile::rename(path,pending)){
        error=QStringLiteral("Could not stage selected trash file; nothing was intentionally deleted.");return false;
    }
    const auto restore=[&]{if(!QFile::rename(pending,path))error+=QStringLiteral(" Pending file retained; use recovery.");};
    if(!db_.transaction()){error=db_.lastError().text();restore();return false;}
    QSqlQuery q(db_);q.prepare("DELETE FROM captures WHERE id=? AND trashed=1");q.addBindValue(id);
    if(!q.exec()||q.numRowsAffected()!=1||!db_.commit()){error=QStringLiteral("Could not delete catalog row.");db_.rollback();restore();return false;}
    if(!regular(pending)||!QFile::remove(pending)){error=QStringLiteral("Catalog row removed, but staged media remains in pending-purge for manual review. Not securely erased.");return false;}
    return true;
}
bool CaptureLibrary::recoverPending(int& recovered,QString& error){
    recovered=0;error.clear();if(!db_.isOpen()||!verifyDirectories(error)){if(error.isEmpty())error=QStringLiteral("Library not open.");return false;}
    QSqlQuery q(db_);if(!q.exec("SELECT id,kind FROM captures")){error=q.lastError().text();return false;}
    int count=0;
    while(q.next()){
        const QString id=q.value(0).toString();const int k=q.value(1).toInt();
        if(!validId(id)||!validKind(k)||++count>libraryFileLimit){error=QStringLiteral("Invalid catalog row during recovery.");return false;}
        const auto path=ownedPath(id,LibraryKind(k)),pending=ownedPath(id,LibraryKind(k),true);
        if(!regular(pending))continue;
        if(QFileInfo::exists(path)||QFileInfo(path).isSymLink())continue;
        if(!QFile::rename(pending,path)){error=QStringLiteral("Could not recover a staged file; it was retained.");return false;}
        ++recovered;
    }return true;
}
}
