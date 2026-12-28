#include "desktop/image_document.hpp"
#include "desktop/editor_tools.hpp"
#include <QFile>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){
    if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<label<<'\n';
}
static bool ink(const QColor& p){return p.red()>180&&p.green()<100&&p.blue()<100;}
static int countInk(const QImage& image,QRect rect){
    int count=0;
    for(int y=rect.top();y<=rect.bottom();++y)for(int x=rect.left();x<=rect.right();++x)
        if(ink(image.pixelColor(x,y)))++count;
    return count;
}
static QByteArray read(const QString& path){
    QFile file(path);if(!file.open(QIODevice::ReadOnly))return {};return file.readAll();
}
static bool write(const QString& path,const QByteArray& bytes){
    QFile file(path);return file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size();
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QString error;
    QImage base(160,110,QImage::Format_ARGB32);base.fill(Qt::white);
    const Annotation legacy{EditTool::Arrow,{20,40},{120,40},Qt::red,4,{},true};
    auto open=legacy;open.tool=EditTool::ArrowOpen;
    auto doubleHead=legacy;doubleHead.tool=EditTool::ArrowDouble;
    auto dash=legacy;dash.tool=EditTool::DashedLine;
    const auto l=renderAnnotations(base,{legacy},error),o=renderAnnotations(base,{open},error),
               d=renderAnnotations(base,{doubleHead},error),s=renderAnnotations(base,{dash},error);
    check(!l.isNull()&&!o.isNull()&&!d.isNull()&&!s.isNull()&&l!=o&&l!=d&&o!=d&&s!=l,
          "legacy arrow and all three new styles render separately");
    check(countInk(d,QRect(22,30,18,7))>0&&countInk(o,QRect(22,30,18,7))==0,
          "double arrow has a second head at the start");
    check(countInk(o,QRect(99,30,21,7))>0&&countInk(o,QRect(99,44,21,7))>0,
          "open head renders separate wings at its end");
    const int row=countInk(s,QRect(24,40,90,1));
    check(row>0&&row<90,"dashed line contains both visible ink and gaps");
    check(base.pixelColor(25,40)==QColor(Qt::white)&&base.pixelColor(100,40)==QColor(Qt::white),
          "rendering preserves base image");
    for(auto tool:{EditTool::ArrowOpen,EditTool::ArrowDouble,EditTool::DashedLine}){
        auto item=legacy;item.tool=tool;
        EditTool decoded=EditTool::Arrow;
        check(parseAnnotationName(annotationName(tool),decoded)&&decoded==tool&&styleable(tool)&&
              usesLineStyleSchema(tool)&&!usesLegacyAnnotationSchema(tool),"new style name and brush support");
        for(auto target:{QPoint(21,40),QPoint(20,41),QPoint(19,39),QPoint(20,80),QPoint(1,40)}){
            item.to=target;item.thickness=1;
            check(validAnnotation(item,base.size(),error)&&!renderAnnotations(base,{item},error).isNull(),
                  "short, reversed and vertical line remains renderable");
        }
        auto invalid=item;invalid.to=invalid.from;
        check(!validAnnotation(invalid,base.size(),error),"coincident anchors refused");
        invalid=item;invalid.text=QStringLiteral("unexpected");
        check(!validAnnotation(invalid,base.size(),error),"line style does not store unrelated text");
        invalid=item;invalid.asset="unexpected";
        check(!validAnnotation(invalid,base.size(),error),"line style does not permit assets");
    }
    ImageDocument doc;
    doubleHead.from={20,67};doubleHead.to={120,67};
    dash.from={20,90};dash.to={120,90};
    Annotation stamp{EditTool::Stamp,{133,12},{151,32},Qt::blue,2,QStringLiteral("check"),true};
    check(doc.setImage(base,error)&&doc.addAnnotations({open,doubleHead,dash,stamp},error),"mixed editable schema-4 style and original stamp fixture");
    const auto initial=doc.image();
    auto switched=doc.annotations()[0];switched.tool=EditTool::DashedLine;
    check(doc.updateAnnotation(0,switched,error)&&doc.annotations()[0].from==open.from&&
          doc.annotations()[0].to==open.to&&doc.image()!=initial&&doc.undo()&&doc.image()==initial,
          "line family style can change in one undoable layer edit");

    auto revised=doc.annotations()[0];revised.color=Qt::blue;revised.thickness=7;
    check(doc.updateAnnotation(0,revised,error)&&doc.image()!=initial&&doc.annotations()[0].tool==EditTool::ArrowOpen,
          "edit brush properties without losing the style");
    check(doc.undo()&&doc.image()==initial&&doc.redo()&&doc.annotations()[0].color==QColor(Qt::blue),
          "style edit undo and redo");
    check(doc.translateAnnotations({0,1},{2,3},0,error)&&doc.annotations()[0].from==QPoint(22,43)&&
          doc.annotations()[1].from==QPoint(22,70)&&doc.annotations()[2].from==QPoint(20,90),
          "group translation respects new styles and unselected layers");
    const auto moved=doc.image();
    QTemporaryDir dir;check(dir.isValid(),"temporary project directory");
    const auto path=dir.filePath(QStringLiteral("styles.capsnap"));
    check(doc.saveProject(path,false,error),"schema-4 project saved");
    const auto bytes=read(path);
    check(bytes.contains("\"schema\":4")&&bytes.contains("arrow-open")&&bytes.contains("arrow-double")&&
          bytes.contains("line-dashed")&&bytes.contains("stampPng"),"schema 4 identifies new styles and existing assets");
    ImageDocument reopened;
    check(reopened.openProject(path,error)&&reopened.image()==moved&&reopened.original()==base&&
          reopened.annotations().size()==4&&reopened.annotations()[0].tool==EditTool::ArrowOpen&&
          reopened.annotations()[1].tool==EditTool::ArrowDouble&&reopened.annotations()[2].tool==EditTool::DashedLine&&
          reopened.annotations()[3].text==QStringLiteral("check"),"mixed schema-4 project roundtrip");
    auto corrupt=bytes;corrupt.replace("\"schema\":4","\"schema\":3");
    const auto bad=dir.filePath(QStringLiteral("invalid.capsnap"));
    check(corrupt!=bytes&&write(bad,corrupt)&&!reopened.openProject(bad,error)&&reopened.image()==moved,
          "older schema cannot silently read new line tools");
    corrupt=bytes;corrupt.replace("\"schema\":4","\"schema\":5");
    check(write(bad,corrupt)&&!reopened.openProject(bad,error)&&reopened.image()==moved,"unknown future schema rejected");
    check(doc.setImage(base,error)&&doc.addAnnotation(legacy,error),"legacy-only fixture");
    const auto oldPath=dir.filePath(QStringLiteral("legacy.capsnap"));
    check(doc.saveProject(oldPath,false,error)&&read(oldPath).contains("\"schema\":1")&&
          reopened.openProject(oldPath,error)&&reopened.image()==l,"existing arrow and schema-1 rendering unchanged");
}
