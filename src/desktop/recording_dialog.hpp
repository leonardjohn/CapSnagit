#pragma once
#include <QDialog>
#include <QMediaCaptureSession>
#include <QMediaRecorder>
#include <QScreenCapture>
#include <QTemporaryDir>
class QComboBox;
class QLabel;
class QPushButton;
class QCloseEvent;
namespace capsnag {
class RecordingDialog final:public QDialog {
public:
    explicit RecordingDialog(QWidget* parent);
protected:
    void closeEvent(QCloseEvent*) override;
    void reject() override;
private:
    void startCapture();
    void togglePause();
    void stopCapture();
    void fail(const QString& message);
    void updateControls();
    void saveCapture();
    QScreenCapture screenCapture_;
    QMediaRecorder recorder_;
    QMediaCaptureSession session_;
    QTemporaryDir temporary_;
    QString recordingPath_;
    QComboBox* screens_=nullptr;
    QLabel* status_=nullptr;
    QPushButton* start_=nullptr;
    QPushButton* pause_=nullptr;
    QPushButton* stop_=nullptr;
    QPushButton* save_=nullptr;
    bool active_=false;
    bool finalizing_=false;
    bool failed_=false;
    bool saved_=true;
};
}
