#include "desktop/local_output.hpp"
#include "desktop/image_document.hpp"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QColorSpace>
#include <cstdlib>
#include <iostream>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif
using namespace capsnag;
static void check(bool pass,const char* name){
    if(!pass){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
static QByteArray contents(const QString& path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};}
static bool makeFile(const QString& path,const QByteArray& data){
    QFile f(path);return f.open(QIODevice::WriteOnly|QIODevice::NewOnly)&&f.write(data)==data.size()&&f.flush();
}
static bool pngWithoutPrivateMetadata(const QByteArray& bytes){
    if(!bytes.startsWith(QByteArray::fromHex("89504e470d0a1a0a")))return false;
    qsizetype pos=8;bool first=true,seenData=false;
    while(pos<=bytes.size()-12){
        const auto* b=reinterpret_cast<const unsigned char*>(bytes.constData()+pos);
        const quint32 n=(quint32(b[0])<<24)|(quint32(b[1])<<16)|(quint32(b[2])<<8)|b[3];
        if(quint64(n)>quint64(bytes.size()-pos-12))return false;
        const auto type=bytes.mid(pos+4,4);
        if(first&&(type!="IHDR"||n!=13))return false;
        first=false;
        if(type=="tEXt"||type=="zTXt"||type=="iTXt"||type=="eXIf"||type=="iCCP")return false;
        if(type=="IDAT")seenData=true;
        pos+=qsizetype(n)+12;
        if(type=="IEND")return n==0&&seenData&&pos==bytes.size();
    }
    return false;
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QTemporaryDir tmp;QString error;
    check(tmp.isValid(),"private test folder");
    const auto success=[](QSaveFile& f,QString&){return f.write("new data")==8;};
    const auto path=tmp.filePath("output.bin");
    check(writeLocalOutput(path,false,success,error)&&contents(path)=="new data","new output published");
    check(!writeLocalOutput(path,false,success,error)&&contents(path)=="new data","existing output not replaced");
    const auto replacement=[](QSaveFile& f,QString&){return f.write("replacement")==11;};
    check(writeLocalOutput(path,true,replacement,error)&&contents(path)=="replacement","explicit replacement");
    const auto failed=tmp.filePath("failed.bin");
    const auto fail=[](QSaveFile& f,QString& reason){f.write("incomplete");reason="synthetic write failure";return false;};
    check(!writeLocalOutput(failed,false,fail,error)&&!QFileInfo::exists(failed),"failed staging not published");
    check(!writeLocalOutput(path,true,fail,error)&&contents(path)=="replacement","failed replacement preserves prior bytes");
    const auto race=tmp.filePath("late.bin");
    const auto collide=[&](QSaveFile& f,QString&){return f.write("candidate")==9&&makeFile(race,"late owner data");};
    check(!writeLocalOutput(race,false,collide,error)&&contents(race)=="late owner data","late destination collision preserves bytes");
    check(!writeLocalOutput(tmp.path(),true,success,error),"directory destination refused");
#ifdef Q_OS_UNIX
    const auto link=tmp.filePath("link.bin");
    check(::symlink(QFile::encodeName(path).constData(),QFile::encodeName(link).constData())==0&&QFileInfo(link).isSymLink(),"synthetic symlink");
    check(!writeLocalOutput(link,true,success,error)&&contents(path)=="replacement","symlink replacement refused");
    const auto missing=tmp.filePath("missing-target"),dangling=tmp.filePath("dangling.bin");
    check(::symlink(QFile::encodeName(missing).constData(),QFile::encodeName(dangling).constData())==0&&QFileInfo(dangling).isSymLink(),"dangling symlink fixture");
    check(!writeLocalOutput(dangling,false,success,error)&&!QFileInfo::exists(missing),"dangling symlink refused");
    const auto permissions=QFileInfo(path).permissions();
    const auto publicBits=QFileDevice::ReadGroup|QFileDevice::WriteGroup|QFileDevice::ExeGroup|
        QFileDevice::ReadOther|QFileDevice::WriteOther|QFileDevice::ExeOther;
    check(!(permissions&publicBits),"owner-only output permission bits");
#else
    std::cout<<"NOT RUN: POSIX link and permissions cases (Windows inherited ACL acceptance pending)\n";
#endif
    check(QDir(tmp.path()).entryList(QStringList{".capsnag-output-*"},QDir::Dirs|QDir::Hidden|QDir::NoDotAndDotDot).isEmpty(),
          "normal staging folders cleaned after success/failure");
    QImage source(80,80,QImage::Format_ARGB32);source.fill(Qt::white);
    source.setText("Comment","synthetic-private-metadata-marker-7392");
    source.setColorSpace(QColorSpace(QColorSpace::SRgb));
    source.setPixel(0,0,qRgba(255,0,0,0));
    for(int y=20;y<=29;++y)for(int x=20;x<=29;++x)source.setPixelColor(x,y,Qt::red);
    ImageDocument doc;
    check(doc.setImage(source,error),"synthetic privacy fixture");
    Annotation lens{EditTool::Magnify,{8,8},{54,54},Qt::blue,1,{},true};
    Annotation cover{EditTool::Redact,{20,20},{29,29},Qt::black,4,{},true};
    check(doc.addAnnotations({lens,cover},error),"overlapping lens/cover fixture");
    const auto png=tmp.filePath("redacted.png");
    check(doc.exportSecurePng(png,false,error),"secure PNG publication");
    QImage decoded(png);bool noRed=!decoded.isNull(),allCovered=noRed;
    for(int y=0;y<decoded.height();++y)for(int x=0;x<decoded.width();++x){
        const auto c=decoded.pixelColor(x,y);if(c.red()>200&&c.green()<80&&c.blue()<80)noRed=false;
        if(x>=20&&x<=29&&y>=20&&y<=29&&c!=QColor(Qt::black))allCovered=false;
    }
    const auto raw=contents(png);
    check(noRed&&allCovered&&decoded.pixel(0,0)==qRgba(0,0,0,0)&&pngWithoutPrivateMetadata(raw)&&!raw.contains("synthetic-private-metadata-marker-7392")&&
          decoded.textKeys().isEmpty(),"redecoded pixels and PNG chunk audit: no source text/EXIF/ICC/trailing data");
    check(doc.original().pixelColor(25,25)==QColor(Qt::red)&&doc.original().text("Comment")=="synthetic-private-metadata-marker-7392",
          "private original remains unchanged");
    cover.visible=false;check(doc.updateAnnotation(1,cover,error)&&!doc.exportSecurePng(tmp.filePath("hidden.png"),false,error),
          "hidden privacy cover refuses export");
    return 0;
}
