#pragma once
#include <QObject>
#include <QString>
#include <functional>
#include <memory>
#include <vector>
namespace capsnag {
// Native exact-chord registrations only; no event tap or generic keyboard logging.
class GlobalHotkeys final : public QObject {
public:
    explicit GlobalHotkeys(QObject* parent=nullptr);
    ~GlobalHotkeys() override;
    bool start(const std::vector<int>& functionKeys,QString& error);
    void stop();
    bool active() const;
    std::function<void(int)> onActivated;
    std::function<void()> onUnavailable;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
