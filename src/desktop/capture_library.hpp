#pragma once
#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <QImage>
#include <memory>
#include <functional>
class QLockFile;
namespace capsnag {
class ImageDocument;
constexpr qint64 libraryByteLimit=10LL*1024*1024*1024;
constexpr int libraryFileLimit=10000;
enum class LibraryKind {Image=0,Project=1,Recording=2};
enum class LibrarySort {Newest,Oldest,Title,Pixels};
enum class LibraryGroup {None,Collection,Source};
struct LibraryEntry {
    QString id,title,tags,createdUtc;
    int width=0,height=0;
    bool favorite=false,trashed=false,indexed=false;
    LibraryKind kind=LibraryKind::Image;
    QString sourceLabel,collection;
};
struct LibraryUsage {
    qint64 bytes=0;
    int files=0,catalogRows=0,missing=0,orphans=0,pending=0,unrecognized=0;
};
class CaptureLibrary {
public:
    explicit CaptureLibrary(QString root);
    ~CaptureLibrary();
    CaptureLibrary(const CaptureLibrary&)=delete;
    CaptureLibrary& operator=(const CaptureLibrary&)=delete;
    bool open(QString& error);
    bool add(const QImage& image,const QString& title,const QString& tags,QString& id,QString& error,const QString& reviewedOcrText={});
    bool addProject(const ImageDocument& document,const QString& title,const QString& tags,QString& id,QString& error);
    bool addRecording(const QString& source,const QString& title,const QString& tags,QString& id,QString& error,const std::function<bool(qint64,qint64)>& progress={});
    QList<LibraryEntry> entries(const QString& search,bool favoritesOnly,bool trash,QString& error,bool searchOcr=false,LibrarySort sort=LibrarySort::Newest,LibraryGroup group=LibraryGroup::None) const;
    bool update(const QString& id,const QString& title,const QString& tags,bool favorite,QString& error);
    bool setGrouping(const QString& id,const QString& sourceLabel,const QString& collection,QString& error);
    bool clearOcrText(const QString& id,QString& error);
    bool clearAllOcrText(QString& error);
    bool setTrashed(const QString& id,bool trash,QString& error);
    bool purgeTrashed(const QString& id,QString& error);
    bool recoverPending(int& recovered,QString& error);
    bool usage(LibraryUsage& usage,QString& error) const;
    bool exportBackup(const QString& destination,QString& error,const std::function<bool(qint64,qint64)>& progress={}) const;
    static bool verifyBackup(const QString& backup,QString& error);
    static bool restoreBackup(const QString& backup,const QString& destination,QString& error,const std::function<bool(qint64,qint64)>& progress={});
    QString imagePath(const QString& id,QString& error) const;
    QString mediaPath(const QString& id,QString& error) const;
    QImage thumbnail(const QString& id,QString& error) const;
    // Explicit preview of an active private project. Never changes the workspace or writes a thumbnail.
    QImage projectPreview(const QString& id,QString& error) const;
    QString root() const{return root_;}
private:
    bool validId(const QString& id) const;
    bool metadataValid(const QString& title,const QString& tags,QString& error) const;
    bool verifyDirectories(QString& error) const;
    bool canAdd(qint64 extra,QString& error) const;
    bool insertMedia(const QString& id,LibraryKind kind,const QString& title,const QString& tags,QSize size,const QString& text,QString& error);
    bool entryKind(const QString& id,LibraryKind& kind,bool& trashed,QString& error) const;
    QString ownedPath(const QString& id,LibraryKind kind,bool pending=false) const;
    QString root_,connection_;
    QSqlDatabase db_;
    std::unique_ptr<QLockFile> lock_;
};
}
