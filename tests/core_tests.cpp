#include "core/workspace.hpp"
#include "core/stitch.hpp"
#include <iostream>
#include <algorithm>
#include <random>
#include <limits>
#include <cstdlib>
using namespace capsnag;
int total = 0;
void check(bool condition, const char* name) {
    ++total;
    if (!condition) { std::cerr << "FAIL: " << name << '\n'; std::exit(1); }
    std::cout << "PASS: " << name << '\n';
}
int main() {
    check(acceptableDimensions(1920, 1080), "standard image");
    check(acceptableDimensions(8192, 8192), "pixel boundary");
    check(!acceptableDimensions(8193, 8192), "pixel boundary exceeded");
    check(!acceptableDimensions(0, 100), "zero width");
    check(!acceptableDimensions(-1, 100), "negative width");
    check(!acceptableDimensions(100, 0), "zero height");
    check(!acceptableDimensions(32769, 1), "side boundary");
    check(!acceptableDimensions(std::numeric_limits<int>::max(), std::numeric_limits<int>::max()), "overflow guard");
    check(acceptableRasterStorage(8192,8192,32,32768,maxRasterBytes),"32-bit raster storage boundary");
    check(!acceptableRasterStorage(8192,8192,64,65536,2*maxRasterBytes),"high-depth raster refused");
    check(acceptableRasterStorage(17,3,1,4,12),"padded monochrome rows");
    check(!acceptableRasterStorage(17,3,1,2,6),"undersized row refused");
    check(!acceptableRasterStorage(1,1,0,4,4),"invalid depth refused");
    check(!acceptableRasterStorage(1,1,129,32,32),"unsupported depth refused");
    check(!acceptableRasterStorage(1,2,32,std::numeric_limits<std::uint64_t>::max(),0),"stride overflow refused");
    check(!acceptableRasterStorage(12,10,32,48,479),"inconsistent byte count refused");
    check(primaryCaptureAvailability("cocoa", "") == CaptureAvailability::Experimental, "macOS adapter");
    check(primaryCaptureAvailability("windows", "") == CaptureAvailability::Experimental, "Windows adapter");
    check(primaryCaptureAvailability("xcb", "x11") == CaptureAvailability::Experimental, "X11 adapter");
    check(primaryCaptureAvailability("xcb", "wayland") == CaptureAvailability::PortalRequired, "XWayland blocked");
    check(primaryCaptureAvailability("wayland-egl", "") == CaptureAvailability::PortalRequired, "Wayland portal required");
    check(primaryCaptureAvailability("offscreen", "") == CaptureAvailability::Unsupported, "headless unsupported");
    Workspace s;
    check(!s.hasImage() && !s.busy(), "initial state");
    check(s.beginCapture() && s.busy(), "capture starts");
    check(!s.beginCapture(), "overlap refused");
    s.endCapture();
    check(!s.busy() && s.beginCapture(), "capture reentry after completion");
    s.endCapture();
    check(s.acceptImage(10, 20) && s.hasImage() && s.width()==10 && s.height()==20, "accept image");
    check(!s.acceptImage(0, 20) && s.width()==10 && s.height()==20, "invalid input preserves existing state");
    s.clearImage();
    check(!s.hasImage(), "clear document");
    check(uniqueVerticalOverlap({1,2,3,4,5}, {4,5,6,7}, 2)==2, "unique scrolling overlap");
    check(uniqueVerticalOverlap({1,2,3}, {4,5,6}, 1)==0, "no scrolling overlap");
    check(uniqueVerticalOverlap({1,1,1}, {1,1,2}, 1)==0, "ambiguous overlap rejected");
    check(uniqueVerticalOverlap({1,2,3}, {1,2,3}, 2)==0, "no new rows rejected");
    check(uniqueVerticalOverlap({1,2}, {2,3}, 0)==0, "invalid minimum rejected");
    check(uniqueVerticalOverlap({1,2,1,2},{1,2,1,2},2)==0,"periodic full repeat rejected");
    // Differential check against the simple full-overlap-rejecting oracle.
    std::mt19937 rng(20261226);
    bool agrees=true;
    for(int iteration=0;iteration<5000;++iteration){
        std::vector<std::uint64_t> a(1+rng()%28),b(1+rng()%28);
        for(auto& n:a)n=rng()%4;
        for(auto& n:b)n=rng()%4;
        const std::size_t min=1+rng()%5;
        std::size_t expected=0;
        if(a.size()<b.size()||!std::equal(b.begin(),b.end(),a.end()-b.size())){
            for(std::size_t len=min;len<=std::min(a.size(),b.size()-1);++len)
                if(std::equal(a.end()-len,a.end(),b.begin())){
                    if(expected){expected=0;break;}
                    expected=len;
                }
        }
        if(uniqueVerticalOverlap(a,b,min)!=expected){agrees=false;break;}
    }
    check(agrees,"linear overlap agrees with 5000 reference cases");
    std::cout << total << " checks passed\n";
}
