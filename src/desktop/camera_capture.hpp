#pragma once
#include <QString>
#include <QImage>
class QWidget;
namespace capsnag {
QImage captureCameraStill(QWidget* parent,QString& error);
}
