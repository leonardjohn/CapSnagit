#pragma once
#include "core/workspace.hpp"
#include <QImage>
namespace capsnag {
inline bool validRasterStorage(const QImage& image) noexcept {
    return !image.isNull()&&image.bytesPerLine()>0&&image.sizeInBytes()>0&&
        acceptableRasterStorage(image.width(),image.height(),image.depth(),
            std::uint64_t(image.bytesPerLine()),std::uint64_t(image.sizeInBytes()));
}
}
