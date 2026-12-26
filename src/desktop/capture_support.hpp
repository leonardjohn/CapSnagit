#pragma once
#include <QImage>
#include <QRect>
#include <QString>
#include <vector>
namespace capsnag {
struct DisplayFrame { QRect logicalGeometry; QImage pixels; };
// Each display is resampled to its logical size. Gaps stay transparent;
// intersecting logical rectangles are rejected instead of silently occluding.
QImage composeLogicalDisplays(const std::vector<DisplayFrame>& frames,QString& error);
QImage cropExactRegion(const QImage& image,const QRect& region,QString& error);
// Preserve physical layout, leaving every unselected pixel transparent.
QImage composeSelectedRegions(const QImage& source,const std::vector<QRect>& regions,QString& error);
bool screenPermission(QString& error);
bool screenPermissionStillGranted(QString& error);
}
