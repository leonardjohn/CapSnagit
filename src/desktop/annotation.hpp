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
    std::vector<QPoint> points; // Stroke tools only; physical coordinates.
    QByteArray asset; // Custom stamp only, bounded PNG; never a file path.
    // -1 preserves the tool's legacy default; 0/1/2 are left/center/right for text and callouts.
    int textAlignment=-1;
    QString fontFamily; // Empty preserves the system default for Text and Callout.
    int fontWeight=-1; // -1 preserves legacy bold; 0 normal; 1 bold.
    bool fontItalic=false;
    bool fontUnderline=false;
    // -1 uses the tool default; 0 none, 1 solid, 2 linear gradient, 3 hatch.
    int fillStyle=-1;
    QColor fillColor2;
};
constexpr int maxAnnotations=100;
constexpr int maxAnnotationText=2048;
QString annotationName(EditTool tool);
bool parseAnnotationName(const QString& name,EditTool& tool);
bool usesLegacyAnnotationSchema(EditTool tool);
bool usesLineStyleSchema(EditTool tool);
bool validAnnotation(const Annotation& layer,QSize canvas,QString& error);
QImage renderAnnotations(const QImage& base,const std::vector<Annotation>& layers,QString& error);
// Sanitizes solid-covered pixels before sampling effects, and reapplies covers last.
QImage renderSecureRedaction(const QImage& base,const std::vector<Annotation>& layers,QString& error);
}
