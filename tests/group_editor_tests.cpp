#include "desktop/image_document.hpp"
#include "desktop/editor_tools.hpp"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace capsnag;
static void check(bool ok,const char* name){
    if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    QString error;QImage base(100,100,QImage::Format_ARGB32);base.fill(Qt::white);
    const Annotation rectangle{EditTool::Rectangle,{10,12},{30,32},Qt::red,2,{},true};
    const Annotation stroke{EditTool::Pen,{40,40},{60,45},Qt::blue,3,{},true,{{40,40},{50,30},{60,45}}};
    const Annotation line{EditTool::Line,{70,20},{80,25},Qt::green,2,{},true};
    const std::vector<Annotation> originals={rectangle,stroke,line};
    ImageDocument doc;
    check(doc.setImage(base,error)&&doc.addAnnotations(originals,error),"three-layer fixture");
    const auto initial=doc.image();const auto before=doc.undoUsage().states;
    check(doc.translateAnnotations({0,1},{100,-100},0,error),"group move clamps collectively");
    check(doc.annotations()[0].from==QPoint(49,0)&&doc.annotations()[1].from==QPoint(79,28)&&doc.annotations()[1].to==QPoint(99,33)&&
          doc.annotations()[1].points[1]==QPoint(89,18)&&doc.annotations()[2].from==line.from,"shared displacement preserves anchors, strokes, order and unselected layer");
    check(doc.undoUsage().states==before+1&&doc.undo()&&doc.image()==initial&&doc.redo()&&doc.annotations()[0].from==QPoint(49,0),"single group history entry and exact undo/redo");
    check(doc.undo()&&doc.translateAnnotations({1,0},{3,3},8,error),"unsorted selection and common snap");
    check(doc.annotations()[0].from==QPoint(16,16)&&doc.annotations()[1].from==QPoint(46,44)&&doc.annotations()[2].from==line.from,"one snap offset for entire group");
    check(doc.undo()&&doc.alignAnnotations({0,1},LayerAlign::Left,error),"group left alignment");
    check(annotationAnchors(doc.annotations()[0]).left()==10&&annotationAnchors(doc.annotations()[1]).left()==10&&doc.annotations()[1].points[1]==QPoint(20,30),"align moves full stroke without altering shape");
    const auto aligned=doc.image();const auto history=doc.undoUsage().states;
    check(!doc.alignAnnotations({0,1},LayerAlign::Left,error)&&doc.undoUsage().states==history&&doc.image()==aligned,"already aligned no history or mutation");
    for(const auto alignment:{LayerAlign::Left,LayerAlign::HorizontalCenter,LayerAlign::Right,LayerAlign::Top,LayerAlign::VerticalCenter,LayerAlign::Bottom}){
        auto copies=originals;check(alignAnnotationGroup(copies,{0,1},base.size(),alignment,error),"all six alignments accepted");
        const auto a=annotationAnchors(copies[0]),b=annotationAnchors(copies[1]);
        bool ok=false;
        switch(alignment){
        case LayerAlign::Left:ok=a.left()==b.left();break;
        case LayerAlign::HorizontalCenter:ok=a.center().x()==b.center().x();break;
        case LayerAlign::Right:ok=a.right()==b.right();break;
        case LayerAlign::Top:ok=a.top()==b.top();break;
        case LayerAlign::VerticalCenter:ok=std::abs(a.center().y()-b.center().y())<=1;break;
        case LayerAlign::Bottom:ok=a.bottom()==b.bottom();break;
        }
        check(ok&&base.rect().contains(a)&&base.rect().contains(b)&&copies[2].from==line.from,"anchor alignment within selection bounds");
    }
    check(!doc.translateAnnotations({0,0},{1,1},0,error)&&!doc.translateAnnotations({0,99},{1,1},0,error)&&
          !doc.translateAnnotations({0},{1,1},0,error)&&!doc.translateAnnotations({0,1},{1,1},7,error),"duplicate, invalid, single indices and snap rejected");
    check(doc.image()==aligned&&doc.undoUsage().states==history,"rejected group commands unchanged");
    auto copies=originals;copies[0].visible=false;
    check(!translateAnnotationGroup(copies,{0,1},base.size(),{1,1},0,error)&&copies[1].from==stroke.from,"hidden layer group refused");
    copies=originals;copies[0].tool=EditTool::Redact;
    check(!alignAnnotationGroup(copies,{0,1},base.size(),LayerAlign::Top,error)&&copies[1].from==stroke.from,"privacy-effect group refused");
    copies=originals;copies[0].tool=EditTool::TextPatch;
    check(!translateAnnotationGroup(copies,{0,1},base.size(),{1,1},0,error),"text patch group refused");
    copies=originals;
    check(translateAnnotationGroup(copies,{0,1},base.size(),{std::numeric_limits<int>::max(),std::numeric_limits<int>::min()},16,error)&&
          annotationAnchors(copies[1]).right()==99&&annotationAnchors(copies[0]).top()==0,"overflow-safe extreme snap and clamp");
    QTemporaryDir dir;check(dir.isValid(),"project temp directory");
    const auto path=dir.filePath("group.capsnap");
    check(doc.saveProject(path,false,error),"group project saved");
    ImageDocument reopened;check(reopened.openProject(path,error)&&reopened.image()==aligned&&reopened.original()==base&&
                                 reopened.annotations()[1].points==doc.annotations()[1].points,"editable group geometry round trip");
    return 0;
}
