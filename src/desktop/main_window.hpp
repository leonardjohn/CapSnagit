#pragma once
#include "desktop/image_document.hpp"
#include <QColor>
#include <QMainWindow>
#include <QPointer>
#include <QRect>
#include <QScreen>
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
    bool saveProject();
    void openProject();
    void manageLayers();
    bool approveFlatten();
    bool approveHiddenCoverExport();
    void saveToLibrary();
    void openLibrary();
    enum class CaptureMode { Display, Region, AllDisplays, RepeatRegion };
    void captureDisplay();
    void captureScreen(CaptureMode mode);
    void captureWindow();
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
    QAction* saveProject_=nullptr;
    QAction* openProject_=nullptr;
    QAction* layers_=nullptr;
    QAction* saveLibrary_=nullptr;
    QAction* openLibrary_=nullptr;
    QAction* regionAction_=nullptr;
    QAction* displayAction_=nullptr;
    QAction* allAction_=nullptr;
    QAction* repeatAction_=nullptr;
    QAction* windowAction_=nullptr;
    QPointer<QScreen> lastRegionScreen_;
    QRect lastRegion_, lastScreenGeometry_;
    QSize lastFrameSize_;
    qreal lastDpr_=0;
    bool ocrBusy_=false;
    QColor color_{QStringLiteral("#e45549")};
    bool unsaved_=false;
    bool projectWorkspace_=false;
    CaptureAvailability availability_ = CaptureAvailability::Unsupported;
};
}
