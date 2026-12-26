#pragma once
#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <QImage>
namespace capsnag {
struct LibraryEntry {
    QString id,title,tags,createdUtc;
    int width=0,height=0;
    bool favorite=false,trashed=false,indexed=false;
};
class CaptureLibrary {
public:
    explicit CaptureLibrary(QString root);
    ~CaptureLibrary();
    CaptureLibrary(const CaptureLibrary&)=delete;
    CaptureLibrary& operator=(const CaptureLibrary&)=delete;
    bool open(QString& error);
    bool add(const QImage& image,const QString& title,const QString& tags,QString& id,QString& error,const QString& reviewedOcrText={});
    QList<LibraryEntry> entries(const QString& search,bool favoritesOnly,bool trash,QString& error,bool searchOcr=false) const;
    bool update(const QString& id,const QString& title,const QString& tags,bool favorite,QString& error);
    bool clearOcrText(const QString& id,QString& error);
    bool clearAllOcrText(QString& error);
    bool setTrashed(const QString& id,bool trash,QString& error);
    QString imagePath(const QString& id,QString& error) const;
    QString root() const{return root_;}
private:
    bool validId(const QString& id) const;
    bool metadataValid(const QString& title,const QString& tags,QString& error) const;
    QString root_,connection_;
    QSqlDatabase db_;
};
}
