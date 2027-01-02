#include "desktop/local_image_ops.hpp"
#include "desktop/image_document.hpp"
#include <QGuiApplication>
#include <QPainter>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QString error;
    QImage source(20,16,QImage::Format_ARGB32);source.fill(Qt::white);
    for(int y=2;y<=5;++y)for(int x=3;x<=7;++x)source.setPixelColor(x,y,QColor("#224488"));
    source.setPixelColor(8,5,QColor("#25478b"));source.setPixelColor(9,6,QColor("#224488"));source.setPixelColor(18,12,QColor("#224488"));
    const auto original=source.copy();
    PixelMask mask;
    check(connectedColorMask(source,source.rect(),{3,2},0,mask,error)&&mask.count==20&&mask.bounds==QRect(3,2,5,4),"exact connected color");
    const auto shown=maskPreview(source,mask,error);
    check(shown.pixel(3,2)==qRgba(255,70,175,255)&&shown.pixel(18,12)==source.pixel(18,12),"mask review highlights only selected pixels");
    auto removed=replaceMaskedPixels(source,mask,Qt::transparent,error);
    check(!removed.isNull()&&removed.pixel(3,2)==0&&removed.pixel(8,5)==source.pixel(8,5)&&removed.pixel(18,12)==source.pixel(18,12),"transparent removal zeros RGBA");
    check(source==original,"source unchanged");
    check(connectedColorMask(source,source.rect(),{3,2},4,mask,error)&&mask.count==21&&mask.bounds==QRect(3,2,6,4),"tolerance and four-connected diagonal rejection");
    check(connectedColorMask(source,QRect(3,2,2,2),{3,2},4,mask,error)&&mask.count==4,"region clips mask");
    const auto prior=mask.count;check(!connectedColorMask(source,QRect(3,2,2,2),{0,0},0,mask,error)&&mask.count==prior,"invalid seed preserves mask");
    check(!connectedColorMask(source,source.rect(),{3,2},65,mask,error),"invalid tolerance");
    check(connectedColorMask(source,source.rect(),{3,2},0,mask,error),"restore selected mask");
    auto moved=moveMaskedPixels(source,mask,{2,1},QColor("#ffcc00"),error);
    check(!moved.isNull()&&moved.pixelColor(3,2)==QColor("#ffcc00")&&moved.pixelColor(5,3)==QColor("#224488")&&moved.pixelColor(9,6)==QColor("#224488"),"overlap-safe move and opaque repair");
    check(moved.pixel(18,12)==source.pixel(18,12)&&moved.pixel(0,0)==source.pixel(0,0),"pixels outside selection/destination retained");
    check(moveMaskedPixels(source,mask,{100,0},Qt::transparent,error).isNull()&&moveMaskedPixels(source,mask,{},Qt::white,error).isNull(),"out of bounds and zero move rejected");
    check(replaceMaskedPixels(source,mask,QColor(0,0,0,127),error).isNull(),"partial repair color rejected");
    auto bad=mask;bad.bits[0]=2;check(replaceMaskedPixels(source,bad,Qt::white,error).isNull(),"malformed mask rejected");
    QImage alpha(5,5,QImage::Format_ARGB32);alpha.fill(Qt::transparent);alpha.setPixelColor(1,1,QColor(255,0,0,128));alpha.setPixelColor(2,1,QColor(255,0,0,255));
    alpha.setPixelColor(1,3,QColor(0,0,255,255));
    check(connectedColorMask(alpha,alpha.rect(),{1,1},0,mask,error)&&mask.count==1,"alpha participates in seed selection");
    auto alphaMove=moveMaskedPixels(alpha,mask,{0,2},Qt::transparent,error);
    check(alphaMove.pixel(1,1)==0&&alphaMove.pixelColor(1,3)==QColor(255,0,0,128)&&alphaMove.pixelColor(2,1)==QColor(Qt::red),"alpha move preserves exact RGBA over opaque destination");
    QImage transparentMove(3,3,QImage::Format_ARGB32);transparentMove.fill(Qt::white);transparentMove.setPixel(1,1,qRgba(0,0,0,0));transparentMove.setPixelColor(1,2,QColor(0,0,255));
    check(connectedColorMask(transparentMove,transparentMove.rect(),{1,1},0,mask,error)&&mask.count==1,"fully transparent object pixel can be selected");
    auto clearedDestination=moveMaskedPixels(transparentMove,mask,{0,1},Qt::transparent,error);
    check(!clearedDestination.isNull()&&clearedDestination.pixel(1,1)==0&&clearedDestination.pixel(1,2)==0,"fully transparent selected pixel clears opaque destination exactly");
    QImage ui(120,80,QImage::Format_ARGB32);ui.fill(Qt::white);
    {QPainter p(&ui);p.fillRect(QRect(10,10,30,20),QColor("#2868a8"));p.fillRect(QRect(56,30,44,32),QColor("#a04828"));p.fillRect(QRect(1,1,2,2),Qt::black);}
    std::vector<GeometryCandidate> candidates;
    check(simplifyCandidates(ui,ui.rect(),{0,0},10,16,16,candidates,error)&&candidates.size()==2,"two large components, tiny fragment ignored");
    check(candidates[0].bounds==QRect(56,30,44,32)&&candidates[1].bounds==QRect(10,10,30,20),"components ordered by size and exact bounds");
    auto layers=simplificationLayers(ui.rect(),Qt::white,candidates,error);
    check(layers.size()==3&&layers[0].tool==EditTool::FilledRectangle&&layers[1].tool==EditTool::FilledRectangle,"editable background and rectangles");
    auto simple=renderAnnotations(ui,layers,error);check(simple.pixelColor(1,1)==QColor(Qt::white)&&simple.pixelColor(11,11)==QColor("#2868a8")&&simple.pixelColor(57,31)==QColor("#a04828"),"simplified preview and colors");
    ImageDocument doc;check(doc.setImage(ui,error)&&doc.addAnnotations(layers,error)&&doc.annotations().size()==3&&doc.undo()&&doc.image()==ui,"atomic overlay with undo and original");
    check(!simplifyCandidates(ui,ui.rect(),{0,0},10,0,16,candidates,error)&&candidates.size()==2,"invalid grouping preserves candidates");
    auto invalid=candidates;invalid[0].bounds=QRect(-1,-1,10,10);check(simplificationLayers(ui.rect(),Qt::white,invalid,error).empty(),"invalid candidate rejected");
    QImage many(90,90,QImage::Format_ARGB32);many.fill(Qt::white);
    {QPainter p(&many);for(int y=2;y<86;y+=6)for(int x=2;x<86;x+=6)p.fillRect(QRect(x,y,3,3),Qt::black);}
    check(simplifyCandidates(many,many.rect(),{0,0},0,16,4,candidates,error)&&candidates.size()==maxSimplifiedCandidates,"candidate count capped");
    check(candidates[0].bounds==QRect(2,2,3,3),"deterministic tie order");
    QImage oversized(2049,2049,QImage::Format_ARGB32);oversized.fill(Qt::white);
    check(!connectedColorMask(oversized,oversized.rect(),{0,0},0,mask,error)&&!simplifyCandidates(oversized,oversized.rect(),{0,0},0,16,4,candidates,error),"bounded work region");
    check(connectedColorMask(oversized,QRect(0,0,8,8),{0,0},0,mask,error)&&mask.count==64,"small region in large source supported");
    return 0;
}
