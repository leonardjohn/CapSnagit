#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
// Windows COM headers must precede Qt's platform headers: they rely on
// Windows SDK's interface and MIDL declarations. Avoid the lean-header
// mode here, which may omit COM types.
#include <windows.h>
#include <objbase.h>
#include <unknwn.h>
#include <UIAutomation.h>
#include <wrl/client.h>
#include "desktop/object_capture.hpp"
#include "core/workspace.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QProcess>
#include <QSaveFile>
#include <QTemporaryDir>
namespace capsnag {
namespace {
using Microsoft::WRL::ComPtr;
enum Result {Ok=0,InvalidRequest=2,Unavailable=3,ProtectedOrOffscreen=4,InvalidGeometry=5,Changed=6,GrabFailed=7,WriteFailed=8};
PhysicalBox box(const RECT& r){return {r.left,r.top,r.right,r.bottom};}
bool equal(const RECT& a,const RECT& b){return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom;}
bool equal(const POINT& a,const POINT& b){return a.x==b.x&&a.y==b.y;}
struct ComApartment{
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    ~ComApartment(){if(SUCCEEDED(hr))CoUninitialize();}
};
struct GdiResources{
    HDC screen=nullptr,memory=nullptr;HBITMAP bitmap=nullptr;HGDIOBJ previous=nullptr;
    ~GdiResources(){
        if(memory&&previous&&previous!=HGDI_ERROR)SelectObject(memory,previous);
        if(bitmap)DeleteObject(bitmap);
        if(memory)DeleteDC(memory);
        if(screen)ReleaseDC(nullptr,screen);
    }
};
QImage grabVisible(const QRect& r){
    GdiResources g;g.screen=GetDC(nullptr);if(!g.screen)return {};
    g.memory=CreateCompatibleDC(g.screen);if(!g.memory)return {};
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=r.width();
    info.bmiHeader.biHeight=-r.height();info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;g.bitmap=CreateDIBSection(g.screen,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!g.bitmap||!pixels)return {};
    g.previous=SelectObject(g.memory,g.bitmap);if(!g.previous||g.previous==HGDI_ERROR)return {};
    if(!BitBlt(g.memory,0,0,r.width(),r.height(),g.screen,r.x(),r.y(),SRCCOPY|CAPTUREBLT)||!GdiFlush())return {};
    QImage result(r.size(),QImage::Format_RGB32);if(result.isNull())return {};
    const auto* src=static_cast<const quint32*>(pixels);
    for(int y=0;y<r.height();++y){
        auto* dst=reinterpret_cast<QRgb*>(result.scanLine(y));
        for(int x=0;x<r.width();++x)dst[x]=src[qint64(y)*r.width()+x]|0xff000000u;
    }
    return result;
}
bool monitorAt(POINT p,MONITORINFO& info){
    const auto handle=MonitorFromPoint(p,MONITOR_DEFAULTTONULL);if(!handle)return false;
    info={};info.cbSize=sizeof(info);return GetMonitorInfoW(handle,&info)!=FALSE;
}
QString safeChildOutput(const QString& root){
    const QFileInfo info(root);
    if(!info.isAbsolute()||!info.isDir()||info.isSymLink()||!info.fileName().startsWith("capsnag-object-")||
       QDir(info.absolutePath()).canonicalPath().compare(QDir(QDir::tempPath()).canonicalPath(),Qt::CaseInsensitive)!=0)return {};
    const auto path=QDir(info.canonicalFilePath()).filePath("capture.png");
    if(QFileInfo::exists(path)||QFileInfo(path).isSymLink())return {};
    return path;
}
}
int runObjectCaptureChild(int argc,char** argv){
    // Must precede Qt GUI and native DPI-dependent API use.
    const bool dpi=SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)!=FALSE||
        AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(),DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    QCoreApplication app(argc,argv);
    const auto args=app.arguments();
    if(args.size()!=3||args[1]!="--internal-object-capture")return InvalidRequest;
    const auto path=safeChildOutput(args[2]);if(path.isEmpty())return InvalidRequest;
    if(!dpi)return Unavailable;
    POINT point{};MONITORINFO monitor{};
    if(!GetPhysicalCursorPos(&point)||!monitorAt(point,monitor))return Unavailable;
    ComApartment com;if(FAILED(com.hr))return Unavailable;
    ComPtr<IUIAutomation> automation;
    if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(automation.GetAddressOf())))||!automation)return Unavailable;
    ComPtr<IUIAutomationElement> element;
    if(FAILED(automation->ElementFromPoint(point,element.GetAddressOf()))||!element)return Unavailable;
    RECT bounds{};BOOL offscreen=TRUE,password=TRUE;
    if(FAILED(element->get_CurrentIsOffscreen(&offscreen))||FAILED(element->get_CurrentIsPassword(&password))||
       FAILED(element->get_CurrentBoundingRectangle(&bounds)))return Unavailable;
    if(offscreen||password)return ProtectedOrOffscreen;
    QRect region;QString error;
    if(!validateObjectBounds(box(bounds),box(monitor.rcMonitor),QPoint(point.x,point.y),false,false,region,error))return InvalidGeometry;
    POINT before{};if(!GetPhysicalCursorPos(&before)||!equal(point,before))return Changed;
    const auto image=grabVisible(region);if(image.isNull())return GrabFailed;
    POINT after{};MONITORINFO afterMonitor{};RECT afterBounds{};BOOL afterOffscreen=TRUE,afterPassword=TRUE;
    if(!GetPhysicalCursorPos(&after)||!equal(point,after)||!monitorAt(after,afterMonitor)||!equal(monitor.rcMonitor,afterMonitor.rcMonitor)||
       FAILED(element->get_CurrentBoundingRectangle(&afterBounds))||!equal(bounds,afterBounds)||
       FAILED(element->get_CurrentIsOffscreen(&afterOffscreen))||FAILED(element->get_CurrentIsPassword(&afterPassword))||afterOffscreen||afterPassword)return Changed;
    ComPtr<IUIAutomationElement> current;BOOL same=FALSE;
    if(FAILED(automation->ElementFromPoint(after,current.GetAddressOf()))||!current||
       FAILED(automation->CompareElements(element.Get(),current.Get(),&same))||!same)return Changed;
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly))return WriteFailed;
    QImageWriter writer(&file,"png");if(!writer.write(image)||!file.commit())return WriteFailed;
    return Ok;
}
QImage captureAccessibleObject(QString& error){
    error.clear();QTemporaryDir stage(QDir(QDir::tempPath()).filePath("capsnag-object-XXXXXX"));
    if(!stage.isValid()){error=QStringLiteral("Could not create private object-capture staging.");return {};}
    QProcess process;process.setProgram(QCoreApplication::applicationFilePath());process.setArguments({"--internal-object-capture",stage.path()});
    process.setWorkingDirectory(stage.path());process.setStandardOutputFile(QProcess::nullDevice());process.setStandardErrorFile(QProcess::nullDevice());
    process.start();
    if(!process.waitForStarted(1500)||!process.waitForFinished(5000)){
        process.kill();process.waitForFinished(1500);error=QStringLiteral("Object lookup timed out or could not start. Use manual region capture.");return {};
    }
    if(process.exitStatus()!=QProcess::NormalExit||process.exitCode()!=Ok){
        switch(process.exitCode()){
        case ProtectedOrOffscreen:error=QStringLiteral("Object is offscreen or a protected/password element.");break;
        case InvalidGeometry:error=QStringLiteral("Object has invalid or cross-display geometry or exceeds limits.");break;
        case Changed:error=QStringLiteral("Pointer or object changed during lookup; hold still and retry.");break;
        default:error=QStringLiteral("Accessible object could not be captured. Use manual region capture.");break;
        }return {};
    }
    const auto path=stage.filePath("capture.png");const QFileInfo info(path);
    if(!info.isFile()||info.isSymLink()||info.size()<=0||info.size()>80LL*1024*1024){error=QStringLiteral("Invalid object snapshot.");return {};}
    QImageReader reader(path,"png");const auto size=reader.size();
    if(!acceptableDimensions(size.width(),size.height())||quint64(size.width())*quint64(size.height())>maxObjectPixels){
        error=QStringLiteral("Object snapshot exceeds limits.");return {};
    }
    const auto result=reader.read();if(result.isNull())error=QStringLiteral("Could not read object snapshot.");
    return result;
}
}
#endif
