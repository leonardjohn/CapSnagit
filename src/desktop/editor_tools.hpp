#pragma once
#include "desktop/annotation.hpp"
#include <QByteArray>
#include <QRect>
#include <QStringList>
namespace capsnag {
constexpr int maxStampSide=96;
constexpr qsizetype maxStampPngBytes=48*1024,maxStampTotalBytes=512*1024;
QStringList originalStampIds();
bool validStamp(const QString& id,const QByteArray& png);
QImage decodeStamp(const QByteArray& bytes);
bool importStamp(const QString& path,QByteArray& png,QString& error);
QRect imageDisplayRect(QSize view,QSize image,int zoomPercent);
QPoint imageCoordinate(QRect display,QSize image,QPoint widgetPoint);
bool supportsEndpointHandles(EditTool tool);
QRect annotationAnchors(const Annotation& layer);
QRect annotationHitBounds(const Annotation& layer,QSize canvas);
int hitAnnotation(const std::vector<Annotation>& layers,QSize canvas,QPoint point);
enum class LayerAlign {Left,HorizontalCenter,Right,Top,VerticalCenter,Bottom};
bool translateAnnotation(Annotation& layer,QSize canvas,QPoint requestedDelta,int snapGrid,QString& error);
bool alignAnnotation(Annotation& layer,QSize canvas,LayerAlign align,QString& error);
// Multi-layer geometry uses the union of selected anchors, never approximate
// rendered bounds. Hidden layers, privacy effects and text patches are deliberately refused.
bool translateAnnotationGroup(std::vector<Annotation>& layers,const std::vector<int>& selection,QSize canvas,QPoint delta,int snapGrid,QString& error);
bool alignAnnotationGroup(std::vector<Annotation>& layers,const std::vector<int>& selection,QSize canvas,LayerAlign align,QString& error);
struct EditorStyle {QString name;QColor color=Qt::red;int width=4;};
bool styleable(EditTool tool);
QString defaultStylePath();
bool validStyles(const std::vector<EditorStyle>& styles,QString& error);
bool loadStyles(const QString& path,std::vector<EditorStyle>& styles,QString& error);
bool saveStyles(const QString& path,const std::vector<EditorStyle>& styles,QString& error);
}
