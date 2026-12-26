#pragma once
#include <QColor>
#include <QImage>
#include <QPoint>
#include <QString>
namespace capsnag {
enum class EditTool { Arrow, Rectangle, Ellipse, Line, Highlight, Text, Pixelate, Redact, Crop };
// Paint a validated non-crop tool into a working ARGB canvas, preserving the base copy.
bool paintAnnotation(QImage& target, EditTool tool, QPoint from, QPoint to,
                     const QColor& color, int thickness, const QString& text = {});
QImage editImage(const QImage& source, EditTool tool, QPoint from, QPoint to,
                 const QColor& color, int thickness, const QString& text = {});
enum class StitchAxis { Vertical, Horizontal };
QImage appendScrollFrame(const QImage& base,const QImage& frame,QString& error,StitchAxis axis=StitchAxis::Vertical);
}
