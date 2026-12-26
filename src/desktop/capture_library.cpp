#include "desktop/capture_library.hpp"
#include "desktop/image_document.hpp"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>
#include <utility>
namespace capsnag {
CaptureLibrary::CaptureLibrary(QString root):root_(std::move(root)),connection_(QUuid::createUuid().toString(QUuid::WithoutBraces)){}
CaptureLibrary::~CaptureLibrary(){
    if(db_.isValid()){db_.close();db_=QSqlDatabase();QSqlDatabase::removeDatabase(connection_);}
}
bool CaptureLibrary::validId(const QString& id) const {
    static const QRegularExpression re(QStringLiteral("^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$"));
    return re.match(id).hasMatch();
}
bool CaptureLibrary::metadataValid(const QString& title,const QString& tags,QString& error) const{
    if(title.trimmed().isEmpty()||title.size()>160||tags.size()>512){error=QStringLiteral("Title must be 1–160 characters; tags at most 512 characters.");return false;}
    return true;
}
bool CaptureLibrary::open(QString& error){
    error.clear();if(db_.isOpen())return true;
    if(root_.isEmpty()||!QDir::isAbsolutePath(root_)){error=QStringLiteral("No absolute local library directory.");return false;}
    QDir root(root_);const auto media=root.filePath(QStringLiteral("media"));const auto file=root.filePath(QStringLiteral("catalog.sqlite"));
    if(QFileInfo(root_).isSymLink()||QFileInfo(media).isSymLink()||QFileInfo(file).isSymLink()){
        error=QStringLiteral("Library links are not supported.");return false;
    }
    if(!root.mkpath(QStringLiteral("media"))){error=QStringLiteral("Cannot create library directory.");return false;}
#ifndef Q_OS_WIN
    QFile::setPermissions(root_,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner);
    QFile::setPermissions(media,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner);
#endif
    if(!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))){error=QStringLiteral("SQLite driver missing from this build.");return false;}
    db_=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection_);db_.setDatabaseName(file);db_.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    if(!db_.open()){error=db_.lastError().text();return false;}
#ifndef Q_OS_WIN
    QFile::setPermissions(file,QFileDevice::ReadOwner|QFileDevice::WriteOwner);
