#include "desktop/capture_library.hpp"
#include "desktop/image_document.hpp"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
static QByteArray bytes(QString path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return f.readAll();}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QTemporaryDir temp;check(temp.isValid(),"temporary catalog");
    QString error;const auto root=temp.filePath("library");QImage image(100,80,QImage::Format_ARGB32);image.fill(Qt::white);
    ImageDocument src;check(src.setImage(image,error)&&src.addAnnotation({EditTool::Redact,{4,4},{10,10},Qt::black,4,{},true},error),"private editable source");
    QString imageId,projectId,recordingId;
    // Container-header fixture only, not a real playable recording.
    const auto mp4=temp.filePath("fixture.mp4");QByteArray stub=QByteArray::fromHex("00000018667479706d703432000000006d70343269736f6d");stub.append(QByteArray(2*1024*1024,'\0'));
    {QFile f(mp4);check(f.open(QIODevice::WriteOnly)&&f.write(stub)==stub.size(),"synthetic MP4 header fixture");}
    {
        CaptureLibrary library(root);check(library.open(error),"schema3 catalog opens");
        {CaptureLibrary other(root);check(!other.open(error),"second instance lock refused");}
        check(library.add(image,"Zulu","tag",imageId,error),"image snapshot");
        check(library.addProject(src,"Alpha project","tag",projectId,error),"private project copy");
        const auto path=library.mediaPath(projectId,error);check(path.endsWith(".capsnap")&&library.imagePath(projectId,error).isEmpty(),"project not misclassified as PNG");
        ImageDocument reopened;check(reopened.openProject(path,error)&&reopened.annotations().size()==1&&reopened.original().convertToFormat(QImage::Format_ARGB32)==image&&reopened.image().pixelColor(5,5)==QColor(Qt::black),"editable copy retains original and cover");
        const auto malformedPath=temp.filePath("malformed.mp4");
        auto malformed=stub;malformed.replace(4,4,"free");
        {QFile bad(malformedPath);check(bad.open(QIODevice::WriteOnly)&&bad.write(malformed)==malformed.size(),"malformed MP4 fixture");}
        QString rejectedId;
        check(!library.addRecording(malformedPath,"Not MP4",{},rejectedId,error)&&rejectedId.isEmpty()&&error.contains("file-type")&&library.entries("Not MP4",false,false,error).isEmpty(),"non-ftyp file refused before catalog insertion");
        const auto truncatedPath=temp.filePath("truncated.mp4");
        {QFile bad(truncatedPath);check(bad.open(QIODevice::WriteOnly)&&bad.write(QByteArray::fromHex("0000000866747970"))==8,"truncated MP4 fixture");}
        check(!library.addRecording(truncatedPath,"Truncated",{},rejectedId,error)&&rejectedId.isEmpty()&&library.entries("Truncated",false,false,error).isEmpty(),"truncated MP4 header refused");
        const auto oversizedPath=temp.filePath("oversized.mp4");
        auto oversized=QByteArray::fromHex("ffffffff667479706d703432000000006d703432");
        {QFile bad(oversizedPath);check(bad.open(QIODevice::WriteOnly)&&bad.write(oversized)==oversized.size(),"oversized MP4 box fixture");}
        check(!library.addRecording(oversizedPath,"Oversized",{},rejectedId,error)&&rejectedId.isEmpty()&&library.entries("Oversized",false,false,error).isEmpty(),"MP4 box larger than file refused");
        QString canceled;check(!library.addRecording(mp4,"Canceled",{},canceled,error,[](qint64,qint64){return false;})&&canceled.isEmpty(),"recording cancellation no entry");
        check(library.addRecording(mp4,"Movie",{},recordingId,error)&&bytes(library.mediaPath(recordingId,error))==stub&&bytes(mp4)==stub,"recording copy exact, source preserved");
        check(library.setGrouping(projectId,"Manual source","Collection A",error),"manual source and collection");
        check(library.entries("collection a",false,false,error).size()==1&&library.entries("manual SOURCE",false,false,error).first().id==projectId,"case insensitive source and collection search");
        check(!library.setGrouping(projectId,QString(161,'x'),{},error),"oversized source label refused");
        const auto sorted=library.entries({},false,false,error,false,LibrarySort::Title);
        check(sorted.size()==3&&sorted.first().id==projectId&&sorted.first().kind==LibraryKind::Project&&sorted.last().id==imageId,"typed catalog and title sort");
        const auto thumb=library.thumbnail(imageId,error);check(!thumb.isNull()&&thumb.width()<=240&&thumb.height()<=160,"bounded thumbnail");
        LibraryUsage usage;check(library.usage(usage,error)&&usage.files==3&&usage.catalogRows==3&&usage.missing==0&&usage.orphans==0&&usage.pending==0&&usage.bytes>=stub.size(),"storage accounting");
        const auto backup=temp.filePath("library-backup");
        check(library.exportBackup(backup,error)&&CaptureLibrary::verifyBackup(backup,error),"verified private library backup export");
        const auto canceledBackup=temp.filePath("library-backup-canceled");
        check(!library.exportBackup(canceledBackup,error,[](qint64,qint64){return false;})&&!QFileInfo::exists(canceledBackup),"canceled backup is not published");
        const auto canceledRestore=temp.filePath("library-restore-canceled");
        check(!CaptureLibrary::restoreBackup(backup,canceledRestore,error,[](qint64,qint64){return false;})&&!QFileInfo::exists(canceledRestore),"canceled restore is not published");
        const auto restoredRoot=temp.filePath("library-restored");
        check(CaptureLibrary::restoreBackup(backup,restoredRoot,error)&&CaptureLibrary::verifyBackup(backup,error),"restore verified backup into new directory");
        {
            CaptureLibrary restored(restoredRoot);LibraryUsage restoredUsage;
            check(restored.open(error)&&restored.entries({},false,false,error).size()==3,"restored typed catalog opens with all entries");
            check(restored.usage(restoredUsage,error)&&restoredUsage.files==3&&restoredUsage.missing==0&&restoredUsage.orphans==0&&restoredUsage.pending==0,"restored media and catalog accounting");
            check(bytes(restored.mediaPath(recordingId,error))==stub,"restored recording bytes match source");
        }
        const auto backupRecording=QDir(backup).filePath("media/"+recordingId+".mp4");
        {
            QFile tampered(backupRecording);check(tampered.open(QIODevice::ReadWrite)&&tampered.seek(tampered.size()-1),"open backup media for tamper fixture");
            const char originalByte=tampered.read(1).value(0);check(tampered.seek(tampered.size()-1)&&tampered.write(QByteArray(1,char(originalByte^0x01)))==1,"tamper backup media byte");
        }
        check(!CaptureLibrary::verifyBackup(backup,error),"backup SHA-256 detects media tampering");
        check(!library.purgeTrashed(imageId,error)&&QFileInfo::exists(library.mediaPath(imageId,error)),"active item purge refused");
        const auto imagePath=library.mediaPath(imageId,error);
        check(library.setTrashed(imageId,true,error),"trash selected item");
        const auto pending=QDir(root).filePath("pending-purge/"+imageId+".png");
        check(QFile::rename(imagePath,pending),"simulate interruption after staging");
        check(library.usage(usage,error)&&usage.missing==1&&usage.pending==1,"detect staged file");
        int recovered=0;check(library.recoverPending(recovered,error)&&recovered==1&&QFileInfo::exists(imagePath)&&!QFileInfo::exists(pending),"recover pending matching row");
        check(library.setTrashed(imageId,false,error)&&library.imagePath(imageId,error)==imagePath,"reversible trash remains");
        check(library.setTrashed(imageId,true,error)&&library.purgeTrashed(imageId,error)&&!QFileInfo::exists(imagePath)&&library.entries({},false,true,error).isEmpty(),"explicit purge removes only selected trash");
        check(library.usage(usage,error)&&usage.files==2&&usage.catalogRows==2,"quota updated after purge");
        const auto orphan=QDir(root).filePath("media/11111111-1111-1111-1111-111111111111.png");
        check(image.save(orphan)&&library.usage(usage,error)&&usage.orphans==1&&QFileInfo::exists(orphan),"orphan reported not removed");
        const auto unmatched=QDir(root).filePath("pending-purge/22222222-2222-2222-2222-222222222222.png");
        check(image.save(unmatched)&&library.recoverPending(recovered,error)&&recovered==0&&QFileInfo::exists(unmatched),"unmatched pending retained");
        const auto unknown=QDir(root).filePath("media/unknown.bin");{QFile f(unknown);check(f.open(QIODevice::WriteOnly)&&f.write("test")==4,"unknown file fixture");}
        QString rejected;check(library.usage(usage,error)&&usage.unrecognized==1&&!library.add(image,"Blocked",{},rejected,error)&&QFileInfo::exists(unknown),"unrecognized file fails closed without deletion");
    }
    {
        CaptureLibrary library(root);check(library.open(error),"catalog and lock reopen");
        const auto found=library.entries("collection a",false,false,error);check(found.size()==1&&found.first().kind==LibraryKind::Project&&found.first().sourceLabel=="Manual source","project kind and grouping persisted");
        check(library.mediaPath("../escape",error).isEmpty(),"traversal refused");
    }
    // Independent schema-2 fixture migrates without losing existing index or metadata.
    const auto legacy=temp.filePath("legacy2");check(QDir().mkpath(legacy),"legacy directory");
    const QString connection="schema2-fixture";
    {
        auto db=QSqlDatabase::addDatabase("QSQLITE",connection);db.setDatabaseName(QDir(legacy).filePath("catalog.sqlite"));
        check(db.open(),"legacy database");QSqlQuery q(db);
        check(q.exec("CREATE TABLE captures(id TEXT PRIMARY KEY,title TEXT NOT NULL,tags TEXT NOT NULL,created_utc TEXT NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,favorite INTEGER NOT NULL DEFAULT 0,trashed INTEGER NOT NULL DEFAULT 0,ocr_text TEXT NOT NULL DEFAULT '')")&&
              q.exec("INSERT INTO captures VALUES('33333333-3333-3333-3333-333333333333','legacy','tag','2026-01-01T00:00:00Z',10,10,1,0,'fixture indexed')")&&
              q.exec("PRAGMA user_version=2"),"schema2 fixture");q.finish();db.close();
    }QSqlDatabase::removeDatabase(connection);
    {
        CaptureLibrary library(legacy);check(library.open(error),"schema2 migration");
        const auto found=library.entries("fixture indexed",true,false,error,true);
        check(found.size()==1&&found.first().kind==LibraryKind::Image&&found.first().indexed&&found.first().sourceLabel.isEmpty(),"schema2 index and image kind preserved");
        LibraryUsage usage;check(library.usage(usage,error)&&usage.missing==1,"migrated missing media reported");
    }
    return 0;
}
