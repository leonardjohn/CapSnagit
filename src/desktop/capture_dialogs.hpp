#pragma once
#include <QImage>
#include <QRect>
#include <QString>
class QWidget;
namespace capsnag {
// Purely local preview of one explicitly captured display; no polling.
bool chooseRegion(QWidget* parent,const QImage& source,QRect& region);
QImage chooseMultipleRegions(QWidget* parent,const QImage& source,QString& error);
bool waitCaptureDelay(QWidget* parent,int seconds);
#ifdef CAPSNAGIT_RECORDING
QImage chooseWindowSnapshot(QWidget* parent,int delay,QString& error);
#endif
}
