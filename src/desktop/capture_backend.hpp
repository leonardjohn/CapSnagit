#pragma once
#include "desktop/capture_support.hpp"
#include <QString>
#include <atomic>
#include <memory>
#include <vector>

namespace capsnag {
struct CaptureSource {
    QString id;
    QString name;
    QRect logicalGeometry;
    qreal devicePixelRatio = 1.0;
    bool primary = false;
};
enum class CaptureStatus {
    Success, Cancelled, InvalidRequest, PermissionDenied, Unsupported,
    SourceUnavailable, TopologyChanged, ResourceLimit, BackendFailure
};
struct CaptureCapabilities {
    bool displayStill = false;
    bool allDisplays = false;
    bool regionSelection = false;
    QString unavailableReason;
    bool periodicStill = true;
    bool stableDisplayIdentity = true;
};
struct CaptureRequest {
    std::vector<CaptureSource> sources;
    quint64 maxPixels = 64ULL * 1024ULL * 1024ULL;
};
struct CaptureBatch {
    CaptureStatus status = CaptureStatus::BackendFailure;
    std::vector<DisplayFrame> frames;
    QString message;
    bool ok() const { return status == CaptureStatus::Success && !frames.empty(); }
};
class CaptureBackend {
public:
    virtual ~CaptureBackend() = default;
    virtual CaptureCapabilities capabilities() const = 0;
    virtual std::vector<CaptureSource> enumerateDisplays() const = 0;
    virtual CaptureBatch captureDisplays(const CaptureRequest& request,
                                         const std::atomic_bool* cancelled = nullptr) = 0;
};
std::unique_ptr<CaptureBackend> createCaptureBackend();
}
