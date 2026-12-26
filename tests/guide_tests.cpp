#include "desktop/guide_document.hpp"
#include "desktop/capture_support.hpp"
#include <QGuiApplication>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){
    if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<label<<'\n';
}
static QByteArray read(const QString& path){QFile file(path);if(!file.open(QIODevice::ReadOnly))return {};return file.readAll();}
static bool write(const QString& path,const QByteArray& bytes){QFile file(path);return file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size();}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QString error;
    QImage fixture(32,24,QImage::Format_ARGB32);
    fixture.fill(Qt::red);fixture.setText(QStringLiteral("fixture"),QStringLiteral("source metadata sentinel"));
    for(int y=2;y<7;++y)for(int x=3;x<10;++x)fixture.setPixelColor(x,y,QColor(12,34,56,128));
    for(int y=15;y<20;++y)for(int x=20;x<29;++x)fixture.setPixelColor(x,y,Qt::blue);
    const std::vector<QRect> regions{QRect(3,2,7,5),QRect(20,15,9,5)};
    const auto combined=composeSelectedRegions(fixture,regions,error);
    check(!combined.isNull()&&combined.size()==QSize(26,18),"selected areas preserve physical bounding dimensions");
    check(combined.pixel(0,0)==fixture.pixel(3,2)&&combined.pixel(25,17)==fixture.pixel(28,19),"selected pixels preserved including alpha");
    bool gapsClean=true;
    for(int y=0;y<combined.height();++y)for(int x=0;x<combined.width();++x){
        const QPoint source(x+3,y+2);
        if(!regions[0].contains(source)&&!regions[1].contains(source)&&combined.pixel(x,y)!=0)gapsClean=false;
    }
    check(gapsClean&&combined.textKeys().isEmpty(),"unselected gaps fully zero and source metadata omitted");
    check(composeSelectedRegions(fixture,{QRect(1,1,8,8),QRect(3,3,8,8)},error).isNull(),"overlapping areas rejected");
    check(composeSelectedRegions(fixture,{QRect(0,0,1,1),QRect(31,22,2,2)},error).isNull(),"out-of-bounds area rejected");
    check(composeSelectedRegions(fixture,{QRect(0,0,1,1)},error).isNull(),"single area refused");
    check(composeSelectedRegions(fixture,{QRect(0,0,1,1),QRect(1,0,1,1)},error).size()==QSize(2,1),"adjacent one-pixel regions accepted");
    std::vector<QRect> excess(17,QRect(0,0,1,1));check(composeSelectedRegions(fixture,excess,error).isNull(),"region count cap");

    SequenceGate gate;check(!gate.canCapture()&&!gate.admitFrame()&&!gate.start(0)&&!gate.start(maxGuideSteps+1),"inactive and invalid sequence refused");
    check(gate.start(2)&&!gate.start(2)&&gate.canCapture()&&gate.admitFrame()&&gate.captured()==1,"sequence requires explicit start and admits first frame");
    check(gate.admitFrame()&&gate.captured()==2&&!gate.canCapture()&&!gate.admitFrame(),"sequence count stops further frames");
    check(gate.start(3)&&gate.admitFrame(),"explicit new sequence starts");
    gate.stop();check(!gate.canCapture()&&!gate.admitFrame()&&gate.captured()==1,"stop prevents stale timer callbacks");

    GuideDocument guide;guide.title=QStringLiteral("Synthetic workflow");guide.layout=GuideLayout::InstructionFirst;
    QImage alpha(20,16,QImage::Format_ARGB32);alpha.fill(QColor(255,0,0,0));alpha.setText(QStringLiteral("private"),QStringLiteral("metadata sentinel"));
    check(appendGuideStep(guide,alpha,QStringLiteral("First instruction"),error),"first step appended");
    check(guide.steps[0].image.pixelColor(0,0)==QColor(Qt::white)&&guide.steps[0].image.textKeys().isEmpty()&&
          guide.steps[0].image.format()==QImage::Format_RGB32,"step flattens alpha onto white and strips source metadata");
    check(appendGuideStep(guide,fixture,QStringLiteral("Second instruction"),error),"second step appended");
    guide.steps[1].marker=QPoint(3,5);
    check(moveGuideStep(guide,1,0)&&guide.steps[0].description==QStringLiteral("Second instruction")&&guide.steps[0].marker==QPoint(3,5),"reorder retains image and marker");
    check(!moveGuideStep(guide,-1,1)&&!moveGuideStep(guide,0,2),"invalid reorder preserves guide");
    check(!appendGuideStep(guide,fixture,QString(maxGuideDescription+1,QChar(u'x')),error)&&guide.steps.size()==2,"invalid description fails without partial append");
    auto invalid=guide;invalid.steps[0].marker=QPoint(-1,2);
    check(!validateGuide(invalid,error),"half-specified marker rejected");
    invalid=guide;invalid.title=QStringLiteral("Bad\nTitle");check(!validateGuide(invalid,error),"multiline title refused");
    GuideDocument full;QImage pixelBudget(2048,2048,QImage::Format_RGB32);pixelBudget.fill(Qt::white);
    for(int i=0;i<8;++i)full.steps.push_back({pixelBudget,{},QPoint(-1,-1)});
    check(validateGuide(full,error)&&guidePixels(full)==maxGuidePixels&&!appendGuideStep(full,fixture,{},error),"combined pixel budget enforced before appending");
    full.steps.clear();for(int i=0;i<maxGuideSteps;++i)full.steps.push_back(guide.steps[0]);
    check(validateGuide(full,error)&&!appendGuideStep(full,fixture,{},error),"guide count cap");

    QTemporaryDir dir;check(dir.isValid(),"temporary guide test directory");
    const auto path=dir.filePath(QStringLiteral("fixture.capguide"));
    check(writeGuideFile(path,guide,false,error),"private guide saved");
    const auto bytes=read(path);
    check(bytes.startsWith("CAPGUID1")&&!bytes.contains("source metadata sentinel")&&!bytes.contains("metadata sentinel"),"bounded independent guide framing and no inherited textual metadata");
    check(!writeGuideFile(path,guide,false,error)&&read(path)==bytes,"unapproved guide overwrite refused");
    GuideDocument reopened;check(readGuideFile(path,reopened,error)&&reopened.title==guide.title&&reopened.layout==guide.layout&&
        reopened.steps.size()==2&&reopened.steps[0].marker==guide.steps[0].marker&&reopened.steps[0].description==guide.steps[0].description&&
        reopened.steps[0].image==guide.steps[0].image,"editable guide roundtrip preserves order, marker, text and pixels");
    const auto invalidPath=dir.filePath(QStringLiteral("invalid.capguide"));
    auto reject=[&](const QByteArray& data,const char* label){
        check(write(invalidPath,data)&&!readGuideFile(invalidPath,reopened,error)&&reopened.title==guide.title&&reopened.steps.size()==2,label);
    };
    reject(bytes.left(bytes.size()-1),"truncated guide rejected without replacing workspace");
    reject(bytes+"extra","trailing bytes rejected");
    auto corrupt=bytes;corrupt[8]=char(0x7f);reject(corrupt,"oversized manifest length rejected");
    corrupt=bytes;corrupt.replace("\"schema\":1","\"schema\":2");check(corrupt!=bytes,"schema corruption fixture changed");reject(corrupt,"unknown schema rejected");
    corrupt=bytes;corrupt.replace("\"markerX\":3","\"markerX\":-");reject(corrupt,"invalid marker metadata rejected");
    corrupt=bytes;corrupt.replace("\"width\":32","\"width\":31");check(corrupt!=bytes,"image-size fixture changed");reject(corrupt,"PNG dimensions must match manifest");
    check(!writeGuideFile(dir.filePath(QStringLiteral("wrong.txt")),guide,false,error),"wrong guide extension refused");

    const auto pdfPath=dir.filePath(QStringLiteral("guide.pdf"));
    check(exportGuidePdf(pdfPath,reopened,false,error),"instruction-first multi-page PDF export");
    const auto pdf=read(pdfPath);
    static const QRegularExpression page(QStringLiteral("/Type\\s*/Page\\b"));
    const auto pdfText=QString::fromLatin1(pdf);
    auto pages=page.globalMatch(pdfText);int pageCount=0;while(pages.hasNext()){pages.next();++pageCount;}
    check(pdf.startsWith("%PDF-")&&pdf.contains("%%EOF")&&pageCount==2,"valid PDF framing and two page objects");
    check(!pdf.contains("metadata sentinel")&&!exportGuidePdf(pdfPath,reopened,false,error)&&read(pdfPath)==pdf,"PDF metadata sentinel absent and no silent overwrite");
    reopened.layout=GuideLayout::Illustrated;
    check(exportGuidePdf(pdfPath,reopened,true,error)&&read(pdfPath).startsWith("%PDF-"),"illustrated layout and explicitly approved overwrite");
    auto empty=GuideDocument{};check(!exportGuidePdf(dir.filePath(QStringLiteral("empty.pdf")),empty,false,error)&&
        !QFileInfo::exists(dir.filePath(QStringLiteral("empty.pdf"))),"empty guide cannot produce PDF");
}
