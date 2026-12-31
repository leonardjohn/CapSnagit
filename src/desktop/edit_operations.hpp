#pragma once
#include <QColor>
#include <QByteArray>
#include <QImage>
#include <QPoint>
#include <QString>
#include <vector>
#include <cstdint>
namespace capsnag {
enum class EditTool { Arrow, Rectangle, Ellipse, Line, Highlight, Text, Pixelate, Redact, Crop,
    Pen, Marker, Callout, Step, Spotlight, Magnify, Blur, FilledRectangle, FilledEllipse, Polygon, FilledPolygon, CutRows, CutColumns, TextPatch, Stamp, Select, ArrowOpen, ArrowDouble, DashedLine };
constexpr int maxStrokePoints=512;
bool isStrokeTool(EditTool tool);
bool isPolygonTool(EditTool tool);
bool isGeometryTool(EditTool tool);
bool isPrivacyTool(EditTool tool);
// Paint a validated non-crop tool into a working ARGB canvas, preserving the base copy.
bool paintAnnotation(QImage& target, EditTool tool, QPoint from, QPoint to,
                     const QColor& color, int thickness, const QString& text = {},
                     const std::vector<QPoint>& points = {}, const QByteArray& asset = {},
                     const QString& fontFamily = {}, int textAlignment = 0, bool bold = true, bool italic = false, bool underline = false, int fillStyle = -1, const QColor& fillColor2 = {});
QImage editImage(const QImage& source, EditTool tool, QPoint from, QPoint to,
                 const QColor& color, int thickness, const QString& text = {});
QImage addImageFrame(const QImage& source,int border,int shadow,const QColor& color,QString& error);
enum class StitchAxis { Vertical, Horizontal };
QImage appendScrollFrame(const QImage& base,const QImage& frame,QString& error,StitchAxis axis=StitchAxis::Vertical,bool allowTolerantMatch=false,bool* tolerantMatchUsed=nullptr);
struct ManualSeamResult {
    QImage image;
    std::uint64_t comparedPixels=0,differentPixels=0;
};
// Explicit overlap and seam offset (base retains [0,seam) of overlap).
// Never auto-applies or infers a match: caller must review the resulting pixels.
bool composeManualSeam(const QImage& base,const QImage& frame,StitchAxis axis,int overlap,int seam,ManualSeamResult& result,QString& error);
// 2–4 rows by 2–4 columns. Caller supplies tiles in explicit row-major order.
// Conservative raster budget covers input storage plus three normalized working copies.
bool addTileGridInputCost(const QImage& tile,std::uint64_t& cost,QString& error);
QImage assembleScrollGrid(const std::vector<QImage>& tiles,int rows,int columns,QString& error);
}
