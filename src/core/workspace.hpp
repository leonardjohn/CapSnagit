#pragma once
#include <cstdint>
#include <string_view>

namespace capsnag {
constexpr std::uint64_t maxImagePixels = 64ULL * 1024 * 1024;
constexpr int maxImageSide = 32768;
constexpr std::uint64_t maxRasterBytes = 256ULL * 1024 * 1024;
// Actual raster storage, including row padding and high-bit-depth formats.
bool acceptableRasterStorage(int width,int height,int depthBits,std::uint64_t rowBytes,
                             std::uint64_t storageBytes) noexcept;
bool acceptableDimensions(int width, int height) noexcept;

enum class CaptureAvailability { Experimental, PortalRequired, Unsupported };
CaptureAvailability primaryCaptureAvailability(std::string_view qtPlatform,
                                              std::string_view sessionType) noexcept;

enum class Activity { Idle, PendingCapture };
class Workspace {
public:
    bool beginCapture() noexcept;
    void endCapture() noexcept;
    bool busy() const noexcept;
    bool hasImage() const noexcept;
    bool acceptImage(int width, int height) noexcept;
    void clearImage() noexcept;
    int width() const noexcept;
    int height() const noexcept;
private:
    Activity activity_ = Activity::Idle;
    int width_ = 0;
    int height_ = 0;
};
}
