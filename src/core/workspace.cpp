#include "core/workspace.hpp"
namespace capsnag {
bool acceptableDimensions(int width, int height) noexcept {
    return width > 0 && height > 0 && width <= maxImageSide &&
           height <= maxImageSide &&
           static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) <= maxImagePixels;
}
CaptureAvailability primaryCaptureAvailability(std::string_view platform, std::string_view session) noexcept {
    if (session == "wayland" || platform.substr(0, 7) == "wayland")
        return CaptureAvailability::PortalRequired;
    if (platform == "cocoa" || platform == "windows" || platform == "xcb")
        return CaptureAvailability::Experimental;
    return CaptureAvailability::Unsupported;
}
bool Workspace::beginCapture() noexcept {
    if (busy()) return false;
    activity_ = Activity::PendingCapture;
    return true;
}
void Workspace::endCapture() noexcept { activity_ = Activity::Idle; }
bool Workspace::busy() const noexcept { return activity_ != Activity::Idle; }
bool Workspace::hasImage() const noexcept { return width_ > 0 && height_ > 0; }
bool Workspace::acceptImage(int width, int height) noexcept {
    if (!acceptableDimensions(width, height)) return false;
    width_ = width;
    height_ = height;
    return true;
}
void Workspace::clearImage() noexcept { width_ = height_ = 0; }
int Workspace::width() const noexcept { return width_; }
int Workspace::height() const noexcept { return height_; }
}
