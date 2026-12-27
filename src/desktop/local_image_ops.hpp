#pragma once
#include "desktop/annotation.hpp"
#include <QImage>
#include <QRect>
namespace capsnag {
constexpr int maxMaskPixels=4*1024*1024;
constexpr int maxSimplifiedCandidates=40;
struct PixelMask {
    QRect region,bounds;
    QByteArray bits; // 0 = retain, 1 = selected; row-major in region
    int count=0;
};
bool connectedColorMask(const QImage& source,QRect region,QPoint seed,int tolerance,PixelMask& mask,QString& error);
QImage maskPreview(const QImage& source,const PixelMask& mask,QString& error);
QImage replaceMaskedPixels(const QImage& source,const PixelMask& mask,const QColor& repair,QString& error);
QImage moveMaskedPixels(const QImage& source,const PixelMask& mask,QPoint delta,const QColor& repair,QString& error);
struct GeometryCandidate {QRect bounds;QColor color;int pixels=0;};
bool simplifyCandidates(const QImage& source,QRect region,QPoint backgroundSeed,int tolerance,int quantum,int minimumPixels,
                        std::vector<GeometryCandidate>& candidates,QString& error);
std::vector<Annotation> simplificationLayers(QRect region,const QColor& background,const std::vector<GeometryCandidate>& candidates,QString& error);
}
