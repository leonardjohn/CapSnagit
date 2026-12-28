#include "desktop/guide_document.hpp"
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){
    if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<label<<'\n';
}
static QByteArray read(const QString& path){
    QFile file(path);if(!file.open(QIODevice::ReadOnly))return {};return file.readAll();
}
static bool write(const QString& path,const QByteArray& bytes){
    QFile file(path);return file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size();
}
static int pages(const QByteArray& pdf){
    if(!pdf.startsWith("%PDF-")||!pdf.contains("%%EOF"))return -1;
    static const QRegularExpression page(QStringLiteral("/Type\\s*/Page\\b"));
    auto m=page.globalMatch(QString::fromLatin1(pdf));int n=0;while(m.hasNext()){m.next();++n;}return n;
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QString error;
    QTemporaryDir dir;check(dir.isValid(),"temporary compact guide directory");
    GuideDocument guide;guide.title=QStringLiteral("Compact synthetic workflow");guide.layout=GuideLayout::Compact;
    QImage wide(320,120,QImage::Format_ARGB32);wide.fill(Qt::red);
    wide.setText(QStringLiteral("private"),QStringLiteral("compact source metadata sentinel"));
    QImage tall(100,240,QImage::Format_ARGB32);tall.fill(Qt::blue);
    for(int i=0;i<5;++i){
        check(appendGuideStep(guide,i%2?wide:tall,QStringLiteral("Instruction %1").arg(i+1),error),"append reviewed synthetic step");
        guide.steps.back().marker=QPoint(i,i+1);
    }
    auto path=dir.filePath(QStringLiteral("compact.capguide"));
    check(writeGuideFile(path,guide,false,error),"schema-2 compact guide saved");
    const auto bytes=read(path);
    check(bytes.startsWith("CAPGUID1")&&bytes.contains("\"schema\":2")&&bytes.contains("\"layout\":2")&&
          !bytes.contains("compact source metadata sentinel"),"compact schema and clean flattened payload");
    GuideDocument reopened;
    check(readGuideFile(path,reopened,error)&&reopened.layout==GuideLayout::Compact&&reopened.steps.size()==guide.steps.size(),
          "compact guide can reopen");
    bool same=true;
    for(std::size_t i=0;i<guide.steps.size();++i){
        const auto& a=guide.steps[i];const auto& b=reopened.steps[i];
        same=same&&a.description==b.description&&a.marker==b.marker&&a.image==b.image;
    }
    check(same,"roundtrip retains ordered text, markers and pixels");
    auto corrupt=bytes;corrupt.replace("\"schema\":2","\"schema\":1");
    const auto bad=dir.filePath(QStringLiteral("invalid.capguide"));
    check(corrupt!=bytes&&write(bad,corrupt)&&!readGuideFile(bad,reopened,error)&&reopened.layout==GuideLayout::Compact&&
          reopened.steps.size()==5,"schema-1 compact mismatch rejected without changing existing guide");
    corrupt=bytes;corrupt.replace("\"layout\":2","\"layout\":1");
    check(corrupt!=bytes&&write(bad,corrupt)&&!readGuideFile(bad,reopened,error),"schema-2 legacy-layout mismatch rejected");
    corrupt=bytes;corrupt.replace("\"schema\":2","\"schema\":3");
    check(corrupt!=bytes&&write(bad,corrupt)&&!readGuideFile(bad,reopened,error),"unknown schema rejected");

    auto pdf=dir.filePath(QStringLiteral("compact.pdf"));
    check(exportGuidePdf(pdf,reopened,false,error),"compact PDF export");
    const auto compact=read(pdf);
    check(pages(compact)==3&&!compact.contains("compact source metadata sentinel"),"five short steps produce three clean PDF pages");
    check(!exportGuidePdf(pdf,reopened,false,error)&&read(pdf)==compact,"explicit replacement required");
    reopened.steps[2].description=QStringLiteral("Detailed instruction\n").repeated(20)+QStringLiteral("Final line");
    check(exportGuidePdf(pdf,reopened,true,error)&&pages(read(pdf))==3,
          "long third step receives its own page between two short pairs");
    reopened.steps[1].description=reopened.steps[2].description;
    check(exportGuidePdf(pdf,reopened,true,error)&&pages(read(pdf))==4,
          "long adjacent steps each use full pages; preceding short step not dropped");
    reopened.layout=GuideLayout::InstructionFirst;
    check(exportGuidePdf(pdf,reopened,true,error)&&pages(read(pdf))==5,"legacy layout remains one page per step");
    auto legacy=dir.filePath(QStringLiteral("legacy.capguide"));
    check(writeGuideFile(legacy,reopened,false,error)&&read(legacy).contains("\"schema\":1")&&
          readGuideFile(legacy,reopened,error)&&reopened.layout==GuideLayout::InstructionFirst,"old format remains schema 1");
    reopened.layout=GuideLayout::Compact;
    reopened.steps[0].description=QString(maxGuideDescription+1,QChar(u'x'));
    const auto prior=read(pdf);
    check(!exportGuidePdf(pdf,reopened,true,error)&&read(pdf)==prior,"invalid text cannot replace prior PDF");
    reopened.steps[0].description.clear();
    reopened.steps.clear();
    for(int i=0;i<maxGuideSteps;++i)reopened.steps.push_back(guide.steps[0]);
    const auto full=dir.filePath(QStringLiteral("full.pdf"));
    check(exportGuidePdf(full,reopened,false,error)&&pages(read(full))==16,"32 short steps produce 16 pages");
    reopened.steps.resize(1);
    const auto single=dir.filePath(QStringLiteral("single.pdf"));
    check(exportGuidePdf(single,reopened,false,error)&&pages(read(single))==1,"singleton compact PDF stays one page");
}
