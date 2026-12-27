#pragma once
#include "desktop/annotation.hpp"
#include "desktop/capture_support.hpp"
#include <optional>
namespace capsnag {
// Pure geometry; no platform I/O or pointer history. The returned marker
// is an original editable stamp, not the OS cursor bitmap.
std::optional<Annotation> sampledPointerMarker(QPoint before,QPoint after,const std::vector<DisplayFrame>& frames,
    bool allDisplays,const std::vector<QRect>& selectedRegions,QSize outputSize);
}
