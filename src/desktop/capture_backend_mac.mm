#include "desktop/capture_backend.hpp"
#include "desktop/image_storage.hpp"
#include <AppKit/AppKit.h>
#include <CoreGraphics/CoreGraphics.h>
#include <QGuiApplication>
#include <QScreen>
#include <QThread>
#include <algorithm>
#include <climits>
#include <limits>
#include <utility>
namespace capsnag {
namespace {
constexpr std::size_t kMaxDisplays=16;
constexpr quint64 kMaxPixels=64ULL*1024ULL*1024ULL;
struct NativeDisplay { CGDirectDisplayID id=0; QScreen* screen=nullptr; };
std::vector<NativeDisplay> activeDisplays() {
 std::vector<NativeDisplay> out;
 if(!QGuiApplication::instance()||QThread::currentThread()!=QGuiApplication::instance()->thread()) return out;
 @autoreleasepool {
  CGDirectDisplayID ids[kMaxDisplays+1]={}; uint32_t count=0;
  if(CGGetActiveDisplayList(uint32_t(kMaxDisplays+1),ids,&count)!=kCGErrorSuccess||!count||count>kMaxDisplays) return out;
  const auto qt=QGuiApplication::screens(); NSArray<NSScreen*>* native=[NSScreen screens];
  for(uint32_t i=0;i<count;++i) {
   auto id=ids[i]; if(!CGDisplayIsOnline(id)) continue; QScreen* match=nullptr;
   for(NSScreen* ns in native) {
    NSNumber* number=[[ns deviceDescription] objectForKey:@"NSScreenNumber"];
    if(!number||number.unsignedIntValue!=id) continue;
    const char* raw=ns.localizedName.UTF8String; QString name=raw?QString::fromUtf8(raw):QString();
    for(QScreen* q:qt) if(q&&q->name()==name){match=q;break;}
    if(!match&&qt.size()==native.count){NSUInteger ix=[native indexOfObject:ns];if(ix<NSUInteger(qt.size()))match=qt[int(ix)];}
    break;
   }
   if(match) out.push_back({id,match});
  }
 }
 return out;
}
QImage grab(CGDirectDisplayID id,QString& error) {
 error.clear(); CGImageRef src=CGDisplayCreateImage(id);
 if(!src){error=QStringLiteral("macOS did not provide display pixels. Check Screen Recording permission and protected-content restrictions.");return {};}
 size_t w=CGImageGetWidth(src),h=CGImageGetHeight(src);
 if(!w||!h||w>32768||h>32768||w>std::numeric_limits<quint64>::max()/h||quint64(w)*quint64(h)>kMaxPixels||w>size_t(INT_MAX)||h>size_t(INT_MAX)){
  CGImageRelease(src);error=QStringLiteral("Display exceeds supported dimensions or pixel budget.");return {};
 }
 QImage image(int(w),int(h),QImage::Format_ARGB32_Premultiplied);
 if(image.isNull()||!validRasterStorage(image)){CGImageRelease(src);error=QStringLiteral("Could not allocate display pixels within the raster limit.");return {};}
 CGColorSpaceRef cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);if(!cs)cs=CGColorSpaceCreateDeviceRGB();
 if(!cs){CGImageRelease(src);error=QStringLiteral("Could not create display color space.");return {};}
 CGContextRef ctx=CGBitmapContextCreate(image.bits(),w,h,8,size_t(image.bytesPerLine()),cs,kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Host);CGColorSpaceRelease(cs);
 if(!ctx){CGImageRelease(src);error=QStringLiteral("Could not initialize display pixel buffer.");return {};}
 CGContextTranslateCTM(ctx,0,CGFloat(h));CGContextScaleCTM(ctx,1,-1);CGContextDrawImage(ctx,CGRectMake(0,0,CGFloat(w),CGFloat(h)),src);
 CGContextRelease(ctx);CGImageRelease(src);image.setDevicePixelRatio(1.0);return image;
}
class MacCaptureBackend final:public CaptureBackend {
public:
 CaptureCapabilities capabilities() const override {CaptureCapabilities c;if(activeDisplays().empty())c.unavailableReason=QStringLiteral("No supported active macOS displays are available.");else{c.displayStill=true;c.allDisplays=true;c.regionSelection=true;}return c;}
 std::vector<CaptureSource> enumerateDisplays() const override {
  std::vector<CaptureSource> out;for(const auto& d:activeDisplays()){CaptureSource s;s.id=QStringLiteral("cg-display:%1").arg(d.id);s.name=d.screen->name().isEmpty()?QStringLiteral("Display %1").arg(out.size()+1):d.screen->name();s.logicalGeometry=d.screen->geometry();s.devicePixelRatio=d.screen->devicePixelRatio();s.primary=d.id==CGMainDisplayID();out.push_back(std::move(s));}return out;
 }
 CaptureBatch captureDisplays(const CaptureRequest& req,const std::atomic_bool* cancel) override {
  auto fail=[](CaptureStatus s,const QString& m){CaptureBatch b;b.status=s;b.message=m;return b;};
  if(cancel&&cancel->load(std::memory_order_relaxed))return fail(CaptureStatus::Cancelled,QStringLiteral("Capture canceled."));
  if(!QGuiApplication::instance()||QThread::currentThread()!=QGuiApplication::instance()->thread())return fail(CaptureStatus::BackendFailure,QStringLiteral("macOS capture must run on the GUI thread."));
  if(req.sources.empty()||req.sources.size()>kMaxDisplays||!req.maxPixels||req.maxPixels>kMaxPixels)return fail(CaptureStatus::InvalidRequest,QStringLiteral("Invalid source count or pixel budget."));
  const auto current=activeDisplays();std::vector<NativeDisplay> selected;selected.reserve(req.sources.size());
  for(const auto& expected:req.sources){
   if(cancel&&cancel->load(std::memory_order_relaxed))return fail(CaptureStatus::Cancelled,QStringLiteral("Capture canceled."));
   if(!expected.id.startsWith(QStringLiteral("cg-display:")))return fail(CaptureStatus::InvalidRequest,QStringLiteral("Source does not belong to the macOS backend."));
   bool parsed=false;uint id=expected.id.mid(11).toUInt(&parsed);if(!parsed)return fail(CaptureStatus::InvalidRequest,QStringLiteral("Invalid display identity."));
   auto it=std::find_if(current.begin(),current.end(),[id](const NativeDisplay& d){return d.id==id;});
   if(it==current.end()||!it->screen)return fail(CaptureStatus::SourceUnavailable,QStringLiteral("Selected display is no longer available."));
   if(it->screen->geometry()!=expected.logicalGeometry||!qFuzzyCompare(it->screen->devicePixelRatio(),expected.devicePixelRatio))return fail(CaptureStatus::TopologyChanged,QStringLiteral("Display geometry or scale changed. Select it again."));
   selected.push_back(*it);
  }
  if(!CGPreflightScreenCaptureAccess())return fail(CaptureStatus::PermissionDenied,QStringLiteral("Screen Recording permission is no longer granted. Enable CapSnagit in System Settings > Privacy & Security > Screen Recording."));
  std::vector<DisplayFrame> frames;frames.reserve(req.sources.size());quint64 pixels=0,bytes=0;
  for(std::size_t i=0;i<req.sources.size();++i){
   if(cancel&&cancel->load(std::memory_order_relaxed))return fail(CaptureStatus::Cancelled,QStringLiteral("Capture canceled."));
   QString error;QImage image=grab(selected[i].id,error);if(image.isNull())return fail(CaptureStatus::BackendFailure,error);
   quint64 n=quint64(image.width())*quint64(image.height()),b=quint64(image.sizeInBytes());
   if(n>req.maxPixels-pixels||b>maxRasterBytes-bytes)return fail(CaptureStatus::ResourceLimit,QStringLiteral("Combined displays exceed the pixel or raster-storage budget."));
   pixels+=n;bytes+=b;frames.push_back({req.sources[i].logicalGeometry,std::move(image)});
  }
  if(cancel&&cancel->load(std::memory_order_relaxed))return fail(CaptureStatus::Cancelled,QStringLiteral("Capture canceled."));
  CaptureBatch result;result.status=CaptureStatus::Success;result.frames=std::move(frames);return result;
 }
};
}
std::unique_ptr<CaptureBackend> createMacCaptureBackend(){return std::make_unique<MacCaptureBackend>();}
}