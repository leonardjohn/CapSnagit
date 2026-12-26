#pragma once
#include "core/workspace.hpp"
class QWidget;
namespace capsnag {
class ImageDocument;
void editGuide(QWidget* parent,const ImageDocument& current,CaptureAvailability availability);
}
