#include "desktop/image_document.hpp"
#include "desktop/image_storage.hpp"
#include <QGuiApplication>
#include <QElapsedTimer>
#include <cstdlib>
#include <iostream>
#include <utility>
using namespace capsnag;
static void check(bool pass,const char* name){
    if(!pass){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
static bool withinHistory(const ImageDocument& d){
    const auto u=d.undoUsage(),r=d.redoUsage();
    return u.states<=maxHistoryStates&&r.states<=maxHistoryStates&&
        u.estimatedBytes<=maxHistoryBytes&&r.estimatedBytes<=maxHistoryBytes;
}
static Annotation rectangle(int i){
    const auto x=30+(i%10)*200,y=30+(i/10)*150;
    return {EditTool::FilledRectangle,{x,y},{x+80,y+50},QColor(30,120,210,255),2,{},true};
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    ImageDocument doc;QString error;QElapsedTimer timer;
    QImage highDepth(32,32,QImage::Format_RGBA64);highDepth.fill(Qt::green);
    check(validRasterStorage(highDepth)&&doc.setImage(highDepth,error)&&doc.original().format()==QImage::Format_RGBA64,
          "supported high-depth raster accepted without format conversion");
    QImage invalid(32769,1,QImage::Format_ARGB32);
    const auto prior=doc.image().cacheKey();
    check(!invalid.isNull()&&!doc.setImage(invalid,error)&&!doc.apply(invalid,error)&&doc.image().cacheKey()==prior&&
          doc.workspace().width()==32,"invalid source and edit preserve current state");
    timer.start();bool valid=true;
    for(int i=0;i<100;++i){
        QImage frame(1920,1080,QImage::Format_ARGB32);frame.fill(qRgb(i,20,40));
        valid=valid&&doc.setImage(std::move(frame),error)&&doc.image().pixel(0,0)==qRgb(i,20,40)&&
              doc.annotations().empty()&&!doc.canUndo()&&!doc.canRedo();
    }
    check(valid,"100 allocated 1080p synthetic image replacements");
    std::cout<<"METRIC synthetic_1080p_replacements_ms="<<timer.elapsed()<<" count=100\n";
    timer.restart();
    for(int i=0;i<30;++i){
        const QSize size=i%2?QSize(2160,3840):QSize(3840,2160);
        QImage frame(size,QImage::Format_ARGB32);frame.fill(qRgb(15,i,30));
        valid=valid&&doc.setImage(std::move(frame),error)&&doc.image().size()==size&&
              doc.image().pixel(0,0)==qRgb(15,i,30)&&doc.undoUsage().states==0&&doc.redoUsage().states==0;
    }
    check(valid,"30 allocated synthetic 4K portrait/landscape replacements");
    std::cout<<"METRIC synthetic_4k_replacements_ms="<<timer.elapsed()<<" count=30\n";
    QImage large(3840,2160,QImage::Format_ARGB32);large.fill(Qt::white);
    check(doc.setImage(std::move(large),error),"4K document prepared");
    std::vector<Annotation> layers;
    for(int i=0;i<maxAnnotations;++i)layers.push_back(rectangle(i));
    timer.restart();
    check(doc.addAnnotations(layers,error)&&doc.annotations().size()==std::size_t(maxAnnotations)&&
          doc.image().pixelColor(60,60)==QColor(30,120,210,255)&&doc.original().pixelColor(60,60)==QColor(Qt::white)&&
          withinHistory(doc),"100-object 4K batch render; source unchanged");
    std::cout<<"METRIC synthetic_4k_100_object_commit_ms="<<timer.elapsed()<<" count=100\n";
    const auto rendered=doc.image().cacheKey();
    check(!doc.addAnnotation(rectangle(0),error)&&doc.image().cacheKey()==rendered&&doc.annotations().size()==100,
          "101st object refused without mutation");
    check(doc.undo()&&doc.annotations().empty()&&doc.redo()&&doc.annotations().size()==100&&withinHistory(doc),
          "large layered document undo and redo");
    // Distinct 4K raster edits accumulate near history byte cap; no timing threshold.
    timer.restart();
    for(int i=0;i<7;++i){
        QImage next(3840,2160,QImage::Format_ARGB32);next.fill(qRgb(20,50,i));
        valid=valid&&doc.apply(std::move(next),error)&&withinHistory(doc);
    }
    check(valid&&doc.undoUsage().states>=1&&doc.undoUsage().states<7,
          "byte-limited history evicts old distinct 4K images");
    int undone=0;
    while(doc.canUndo()){if(!doc.undo()||!withinHistory(doc)||++undone>int(maxHistoryStates))check(false,"bounded byte undo");}
    int redone=0;
    while(doc.canRedo()){if(!doc.redo()||!withinHistory(doc)||++redone>int(maxHistoryStates))check(false,"bounded byte redo");}
    check(undone>0&&redone>0,"byte-limited history steps remain usable");
    std::cout<<"METRIC synthetic_4k_raster_history_ms="<<timer.elapsed()<<" edits=7 undo="<<undone<<" redo="<<redone<<'\n';
    QImage small(128,128,QImage::Format_ARGB32);small.fill(Qt::white);
    check(doc.setImage(small,error)&&doc.undoUsage().states==0&&doc.redoUsage().states==0,"replacement clears both stacks");
    for(int i=0;i<25;++i){
        QImage next=small;next.fill(qRgb(i,100,90));
        valid=valid&&doc.apply(std::move(next),error)&&withinHistory(doc);
    }
    check(valid&&doc.undoUsage().states==maxHistoryStates,"20-state count cap");
    check(doc.undo()&&doc.canRedo()&&doc.setImage(small,error)&&!doc.canUndo()&&!doc.canRedo(),"new image clears redo");
    return 0;
}
