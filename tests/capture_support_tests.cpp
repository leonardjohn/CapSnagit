#include "desktop/capture_support.hpp"
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}std::cout<<"PASS: "<<label<<'\n';}
int main(){
    QString error;
    auto r=mapLogicalRegionToPixels(QRect(-1820,100,200,100),QRect(-1920,0,1920,1080),QSize(3840,2160),error);
    check(r==QRect(200,200,400,200)&&error.isEmpty(),"negative-origin Retina selection maps to physical pixels");
    r=mapLogicalRegionToPixels(QRect(100,50,300,200),QRect(0,0,1280,800),QSize(1920,1200),error);
    check(r==QRect(150,75,450,300)&&error.isEmpty(),"mixed-DPI scale maps logical region to frame pixels");
    r=mapLogicalRegionToPixels(QRect(1,1,3,3),QRect(0,0,10,10),QSize(13,13),error);
    check(r==QRect(1,1,4,4)&&error.isEmpty(),"fractional scale rounds outward to retain selected pixels");
    r=mapLogicalRegionToPixels(QRect(-10,0,20,20),QRect(0,0,100,100),QSize(200,200),error);
    check(r.isNull()&&!error.isEmpty(),"selection crossing display boundary is rejected");
    error.clear();r=mapLogicalRegionToPixels(QRect(0,0,1,20),QRect(0,0,100,100),QSize(200,200),error);
    check(r.isNull()&&!error.isEmpty(),"undersized logical selection is rejected");
    error.clear();r=mapLogicalRegionToPixels(QRect(0,0,20,20),QRect(0,0,100,100),QSize(0,200),error);
    check(r.isNull()&&!error.isEmpty(),"invalid captured frame size is rejected");
    return 0;
}
