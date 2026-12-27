#pragma once
#include <QColor>
#include <QByteArray>
#include <QImage>
#include <QPoint>
#include <QString>
#include <vector>
namespace capsnag {
enum class EditTool { Arrow, Rectangle, Ellipse, Line, Highlight, Text, Pixelate, Redact, Crop,
    Pen, Marker, Callout, Step, Spotlight, Magnify, Blur, FilledRectangle, FilledEllipse, CutRows, CutColumns, TextPatch, Stamp, Select };
constexpr int maxStrokePoints=512;
bool isStrokeTool(EditTool tool);
bool isGeometryTool(EditTool tool);
bool isPrivacyTool(EditTool tool);
// Paint a validated non-crop tool into a working ARGB canvas, preserving the base copy.
bool paintAnnotation(QImage& target, EditTool tool, QPoint from, QPoint to,
                     const QColor& color, int thickness, const QString& text = {},
                     const std::vector<QPoint>& points = {}, const QByteArray& asset = {});
QImage editImage(const QImage& source, EditTool tool, QPoint from, QPoint to,
                 const QColor& color, int thickness, const QString& text = {});
QImage addImageFrame(const QImage& source,int border,int shadow,const QColor& color,QString& error);
enum class StitchAxis { Vertical, Horizontal };
QImage appendScrollFrame(const QImage& base,const QImage& frame,QString& error,StitchAxis axis=StitchAxis::Vertical);
}
