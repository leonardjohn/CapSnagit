#pragma once
#include "desktop/edit_operations.hpp"
#include <QSize>
#include <vector>
namespace capsnag {
// Ordered, editable objects in the working bitmap's physical coordinate space.
struct Annotation {
    EditTool tool=EditTool::Arrow;
    QPoint from, to;
    QColor color=Qt::red;
    int thickness=4;
    QString text;
    bool visible=true;
    std::vector<QPoint> points; // Stroke or closed polygon paths; physical coordinates.
    QByteArray asset; // Custom stamp only, bounded PNG; never a file path.
    QString fontFamily; // Optional local font family for text, callout and text-patch layers.
    int textAlignment=0; // 0 left, 1 center, 2 right.
    bool bold=true;
    bool italic=false;
    bool underline=false;
    int fillStyle=-1; // -1 tool default, 0 none, 1 solid, 2 linear gradient, 3 hatch.
    QColor fillColor2;
};
constexpr int maxAnnotations=100;
constexpr int maxAnnotationText=2048;
QString annotationName(EditTool tool);
bool parseAnnotationName(const QString& name,EditTool& tool);
bool usesLegacyAnnotationSchema(EditTool tool);
bool usesLineStyleSchema(EditTool tool);
bool usesTextStyleSchema(EditTool tool);
bool validAnnotation(const Annotation& layer,QSize canvas,QString& error);
QImage renderAnnotations(const QImage& base,const std::vector<Annotation>& layers,QString& error);
// Sanitizes solid-covered pixels before sampling effects, and reapplies covers last.
QImage renderSecureRedaction(const QImage& base,const std::vector<Annotation>& layers,QString& error);
}
