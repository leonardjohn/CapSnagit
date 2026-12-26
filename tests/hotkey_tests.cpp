#include "desktop/global_hotkeys.hpp"
#include <QGuiApplication>
#include <iostream>
#include <cstdlib>
using namespace capsnag;
void check(bool condition,const char* name){if(!condition){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    GlobalHotkeys keys;QString error;int calls=0;keys.onActivated=[&](int){++calls;};
    check(!keys.active(),"not enabled by default");
    check(!keys.start({},error)&&!error.isEmpty()&&!keys.active(),"empty shortcut list refused");
    check(!keys.start({1,1},error)&&!error.isEmpty()&&!keys.active(),"duplicate shortcut refused");
    check(!keys.start({12},error)&&!error.isEmpty()&&!keys.active(),"reserved/out of range key refused");
    check(!keys.start({4},error)&&!error.isEmpty()&&!keys.active(),"offscreen native registration forbidden");
    keys.stop();keys.stop();
    check(!keys.active()&&calls==0,"idempotent stop; no background activation");
}
