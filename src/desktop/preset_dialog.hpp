#pragma once
#include "desktop/capture_presets.hpp"
class QWidget;
namespace capsnag {
bool editCapturePresets(QWidget* parent,std::vector<CapturePreset>& presets,const QString& path);
}
