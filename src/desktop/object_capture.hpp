#pragma once
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QString>
namespace capsnag {
// Half-open physical coordinates; no Qt high-DPI logical transform.
struct PhysicalBox {qint64 left=0,top=0,right=0,bottom=0;};
constexpr quint64 maxObjectPixels=16ULL*1024*1024;
bool validateObjectBounds(PhysicalBox element,PhysicalBox monitor,QPoint pointer,bool offscreen,bool password,QRect& result,QString& error);
#ifdef Q_OS_WIN
// Child process of the same executable; only invoked by an explicit capture.
int runObjectCaptureChild(int argc,char** argv);
#endif
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
QImage captureAccessibleObject(QString& error);
#endif
#ifdef Q_OS_MACOS
bool objectCapturePermission(QString& error);
#endif
}
