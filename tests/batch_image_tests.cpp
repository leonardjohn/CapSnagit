#include "desktop/batch_image.hpp"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
static QByteArray contents(QString path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return f.readAll();}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QTemporaryDir temp;check(temp.isValid(),"temporary fixture");QDir root(temp.path());check(root.mkdir("output"),"output directory");
    const auto dest=root.filePath("output");QString error;QImage source(4,3,QImage::Format_ARGB32);source.fill(Qt::transparent);source.setPixelColor(0,0,Qt::red);source.setPixelColor(3,2,Qt::blue);
    source.setText("fixture","secret-like synthetic metadata");auto input=root.filePath("source.png");check(source.save(input),"write PNG source");const auto inputBytes=contents(input);
    BatchOptions options;options.rotation=90;
    auto rotated=transformBatchImage(source,options,error);
    check(rotated.size()==QSize(3,4)&&rotated.pixelColor(2,0)==QColor(Qt::red)&&rotated.pixelColor(0,3)==QColor(Qt::blue),"clockwise rotation exact");
    check(rotated.textKeys().isEmpty()&&rotated.pixel(0,0)==0,"fresh metadata-free alpha output");
    options.rotation=0;options.grayscale=true;options.border=1;options.borderColor=QColor("#eedd11");
    auto framed=transformBatchImage(source,options,error);check(framed.size()==QSize(6,5)&&framed.pixelColor(0,0)==options.borderColor,"border dimensions/color");
    const auto gray=framed.pixelColor(1,1);check(gray.red()==gray.green()&&gray.green()==gray.blue()&&gray.alpha()==255&&framed.pixel(2,1)==0,"grayscale preserves alpha");
    options={};options.maxSide=2;const auto small=transformBatchImage(source,options,error);check(small.width()==2&&small.height()>=1&&small.height()<=2,"resize long side with integer aspect rounding");
    options.maxSide=10;check(transformBatchImage(source,options,error).size()==source.size(),"never upscale");
    options={};options.format="jpeg";auto opaque=transformBatchImage(source,options,error);
    check(opaque.pixelColor(1,1)==QColor(Qt::white)&&!opaque.hasAlphaChannel(),"JPEG white composite");
    options={};std::vector<BatchItem> items;auto missing=root.filePath("missing.png");
    check(prepareBatch({input,missing,input},dest,options,items,error)&&items.size()==3&&items[0].preflightError.isEmpty()&&!items[1].preflightError.isEmpty()&&!items[2].preflightError.isEmpty(),"per-item missing and duplicate preflight");
    check(runBatchItem(items[0],options,error),"actual PNG encoder and publication");
    const auto output=items[0].destination;QImageReader reader(output);const auto reopened=reader.read();
    check(!reopened.isNull()&&reopened.size()==source.size()&&reopened.pixelColor(0,0)==QColor(Qt::red)&&reopened.pixel(1,1)==0&&reopened.textKeys().isEmpty(),"output pixels and stripped metadata");
    const auto saved=contents(output);check(!runBatchItem(items[0],options,error)&&contents(output)==saved&&contents(input)==inputBytes,"existing target refused, originals untouched");
    check(!runBatchItem(items[1],options,error)&&!QFileInfo::exists(items[1].destination),"failed input creates no output");
    options.prefix="alternate";check(prepareBatch({input},dest,options,items,error)&&items[0].preflightError.isEmpty(),"new batch output plan");
    QFile collision(QDir(dest).filePath("ALTERNATE-001.PNG"));check(collision.open(QIODevice::WriteOnly)&&collision.write("sentinel")==8,"write case-collision fixture");collision.close();
    check(!runBatchItem(items[0],options,error)&&contents(collision.fileName())=="sentinel","late case-folded collision refused");
    options.prefix="../bad";check(!prepareBatch({input},dest,options,items,error)&&items.size()==1,"unsafe prefix rejected preserves plan");
    options={};options.prefix="corrupt";const auto corrupt=root.filePath("corrupt.png");QFile bad(corrupt);check(bad.open(QIODevice::WriteOnly)&&bad.write("bad image")==9,"write corrupt input");bad.close();
    check(prepareBatch({corrupt},dest,options,items,error)&&!runBatchItem(items[0],options,error)&&!QFileInfo::exists(items[0].destination),"corrupt decode no publication");
    check(!prepareBatch({},dest,options,items,error)&&!prepareBatch({input},root.filePath("absent"),options,items,error),"invalid input list/destination");
#ifndef Q_OS_WIN
    const auto symlink=root.filePath("link.png");check(QFile::link(input,symlink),"create source symlink");check(prepareBatch({symlink},dest,options,items,error)&&!items[0].preflightError.isEmpty(),"source symlink refused");
#endif
    check(QDir(dest).entryList(QStringList{".capsnag-batch-*"},QDir::Dirs|QDir::Hidden|QDir::NoDotAndDotDot).isEmpty(),"staging cleanup");
    check(contents(input)==inputBytes,"original bytes unchanged");
    return 0;
}
