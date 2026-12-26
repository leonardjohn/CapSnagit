#pragma once
#include <QColor>
#include <QImage>
#include <QPoint>
#include <QString>
namespace capsnag {
enum class EditTool { Arrow, Rectangle, Ellipse, Line, Highlight, Text, Pixelate, Redact, Crop };
QImage editImage(const QImage& source, EditTool tool, QPoint from, QPoint to,
                 const QColor& color, int thickness, const QString& text = {});
QImage appendScrollFrame(const QImage& base, const QImage& frame, QString& error);
}
