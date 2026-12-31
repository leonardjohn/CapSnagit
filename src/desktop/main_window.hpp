#pragma once
#include "desktop/image_document.hpp"
#include "desktop/capture_presets.hpp"
#include "desktop/global_hotkeys.hpp"
#include "desktop/editor_tools.hpp"
#include <QColor>
#include <QMainWindow>
#include <QRect>
#include <vector>
class QLabel;
class QPushButton;
class QComboBox;
class QSpinBox;
class QAction;
class QMenu;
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
    void saveProjectToLibrary();
    void importRecordingToLibrary();
    void saveLibrarySnapshot(const QString& reviewedOcrText);
    void openLibrary();
    void openLibraryAt(const QString& root);
    enum class CaptureMode { Display, Region, FixedRegion, MultipleRegions, AllDisplays, RepeatRegion, AppendDown, AppendRight };
    void captureDisplay();
    void capturePeriodic();
    void captureScreen(CaptureMode mode,int presetDelay=-1,QRect fixed={},PresetOutput output=PresetOutput::Preview);
    void captureWindow(int presetDelay=-1,PresetOutput output=PresetOutput::Preview);
    void captureObject();
    void captureOutput(PresetOutput output);
    void rebuildPresetMenu();
    void managePresets();
    void runPreset(CapturePreset preset,bool fromGlobal);
    void setHotkeys(bool active);
    void exportImage();
    void exportSecurePng();
    void applyStroke(std::vector<QPoint> points);
    void addFrame();
    void renumberSteps();
    void copyImage();
    void applySelection(QPoint from,QPoint to,bool additive=false);
    void selectLayer(int index);
    void selectLayers(std::vector<int> indices);
    void moveSelection(QPoint from,QPoint to);
    void alignSelected(LayerAlign align);
    void duplicateSelected();
    bool commitSelected(Annotation layer,const QString& message);
    void refreshStyles();
    void storeStyle();
    void deleteStyle();
    void applyStyle();
    QString informationOverlay();

    void rotate();
    void resizeImage();
    void appendFrame(StitchAxis axis);
    void assembleGrid();
    void manualSeam();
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
    QComboBox* textAlign_=nullptr;
    QPushButton* font_=nullptr;
    QString fontFamily_;
    int fontWeight_=-1;
    bool fontItalic_=false;
    bool fontUnderline_=false;
    QComboBox* fillStyle_=nullptr;
    QPushButton* fillColor2Button_=nullptr;
    QColor fillColor2_=Qt::white;
    QComboBox* zoom_=nullptr;
    QComboBox* snap_=nullptr;
    QComboBox* stylesBox_=nullptr;
    std::vector<EditorStyle> styles_;
    bool stylesWritable_=true;
    int selectedLayer_=-1;
    std::vector<int> selectedLayers_;
    QSpinBox* delay_ = nullptr;
    QAction* undo_ = nullptr;
    QAction* redo_ = nullptr;
    QAction* rotate_ = nullptr;
    QAction* frame_=nullptr;
    QAction* renumber_=nullptr;
    QAction* secureExport_=nullptr;
    QAction* resize_ = nullptr;
    QAction* restore_ = nullptr;
    QAction* append_ = nullptr;
    QAction* appendRight_=nullptr;
    QAction* tileGrid_=nullptr;
    QAction* manualSeam_=nullptr;
    QAction* ocr_ = nullptr;
    QAction* saveProject_=nullptr;
    QAction* openProject_=nullptr;
    QAction* layers_=nullptr;
    QAction* saveLibrary_=nullptr;
    QAction* saveProjectLibrary_=nullptr;
    QAction* importRecordingLibrary_=nullptr;
    QAction* openLibrary_=nullptr;
    QAction* restoreLibrary_=nullptr;
    QAction* alternateLibrary_=nullptr;
    QAction* regionAction_=nullptr;
    QAction* multiRegionAction_=nullptr;
    QAction* menuCaptureAction_=nullptr;
    QAction* pointerOverlay_=nullptr;
    QAction* objectCapture_=nullptr;
    QAction* guideAction_=nullptr;
    QAction* displayAction_=nullptr;
    QAction* allAction_=nullptr;
    QAction* repeatAction_=nullptr;
    QAction* windowAction_=nullptr;
    QAction* scrollDown_=nullptr;
    QAction* scrollRight_=nullptr;
    QAction* managePresets_=nullptr;
    QAction* hotkeysAction_=nullptr;
    QMenu* presetMenu_=nullptr;
    std::vector<CapturePreset> presets_;
    GlobalHotkeys hotkeys_;
    bool scrollAnchorValid_=false;
    bool presetDispatch_=false;
    QString lastRegionDisplayId_;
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
