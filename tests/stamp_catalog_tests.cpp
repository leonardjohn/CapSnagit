#include "desktop/stamp_catalog.hpp"
#include "desktop/editor_tools.hpp"
#include "desktop/image_document.hpp"
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLockFile>
#include <QTemporaryDir>
#include <QBuffer>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){
    if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
static QByteArray read(const QString& path){
    QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return f.readAll();
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    QTemporaryDir dir;check(dir.isValid(),"temporary directory");
    QString error;
    const auto path=dir.filePath(QStringLiteral("stamps.json"));
    const auto input=dir.filePath(QStringLiteral("source-only.png"));
    StampCatalog catalog;check(loadStampCatalog(path,catalog,error)&&catalog.entries.empty()&&catalog.revision.isEmpty()&&!QFileInfo::exists(path),"missing catalog has no write");
    QImage source(96,96,QImage::Format_ARGB32);source.fill(qRgba(255,37,99,0));
    for(int y=20;y<76;++y)for(int x=20;x<76;++x)source.setPixel(x,y,qRgba(30,120,88,180));
    source.setText("fixture","private-source-marker");
    check(source.save(input),"local fixture");
    QByteArray png;check(importStamp(input,png,error),"bounded normalized local stamp");
    auto decoded=decodeStamp(png);check(decoded.textKeys().isEmpty()&&decoded.pixel(0,0)==0&&decoded.pixelColor(48,48).alpha()==180,"metadata and hidden RGB removed; visible alpha retained");
    catalog.entries={{"Review",png}};
    check(saveStampCatalog(path,catalog,error)&&catalog.revision.size()==32,"first atomic save");
    const auto saved=read(path);
    check(!saved.isEmpty()&&!saved.contains("source-only")&&!saved.contains("private-source-marker")&&!saved.contains(input.toUtf8()),"catalog excludes source paths and metadata");
#ifdef Q_OS_UNIX
    auto mode=QFileInfo(path).permissions();
    check(!(mode&(QFileDevice::ReadGroup|QFileDevice::WriteGroup|QFileDevice::ReadOther|QFileDevice::WriteOther)),"owner-only catalog mode");
#endif
    StampCatalog reopened;check(loadStampCatalog(path,reopened,error)&&reopened.entries.size()==1&&reopened.entries[0].png==png&&reopened.revision==catalog.revision,"exact reload");
    auto duplicate=reopened;duplicate.entries.push_back({"review",png});
    check(!saveStampCatalog(path,duplicate,error)&&read(path)==saved,"duplicate name refused without overwrite");
    auto invalid=reopened;invalid.entries[0].name="bad\nname";
    check(!saveStampCatalog(path,invalid,error)&&read(path)==saved,"control name refused");
    invalid=reopened;invalid.entries[0].png+="trailing";
    check(!saveStampCatalog(path,invalid,error)&&read(path)==saved,"trailing PNG data refused");
    auto raw=read(input);check(!validStampCatalog({{"Raw",raw}},error),"PNG text metadata refused");
    invalid=reopened;invalid.entries.resize(maxReusableStamps+1,{"Extra",png});
    check(!saveStampCatalog(path,invalid,error),"count limit");
    QImage noise(96,96,QImage::Format_ARGB32);quint32 random=1234567;
    for(int y=0;y<96;++y)for(int x=0;x<96;++x){
        random^=random<<13;random^=random>>17;random^=random<<5;
        noise.setPixel(x,y,random|0x01000000u);
    }
    const auto noiseFile=dir.filePath("noise.png");check(noise.save(noiseFile),"noise fixture");
    QByteArray dense;check(importStamp(noiseFile,dense,error)&&dense.size()>maxStampTotalBytes/maxReusableStamps,"dense fixture exceeds aggregate per-entry allowance");
    std::vector<ReusableStamp> many;
    for(int i=0;i<maxReusableStamps;++i)many.push_back({QString::number(i),dense});
    check(!validStampCatalog(many,error)&&error.contains("512"),"combined asset limit");
    QLockFile lock(path+".lock");check(lock.tryLock(0),"cooperating writer lock");
    auto conflict=reopened;conflict.entries[0].name="Busy";
    check(!saveStampCatalog(path,conflict,error)&&read(path)==saved,"locked catalog refused");lock.unlock();
    auto stale=reopened;reopened.entries[0].name="Renamed";
    check(saveStampCatalog(path,reopened,error)&&reopened.revision!=stale.revision,"rename committed with revised digest");
    stale.entries[0].name="Stale";
    check(!saveStampCatalog(path,stale,error),"stale writer refused");
    QImage base(110,110,QImage::Format_ARGB32);base.fill(Qt::white);
    ImageDocument doc;check(doc.setImage(base,error),"project base");
    Annotation a{EditTool::Stamp,{5,5},{100,100},Qt::red,4,"custom",true,{},reopened.entries[0].png};
    check(doc.addAnnotation(a,error),"embed independent project stamp");
    const auto rendered=doc.image();const auto project=dir.filePath("copy.capsnap");
    check(doc.saveProject(project,false,error),"independent editable project persisted");
    reopened.entries.clear();check(saveStampCatalog(path,reopened,error),"remove catalog item");
    ImageDocument copy;check(copy.openProject(project,error)&&copy.annotations()[0].asset==png&&copy.image()==rendered,"catalog removal leaves embedded project pixels");
    QFile bad(path);check(bad.open(QIODevice::WriteOnly|QIODevice::Truncate),"malformed fixture");
    bad.write(R"({"schema":2,"stamps":[]})");bad.close();
    const auto badBytes=read(path);
    check(!loadStampCatalog(path,stale,error)&&stale.entries[0].name=="Stale","malformed catalog preserves model");
    check(!saveStampCatalog(path,stale,error)&&read(path)==badBytes,"malformed catalog never overwritten");
    return 0;
}
