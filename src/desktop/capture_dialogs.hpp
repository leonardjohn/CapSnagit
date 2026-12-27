#pragma once
#include <QImage>
#include <QRect>
#include <QString>
#include <vector>
class QWidget;
namespace capsnag {
// Purely local preview of one explicitly captured display; no polling.
bool chooseRegion(QWidget* parent,const QImage& source,QRect& region);
QImage chooseMultipleRegions(QWidget* parent,const QImage& source,QString& error,std::vector<QRect>* selected=nullptr);
bool waitCaptureDelay(QWidget* parent,int seconds);
#ifdef CAPSNAGIT_RECORDING
QImage chooseWindowSnapshot(QWidget* parent,int delay,QString& error);
#endif
}
