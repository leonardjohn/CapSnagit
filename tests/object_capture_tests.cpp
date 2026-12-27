#include "desktop/object_capture.hpp"
#include <QCoreApplication>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace capsnag;
static void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    const PhysicalBox monitor{-1920,-100,0,980},element{-1800,0,-1500,200};
    const QPoint pointer(-1700,100);
    QRect result;QString error;
    check(validateObjectBounds(element,monitor,pointer,false,false,result,error)&&result==QRect(-1800,0,300,200),"negative physical monitor and half-open element");
    check(!validateObjectBounds(element,monitor,pointer,true,false,result,error)&&!result.isValid(),"offscreen element rejected");
    check(!validateObjectBounds(element,monitor,pointer,false,true,result,error),"password element rejected");
    check(!validateObjectBounds(element,monitor,{-1500,100},false,false,result,error),"half-open right edge excluded");
    check(!validateObjectBounds(element,monitor,{-1700,200},false,false,result,error),"half-open bottom edge excluded");
    check(validateObjectBounds(element,monitor,{-1800,0},false,false,result,error),"top-left inclusive");
    check(!validateObjectBounds({-2000,0,-1500,200},monitor,pointer,false,false,result,error),"spanning monitor rejected");
    check(!validateObjectBounds({-1800,0,-1800,200},monitor,pointer,false,false,result,error),"empty element rejected");
    check(!validateObjectBounds({std::numeric_limits<qint64>::min(),0,std::numeric_limits<qint64>::max(),200},monitor,pointer,false,false,result,error),"extreme coordinate overflow rejected");
    check(!validateObjectBounds({0,0,8192,8192},{0,0,8192,8192},{1,1},false,false,result,error),"bounded object work limit");
    check(validateObjectBounds({0,0,4096,4096},{0,0,4096,4096},{4095,4095},false,false,result,error)&&result.size()==QSize(4096,4096),"exact 16Mi-pixel work boundary");
    check(!validateObjectBounds({0,0,1,1},{0,0,0,1},{0,0},false,false,result,error),"invalid monitor rejected");
    return 0;
}
