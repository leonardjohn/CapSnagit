#pragma once
#include "desktop/local_image_ops.hpp"
class QWidget;
namespace capsnag {
struct LocalImageResult {QImage raster;std::vector<Annotation> layers;};
bool reviewLocalImageOperation(QWidget* parent,const QImage& source,int remainingLayers,LocalImageResult& result);
}
