#pragma once
#include "desktop/image_document.hpp"
#include <QColor>
#include <QMainWindow>
class QLabel;
class QPushButton;
class QComboBox;
class QSpinBox;
class QAction;
class QCloseEvent;
namespace capsnag {
class Canvas;
class MainWindow final : public QMainWindow {
public:
    MainWindow();
protected:
    void closeEvent(QCloseEvent* event) override;
private:
    bool approveReplaceDocument();
    void importImage();
    void captureDisplay();
    void exportImage();
    void copyImage();
    void applySelection(QPoint from,QPoint to);
    void rotate();
    void resizeImage();
    void appendFrame();
    void extractText();
    void editResult(QImage image,const QString& message);
    void updateWorkspace(const QString& message);
    void error(const QString& message);
    ImageDocument document_;
    Canvas* preview_ = nullptr;
    QLabel* details_ = nullptr;
    QPushButton* import_ = nullptr;
    QPushButton* capture_ = nullptr;
    QPushButton* copy_ = nullptr;
    QPushButton* export_ = nullptr;
    QComboBox* tool_ = nullptr;
    QSpinBox* stroke_ = nullptr;
    QSpinBox* delay_ = nullptr;
    QAction* undo_ = nullptr;
    QAction* redo_ = nullptr;
    QAction* rotate_ = nullptr;
    QAction* resize_ = nullptr;
    QAction* restore_ = nullptr;
    QAction* append_ = nullptr;
    QAction* ocr_ = nullptr;
    bool ocrBusy_=false;
    QColor color_{QStringLiteral("#e45549")};
    bool unsaved_=false;
    CaptureAvailability availability_ = CaptureAvailability::Unsupported;
};
}
