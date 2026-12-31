#include "desktop/edit_operations.hpp"
#include "desktop/image_document.hpp"
#include <QGuiApplication>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){
    if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QString error;
    QImage source(96,80,QImage::Format_ARGB32);
    for(int y=0;y<80;++y)for(int x=0;x<96;++x)source.setPixel(x,y,qRgba(x,y,(x*11+y*3)%251,1+(x+y)%255));
    auto a=source.copy(0,0,96,50),b=source.copy(0,30,96,50);
    a.setText("fixture","source metadata");
    ManualSeamResult result;
    check(composeManualSeam(a,b,StitchAxis::Vertical,20,10,result,error)&&result.image==source&&
          result.comparedPixels==1920&&result.differentPixels==0,"exact vertical seam reconstruction and counts");
    check(result.image.textKeys().isEmpty()&&a.text("fixture")=="source metadata","fresh result without source metadata");
    b.setPixel(1,0,qRgba(190,90,12,180));b.setPixel(3,10,qRgba(70,220,31,195));b.setPixel(4,19,qRgba(71,221,32,196));
    bool tolerantUsed=false;
    check(appendScrollFrame(a,b,error,StitchAxis::Vertical,true,&tolerantUsed)==source&&tolerantUsed,"confidence matcher accepts sparse pixel changes and reports tolerant use");
    auto heavilyChanged=b;for(int y=0;y<5;++y)for(int x=0;x<96;++x)heavilyChanged.setPixel(x,y,qRgb(0,0,0));
    tolerantUsed=true;check(appendScrollFrame(a,heavilyChanged,error,StitchAxis::Vertical,true,&tolerantUsed).isNull()&&!tolerantUsed,"confidence matcher refuses large dynamic overlap changes");
    check(composeManualSeam(a,b,StitchAxis::Vertical,20,10,result,error)&&result.differentPixels==3&&result.comparedPixels==1920,"manual mismatch count");
    auto expected=source;expected.setPixel(3,40,b.pixel(3,10));expected.setPixel(4,49,b.pixel(4,19));
    check(result.image==expected,"manual seam keeps current prefix, next suffix and exact alpha");
    check(composeManualSeam(a,b,StitchAxis::Vertical,20,20,result,error)&&result.image==source,"all overlap from current");
    expected.setPixel(1,30,b.pixel(1,0));
    check(composeManualSeam(a,b,StitchAxis::Vertical,20,0,result,error)&&result.image==expected,"all overlap from next");
    const auto left=source.copy(0,0,58,80);auto right=source.copy(38,0,58,80);
    right.setPixel(3,1,qRgba(200,190,180,170));right.setPixel(13,2,qRgba(170,180,190,200));
    expected=source;expected.setPixel(51,2,right.pixel(13,2));
    check(composeManualSeam(left,right,StitchAxis::Horizontal,20,10,result,error)&&result.image==expected&&result.comparedPixels==1600&&result.differentPixels==2,"horizontal mismatch seam and alpha");
    check(composeManualSeam(left,right,StitchAxis::Horizontal,0,0,result,error)&&result.image.size()==QSize(116,80)&&
          result.comparedPixels==0&&result.differentPixels==0&&result.image.copy(58,0,58,80)==right,"explicit no-overlap join");
    const auto saved=result.image;ImageDocument doc;check(doc.setImage(left,error),"previous document");
    check(!composeManualSeam(left,right,StitchAxis::Horizontal,-1,0,result,error)&&
          !composeManualSeam(left,right,StitchAxis::Horizontal,20,21,result,error)&&
          !composeManualSeam(left,right,StitchAxis::Horizontal,58,10,result,error)&&result.image==saved,
          "invalid overlap and seam refused without replacing preview");
    // Explicit mismatched cross-axis, invalid axis, null input and over-budget input.
    const auto prior=result.image;
    check(!composeManualSeam(left,right.copy(0,0,58,79),StitchAxis::Horizontal,20,5,result,error)&&
          !composeManualSeam(left,right,static_cast<StitchAxis>(17),20,5,result,error)&&
          !composeManualSeam(left,QImage{},StitchAxis::Horizontal,0,0,result,error)&&result.image==prior,"invalid inputs preserve result");
    QImage large(4096,2160,QImage::Format_ARGB32);large.fill(Qt::white);
    check(!composeManualSeam(large,large,StitchAxis::Vertical,16,8,result,error)&&error.contains("budget")&&result.image==prior,"aggregate estimate rejects oversized working set");
    check(doc.image()==left&&doc.original()==left&&a.pixel(1,30)==source.pixel(1,30),"preview and failures do not change original workspace");
    check(doc.apply(saved,error)&&doc.canUndo()&&doc.undo()&&doc.image()==left,"accepted raster join has one reversible edit");
    return 0;
}
