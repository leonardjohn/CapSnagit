#include "desktop/capture_library.hpp"
#include "desktop/image_document.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){
    if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<label<<'\n';
}
static QByteArray read(const QString& path){
    QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return f.readAll();
}
static bool write(const QString& path,const QByteArray& bytes){
    QFile f(path);return f.open(QIODevice::WriteOnly)&&f.write(bytes)==bytes.size();
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QString error;
    QTemporaryDir dir;check(dir.isValid(),"temporary preview catalog");
    const auto root=dir.filePath(QStringLiteral("catalog"));
    CaptureLibrary library(root);check(library.open(error),"local catalog opened");
    QImage source(100,80,QImage::Format_ARGB32);source.fill(Qt::yellow);
    source.setText(QStringLiteral("private"),QStringLiteral("source metadata sentinel"));
    ImageDocument doc;check(doc.setImage(source,error),"private project input");
    const Annotation cover{EditTool::Redact,{4,4},{20,20},Qt::black,4,{},true};
    const Annotation hidden{EditTool::FilledRectangle,{45,30},{70,60},Qt::red,4,{},false};
    const Annotation arrow{EditTool::ArrowOpen,{30,10},{85,10},Qt::blue,2,{},true};
    check(doc.addAnnotations({cover,hidden,arrow},error),"visible cover, hidden layer and schema-4 arrow");
    QString id,imageId;
    check(library.addProject(doc,QStringLiteral("Private project"),{},id,error)&&
          library.add(source,QStringLiteral("Snapshot"),{},imageId,error),"private typed media copies");
    const auto path=library.mediaPath(id,error);
    const auto before=read(path);check(!before.isEmpty(),"saved project bytes");
    const auto result=library.projectPreview(id,error);
    check(!result.isNull()&&result.size()==source.size()&&result.textKeys().isEmpty(),"bounded fresh preview without source metadata");
    check(result.pixelColor(10,10)==QColor(Qt::black)&&result.pixelColor(55,45)==QColor(Qt::yellow)&&
          result.pixelColor(55,10)==QColor(Qt::blue),"preview renders visible cover and arrow, omits hidden annotation");
    check(doc.original().pixelColor(10,10)==QColor(Qt::yellow)&&doc.annotations().size()==3&&read(path)==before,
          "active source document and stored private project remain unchanged");
    check(library.thumbnail(id,error).isNull()&&library.projectPreview(imageId,error).isNull()&&
          library.projectPreview(QStringLiteral("../unsafe"),error).isNull(),"wrong media kind and invalid id refused");
    LibraryUsage usage;
    check(library.usage(usage,error)&&usage.files==2&&usage.catalogRows==2&&usage.unrecognized==0,"no separate file or row persisted");
    check(library.setTrashed(id,true,error)&&library.projectPreview(id,error).isNull()&&library.setTrashed(id,false,error),
          "trashed private project not previewed");
    const auto held=dir.filePath(QStringLiteral("held.capsnap"));
    check(QFile::rename(path,held)&&library.projectPreview(id,error).isNull(),"missing media refused");
#ifndef Q_OS_WIN
    check(QFile::link(held,path)&&library.projectPreview(id,error).isNull()&&QFile::remove(path),"symbolic link refused");
#endif
    check(write(path,before.left(20))&&library.projectPreview(id,error).isNull(),"truncated media refused");
    check(QFile::remove(path)&&QFile::rename(held,path)&&!library.projectPreview(id,error).isNull(),"restored trusted project preview");
    {
        QFile sparse(path);
        check(sparse.open(QIODevice::ReadWrite)&&sparse.resize(64LL*1024*1024+1),"oversized preview fixture");
    }
    check(library.projectPreview(id,error).isNull()&&error.contains(QStringLiteral("64 MiB")),"preview encoded size cap");
    check(write(path,before)&&read(path)==before,"original project restored after fixture");
    QImage large(1200,600,QImage::Format_ARGB32);large.fill(Qt::cyan);
    ImageDocument wide;QString wideId;
    check(wide.setImage(large,error)&&library.addProject(wide,QStringLiteral("Wide project"),{},wideId,error),"wider fixture stored");
    const auto scaled=library.projectPreview(wideId,error);
    check(scaled.size()==QSize(240,120)&&scaled.pixelColor(100,60)==QColor(Qt::cyan),"aspect-preserving 240-by-160 preview cap");
    check(library.usage(usage,error)&&usage.files==3&&usage.catalogRows==3&&usage.orphans==0,"preview has no storage side effects");
}
