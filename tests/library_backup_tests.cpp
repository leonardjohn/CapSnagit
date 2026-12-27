#include "desktop/capture_library.hpp"
#include "desktop/image_document.hpp"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name,const QString& detail={}){
    if(!ok){std::cerr<<"FAIL: "<<name<<" "<<detail.toStdString()<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
static QByteArray bytes(const QString& path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};}
static bool write(const QString& path,const QByteArray& content){QFile f(path);return f.open(QIODevice::WriteOnly|QIODevice::Truncate)&&f.write(content)==content.size()&&f.flush();}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QTemporaryDir temp;check(temp.isValid(),"temporary source");
    QString error,imageId,projectId,movieId;QImage image(50,40,QImage::Format_ARGB32);image.fill(Qt::white);
    ImageDocument doc;check(doc.setImage(image,error)&&doc.addAnnotation({EditTool::Redact,{3,3},{10,10},Qt::black,3,{},true},error),"editable source",error);
    const auto root=temp.filePath("library"),backup=temp.filePath("backup"),restored=temp.filePath("restored"),canceled=temp.filePath("canceled");
    // MP4 header only. No playback or codec claim.
    const auto movie=temp.filePath("fixture.mp4");
    const auto stub=QByteArray::fromHex("00000018667479706d703432000000006d70343269736f6d")+QByteArray(2*1024*1024,'x');
    check(write(movie,stub),"header fixture");
    CaptureLibrary lib(root);check(lib.open(error),"open source",error);
    check(lib.add(image,"Visible image","synthetic",imageId,error,"Reviewed fixture OCR")&&lib.update(imageId,"Visible image","synthetic",true,error)&&lib.setGrouping(imageId,"manual fixture","collection",error),"indexed image metadata",error);
    check(lib.addProject(doc,"Private project","synthetic",projectId,error)&&lib.setTrashed(projectId,true,error),"trashed project",error);
    check(lib.addRecording(movie,"Recording",{},movieId,error),"recording copy",error);
    const auto imageRelative="media/"+imageId+".png",projectRelative="media/"+projectId+".capsnap",movieRelative="media/"+movieId+".mp4";
    const auto sourceImage=bytes(QDir(root).filePath(imageRelative)),sourceProject=bytes(QDir(root).filePath(projectRelative));
    check(!sourceImage.isEmpty()&&!sourceProject.isEmpty(),"source media exists");
    check(!lib.exportBackup(QDir(root).filePath("nested"),error)&&!QFileInfo::exists(QDir(root).filePath("nested")),"nested target refused");
    check(!lib.exportBackup(canceled,error,[](qint64,qint64){return false;})&&!QFileInfo::exists(canceled),"export cancellation no publish",error);
    check(lib.exportBackup(backup,error),"export verified backup",error);
    check(CaptureLibrary::verifyBackup(backup,error),"independent backup verification",error);
    check(bytes(QDir(backup).filePath(imageRelative))==sourceImage&&bytes(QDir(backup).filePath(projectRelative))==sourceProject&&bytes(QDir(backup).filePath(movieRelative))==stub,"all media exact");
    const auto manifest=QDir(backup).filePath("manifest.json");const auto manifestBytes=bytes(manifest);
    check(!lib.exportBackup(backup,error)&&bytes(manifest)==manifestBytes,"existing backup not overwritten");
    check(!CaptureLibrary::restoreBackup(backup,canceled,error,[](qint64,qint64){return false;})&&!QFileInfo::exists(canceled),"restore cancellation no publish");
    check(!CaptureLibrary::restoreBackup(backup,root,error),"active library cannot be overwritten");
    check(CaptureLibrary::restoreBackup(backup,restored,error),"verified restore to new library",error);
    check(!QFileInfo::exists(QDir(restored).filePath("manifest.json"))&&bytes(QDir(restored).filePath(projectRelative))==sourceProject&&bytes(QDir(restored).filePath(movieRelative))==stub,"restored media exact and separate");
    {
        CaptureLibrary copy(restored);check(copy.open(error),"reopen restored catalog",error);
        auto result=copy.entries("Reviewed fixture OCR",true,false,error,true);
        check(result.size()==1&&result.first().id==imageId&&result.first().sourceLabel=="manual fixture"&&result.first().collection=="collection","metadata and index preserved",error);
        result=copy.entries({},false,true,error);check(result.size()==1&&result.first().id==projectId&&result.first().kind==LibraryKind::Project,"typed trash preserved");
        check(copy.setTrashed(projectId,false,error),"recover from copied trash");
        ImageDocument reopened;check(reopened.openProject(copy.mediaPath(projectId,error),error)&&reopened.original().convertToFormat(QImage::Format_ARGB32)==image&&reopened.annotations().size()==1,"original and editable hidden data preserved",error);
        check(lib.entries({},false,true,error).size()==1,"active source unaffected by restore edits");
    }
    const auto failed=temp.filePath("failed");
    auto json=QJsonDocument::fromJson(manifestBytes).object();auto rows=json.value("files").toArray();auto first=rows.at(0).toObject();first["path"]="../escape";rows.replace(0,first);json["files"]=rows;
    check(write(manifest,QJsonDocument(json).toJson())&&!CaptureLibrary::verifyBackup(backup,error)&&!CaptureLibrary::restoreBackup(backup,failed,error)&&!QFileInfo::exists(failed),"traversal manifest refused");
    check(write(manifest,manifestBytes),"restore fixture manifest");
    const auto recording=QDir(backup).filePath(movieRelative);auto tampered=stub;tampered[tampered.size()-1]='y';
    check(write(recording,tampered)&&!CaptureLibrary::verifyBackup(backup,error)&&!CaptureLibrary::restoreBackup(backup,failed,error)&&!QFileInfo::exists(failed),"same-size data tampering detected");
    check(write(recording,stub)&&CaptureLibrary::verifyBackup(backup,error),"identical restored bytes reverify",error);
    const auto unexpected=QDir(backup).filePath("extra.txt");
    check(write(unexpected,"extra")&&!CaptureLibrary::verifyBackup(backup,error)&&QFile::remove(unexpected),"unexpected file rejected");
#ifndef Q_OS_WIN
    check(QFile::link(movie,QDir(backup).filePath("linked"))&&!CaptureLibrary::verifyBackup(backup,error)&&QFile::remove(QDir(backup).filePath("linked")),"symbolic link rejected");
#endif
    const auto orphan=QDir(root).filePath("media/11111111-1111-1111-1111-111111111111.png");
    check(image.save(orphan)&&!lib.exportBackup(failed,error)&&!QFileInfo::exists(failed)&&QFileInfo::exists(orphan),"orphan refuses backup without deletion");
    check(bytes(QDir(root).filePath(imageRelative))==sourceImage&&bytes(QDir(root).filePath(projectRelative))==sourceProject&&bytes(movie)==stub,"source content unchanged");
    check(CaptureLibrary::verifyBackup(backup,error),"backup remains valid",error);
    return 0;
}