#endif
    QSqlQuery version(db_);
    if(!version.exec(QStringLiteral("PRAGMA user_version"))||!version.next()){
        error=version.lastError().text();db_.close();return false;
    }
    int v=version.value(0).toInt();version.finish();
    if(v==1)return true;
    if(v!=0){error=QStringLiteral("Unsupported library schema version.");db_.close();return false;}
    if(!db_.transaction()){error=db_.lastError().text();db_.close();return false;}
    QSqlQuery create(db_);
    if(!create.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS captures(id TEXT PRIMARY KEY,title TEXT NOT NULL,tags TEXT NOT NULL,created_utc TEXT NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,favorite INTEGER NOT NULL DEFAULT 0,trashed INTEGER NOT NULL DEFAULT 0)"))||
       !create.exec(QStringLiteral("PRAGMA user_version=1"))||!db_.commit()){
        error=create.lastError().text();if(error.isEmpty())error=db_.lastError().text();db_.rollback();db_.close();return false;
    }
    return true;
}
bool CaptureLibrary::add(const QImage& image,const QString& title,const QString& tags,QString& id,QString& error){
    error.clear();id.clear();if(!db_.isOpen()){error=QStringLiteral("Library not open.");return false;}
    if(!metadataValid(title,tags,error)||image.isNull()||!acceptableDimensions(image.width(),image.height())){
        if(error.isEmpty())error=QStringLiteral("Invalid image.");return false;
    }
    const auto newId=QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto file=QDir(root_).filePath(QStringLiteral("media/")+newId+QStringLiteral(".png"));
    if(QFileInfo(QDir(root_).filePath(QStringLiteral("media"))).isSymLink()){
        error=QStringLiteral("Linked media directory is not allowed.");return false;
    }
    ImageDocument doc;
    if(!doc.setImage(image,error)||!doc.exportPng(file,false,error))return false;
#ifndef Q_OS_WIN
    QFile::setPermissions(file,QFileDevice::ReadOwner|QFileDevice::WriteOwner);
#endif
    if(QFileInfo(file).size()>256LL*1024*1024){QFile::remove(file);error=QStringLiteral("Encoded image exceeds library size limit.");return false;}
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("INSERT INTO captures(id,title,tags,created_utc,width,height) VALUES(?,?,?,?,?,?)"));
    q.addBindValue(newId);q.addBindValue(title.trimmed());q.addBindValue(tags.trimmed().isEmpty()?QStringLiteral(""):tags.trimmed());q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));
    q.addBindValue(image.width());q.addBindValue(image.height());
    if(!q.exec()){QFile::remove(file);error=q.lastError().text();return false;}
    id=newId;return true;
}
QList<LibraryEntry> CaptureLibrary::entries(const QString& search,bool favoritesOnly,bool trash,QString& error) const{
    error.clear();QList<LibraryEntry> result;if(!db_.isOpen()){error=QStringLiteral("Library not open.");return result;}
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("SELECT id,title,tags,created_utc,width,height,favorite,trashed FROM captures WHERE trashed=? AND (?=0 OR favorite=1) ORDER BY created_utc DESC,id DESC"));
    q.addBindValue(trash?1:0);q.addBindValue(favoritesOnly?1:0);
    if(!q.exec()){error=q.lastError().text();return result;}
    while(q.next()){
        LibraryEntry e{q.value(0).toString(),q.value(1).toString(),q.value(2).toString(),q.value(3).toString(),q.value(4).toInt(),q.value(5).toInt(),q.value(6).toBool(),q.value(7).toBool()};
        if(!validId(e.id)){error=QStringLiteral("Catalog contains an invalid media identifier.");return {};}
        if(search.trimmed().isEmpty()||(e.title+QStringLiteral(" ")+e.tags+QStringLiteral(" ")+e.createdUtc).contains(search.trimmed(),Qt::CaseInsensitive))result<<e;
        if(result.size()>=1000)break;
    }
    return result;
}
bool CaptureLibrary::update(const QString& id,const QString& title,const QString& tags,bool favorite,QString& error){
    error.clear();if(!db_.isOpen()||!validId(id)){error=QStringLiteral("Invalid catalog entry.");return false;}
    if(!metadataValid(title,tags,error))return false;
    QSqlQuery q(db_);
    q.prepare(QStringLiteral("UPDATE captures SET title=?,tags=?,favorite=? WHERE id=?"));
    q.addBindValue(title.trimmed());q.addBindValue(tags.trimmed().isEmpty()?QStringLiteral(""):tags.trimmed());q.addBindValue(favorite?1:0);q.addBindValue(id);
    if(!q.exec()||q.numRowsAffected()!=1){error=QStringLiteral("Could not update catalog entry.");return false;}return true;
}
bool CaptureLibrary::setTrashed(const QString& id,bool trash,QString& error){
    error.clear();if(!db_.isOpen()||!validId(id)){error=QStringLiteral("Invalid catalog entry.");return false;}
    QSqlQuery q(db_);q.prepare(QStringLiteral("UPDATE captures SET trashed=? WHERE id=?"));q.addBindValue(trash?1:0);q.addBindValue(id);
    if(!q.exec()||q.numRowsAffected()!=1){error=QStringLiteral("Could not update trash state.");return false;}return true;
}
QString CaptureLibrary::imagePath(const QString& id,QString& error) const{
    error.clear();if(!db_.isOpen()||!validId(id)){error=QStringLiteral("Invalid media identifier.");return {};}
    QSqlQuery q(db_);q.prepare(QStringLiteral("SELECT id FROM captures WHERE id=? AND trashed=0"));q.addBindValue(id);
    if(!q.exec()||!q.next()){error=QStringLiteral("Capture missing or in trash.");return {};}
    auto path=QDir(root_).filePath(QStringLiteral("media/")+id+QStringLiteral(".png"));
    QFileInfo info(path);
    if(QFileInfo(QDir(root_).filePath(QStringLiteral("media"))).isSymLink()||info.isSymLink()||!info.isFile()||!info.isReadable()){
        error=QStringLiteral("Local capture file missing or linked.");return {};
    }
    return path;
}
}
