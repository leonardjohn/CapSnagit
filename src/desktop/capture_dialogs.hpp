#pragma once
#include <QImage>
#include <QRect>
#include <QString>
#include <vector>
class QWidget;
namespace capsnag { class CaptureBackend; struct CaptureSource; }
namespace capsnag {
// Purely local preview of one explicitly captured display; no polling.
bool chooseRegion(QWidget* parent,const QImage& source,QRect& region);
// Select on the live display. Returns a global logical-coordinate rectangle.
bool chooseLiveRegion(QWidget* parent,const QRect& displayGeometry,QRect& globalRegion);
QImage chooseMultipleRegions(QWidget* parent,const QImage& source,QString& error,std::vector<QRect>* selected=nullptr);
bool waitCaptureDelay(QWidget* parent,int seconds);
// Explicit local timed session; no automatic files. Returns only a user-approved frame.
QImage periodicCapture(QWidget* parent,QWidget* hideDuringCapture,CaptureBackend& backend,
                       const CaptureSource& source,int intervalSeconds,QString& error);
#ifdef CAPSNAGIT_QT_WINDOW_CAPTURE
QImage chooseWindowSnapshot(QWidget* parent,int delay,QString& error);
#endif
}
