#pragma once
#include "core/workspace.hpp"
#include <QDialog>
#include <QImage>
#include <memory>
namespace capsnag {
QImage captureCameraStill(QWidget* parent,QString& error);
class RecordingDialog final:public QDialog {
public:
    explicit RecordingDialog(QWidget* parent,CaptureAvailability availability);
    ~RecordingDialog() override;
protected:
    void closeEvent(QCloseEvent*) override;
    void reject() override;
private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};
}
