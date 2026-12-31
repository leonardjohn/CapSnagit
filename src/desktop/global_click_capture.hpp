#pragma once
#include <QObject>
#include <QRect>
#include <QPoint>
#include <QString>
#include <functional>
#include <memory>

namespace capsnag {
// Listen-only, left-button-down notifications. No keyboard, text, button-up,
// raw event stream or persistent click history is collected.
bool clickCaptureSessionAllowed(const QString& platform,const QString& session);
bool clickCapturePointAllowed(QPoint point,const QRect& selectedDisplay,const QRect& controllerBounds);
class GlobalClickCapture final : public QObject {
public:
    explicit GlobalClickCapture(QObject* parent=nullptr);
    ~GlobalClickCapture() override;
    bool start(QString& error);
    void stop();
    bool active() const;
    std::function<bool(QPoint)> acceptsPoint; // Filter before coordinates enter the Qt event queue.
    std::function<void(QPoint)> onClick;
    std::function<void()> onUnavailable;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
