#include "desktop/main_window.hpp"
#include "desktop/canvas.hpp"
#include "desktop/capture_dialogs.hpp"
#include "desktop/capture_support.hpp"
#include "desktop/capture_backend.hpp"
#include "desktop/cursor_overlay.hpp"
#include "desktop/object_capture.hpp"
#include <QCursor>
#include "desktop/capture_library.hpp"
#include "desktop/library_dialog.hpp"
#include "desktop/edit_operations.hpp"
#include "desktop/layer_dialog.hpp"
#include "desktop/stamp_catalog.hpp"
#include "desktop/stamp_catalog_dialog.hpp"
#include "desktop/preset_dialog.hpp"
#include "desktop/ocr.hpp"
#include "desktop/ocr_dialog.hpp"
#include "desktop/guide_dialog.hpp"
#include "desktop/media_edit_dialog.hpp"
#include "desktop/caption_dialog.hpp"
#include "desktop/local_image_dialog.hpp"
#include "desktop/batch_dialog.hpp"
#include <QSignalBlocker>
#include <QScrollArea>
#include <QCheckBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QUrl>
#include <QSysInfo>
#include <algorithm>
#ifdef CAPSNAGIT_RECORDING
#include "desktop/recording_dialog.hpp"
#endif
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColorDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QCloseEvent>
#include <QProcess>
#include <QEventLoop>
#include <QProgressDialog>
#include <QPainter>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <memory>
#include <QComboBox>
#include <QFileDialog>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDialog>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFormLayout>
#include <QFontMetrics>
#include <QInputDialog>
#include <QLineEdit>
#include <QStringList>
#include <utility>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPointer>
#include <QPixmap>
#include <QDateTime>
#include <vector>
#include <QPushButton>
#include <QScreen>
#include <QSpinBox>
#include <QStatusBar>
#include <QTimer>
#include <QTransform>
#include <QVBoxLayout>

namespace capsnag {
namespace {
bool supportsFillStyle(EditTool tool){return tool==EditTool::Rectangle||tool==EditTool::Ellipse||tool==EditTool::FilledRectangle||tool==EditTool::FilledEllipse||tool==EditTool::Polygon;}
}
MainWindow::MainWindow() {
    setWindowTitle(QStringLiteral("CapSnagit"));
    resize(1100,720); setMinimumSize(700,470);
    availability_=primaryCaptureAvailability(QGuiApplication::platformName().toStdString(),qEnvironmentVariable("XDG_SESSION_TYPE").toStdString());
    auto* root=new QWidget;
    auto* column=new QVBoxLayout(root);
    column->setContentsMargins(20,16,20,12); column->setSpacing(12);
    auto* first=new QHBoxLayout;
    auto* brand=new QLabel(QStringLiteral("CapSnagit"));
    auto font=brand->font(); font.setPointSize(18); font.setBold(true); brand->setFont(font);
    first->addWidget(brand); first->addStretch();
    import_=new QPushButton(tr("Open…"));
    capture_=new QPushButton(tr("Capture display…"));
    copy_=new QPushButton(tr("Copy"));
    export_=new QPushButton(tr("Export…"));
    for (auto* button:{import_,capture_,copy_,export_}) {button->setMinimumHeight(34);first->addWidget(button);}
    column->addLayout(first);
    auto* tools=new QHBoxLayout;
    tool_=new QComboBox; tool_->setAccessibleName(tr("Edit tool"));
    for (const auto entry: {std::pair<EditTool,const char*>{EditTool::Arrow,"Arrow"},
          {EditTool::ArrowOpen,"Open arrow"},{EditTool::ArrowDouble,"Double-ended arrow"},{EditTool::DashedLine,"Dashed line"},
          {EditTool::Rectangle,"Rectangle"},{EditTool::Ellipse,"Ellipse"},{EditTool::Line,"Line"},
          {EditTool::FilledRectangle,"Filled rectangle"},{EditTool::FilledEllipse,"Filled ellipse"},
          {EditTool::Pen,"Pen"},{EditTool::Marker,"Marker"},{EditTool::Polygon,"Filled polygon"},{EditTool::Highlight,"Highlight"},{EditTool::Text,"Text"},
          {EditTool::Callout,"Text callout"},{EditTool::Step,"Numbered step"},{EditTool::Spotlight,"Spotlight"},
          {EditTool::Magnify,"Magnify 2×"},{EditTool::Blur,"Soft blur"},{EditTool::Pixelate,"Pixelate"},
          {EditTool::Redact,"Solid cover"},{EditTool::Stamp,"Stamp"},{EditTool::TextPatch,"Information overlay"},{EditTool::Select,"Select / move"},{EditTool::Crop,"Crop"},{EditTool::CutRows,"Cut out rows"},{EditTool::CutColumns,"Cut out columns"}})
        tool_->addItem(tr(entry.second),int(entry.first));
    stroke_=new QSpinBox; stroke_->setRange(1,128); stroke_->setValue(4); stroke_->setAccessibleName(tr("Stroke width"));
    auto* color=new QPushButton(tr("Color…"));
    textAlign_=new QComboBox;textAlign_->setAccessibleName(tr("Text alignment"));
    textAlign_->addItem(tr("Default alignment"),-1);textAlign_->addItem(tr("Left"),0);textAlign_->addItem(tr("Center"),1);textAlign_->addItem(tr("Right"),2);
    textAlign_->setEnabled(false);
    font_=new QPushButton(tr("Font…"));font_->setAccessibleName(tr("Text font"));font_->setEnabled(false);
    fillStyle_=new QComboBox;fillStyle_->setAccessibleName(tr("Shape fill style"));
    fillStyle_->addItem(tr("Tool default"),-1);fillStyle_->addItem(tr("No fill"),0);fillStyle_->addItem(tr("Solid"),1);fillStyle_->addItem(tr("Linear gradient"),2);fillStyle_->addItem(tr("Hatch"),3);fillStyle_->setEnabled(false);
    fillColor2Button_=new QPushButton(tr("Gradient color…"));fillColor2Button_->setAccessibleName(tr("Gradient end color"));fillColor2Button_->setEnabled(false);
    delay_=new QSpinBox; delay_->setRange(0,30); delay_->setSuffix(tr(" s")); delay_->setAccessibleName(tr("Capture delay"));
    tools->addWidget(new QLabel(tr("Tool"))); tools->addWidget(tool_); tools->addWidget(new QLabel(tr("Width"))); tools->addWidget(stroke_); tools->addWidget(color);
    tools->addWidget(new QLabel(tr("Text align")));tools->addWidget(textAlign_);
    tools->addWidget(font_);
    tools->addWidget(new QLabel(tr("Fill")));tools->addWidget(fillStyle_);tools->addWidget(fillColor2Button_);
    tools->addStretch(); tools->addWidget(new QLabel(tr("Capture delay"))); tools->addWidget(delay_);
    column->addLayout(tools);
    auto* controls=new QHBoxLayout;
    zoom_=new QComboBox;zoom_->setAccessibleName(tr("Canvas zoom"));zoom_->addItem(tr("Fit"),0);
    for(int z:{25,50,100,150,200})zoom_->addItem(tr("%1%").arg(z),z);
    snap_=new QComboBox;snap_->setAccessibleName(tr("Snap moved layer anchors"));snap_->addItem(tr("No snap"),0);snap_->addItem(tr("8 px"),8);snap_->addItem(tr("16 px"),16);
    stylesBox_=new QComboBox;stylesBox_->setAccessibleName(tr("Quick annotation styles"));stylesBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);stylesBox_->setMinimumContentsLength(12);
    auto* saveStyle=new QPushButton(tr("Save style…"));auto* removeStyle=new QPushButton(tr("Delete style"));auto* useStyle=new QPushButton(tr("Style selected layer"));
    controls->addWidget(new QLabel(tr("Zoom")));controls->addWidget(zoom_);controls->addWidget(new QLabel(tr("Snap")));controls->addWidget(snap_);
    controls->addStretch();controls->addWidget(stylesBox_);controls->addWidget(saveStyle);controls->addWidget(removeStyle);controls->addWidget(useStyle);
    column->addLayout(controls);
    preview_=new Canvas;auto* scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setWidget(preview_);
    scroll->setAccessibleName(tr("Image viewport; scroll to pan when zoomed"));column->addWidget(scroll,1);
    auto* keyboardHint=new QLabel(tr("Canvas keyboard: arrows move, Shift moves 10 pixels, Enter/Space start and finish, Esc cancels."));
    keyboardHint->setWordWrap(true);column->addWidget(keyboardHint);
    preview_->onKeyboardPosition=[scroll,keyboardHint](QPoint pixel,QPoint widget,bool){
        scroll->ensureVisible(widget.x(),widget.y(),24,24);
        keyboardHint->setText(QObject::tr("Last keyboard pixel %1, %2. Arrows move; Shift ×10; Enter/Space; Esc cancels.").arg(pixel.x()).arg(pixel.y()));
    };
    QString styleError;stylesWritable_=loadStyles(defaultStylePath(),styles_,styleError);
    refreshStyles();saveStyle->setEnabled(stylesWritable_);removeStyle->setEnabled(stylesWritable_);
    connect(zoom_,&QComboBox::currentIndexChanged,this,[this](int){preview_->setZoomPercent(zoom_->currentData().toInt());});
    connect(stylesBox_,&QComboBox::currentIndexChanged,this,[this](int i){
        if(i>0&&i<=int(styles_.size())){color_=styles_[std::size_t(i-1)].color;stroke_->setValue(styles_[std::size_t(i-1)].width);}
    });
    connect(saveStyle,&QPushButton::clicked,this,&MainWindow::storeStyle);
    connect(removeStyle,&QPushButton::clicked,this,&MainWindow::deleteStyle);
    connect(useStyle,&QPushButton::clicked,this,&MainWindow::applyStyle);

    details_=new QLabel; column->addWidget(details_);
    setCentralWidget(root);
    auto* file=menuBar()->addMenu(tr("File"));
    file->addAction(tr("Open image…"),this,&MainWindow::importImage,QKeySequence::Open);
    file->addAction(tr("Export image…"),this,&MainWindow::exportImage,QKeySequence::SaveAs);
    secureExport_=file->addAction(tr("Export secure redacted PNG…"),this,&MainWindow::exportSecurePng);
    openProject_=file->addAction(tr("Open editable project…"),this,&MainWindow::openProject);
    saveProject_=file->addAction(tr("Save editable project as…"),this,[this]{saveProject();},QKeySequence::Save);
    file->addAction(tr("Batch images locally…"),this,[this]{if(!document_.workspace().busy()&&!ocrBusy_)showBatchImageDialog(this);});
    file->addAction(tr("Offline captions and chapters…"),this,[this]{if(!document_.workspace().busy()&&!ocrBusy_)showCaptionDialog(this);});
    file->addSeparator();
    saveLibrary_=file->addAction(tr("Save flattened snapshot to library…"),this,&MainWindow::saveToLibrary);
    saveProjectLibrary_=file->addAction(tr("Save private editable copy to library…"),this,&MainWindow::saveProjectToLibrary);
    importRecordingLibrary_=file->addAction(tr("Copy local MP4 into library…"),this,&MainWindow::importRecordingToLibrary);
    openLibrary_=file->addAction(tr("Browse local library…"),this,&MainWindow::openLibrary);
    restoreLibrary_=file->addAction(tr("Restore backup to new library…"),this,[this]{
        if(document_.workspace().busy()||ocrBusy_)return;
        QString reason;const auto root=restoreLibraryBackup(this,reason);
        if(root.isEmpty()){if(!reason.isEmpty())error(reason);return;}
        if(QMessageBox::question(this,tr("Restored private library"),tr("Verified restore at %1. Your default library is unchanged. Browse the restored copy now?").arg(root),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)openLibraryAt(root);
    });
    alternateLibrary_=file->addAction(tr("Browse alternate local library…"),this,[this]{
        if(document_.workspace().busy()||ocrBusy_)return;
        const auto root=QFileDialog::getExistingDirectory(this,tr("Choose a trusted existing local library"));if(root.isEmpty())return;
        const QFileInfo catalog(QDir(root).filePath("catalog.sqlite"));
        if(!catalog.isFile()||catalog.isSymLink()||!QFileInfo(QDir(root).filePath("pending-purge")).isDir()){error(tr("Select an existing restored or active library, not a backup directory."));return;}
        openLibraryAt(root);
    });
#ifdef CAPSNAGIT_RECORDING
    auto* record=menuBar()->addMenu(tr("Recording"));
    record->addAction(tr("Local recording studio (experimental)…"),this,[this]{
        if(document_.workspace().busy()||ocrBusy_)return;
        RecordingDialog dialog(this,availability_); dialog.exec();
    });
    record->addAction(tr("Camera still…"),this,[this]{
        if(document_.workspace().busy()||ocrBusy_||!approveReplaceDocument())return;
        if(!document_.workspace().beginCapture())return;
        updateWorkspace(tr("Select camera…"));
        QString reason;const auto image=captureCameraStill(this,reason);
        const bool ok=!image.isNull()&&document_.setImage(image,reason);
        document_.workspace().endCapture();
        if(ok){scrollAnchorValid_=false;projectWorkspace_=false;unsaved_=true;updateWorkspace(tr("Camera still — review before sharing"));}
        else{updateWorkspace(reason.isEmpty()?tr("Camera cancelled"):tr("Camera capture failed"));if(!reason.isEmpty())error(reason);}
    });
#endif
    auto* media=menuBar()->addMenu(tr("Media"));
    media->addAction(tr("Local video editor…"),this,[this]{if(!document_.workspace().busy()&&!ocrBusy_)showMediaEditor(this);});
    auto* captureMenu=menuBar()->addMenu(tr("Capture"));
    displayAction_=captureMenu->addAction(tr("Selected display…"),this,&MainWindow::captureDisplay);
    captureMenu->addAction(tr("Periodic / time-lapse capture…"),this,&MainWindow::capturePeriodic);
    regionAction_=captureMenu->addAction(tr("Region on selected display…"),this,[this]{captureScreen(CaptureMode::Region);});
    multiRegionAction_=captureMenu->addAction(tr("Multiple regions on selected display…"),this,[this]{captureScreen(CaptureMode::MultipleRegions);});
    menuCaptureAction_=captureMenu->addAction(tr("Capture transient menu (delayed display)…"),this,[this]{
        if(QMessageBox::question(this,tr("Delayed transient UI capture"),tr("After choosing the display, open the popup or menu during the countdown and leave it visible. The chosen display is captured; crop unwanted pixels afterward. Some compositors or protected UI may omit transient content."),
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes)captureScreen(CaptureMode::Display,qMax(5,delay_->value()));
    });
    allAction_=captureMenu->addAction(tr("All displays (logical scale)"),this,[this]{captureScreen(CaptureMode::AllDisplays);});
    repeatAction_=captureMenu->addAction(tr("Repeat last region"),this,[this]{captureScreen(CaptureMode::RepeatRegion);});
#ifdef CAPSNAGIT_QT_WINDOW_CAPTURE
    windowAction_=captureMenu->addAction(tr("Selected window…"),this,[this]{captureWindow();});
#endif
    objectCapture_=captureMenu->addAction(tr("Visible object capture…"),this,&MainWindow::captureObject);
    pointerOverlay_=captureMenu->addAction(tr("Include editable pointer marker in still captures (this session)"));
    pointerOverlay_->setCheckable(true);pointerOverlay_->setChecked(false);
    connect(pointerOverlay_,&QAction::toggled,this,[this](bool enabled){
        if(enabled)statusBar()->showMessage(tr("Adds an original marker at a stable sampled pointer position on display captures; cannot remove a native cursor already in pixels. Turn off for guided scroll."),15000);
        else statusBar()->showMessage(tr("Separate pointer marker disabled; native cursor visibility depends on the capture backend."),10000);
    });
    captureMenu->addSeparator();
    scrollDown_=captureMenu->addAction(tr("Append next region down (guided scroll)…"),this,[this]{captureScreen(CaptureMode::AppendDown);});
    scrollRight_=captureMenu->addAction(tr("Append next region right (guided scroll)…"),this,[this]{captureScreen(CaptureMode::AppendRight);});
    captureMenu->addSeparator();
    presetMenu_=captureMenu->addMenu(tr("Run preset"));
    managePresets_=captureMenu->addAction(tr("Manage capture presets…"),this,&MainWindow::managePresets);
    hotkeysAction_=captureMenu->addAction(tr("Enable global capture shortcuts for this session"));
    hotkeysAction_->setCheckable(true);
    connect(hotkeysAction_,&QAction::toggled,this,&MainWindow::setHotkeys);
    hotkeys_.onActivated=[this](int key){
        if(!hotkeys_.active()||document_.workspace().busy()||QApplication::activeModalWidget()||presetDispatch_)return;
        for(const auto& preset:presets_)if(preset.functionKey==key){runPreset(preset,true);return;}
    };
    hotkeys_.onUnavailable=[this]{setHotkeys(false);error(tr("Global shortcut connection was lost."));};
    QString presetError;
    if(!loadPresets(defaultPresetPath(),presets_,presetError))presets_=defaultPresets();
    rebuildPresetMenu();
    auto* guideMenu=menuBar()->addMenu(tr("Guide"));
    guideAction_=guideMenu->addAction(tr("Create or open illustrated guide…"),this,[this]{
        if(document_.workspace().busy()||ocrBusy_)return;
        editGuide(this,document_,availability_);
    });
    auto* edit=menuBar()->addMenu(tr("Edit"));
    undo_=edit->addAction(tr("Undo"),this,[this]{if(document_.undo()){scrollAnchorValid_=false;unsaved_=true;updateWorkspace(tr("Undo"));}},QKeySequence::Undo);
    redo_=edit->addAction(tr("Redo"),this,[this]{if(document_.redo()){scrollAnchorValid_=false;unsaved_=true;updateWorkspace(tr("Redo"));}},QKeySequence::Redo);
    layers_=edit->addAction(tr("Manage annotation layers…"),this,&MainWindow::manageLayers);
    auto* align=edit->addMenu(tr("Align selected layer anchors"));
    for(const auto entry:{std::pair<LayerAlign,const char*>{LayerAlign::Left,"Left"}, {LayerAlign::HorizontalCenter,"Horizontal center"}, {LayerAlign::Right,"Right"}, {LayerAlign::Top,"Top"}, {LayerAlign::VerticalCenter,"Vertical center"}, {LayerAlign::Bottom,"Bottom"}})
        align->addAction(tr(entry.second),this,[this,entry]{alignSelected(entry.first);});
    edit->addAction(tr("Duplicate selected layer"),this,&MainWindow::duplicateSelected);
    edit->addAction(tr("Manage reusable stamps…"),this,[this]{if(!document_.workspace().busy()&&!ocrBusy_)manageReusableStamps(this);});
    edit->addAction(tr("Copy image"),this,&MainWindow::copyImage,QKeySequence::Copy);
    rotate_=edit->addAction(tr("Rotate 90°"),this,&MainWindow::rotate);
    frame_=edit->addAction(tr("Add border and shadow…"),this,&MainWindow::addFrame);
    renumber_=edit->addAction(tr("Renumber step markers by layer order"),this,&MainWindow::renumberSteps);
    resize_=edit->addAction(tr("Resize proportionally…"),this,&MainWindow::resizeImage);
    restore_=edit->addAction(tr("Restore original"),this,[this]{
        if(!document_.annotations().empty()&&QMessageBox::question(this,tr("Restore original?"),tr("Restore original pixels and remove all current layers? Undo may recover them within the session limit."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        QString reason; if(document_.restoreOriginal(reason)){scrollAnchorValid_=false;unsaved_=true;updateWorkspace(tr("Original restored"));} else error(reason);
    });
    append_=edit->addAction(tr("Append overlapping file down…"),this,[this]{appendFrame(StitchAxis::Vertical);});
    appendRight_=edit->addAction(tr("Append overlapping file right…"),this,[this]{appendFrame(StitchAxis::Horizontal);});
    tileGrid_=edit->addAction(tr("Assemble tiled screenshots…"),this,&MainWindow::assembleGrid);
    manualSeam_=edit->addAction(tr("Manually join screenshot seam…"),this,&MainWindow::manualSeam);
    edit->addAction(tr("Local image operations…"),this,[this]{
        if(document_.workspace().busy()||ocrBusy_||document_.image().isNull())return;
        LocalImageResult result;
        if(!reviewLocalImageOperation(this,document_.image(),maxAnnotations-int(document_.annotations().size()),result))return;
        if(!result.raster.isNull()){editResult(std::move(result.raster),tr("Reviewed local pixel edit applied; original retained"));return;}
        QString reason;if(!document_.addAnnotations(std::move(result.layers),reason)){error(reason);return;}
        scrollAnchorValid_=false;unsaved_=true;updateWorkspace(tr("Editable simplified rectangles added; not secure redaction"));
    });
    ocr_=edit->addAction(tr("Review text / sensitive data (local OCR)…"),this,&MainWindow::extractText);
    statusBar()->addPermanentWidget(new QLabel(tr("Local workspace · 0.46.0 preview")));
    connect(import_,&QPushButton::clicked,this,&MainWindow::importImage);
    connect(capture_,&QPushButton::clicked,this,&MainWindow::captureDisplay);
    connect(copy_,&QPushButton::clicked,this,&MainWindow::copyImage);
    connect(export_,&QPushButton::clicked,this,&MainWindow::exportImage);
    connect(color,&QPushButton::clicked,this,[this]{ const auto selected=QColorDialog::getColor(color_,this,tr("Annotation color"),QColorDialog::ShowAlphaChannel);if(selected.isValid())color_=selected; });
    connect(font_,&QPushButton::clicked,this,[this]{
        QFont initial;
        if(selectedLayer_>=0&&selectedLayer_<int(document_.annotations().size())){
            const auto& layer=document_.annotations()[std::size_t(selectedLayer_)];
            if(layer.tool==EditTool::Text||layer.tool==EditTool::Callout){if(!layer.fontFamily.isEmpty())initial.setFamily(layer.fontFamily);initial.setBold(layer.fontWeight==-1||layer.fontWeight==1);initial.setItalic(layer.fontItalic);initial.setUnderline(layer.fontUnderline);}
        }else{if(!fontFamily_.isEmpty())initial.setFamily(fontFamily_);initial.setBold(fontWeight_==-1||fontWeight_==1);initial.setItalic(fontItalic_);initial.setUnderline(fontUnderline_);}
        bool ok=false;const QFont selected=QFontDialog::getFont(&ok,initial,this,tr("Text font"));if(!ok)return;
        fontFamily_=selected.family();fontWeight_=selected.bold()?1:0;fontItalic_=selected.italic();fontUnderline_=selected.underline();
        if(selectedLayer_>=0&&selectedLayer_<int(document_.annotations().size())){
            auto layer=document_.annotations()[std::size_t(selectedLayer_)];
            if(layer.tool==EditTool::Text||layer.tool==EditTool::Callout){layer.fontFamily=fontFamily_;layer.fontWeight=fontWeight_;layer.fontItalic=fontItalic_;layer.fontUnderline=fontUnderline_;commitSelected(std::move(layer),tr("Text font updated"));}
        }
        font_->setText(tr("Font: %1").arg(fontFamily_));
    });
    connect(fillStyle_,&QComboBox::currentIndexChanged,this,[this](int){
        const int style=fillStyle_->currentData().toInt();
        fillColor2Button_->setEnabled(supportsFillStyle(static_cast<EditTool>(tool_->currentData().toInt()))&&style==2);
        if(selectedLayer_<0||selectedLayer_>=int(document_.annotations().size()))return;
        auto layer=document_.annotations()[std::size_t(selectedLayer_)];if(!supportsFillStyle(layer.tool)||layer.fillStyle==style)return;
        layer.fillStyle=style;layer.fillColor2=style==2?fillColor2_:QColor();commitSelected(std::move(layer),tr("Shape fill style updated"));
    });
    connect(fillColor2Button_,&QPushButton::clicked,this,[this]{
        const auto selected=QColorDialog::getColor(fillColor2_,this,tr("Gradient end color"));if(!selected.isValid())return;
        fillColor2_=selected;fillColor2Button_->setText(tr("Gradient: %1").arg(selected.name(QColor::HexRgb)));
        if(selectedLayer_<0||selectedLayer_>=int(document_.annotations().size()))return;
        auto layer=document_.annotations()[std::size_t(selectedLayer_)];if(!supportsFillStyle(layer.tool)||layer.fillStyle!=2)return;
        layer.fillColor2=selected;commitSelected(std::move(layer),tr("Gradient end color updated"));
    });
    preview_->onSelection=[this](QPoint from,QPoint to){applySelection(from,to,false);};
    preview_->onSelectionWithModifiers=[this](QPoint from,QPoint to,bool additive){applySelection(from,to,additive);};
    preview_->onStroke=[this](std::vector<QPoint> points){applyStroke(std::move(points));};
    preview_->onEndpointMoved=[this](int endpoint,QPoint point){
        if(selectedLayer_<0||selectedLayer_>=int(document_.annotations().size()))return;
        auto layer=document_.annotations()[std::size_t(selectedLayer_)];
        if(endpoint==0)layer.from=point;else if(endpoint==1)layer.to=point;else return;
        if(layer.from==layer.to){statusBar()->showMessage(tr("A line, arrow or callout must keep distinct anchors."),5000);return;}
        commitSelected(std::move(layer),tr("Annotation endpoint moved — undo restores the previous geometry"));
    };
    connect(textAlign_,&QComboBox::currentIndexChanged,this,[this](int){
        if(selectedLayer_<0||selectedLayer_>=int(document_.annotations().size()))return;
        auto layer=document_.annotations()[std::size_t(selectedLayer_)];
        if(layer.tool!=EditTool::Text&&layer.tool!=EditTool::Callout)return;
        const int alignment=textAlign_->currentData().toInt();if(layer.textAlignment==alignment)return;
        layer.textAlignment=alignment;commitSelected(std::move(layer),tr("Text alignment updated"));
    });
    connect(tool_,&QComboBox::currentIndexChanged,this,[this](int){
        const auto tool=static_cast<EditTool>(tool_->currentData().toInt());
        preview_->setStrokeMode(isStrokeTool(tool));preview_->setMultiSelectEnabled(tool==EditTool::Select);
        textAlign_->setEnabled(tool==EditTool::Text||tool==EditTool::Callout);
        font_->setEnabled(tool==EditTool::Text||tool==EditTool::Callout);
        fillStyle_->setEnabled(supportsFillStyle(tool));fillColor2Button_->setEnabled(supportsFillStyle(tool)&&fillStyle_->currentData().toInt()==2);
        if(tool!=EditTool::Select)selectLayer(-1);
        if(tool==EditTool::Callout)statusBar()->showMessage(tr("Drag from text box position to target; enter callout text."),8000);
        else if(tool==EditTool::Select)statusBar()->showMessage(tr("Click a visible layer; Shift-drag to add layers to a group; drag a selected layer to move the group. Scroll to pan when zoomed."),8000);
        else if(tool==EditTool::Stamp)statusBar()->showMessage(tr("Drag a rectangle for an original symbol or a local custom image."),8000);
        else if(tool==EditTool::TextPatch)statusBar()->showMessage(tr("Drag a rectangle for a reviewed information overlay."),8000);
        else if(tool==EditTool::Step)statusBar()->showMessage(tr("Click to place a numbered step."),8000);
        else if(tool==EditTool::CutRows||tool==EditTool::CutColumns)statusBar()->showMessage(tr("Drag across the rows or columns to remove; the rest will be joined."),8000);
        else if(isStrokeTool(tool))statusBar()->showMessage(tr("Draw a freehand stroke inside the canvas."),8000);
    });
    const auto initialTool=static_cast<EditTool>(tool_->currentData().toInt());preview_->setStrokeMode(isStrokeTool(initialTool));preview_->setMultiSelectEnabled(initialTool==EditTool::Select);
    updateWorkspace(!styleError.isEmpty()?tr("Quick styles unavailable; existing settings preserved: %1").arg(styleError):presetError.isEmpty()?tr("Ready"):tr("Could not load capture presets; defaults shown: %1").arg(presetError));
    if(availability_!=CaptureAvailability::Experimental) capture_->setToolTip(tr("Capture unavailable here. Wayland portal support is planned; use local image import."));
}
void MainWindow::updateWorkspace(const QString& message) {
    const auto& state=document_.workspace();
    const bool idle=!state.busy(), has=idle&&state.hasImage();
    import_->setEnabled(idle); capture_->setEnabled(idle&&availability_==CaptureAvailability::Experimental);
    const bool canCapture=idle&&availability_==CaptureAvailability::Experimental;
    for(auto* action:{displayAction_,regionAction_,multiRegionAction_,menuCaptureAction_,allAction_,windowAction_,objectCapture_})if(action)action->setEnabled(canCapture);
    const bool repeat=canCapture&&!lastRegionDisplayId_.isEmpty()&&lastRegion_.isValid();
    repeatAction_->setEnabled(repeat);
    scrollDown_->setEnabled(repeat&&has&&scrollAnchorValid_&&document_.image().width()==lastRegion_.width());
    scrollRight_->setEnabled(repeat&&has&&scrollAnchorValid_&&document_.image().height()==lastRegion_.height());
    presetMenu_->setEnabled(canCapture);
    managePresets_->setEnabled(idle);guideAction_->setEnabled(idle&&!ocrBusy_);
    hotkeysAction_->setEnabled(canCapture);pointerOverlay_->setEnabled(canCapture);
    saveProject_->setEnabled(has);openProject_->setEnabled(idle);layers_->setEnabled(has&&!document_.annotations().empty());
    saveLibrary_->setEnabled(has);saveProjectLibrary_->setEnabled(has);importRecordingLibrary_->setEnabled(idle&&!ocrBusy_);openLibrary_->setEnabled(idle);restoreLibrary_->setEnabled(idle&&!ocrBusy_);alternateLibrary_->setEnabled(idle&&!ocrBusy_);
    copy_->setEnabled(has); export_->setEnabled(has); secureExport_->setEnabled(has);tool_->setEnabled(has); stroke_->setEnabled(has);
    frame_->setEnabled(has);renumber_->setEnabled(has&&std::any_of(document_.annotations().begin(),document_.annotations().end(),[](const Annotation& a){return a.tool==EditTool::Step;}));
    undo_->setEnabled(has&&document_.canUndo()); redo_->setEnabled(has&&document_.canRedo());
    for(auto* action:{rotate_,resize_,restore_,append_,appendRight_})action->setEnabled(has);
    ocr_->setEnabled(has&&!ocrBusy_);tileGrid_->setEnabled(idle&&!ocrBusy_);manualSeam_->setEnabled(has&&!ocrBusy_);
    details_->setText(state.hasImage()?tr("%1 × %2 pixels · %3 layers · %4").arg(state.width()).arg(state.height()).arg(document_.annotations().size()).arg(unsaved_?tr("Unsaved changes"):tr("Saved / opened")):tr("No image loaded"));
    if(availability_==CaptureAvailability::PortalRequired)details_->setText(details_->text()+tr(" · Wayland display capture unavailable"));
    preview_->setEnabled(has);preview_->setImage(document_.image());selectedLayer_=-1;selectedLayers_.clear();zoom_->setEnabled(has);snap_->setEnabled(has);statusBar()->showMessage(message,8000);
}
void MainWindow::closeEvent(QCloseEvent* event){
    if(document_.workspace().busy()||ocrBusy_||!approveReplaceDocument()){event->ignore();return;}hotkeys_.stop();event->accept();
}
void MainWindow::error(const QString& message){statusBar()->showMessage(message,10000);QMessageBox::warning(this,tr("CapSnagit"),message);}
bool MainWindow::approveReplaceDocument() {
    if(!unsaved_)return true;
    const auto answer=QMessageBox::question(this,tr("Unsaved workspace"),tr("Save an editable project before replacing or closing this workspace?"),
        QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel);
    return answer==QMessageBox::Discard||(answer==QMessageBox::Save&&saveProject());
}
void MainWindow::importImage(){
    if(document_.workspace().busy()||!approveReplaceDocument())return;
    const auto path=QFileDialog::getOpenFileName(this,tr("Open local image"),{},tr("Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp *.tif *.tiff);;All files (*)"));
    if(path.isEmpty())return;
    QString reason;
    if(!document_.load(path,reason)){error(reason);return;}
    scrollAnchorValid_=false;unsaved_=false;projectWorkspace_=false;updateWorkspace(tr("Image opened locally"));
}
bool MainWindow::saveProject(){
    if(document_.workspace().busy()||document_.image().isNull())return false;
    if(QMessageBox::question(this,tr("Private editable project"),tr("The .capsnap file retains original and working pixels, including content beneath covers and hidden layers. It is not a sanitized export. Save it only to a private local destination."),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return false;
    auto path=QFileDialog::getSaveFileName(this,tr("Save editable project"),QStringLiteral("capture.capsnap"),tr("CapSnagit project (*.capsnap)"),nullptr,QFileDialog::DontConfirmOverwrite);
    if(path.isEmpty())return false;
    if(QFileInfo(path).suffix().isEmpty())path+=QStringLiteral(".capsnap");
    const bool exists=QFileInfo::exists(path);
    if(exists&&QMessageBox::question(this,tr("Replace project?"),tr("Replace the existing project file?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return false;
    QString reason;if(!document_.saveProject(path,exists,reason)){error(reason);return false;}
    unsaved_=false;projectWorkspace_=true;updateWorkspace(tr("Editable project saved locally"));return true;
}
void MainWindow::openProject(){
    if(document_.workspace().busy()||!approveReplaceDocument())return;
    const auto path=QFileDialog::getOpenFileName(this,tr("Open editable project"),{},tr("CapSnagit project (*.capsnap)"));
    if(path.isEmpty())return;
    QString reason;if(!document_.openProject(path,reason)){error(reason);return;}
    scrollAnchorValid_=false;unsaved_=false;projectWorkspace_=true;updateWorkspace(tr("Editable project reopened locally"));
}
void MainWindow::manageLayers(){
    if(document_.workspace().busy()||document_.annotations().empty())return;
    if(manageAnnotations(this,document_)){unsaved_=true;updateWorkspace(tr("Annotation layers updated"));}
}
bool MainWindow::approveFlatten(){
    return document_.annotations().empty()||QMessageBox::question(this,tr("Bake annotations into image?"),
        tr("This raster operation discards separate editable layers (hidden layers are omitted). Undo can restore the previous state within the history limit. The private original is retained."),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes;
}
bool MainWindow::approveHiddenCoverExport(){
    const auto& layers=document_.annotations();
    const bool hidden=std::any_of(layers.begin(),layers.end(),[](const Annotation& a){return !a.visible&&isPrivacyTool(a.tool);});
    return !hidden||QMessageBox::warning(this,tr("Hidden privacy effect"),
        tr("This image has a hidden cover, blur or pixelation layer. Its pixels will be visible in the flattened output. Continue only after reviewing the image."),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes;
}
void MainWindow::saveToLibrary(){saveLibrarySnapshot({});}
void MainWindow::saveLibrarySnapshot(const QString& reviewedOcrText){
    if(document_.workspace().busy()||document_.image().isNull()||!approveHiddenCoverExport())return;
    if(!reviewedOcrText.isEmpty()&&QMessageBox::question(this,tr("Store reviewed OCR text locally?"),
        tr("The catalog will retain the reviewed text separately from the flattened snapshot. It may include sensitive content, is not encrypted, and clearing the index cannot guarantee erasure from database files or backups. Store only text you intend to keep."),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
    bool ok=false;auto title=QInputDialog::getText(this,tr("Save local snapshot"),tr("Title (flattened pixels only)"),QLineEdit::Normal,tr("Capture"),&ok);if(!ok)return;
    auto tags=QInputDialog::getText(this,tr("Tags"),tr("Optional comma-separated tags"),QLineEdit::Normal,{},&ok);if(!ok)return;
    CaptureLibrary library(defaultLibraryRoot());QString reason,id;
    if(!library.open(reason)||!library.add(document_.image(),title,tags,id,reason,reviewedOcrText)){error(reason);return;}
    statusBar()->showMessage(reviewedOcrText.isEmpty()?tr("Flattened snapshot saved to local library"):tr("Snapshot and reviewed OCR text saved locally"),8000);
}
void MainWindow::saveProjectToLibrary(){
    if(document_.workspace().busy()||ocrBusy_||document_.image().isNull())return;
    if(QMessageBox::question(this,tr("Save private editable copy?"),tr("The saved project contains original pixels and hidden layers, including covered information. The library is local plaintext. This is a separate copy, not secure redaction."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
    bool ok=false;auto title=QInputDialog::getText(this,tr("Private project title"),tr("Title"),QLineEdit::Normal,tr("Editable capture"),&ok);if(!ok)return;
    auto tags=QInputDialog::getText(this,tr("Tags"),tr("Optional tags"),QLineEdit::Normal,{},&ok);if(!ok)return;
    CaptureLibrary library(defaultLibraryRoot());QString reason,id;
    if(!library.open(reason)||!library.addProject(document_,title,tags,id,reason)){error(reason);return;}
    statusBar()->showMessage(tr("Private editable copy stored in local library"),8000);
}
void MainWindow::importRecordingToLibrary(){
    if(document_.workspace().busy()||ocrBusy_)return;
    const auto source=QFileDialog::getOpenFileName(this,tr("Select local MP4 recording"),{},tr("MP4 (*.mp4)"));if(source.isEmpty())return;
    if(QMessageBox::question(this,tr("Copy local recording?"),tr("Keep a separate private copy in the local library. Original file remains unchanged; the MP4 header is checked but playback and tracks are not certified. Review any private content first."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
    bool ok=false;const auto title=QInputDialog::getText(this,tr("Recording title"),tr("Title"),QLineEdit::Normal,QFileInfo(source).completeBaseName().left(160),&ok);if(!ok)return;
    const auto tags=QInputDialog::getText(this,tr("Tags"),tr("Optional tags"),QLineEdit::Normal,{},&ok);if(!ok)return;
    CaptureLibrary library(defaultLibraryRoot());QString reason,id;if(!library.open(reason)){error(reason);return;}
    QProgressDialog progress(tr("Copying approved local recording"),tr("Cancel"),0,100,this);progress.setWindowModality(Qt::WindowModal);progress.setMinimumDuration(0);progress.setAutoClose(false);progress.show();
    const bool saved=library.addRecording(source,title,tags,id,reason,[&](qint64 copied,qint64 total){progress.setValue(total>0?int(copied*100/total):0);return !progress.wasCanceled();});
    progress.close();if(!saved){error(reason);return;}statusBar()->showMessage(tr("Recording copy saved in local library"),8000);
}
void MainWindow::openLibrary(){openLibraryAt(defaultLibraryRoot());}
void MainWindow::openLibraryAt(const QString& root){
    if(document_.workspace().busy()||ocrBusy_)return;
    QString reason;auto path=browseLibrary(this,root,reason);
    if(path.isEmpty()){if(!reason.isEmpty())error(reason);return;}
    const auto suffix=QFileInfo(path).suffix();
    if(suffix=="mp4"){
        if(QMessageBox::question(this,tr("Open local recording?"),tr("Hand this local MP4 copy to the operating system's associated player? CapSnagit cannot control that player's external behavior."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes&&!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))error(tr("No viewer could open the recording."));
        return;
    }
    if(!approveReplaceDocument())return;
    const bool project=suffix=="capsnap";
    if(!(project?document_.openProject(path,reason):document_.load(path,reason))){error(reason);return;}
    scrollAnchorValid_=false;unsaved_=false;projectWorkspace_=project;updateWorkspace(project?tr("Opened private editable library copy"):tr("Opened flattened library snapshot"));
}
void MainWindow::rebuildPresetMenu(){
    presetMenu_->clear();
    for(const auto& p:presets_){
        auto name=p.name;name.replace(QStringLiteral("&"),QStringLiteral("&&"));
        auto* action=presetMenu_->addAction(name,this,[this,p]{runPreset(p,false);});
#ifndef CAPSNAGIT_QT_WINDOW_CAPTURE
        if(p.kind==PresetKind::Window)action->setEnabled(false);
#endif
    }
    if(presets_.empty())presetMenu_->addAction(tr("No saved presets"))->setEnabled(false);
}
void MainWindow::managePresets(){
    if(document_.workspace().busy())return;
    setHotkeys(false);
    if(editCapturePresets(this,presets_,defaultPresetPath())){
        rebuildPresetMenu();statusBar()->showMessage(tr("Presets saved locally. Enable global shortcuts for this session if desired."),10000);
    }
}
void MainWindow::setHotkeys(bool enabled){
    QSignalBlocker block(hotkeysAction_);
    if(!enabled){hotkeys_.stop();hotkeysAction_->setChecked(false);statusBar()->showMessage(tr("Global shortcuts disabled"),5000);return;}
    std::vector<int> keys;for(const auto& p:presets_)if(p.functionKey)keys.push_back(p.functionKey);
    QString reason;
    if(!hotkeys_.start(keys,reason)){hotkeysAction_->setChecked(false);error(reason);return;}
    hotkeysAction_->setChecked(true);statusBar()->showMessage(tr("Global capture shortcuts enabled for this session"),10000);
}
void MainWindow::runPreset(CapturePreset p,bool fromGlobal){
    if(document_.workspace().busy()||availability_!=CaptureAvailability::Experimental||presetDispatch_||QApplication::activeModalWidget())return;
    // Prevent queued native callbacks from nesting capture or confirmation dialogs.
    struct Guard{bool& value;explicit Guard(bool& v):value(v){value=true;}~Guard(){value=false;}} guard(presetDispatch_);
    if(fromGlobal){
        showNormal();raise();activateWindow();
        QMessageBox confirm(QMessageBox::Question,tr("Global capture preset"),tr("Run capture preset %1 now?").arg(p.name),QMessageBox::Yes|QMessageBox::Cancel,this);
        confirm.setTextFormat(Qt::PlainText);confirm.setDefaultButton(QMessageBox::Cancel);
        if(confirm.exec()!=QMessageBox::Yes)return;
    }
    switch(p.kind){
    case PresetKind::Display:captureScreen(CaptureMode::Display,p.delay,{},p.output);break;
    case PresetKind::Region:captureScreen(CaptureMode::Region,p.delay,{},p.output);break;
    case PresetKind::FixedRegion:captureScreen(CaptureMode::FixedRegion,p.delay,p.region,p.output);break;
    case PresetKind::RepeatRegion:captureScreen(CaptureMode::RepeatRegion,p.delay,{},p.output);break;
    case PresetKind::AllDisplays:captureScreen(CaptureMode::AllDisplays,p.delay,{},p.output);break;
    case PresetKind::Window:captureWindow(p.delay,p.output);break;
    }
}
void MainWindow::captureOutput(PresetOutput output){
    if(output==PresetOutput::ExportPrompt)exportImage();
    else if(output==PresetOutput::LibraryPrompt)saveToLibrary();
}
void MainWindow::captureDisplay(){captureScreen(CaptureMode::Display);}
void MainWindow::capturePeriodic(){
    if(document_.workspace().busy()||ocrBusy_||availability_!=CaptureAvailability::Experimental)return;
    if(!approveReplaceDocument())return;
    auto backend=createCaptureBackend();
    const auto capabilities=backend->capabilities();
    if(!capabilities.displayStill){error(capabilities.unavailableReason.isEmpty()?tr("Display capture is unavailable on this session."):capabilities.unavailableReason);return;}
    if(!capabilities.periodicStill){error(tr("Periodic capture is unavailable for system-portal-selected sources. Use a single capture instead."));return;}
    QString reason;
    if(!screenPermission(reason)){error(reason);return;}
    const auto displays=backend->enumerateDisplays();
    if(displays.empty()){error(tr("No display is currently available."));return;}
    QStringList options;
    for(std::size_t i=0;i<displays.size();++i)options<<tr("%1 — %2 (%3 × %4 logical)").arg(i+1).arg(displays[i].name).arg(displays[i].logicalGeometry.width()).arg(displays[i].logicalGeometry.height());
    bool ok=false;
    const auto chosen=QInputDialog::getItem(this,tr("Periodic capture source"),tr("Choose one fixed display for this session"),options,0,false,&ok);
    if(!ok)return;
    const int index=options.indexOf(chosen);
    if(index<0||std::size_t(index)>=displays.size())return;
    const int interval=QInputDialog::getInt(this,tr("Periodic capture interval"),tr("Seconds between captures (2–60)"),5,2,60,1,&ok);
    if(!ok)return;
    if(!document_.workspace().beginCapture())return;
    updateWorkspace(tr("Periodic capture session ready"));
    const auto image=periodicCapture(this,this,*backend,displays[std::size_t(index)],interval,reason);
    document_.workspace().endCapture();
    if(image.isNull()){
        updateWorkspace(tr("Periodic capture canceled or stopped"));
        if(!reason.isEmpty())error(reason);
        return;
    }
    if(!document_.setImage(image,reason)){updateWorkspace(tr("Periodic capture failed"));error(reason);return;}
    scrollAnchorValid_=false;unsaved_=true;projectWorkspace_=false;
    updateWorkspace(tr("Periodic capture frame selected — review before sharing"));
}

void MainWindow::captureScreen(CaptureMode mode,int presetDelay,QRect fixed,PresetOutput output) {
    if(document_.workspace().busy()||availability_!=CaptureAvailability::Experimental)return;
    const bool append=mode==CaptureMode::AppendDown||mode==CaptureMode::AppendRight;
    const bool reuse=mode==CaptureMode::RepeatRegion||append;
    if(append){
        if(!scrollAnchorValid_||document_.image().isNull()||
           (mode==CaptureMode::AppendDown?document_.image().width()!=lastRegion_.width():document_.image().height()!=lastRegion_.height())){
            error(tr("Start with a region capture on the intended scrolling source."));return;
        }
        if(!approveFlatten())return;
        if(QMessageBox::question(this,tr("Guided scroll capture"),tr("Scroll the original content %1 during the countdown, leaving at least 16 pixels of overlap and at least 16 pixels of new content. Keep the region stationary and avoid sticky or repeated content; CapSnagit appends only on a unique high-confidence alignment and refuses large or ambiguous changes.").arg(mode==CaptureMode::AppendDown?tr("down"):tr("right")),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
    }else if(!approveReplaceDocument())return;

    auto backend=std::shared_ptr<CaptureBackend>(createCaptureBackend().release());
    const auto capabilities=backend->capabilities();
    if(!capabilities.displayStill){error(capabilities.unavailableReason.isEmpty()?tr("Display capture is unavailable on this session."):capabilities.unavailableReason);return;}
    if(mode==CaptureMode::AllDisplays&&!capabilities.allDisplays){error(tr("All-display composition is not supported by this capture provider."));return;}
    if(reuse&&!capabilities.stableDisplayIdentity){error(tr("Repeat-region and guided scrolling require a stable display identity, which the system portal does not expose."));return;}
    QString reason;
    if(!screenPermission(reason)){error(reason);return;}
    const auto displays=backend->enumerateDisplays();
    if(displays.empty()){error(tr("No display available."));return;}
    std::vector<CaptureSource> sources;
    if(mode==CaptureMode::AllDisplays){
        if(displays.size()>16){error(tr("Too many displays; select a single display."));return;}
        sources=displays;
        if(QMessageBox::question(this,tr("Capture all displays?"),tr("All active displays will be captured and resampled to logical desktop coordinates. Choose Yes only if every display is safe to capture."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    }else if(reuse){
        const auto it=std::find_if(displays.begin(),displays.end(),[this](const CaptureSource& source){return source.id==lastRegionDisplayId_;});
        if(it==displays.end()||!lastRegion_.isValid()||it->logicalGeometry!=lastScreenGeometry_||!qFuzzyCompare(it->devicePixelRatio,lastDpr_)){
            error(tr("Display identity, geometry or scale changed. Select a new region."));return;
        }
        sources.push_back(*it);
    }else{
        QStringList options;
        for(std::size_t i=0;i<displays.size();++i){
            const auto& display=displays[i];
            options<<tr("%1 — %2 (%3 × %4 logical)").arg(i+1).arg(display.name).arg(display.logicalGeometry.width()).arg(display.logicalGeometry.height());
        }
        bool ok=false;
        const auto item=QInputDialog::getItem(this,tr("Choose display"),tr("Display"),options,0,false,&ok);
        if(!ok)return;
        const int index=options.indexOf(item);if(index<0||std::size_t(index)>=displays.size())return;
        sources.push_back(displays[std::size_t(index)]);
    }
    if(!document_.workspace().beginCapture())return;
    updateWorkspace(tr("Preparing capture…"));hide();
    const int seconds=append?qMax(3,delay_->value()):(presetDelay>=0?presetDelay:delay_->value());
    if(!waitCaptureDelay(this,seconds)){document_.workspace().endCapture();show();updateWorkspace(tr("Capture canceled"));return;}
    QRect liveRegionGlobal;
    const bool useLiveRegion=mode==CaptureMode::Region&&capabilities.stableDisplayIdentity;
    if(useLiveRegion&&!chooseLiveRegion(this,sources.front().logicalGeometry,liveRegionGlobal)){
        document_.workspace().endCapture();show();updateWorkspace(tr("Live region selection canceled"));return;
    }
    const bool withMarker=pointerOverlay_->isChecked()&&!append;
    QTimer::singleShot(350,this,[this,sources,mode,fixed,output,append,reuse,withMarker,backend,liveRegionGlobal,useLiveRegion]{
        QString reason;QImage result;std::vector<DisplayFrame> frames;
        const bool validBefore=screenPermissionStillGranted(reason);
        const QPoint pointerBefore=withMarker&&validBefore?QCursor::pos():QPoint{};
        if(validBefore){
            CaptureRequest request;request.sources=sources;
            const auto batch=backend->captureDisplays(request);
            if(!batch.ok())reason=batch.message;
            else frames=batch.frames;
        }
        bool valid=validBefore&&!frames.empty();
        // The live overlay was drawn against the originally selected display geometry.
        // Refuse if the backend reports changed topology/geometry before the pixel read;
        // otherwise the same global rectangle could be silently applied to a different frame.
        if(valid&&useLiveRegion&&frames.front().logicalGeometry!=sources.front().logicalGeometry){
            valid=false;
            reason=tr("Display geometry changed during region selection. Select the region again.");
        }
        const QPoint pointerAfter=withMarker&&valid?QCursor::pos():QPoint{};
        if(valid)result=mode==CaptureMode::AllDisplays?composeLogicalDisplays(frames,reason):frames.front().pixels;
        std::vector<QRect> selectedRegions;
        show();raise();activateWindow();
        if(!result.isNull()&&(mode==CaptureMode::Region||mode==CaptureMode::FixedRegion)){
            QRect chosen=fixed;
            if(mode==CaptureMode::Region){
                if(useLiveRegion)chosen=mapLogicalRegionToPixels(liveRegionGlobal,frames.front().logicalGeometry,result.size(),reason);
                else if(!chooseRegion(this,result,chosen)){document_.workspace().endCapture();updateWorkspace(tr("Region capture canceled"));return;}
                if(!chosen.isValid()){document_.workspace().endCapture();updateWorkspace(tr("Region capture failed"));error(reason);return;}
            }
            const auto size=result.size();selectedRegions.push_back(chosen);
            auto cropped=cropExactRegion(result,chosen,reason);
            if(!cropped.isNull()){lastRegionDisplayId_=sources.front().id;lastRegion_=chosen;lastScreenGeometry_=sources.front().logicalGeometry;lastFrameSize_=size;lastDpr_=sources.front().devicePixelRatio;}
            result=cropped;
        }else if(!result.isNull()&&mode==CaptureMode::MultipleRegions){
            result=chooseMultipleRegions(this,result,reason,&selectedRegions);
            if(result.isNull()&&reason.isEmpty()){document_.workspace().endCapture();updateWorkspace(tr("Multiple region capture canceled"));return;}
        }else if(!result.isNull()&&reuse){
            if(result.size()!=lastFrameSize_){result=QImage{};reason=tr("Physical frame size changed. Select a new region.");}
            else {selectedRegions.push_back(lastRegion_);result=cropExactRegion(result,lastRegion_,reason);}
        }
        bool tolerantOverlapUsed=false;
        if(append&&!result.isNull())result=appendScrollFrame(document_.image(),result,reason,mode==CaptureMode::AppendDown?StitchAxis::Vertical:StitchAxis::Horizontal,true,&tolerantOverlapUsed);
        const bool success=!result.isNull()&&(append?document_.apply(result,reason):document_.setImage(result,reason));
        document_.workspace().endCapture();
        if(!success){updateWorkspace(tr("Capture failed"));error(reason.isEmpty()?tr("Capture unavailable."):reason);return;}
        unsaved_=true;
        if(append){updateWorkspace(tolerantOverlapUsed?tr("High-confidence tolerant overlap appended — inspect seam carefully"):tr("Exact scrolling frame appended — review seam"));return;}
        projectWorkspace_=false;
        scrollAnchorValid_=mode==CaptureMode::Region||mode==CaptureMode::FixedRegion||mode==CaptureMode::RepeatRegion;
        QString status=mode==CaptureMode::AllDisplays?tr("Logical-scale display composite — review before sharing"):tr("Capture complete — review before sharing");
        if(withMarker){
            const auto layer=sampledPointerMarker(pointerBefore,pointerAfter,frames,mode==CaptureMode::AllDisplays,selectedRegions,document_.image().size());
            if(layer&&document_.addAnnotation(*layer,reason)){
                scrollAnchorValid_=false;status=tr("Editable pointer marker added — move or remove in Layers; turn off for guided scroll");
            }else status=tr("Capture complete without separate pointer marker (unstable, outside selection, edge, or resource limit); review native pixels");
        }
        updateWorkspace(status);
        captureOutput(output);
    });
}
void MainWindow::captureObject(){
    if(document_.workspace().busy()||ocrBusy_||availability_!=CaptureAvailability::Experimental)return;
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    if(!approveReplaceDocument())return;
    if(QMessageBox::question(this,tr("Capture an accessible visible object?"),
        tr("After the countdown, hold the pointer over the intended visible object without clicking. CapSnagit looks up its role and bounds, then captures only the visible screen pixels in that rectangle. It does not read the object's text or value or reveal hidden content. Offscreen, password, cross-display and unavailable objects are refused. Review the resulting pixels before accepting."),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
#ifdef Q_OS_MACOS
    QString permissionError;
    if(!objectCapturePermission(permissionError)){error(permissionError);return;}
#endif
    if(!document_.workspace().beginCapture())return;
    updateWorkspace(tr("Preparing accessible-object capture…"));hide();
    if(!waitCaptureDelay(this,qMax(3,delay_->value()))){document_.workspace().endCapture();show();updateWorkspace(tr("Object capture canceled"));return;}
    QTimer::singleShot(350,this,[this]{
        QString reason;const auto image=captureAccessibleObject(reason);show();raise();activateWindow();
        if(image.isNull()){document_.workspace().endCapture();updateWorkspace(tr("Object capture unavailable"));error(reason);return;}
        QRect region;if(!chooseRegion(this,image,region)){document_.workspace().endCapture();updateWorkspace(tr("Object capture canceled"));return;}
        const auto chosen=cropExactRegion(image,region,reason);const bool ok=!chosen.isNull()&&document_.setImage(chosen,reason);
        document_.workspace().endCapture();
        if(!ok){updateWorkspace(tr("Object capture failed"));error(reason);return;}
        scrollAnchorValid_=false;unsaved_=true;projectWorkspace_=false;updateWorkspace(tr("Reviewed visible object pixels — native cursor visibility varies"));
    });
#else
    if(QMessageBox::question(this,tr("Select visible object manually"),tr("Native accessibility-element lookup is provided on Windows and macOS. On this platform, select the visible object from a frozen display using manual region capture."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes)
        captureScreen(CaptureMode::Region);
#endif
}
void MainWindow::captureWindow(int presetDelay,PresetOutput output){
#ifdef CAPSNAGIT_QT_WINDOW_CAPTURE
    if(document_.workspace().busy()||availability_!=CaptureAvailability::Experimental||!approveReplaceDocument())return;
    QString reason;if(!screenPermission(reason)){error(reason);return;}
    if(!document_.workspace().beginCapture())return;updateWorkspace(tr("Select a window…"));
    const auto image=chooseWindowSnapshot(this,presetDelay>=0?presetDelay:delay_->value(),reason);
    const bool success=!image.isNull()&&document_.setImage(image,reason);
    document_.workspace().endCapture();
    if(success){scrollAnchorValid_=false;unsaved_=true;projectWorkspace_=false;updateWorkspace(pointerOverlay_->isChecked()?tr("Window snapshot — separate pointer marker unavailable for window capture; review native pixels"):tr("Window snapshot — review before sharing"));captureOutput(output);}
    else{updateWorkspace(reason.isEmpty()?tr("Window capture canceled"):tr("Window capture failed"));if(!reason.isEmpty())error(reason);}
#else
    Q_UNUSED(presetDelay);Q_UNUSED(output);error(tr("Selected-window capture requires Qt 6.6 or newer with Qt Multimedia window-capture support."));
#endif
}
void MainWindow::applySelection(QPoint from,QPoint to,bool additive) {
    if(document_.workspace().busy()||document_.image().isNull())return;
    const auto tool=static_cast<EditTool>(tool_->currentData().toInt());
    if(tool==EditTool::Select){
        if(!additive){moveSelection(from,to);return;}
        auto selection=selectedLayers_;
        bool refused=false;
        const auto eligible=[&](int index){
            if(index<0||index>=int(document_.annotations().size()))return false;
            const auto& layer=document_.annotations()[std::size_t(index)];
            if(!layer.visible||isPrivacyTool(layer.tool)||layer.tool==EditTool::TextPatch){refused=true;return false;}
            return true;
        };
        if(from==to){
            const int hit=hitAnnotation(document_.annotations(),document_.image().size(),from);
            if(eligible(hit)){
                const auto found=std::find(selection.begin(),selection.end(),hit);
                if(found==selection.end())selection.push_back(hit);else selection.erase(found);
            }
        }else{
            const QRect marquee=QRect(from,to).normalized();
            for(int i=0;i<int(document_.annotations().size());++i){
                const auto& layer=document_.annotations()[std::size_t(i)];
                if(!layer.visible)continue;
                if(isPrivacyTool(layer.tool)||layer.tool==EditTool::TextPatch){
                    if(annotationHitBounds(layer,document_.image().size()).intersects(marquee))refused=true;
                    continue;
                }
                if(annotationHitBounds(layer,document_.image().size()).intersects(marquee)&&
                   std::find(selection.begin(),selection.end(),i)==selection.end())selection.push_back(i);
            }
        }
        std::sort(selection.begin(),selection.end());
        selection.erase(std::unique(selection.begin(),selection.end()),selection.end());
        if(refused)statusBar()->showMessage(tr("Hidden layers, privacy effects and information overlays are not included in direct group selection."),7000);
        selectLayers(std::move(selection));return;
    }
    QString text;QByteArray asset;
    if(tool==EditTool::Stamp){
        if(from==to)return;
        auto ids=originalStampIds();const int originalCount=int(ids.size());ids<<tr("Custom local image…");
        StampCatalog catalog;QString catalogError;
        if(loadStampCatalog(defaultStampCatalogPath(),catalog,catalogError)){
            for(const auto& stamp:catalog.entries)ids<<tr("Saved: %1").arg(stamp.name);
        }else statusBar()->showMessage(tr("Reusable catalog unavailable; one-time stamps still work: %1").arg(catalogError),10000);
        bool ok=false;const auto choice=QInputDialog::getItem(this,tr("Stamp"),tr("Original symbol, saved stamp or local image"),ids,0,false,&ok);
        if(!ok)return;
        const int index=int(ids.indexOf(choice));
        if(index==originalCount){
            const auto path=QFileDialog::getOpenFileName(this,tr("Choose custom stamp"),{},tr("Still images (*.png *.jpg *.jpeg *.bmp *.webp)"));
            if(path.isEmpty())return;QString reason;if(!importStamp(path,asset,reason)){error(reason);return;}text=QStringLiteral("custom");
        }else if(index>originalCount&&std::size_t(index-originalCount-1)<catalog.entries.size()){
            text=QStringLiteral("custom");asset=catalog.entries[std::size_t(index-originalCount-1)].png;
        }else if(index>=0&&index<originalCount)text=choice;
        else return;
    }
    if(tool==EditTool::TextPatch){if(from==to)return;text=informationOverlay();if(text.isEmpty())return;}
    if(tool==EditTool::Text||tool==EditTool::Callout){
        if(tool==EditTool::Text&&from==to&&textAlign_->currentData().toInt()!=-1){
            statusBar()->showMessage(tr("Drag a text box region to use left, center or right alignment."),6000);return;
        }
        bool ok=false;text=QInputDialog::getText(this,tool==EditTool::Callout?tr("Text callout"):tr("Text annotation"),tr("Text"),QLineEdit::Normal,{},&ok);if(!ok||text.trimmed().isEmpty())return;
    }
    if(tool==EditTool::Step){
        const int next=1+int(std::count_if(document_.annotations().begin(),document_.annotations().end(),[](const Annotation& a){return a.tool==EditTool::Step;}));
        bool ok=false;const int n=QInputDialog::getInt(this,tr("Step marker"),tr("Number"),next,1,999,1,&ok);if(!ok)return;text=QString::number(n);to=from;
    }
    if(isGeometryTool(tool)){
        auto result=editImage(document_.image(),tool,from,to,color_,stroke_->value(),text);
        if(result.isNull()){error(tr("Choose a valid selection that leaves some image pixels."));return;}
        editResult(std::move(result),tool==EditTool::Crop?tr("Image cropped"):tr("Selected band removed"));
        return;
    }
    Annotation annotation{tool,from,to,color_,stroke_->value(),text,true};
    if(tool==EditTool::Text||tool==EditTool::Callout){annotation.textAlignment=textAlign_->currentData().toInt();annotation.fontFamily=fontFamily_;annotation.fontWeight=fontWeight_;annotation.fontItalic=fontItalic_;annotation.fontUnderline=fontUnderline_;}
    if(supportsFillStyle(tool)){annotation.fillStyle=fillStyle_->currentData().toInt();if(annotation.fillStyle==2)annotation.fillColor2=fillColor2_;}
    annotation.asset=std::move(asset);if(tool==EditTool::TextPatch)annotation.color.setAlpha(255);
    QString reason;
    if(!document_.addAnnotation(std::move(annotation),reason)){error(reason);return;}
    scrollAnchorValid_=false;unsaved_=true;updateWorkspace(tool==EditTool::Redact?tr("Editable solid cover; private project retains source pixels"):tr("Editable annotation added"));
}
void MainWindow::selectLayer(int index){
    selectedLayer_=index>=0&&index<int(document_.annotations().size())?index:-1;
    selectedLayers_.clear();if(selectedLayer_>=0)selectedLayers_.push_back(selectedLayer_);
    if(selectedLayer_>=0){
        const auto& layer=document_.annotations()[std::size_t(selectedLayer_)];
        preview_->setSelectionRectangle(annotationHitBounds(layer,document_.image().size()));
        preview_->setEndpointHandles(supportsEndpointHandles(layer.tool),layer.from,layer.to);
        const bool textTool=layer.tool==EditTool::Text||layer.tool==EditTool::Callout;
        textAlign_->setEnabled(textTool);font_->setEnabled(textTool);
        if(textTool){fontFamily_=layer.fontFamily;fontWeight_=layer.fontWeight;fontItalic_=layer.fontItalic;fontUnderline_=layer.fontUnderline;font_->setText(fontFamily_.isEmpty()?tr("Font…"):tr("Font: %1").arg(fontFamily_));}
        else{fontFamily_.clear();fontWeight_=-1;fontItalic_=false;fontUnderline_=false;font_->setText(tr("Font…"));}
        const bool fillTool=supportsFillStyle(layer.tool);fillStyle_->setEnabled(fillTool);fillColor2Button_->setEnabled(fillTool&&layer.fillStyle==2);
        if(fillTool){if(layer.fillColor2.isValid())fillColor2_=layer.fillColor2;fillColor2Button_->setText(fillColor2_.isValid()?tr("Gradient: %1").arg(fillColor2_.name(QColor::HexRgb)):tr("Gradient color…"));}
        {
            const QSignalBlocker blocker(textAlign_);
            if(textTool){const int alignmentIndex=textAlign_->findData(layer.textAlignment);textAlign_->setCurrentIndex(alignmentIndex>=0?alignmentIndex:0);}
            else textAlign_->setCurrentIndex(0);
        }
        {
            const QSignalBlocker blocker(fillStyle_);
            if(fillTool){const int fillIndex=fillStyle_->findData(layer.fillStyle);fillStyle_->setCurrentIndex(fillIndex>=0?fillIndex:0);}
            else fillStyle_->setCurrentIndex(0);
        }
    }else{
        preview_->setSelectionRectangle({});
        preview_->setEndpointHandles(false,{},{});
        const auto activeTool=static_cast<EditTool>(tool_->currentData().toInt());
        const bool textTool=activeTool==EditTool::Text||activeTool==EditTool::Callout;
        textAlign_->setEnabled(textTool);font_->setEnabled(textTool);
        font_->setText(fontFamily_.isEmpty()?tr("Font…"):tr("Font: %1").arg(fontFamily_));
        const bool fillTool=supportsFillStyle(activeTool);fillStyle_->setEnabled(fillTool);fillColor2Button_->setEnabled(fillTool&&fillStyle_->currentData().toInt()==2);
        const QSignalBlocker blocker(textAlign_);textAlign_->setCurrentIndex(0);
        const QSignalBlocker fillBlocker(fillStyle_);if(!fillTool)fillStyle_->setCurrentIndex(0);
    }
}
bool MainWindow::commitSelected(Annotation layer,const QString& message){
    if(selectedLayer_<0||selectedLayer_>=int(document_.annotations().size())||document_.workspace().busy())return false;
    const int index=selectedLayer_;const auto& prior=document_.annotations()[std::size_t(index)];
    if((isPrivacyTool(prior.tool)||prior.tool==EditTool::TextPatch)&&(layer.from!=prior.from||layer.to!=prior.to)&&
       QMessageBox::question(this,tr("Move privacy effect?"),tr("Moving this layer may uncover sensitive pixels. Review the result before sharing."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return false;
    QString reason;if(!document_.updateAnnotation(index,std::move(layer),reason)){error(reason);return false;}
    unsaved_=true;scrollAnchorValid_=false;updateWorkspace(message);selectLayer(index);return true;
}
void MainWindow::selectLayers(std::vector<int> indices){
    indices.erase(std::remove_if(indices.begin(),indices.end(),[&](int i){
        return i<0||i>=int(document_.annotations().size())||
            !document_.annotations()[std::size_t(i)].visible||
            isPrivacyTool(document_.annotations()[std::size_t(i)].tool)||
            document_.annotations()[std::size_t(i)].tool==EditTool::TextPatch;
    }),indices.end());
    std::sort(indices.begin(),indices.end());indices.erase(std::unique(indices.begin(),indices.end()),indices.end());
    if(indices.size()<=1){selectLayer(indices.empty()?-1:indices.front());return;}
    selectedLayer_=-1;selectedLayers_=std::move(indices);
    QRect bounds;for(int index:selectedLayers_){const auto hit=annotationHitBounds(document_.annotations()[std::size_t(index)],document_.image().size());bounds=bounds.isNull()?hit:bounds.united(hit);}
    preview_->setSelectionRectangle(bounds);preview_->setEndpointHandles(false,{},{});
    textAlign_->setEnabled(false);font_->setEnabled(false);fillStyle_->setEnabled(false);fillColor2Button_->setEnabled(false);
    statusBar()->showMessage(tr("%1 layers selected. Drag a selected layer to move the group; use Manage annotation layers for group alignment.").arg(selectedLayers_.size()),8000);
}
void MainWindow::moveSelection(QPoint from,QPoint to){
    if(selectedLayers_.size()>=2){
        const int hit=hitAnnotation(document_.annotations(),document_.image().size(),from);
        if(std::find(selectedLayers_.begin(),selectedLayers_.end(),hit)!=selectedLayers_.end()){
            if(from==to){statusBar()->showMessage(tr("%1 layers selected").arg(selectedLayers_.size()),4000);return;}
            const auto selection=selectedLayers_;QString reason;
            if(!document_.translateAnnotations(selection,to-from,snap_->currentData().toInt(),reason)){error(reason);return;}
            unsaved_=true;scrollAnchorValid_=false;updateWorkspace(tr("Selected layers moved together — undo restores the group"));
            selectLayers(selection);return;
        }
    }
    selectLayer(hitAnnotation(document_.annotations(),document_.image().size(),from));
    if(selectedLayer_<0){statusBar()->showMessage(tr("No visible layer selected."),4000);return;}
    if(from==to){statusBar()->showMessage(tr("Layer %1 selected").arg(selectedLayer_+1),4000);return;}
    auto layer=document_.annotations()[std::size_t(selectedLayer_)];const auto prior=layer.from;
    QString reason;if(!translateAnnotation(layer,document_.image().size(),to-from,snap_->currentData().toInt(),reason)){error(reason);return;}
    if(layer.from!=prior)commitSelected(std::move(layer),tr("Layer moved — undo restores previous position"));
}
void MainWindow::alignSelected(LayerAlign align){
    if(document_.workspace().busy()||selectedLayer_<0||selectedLayer_>=int(document_.annotations().size())){statusBar()->showMessage(tr("Use Select / move to choose a visible layer first."),4000);return;}
    auto layer=document_.annotations()[std::size_t(selectedLayer_)];const auto prior=layer.from;
    QString reason;if(!alignAnnotation(layer,document_.image().size(),align,reason)){error(reason);return;}
    if(layer.from!=prior)commitSelected(std::move(layer),tr("Layer anchors aligned"));
}
void MainWindow::duplicateSelected(){
    if(document_.workspace().busy()||selectedLayer_<0||selectedLayer_>=int(document_.annotations().size())){statusBar()->showMessage(tr("Use Select / move to choose a visible layer first."),4000);return;}
    auto layer=document_.annotations()[std::size_t(selectedLayer_)];QString reason;
    if(!translateAnnotation(layer,document_.image().size(),{8,8},0,reason)||!document_.addAnnotation(std::move(layer),reason)){error(reason);return;}
    unsaved_=true;scrollAnchorValid_=false;updateWorkspace(tr("Layer duplicated"));selectLayer(int(document_.annotations().size())-1);
}
void MainWindow::refreshStyles(){
    const QSignalBlocker blocker(stylesBox_);stylesBox_->clear();stylesBox_->addItem(tr("Quick styles"));
    for(const auto& style:styles_)stylesBox_->addItem(style.name);
}
void MainWindow::storeStyle(){
    if(!stylesWritable_||document_.workspace().busy())return;
    bool ok=false;const auto name=QInputDialog::getText(this,tr("Save quick style"),tr("Name (current color and width only)"),QLineEdit::Normal,{},&ok).trimmed();
    if(!ok||name.isEmpty())return;
    auto candidate=styles_;auto it=std::find_if(candidate.begin(),candidate.end(),[&](const EditorStyle& s){return s.name.compare(name,Qt::CaseInsensitive)==0;});
    EditorStyle value{name,color_,stroke_->value()};
    if(it==candidate.end())candidate.push_back(value);
    else{if(QMessageBox::question(this,tr("Replace quick style?"),tr("Replace the saved color and width for this name?"),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;*it=value;}
    QString reason;if(!saveStyles(defaultStylePath(),candidate,reason)){error(reason);return;}
    styles_=std::move(candidate);refreshStyles();stylesBox_->setCurrentText(name);statusBar()->showMessage(tr("Quick style saved locally"),4000);
}
void MainWindow::deleteStyle(){
    const int i=stylesBox_->currentIndex()-1;if(!stylesWritable_||document_.workspace().busy()||i<0||i>=int(styles_.size()))return;
    if(QMessageBox::question(this,tr("Delete quick style?"),tr("Remove this saved color and width? Existing annotations are unchanged."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
    auto candidate=styles_;candidate.erase(candidate.begin()+i);QString reason;if(!saveStyles(defaultStylePath(),candidate,reason)){error(reason);return;}
    styles_=std::move(candidate);refreshStyles();
}
void MainWindow::applyStyle(){
    const int i=stylesBox_->currentIndex()-1;
    if(document_.workspace().busy()||selectedLayer_<0||selectedLayer_>=int(document_.annotations().size())||i<0||i>=int(styles_.size())){statusBar()->showMessage(tr("Select a layer and a saved quick style first."),4000);return;}
    auto layer=document_.annotations()[std::size_t(selectedLayer_)];
    if(!styleable(layer.tool)||(layer.tool==EditTool::Stamp&&layer.text=="custom")){statusBar()->showMessage(tr("This layer does not support brush styling."),4000);return;}
    const auto& style=styles_[std::size_t(i)];if(layer.color==style.color&&layer.thickness==style.width)return;
    layer.color=style.color;layer.thickness=style.width;commitSelected(std::move(layer),tr("Quick style applied to selected layer"));
}
QString MainWindow::informationOverlay(){
    QDialog dialog(this);dialog.setWindowTitle(tr("Choose information to display"));auto* layout=new QVBoxLayout(&dialog);
    auto* utc=new QCheckBox(tr("Current UTC time (not original capture time)"));auto* os=new QCheckBox(tr("Current operating system"));auto* size=new QCheckBox(tr("Current image dimensions"));
    layout->addWidget(utc);layout->addWidget(os);layout->addWidget(size);layout->addWidget(new QLabel(tr("Optional application or source label (entered manually)")));
    auto* label=new QLineEdit;label->setMaxLength(256);layout->addWidget(label);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return {};
    QStringList lines;if(utc->isChecked())lines<<QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    if(os->isChecked())lines<<QSysInfo::prettyProductName();
    if(size->isChecked())lines<<tr("%1 × %2 px").arg(document_.image().width()).arg(document_.image().height());
    if(!label->text().trimmed().isEmpty())lines<<label->text().trimmed();
    return lines.join(QStringLiteral(" · "));
}
void MainWindow::applyStroke(std::vector<QPoint> points){
    if(document_.workspace().busy()||document_.image().isNull())return;
    const auto tool=static_cast<EditTool>(tool_->currentData().toInt());
    if(!isStrokeTool(tool)||points.size()<2)return;
    if(points.size()>maxStrokePoints){error(tr("Stroke exceeded 512 points; use shorter strokes."));return;}
    Annotation layer{tool,points.front(),points.back(),color_,stroke_->value(),{},true,std::move(points)};
    if(tool==EditTool::Polygon){layer.fillStyle=fillStyle_->currentData().toInt();if(layer.fillStyle==2)layer.fillColor2=fillColor2_;}
    QString reason;if(!document_.addAnnotation(std::move(layer),reason)){error(reason);return;}
    scrollAnchorValid_=false;unsaved_=true;updateWorkspace(tool==EditTool::Polygon?tr("Filled polygon added"):tr("Editable freehand stroke added"));
}
void MainWindow::addFrame(){
    if(document_.workspace().busy()||document_.image().isNull())return;
    bool ok=false;const int border=QInputDialog::getInt(this,tr("Border and shadow"),tr("Border width (pixels; current annotation color)"),8,0,128,1,&ok);if(!ok)return;
    const int shadow=QInputDialog::getInt(this,tr("Border and shadow"),tr("Feathered shadow margin (pixels)"),12,0,64,1,&ok);if(!ok)return;
    QString reason;auto image=addImageFrame(document_.image(),border,shadow,color_,reason);
    if(image.isNull()){error(reason);return;}editResult(std::move(image),tr("Border and shadow applied"));
}
void MainWindow::renumberSteps(){
    if(document_.workspace().busy())return;
    QString reason;if(!document_.renumberSteps(reason)){error(reason);return;}
    scrollAnchorValid_=false;unsaved_=true;updateWorkspace(tr("Step markers renumbered by layer order"));
}
void MainWindow::editResult(QImage image,const QString& message){
    if(!approveFlatten())return;
    QString reason;if(!document_.apply(std::move(image),reason)){error(reason);return;}scrollAnchorValid_=false;unsaved_=true;updateWorkspace(message);
}
void MainWindow::rotate(){if(document_.image().isNull())return;QTransform transform;transform.rotate(90);editResult(document_.image().transformed(transform),tr("Rotated 90°"));}
void MainWindow::resizeImage(){
    const auto& image=document_.image(); if(image.isNull())return;
    bool ok=false;const int width=QInputDialog::getInt(this,tr("Resize image"),tr("Width in pixels"),image.width(),1,maxImageSide,1,&ok);if(!ok)return;
    const int height=qMax(1,qRound(double(image.height())*width/image.width()));
    if(!acceptableDimensions(width,height)){error(tr("Requested dimensions exceed image limits."));return;}
    editResult(image.scaled(width,height,Qt::IgnoreAspectRatio,Qt::SmoothTransformation),tr("Image resized"));
}
void MainWindow::appendFrame(StitchAxis axis){
    if(document_.image().isNull())return;
    const auto path=QFileDialog::getOpenFileName(this,tr("Choose next overlapping frame"),{},tr("Images (*.png *.jpg *.bmp *.webp)"));if(path.isEmpty())return;
    ImageDocument frame;QString reason;
    if(!frame.load(path,reason)){error(reason);return;}
    bool tolerantOverlapUsed=false;
    const auto merged=appendScrollFrame(document_.image(),frame.image(),reason,axis,true,&tolerantOverlapUsed);
    if(merged.isNull()){error(reason);return;}
    editResult(merged,tolerantOverlapUsed?tr("High-confidence tolerant overlap appended — inspect seam carefully"):tr("Exact overlapping frame appended"));
}
void MainWindow::manualSeam(){
    if(document_.workspace().busy()||ocrBusy_||document_.image().isNull())return;
    if(std::any_of(document_.annotations().begin(),document_.annotations().end(),[](const Annotation& a){return isPrivacyTool(a.tool)||a.tool==EditTool::TextPatch;})){
        error(tr("Manual seam changes may replace covered pixels. Use a separate unannotated approved screenshot and apply privacy effects after the join."));return;
    }
    bool ok=false;const QStringList directions={tr("Down"),tr("Right")};
    const auto direction=QInputDialog::getItem(this,tr("Manual seam"),tr("Append next local screenshot"),directions,0,false,&ok);if(!ok)return;
    const bool vertical=direction==directions[0];const auto axis=vertical?StitchAxis::Vertical:StitchAxis::Horizontal;
    const auto path=QFileDialog::getOpenFileName(this,tr("Choose next screenshot"),{},tr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.tif *.tiff)"));if(path.isEmpty())return;
    const auto base=document_.image();ImageDocument frame;QString reason;
    if(!frame.load(path,reason)){error(reason);return;}
    const auto pixels=frame.image();
    if(vertical?base.width()!=pixels.width():base.height()!=pixels.height()){
        error(tr("Both screenshots must have equal cross-axis dimensions; no rescaling is performed."));return;
    }
    const int maxOverlap=std::min(vertical?base.height():base.width(),vertical?pixels.height():pixels.width())-1;
    ManualSeamResult merged;
    QDialog review(this);review.setWindowTitle(tr("Review manual screenshot seam"));review.resize(900,650);
    auto* layout=new QVBoxLayout(&review);
    auto* info=new QLabel(tr("Choose the number of overlapping rows/columns and how much of that overlap to keep from the current image. Different pixels may indicate changing content or incorrect alignment. This is a manual composition, not a verified match or a redacted export."));
    info->setWordWrap(true);layout->addWidget(info);
    auto* form=new QFormLayout;layout->addLayout(form);
    auto* overlap=new QSpinBox;overlap->setRange(0,maxOverlap);overlap->setValue(std::min(16,maxOverlap));form->addRow(tr("Overlap (pixels, 0 = none)"),overlap);
    auto* seam=new QSpinBox;seam->setRange(0,overlap->value());seam->setValue(overlap->value());form->addRow(tr("Keep current image's overlap (pixels)"),seam);
    auto* zoom=new QComboBox;zoom->addItem(tr("Fit"),0);zoom->addItem(tr("100%"),100);form->addRow(tr("Preview zoom"),zoom);
    auto* generate=new QPushButton(tr("Generate preview"));form->addRow(generate);
    auto* summary=new QLabel(tr("Generate a preview before applying."));summary->setWordWrap(true);layout->addWidget(summary);
    auto* canvas=new Canvas;auto* scroll=new QScrollArea(&review);scroll->setWidgetResizable(true);scroll->setWidget(canvas);layout->addWidget(scroll,1);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    auto* apply=buttons->button(QDialogButtonBox::Ok);apply->setText(tr("Apply reviewed join"));apply->setEnabled(false);
    auto invalidate=[&]{merged={};canvas->setImage({});apply->setEnabled(false);summary->setText(tr("Settings changed. Generate a fresh preview before applying."));};
    connect(overlap,&QSpinBox::valueChanged,&review,[&](int value){seam->setMaximum(value);invalidate();});
    connect(seam,&QSpinBox::valueChanged,&review,[&](int){invalidate();});
    connect(zoom,&QComboBox::currentIndexChanged,&review,[&](int){canvas->setZoomPercent(zoom->currentData().toInt());});
    connect(generate,&QPushButton::clicked,&review,[&]{
        invalidate();
        if(!composeManualSeam(base,pixels,axis,overlap->value(),seam->value(),merged,reason)){
            summary->setText(reason);return;
        }
        canvas->setImage(merged.image);
        const auto seamPosition=(vertical?base.height():base.width())-overlap->value()+seam->value();
        summary->setText(tr("%1 × %2 pixels. %3 of %4 compared overlap pixels differ. Seam at %5 on the chosen axis. Inspect at 100% before applying.").arg(merged.image.width()).arg(merged.image.height()).arg(merged.differentPixels).arg(merged.comparedPixels).arg(seamPosition));
        apply->setEnabled(true);
    });
    connect(buttons,&QDialogButtonBox::accepted,&review,[&]{if(!merged.image.isNull())review.accept();});
    connect(buttons,&QDialogButtonBox::rejected,&review,&QDialog::reject);
    if(review.exec()!=QDialog::Accepted||merged.image.isNull())return;
    editResult(std::move(merged.image),tr("Manually reviewed seam joined; alignment is not automatically certified"));
}
void MainWindow::assembleGrid(){
    if(document_.workspace().busy()||ocrBusy_)return;
    bool approved=false;
    const int rows=QInputDialog::getInt(this,tr("Screenshot grid"),tr("Rows (top to bottom)"),2,2,4,1,&approved);
    if(!approved)return;
    const int columns=QInputDialog::getInt(this,tr("Screenshot grid"),tr("Columns (left to right)"),2,2,4,1,&approved);
    if(!approved)return;
    std::vector<QString> paths(std::size_t(rows*columns));
    {
        QDialog picker(this);picker.setWindowTitle(tr("Choose ordered screenshot tiles"));
        auto* layout=new QVBoxLayout(&picker);
        auto* info=new QLabel(tr("Choose one local screenshot per cell, in its actual position. Adjacent tiles must overlap by at least 16 identical pixels across the full seam. Use static content at the same scale; no automatic scrolling or guessing."));
        info->setWordWrap(true);layout->addWidget(info);
        auto* grid=new QGridLayout;layout->addLayout(grid);
        auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Ok)->setText(tr("Assemble"));buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
        for(int r=0;r<rows;++r)for(int c=0;c<columns;++c){
            const auto slot=std::size_t(r*columns+c);
            const auto label=tr("Row %1 · Column %2").arg(r+1).arg(c+1);
            auto* choose=new QPushButton(label+tr("\nChoose image…"));
            choose->setAccessibleName(label);grid->addWidget(choose,r,c);
            connect(choose,&QPushButton::clicked,&picker,[&,choose,slot,label]{
                const auto path=QFileDialog::getOpenFileName(&picker,label,{},tr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.tif *.tiff)"));
                if(path.isEmpty())return;
                const auto canonical=QFileInfo(path).canonicalFilePath();
                if(canonical.isEmpty()||!QFileInfo(canonical).isFile()){
                    QMessageBox::warning(&picker,tr("Screenshot grid"),tr("Choose a readable local file."));return;
                }
                for(std::size_t i=0;i<paths.size();++i)if(i!=slot&&paths[i]==canonical){
                    QMessageBox::warning(&picker,tr("Screenshot grid"),tr("This file is already assigned to another cell."));return;
                }
                paths[slot]=canonical;choose->setText(label+QStringLiteral("\n")+QFontMetrics(choose->font()).elidedText(QFileInfo(path).fileName(),Qt::ElideMiddle,170));
                choose->setToolTip(path);choose->setAccessibleName(label+QStringLiteral(": ")+QFileInfo(path).fileName());
                buttons->button(QDialogButtonBox::Ok)->setEnabled(std::all_of(paths.begin(),paths.end(),[](const QString& p){return !p.isEmpty();}));
            });
        }
        layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&picker,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&picker,&QDialog::reject);
        if(picker.exec()!=QDialog::Accepted)return;
    }
    QString reason;
    QImage merged;
    {
        std::uint64_t cost=0;std::vector<QImage> tiles;tiles.reserve(paths.size());
        for(std::size_t i=0;i<paths.size();++i){
            ImageDocument tile;
            if(!tile.load(paths[i],reason)||!addTileGridInputCost(tile.image(),cost,reason)){
                error(tr("Row %1 · Column %2: %3").arg(i/std::size_t(columns)+1).arg(i%std::size_t(columns)+1).arg(reason));return;
            }
            tiles.push_back(tile.image());
        }
        merged=assembleScrollGrid(tiles,rows,columns,reason);
    }
    if(merged.isNull()){error(reason);return;}
    {
        QDialog review(this);review.setWindowTitle(tr("Review assembled screenshots"));review.resize(900,600);
        auto* layout=new QVBoxLayout(&review);
        auto* info=new QLabel(tr("%1 × %2 pixels. Review the joins before opening as a new image; the current workspace is unchanged until you approve.").arg(merged.width()).arg(merged.height()));
        info->setWordWrap(true);layout->addWidget(info);
        auto* zoom=new QComboBox(&review);zoom->setAccessibleName(tr("Review zoom"));
        zoom->addItem(tr("Fit"),0);zoom->addItem(tr("100%"),100);layout->addWidget(zoom);
        auto* canvas=new Canvas;canvas->setImage(merged);
        auto* scroll=new QScrollArea(&review);scroll->setWidgetResizable(true);scroll->setWidget(canvas);layout->addWidget(scroll,1);
        connect(zoom,&QComboBox::currentIndexChanged,&review,[zoom,canvas](int){canvas->setZoomPercent(zoom->currentData().toInt());});
        auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Ok)->setText(tr("Open as new image"));layout->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&review,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,&review,&QDialog::reject);
        if(review.exec()!=QDialog::Accepted)return;
    }
    if(!approveReplaceDocument())return;
    if(!document_.setImage(std::move(merged),reason)){error(reason);return;}
    scrollAnchorValid_=false;projectWorkspace_=false;unsaved_=true;updateWorkspace(tr("Tiled screenshots assembled locally"));
}
void MainWindow::extractText(){
    if(document_.workspace().busy()||document_.image().isNull()||ocrBusy_)return;
    const auto program=QStandardPaths::findExecutable(QStringLiteral("tesseract"));
    if(program.isEmpty()||!QFileInfo(program).isAbsolute()||!QFileInfo(program).isFile()){
        error(tr("Install trusted Tesseract OCR and language data locally first. CapSnagit will not download or upload anything."));return;
    }
    bool approved=false;
    const auto language=QInputDialog::getText(this,tr("Local OCR"),tr("Installed Tesseract language codes, joined with + (for example eng or eng+chi_sim)"),QLineEdit::Normal,QStringLiteral("eng"),&approved).trimmed();
    if(!approved)return;
    if(!validOcrLanguage(language)){error(tr("Use up to four installed language codes, letters/digits/underscores only."));return;}
    const auto snapshot=document_.image();
    QTemporaryDir temporary;
    if(!temporary.isValid()){error(tr("Could not create local OCR scratch directory."));return;}
    const auto source=temporary.filePath(QStringLiteral("ocr.png"));
    QImage input(snapshot.size(),QImage::Format_ARGB32);
    if(input.isNull()){error(tr("Not enough image memory."));return;}
    input.fill(Qt::transparent);
    {QPainter painter(&input);if(!painter.isActive()){error(tr("Could not render OCR input."));return;}
        painter.setCompositionMode(QPainter::CompositionMode_Source);painter.drawImage(QPoint(0,0),snapshot);}
    if(!input.save(source,"PNG")){error(tr("Could not write local OCR input."));return;}
    input=QImage{};
    QProcess process;
    process.setProgram(program);
    process.setArguments({source,QStringLiteral("stdout"),QStringLiteral("-l"),language,QStringLiteral("tsv")});
    process.setStandardErrorFile(QProcess::nullDevice());
    QEventLoop loop;QTimer timer;timer.setSingleShot(true);
    QProgressDialog progress(tr("Recognizing text locally…"),tr("Cancel"),0,0,this);
    progress.setWindowModality(Qt::WindowModal);progress.setMinimumDuration(0);progress.setAutoClose(false);progress.setAutoReset(false);
    QByteArray output;bool completed=false,cancelled=false,timedOut=false,tooLarge=false,success=false;
    const auto collect=[&]{
        const auto bytes=process.readAllStandardOutput();
        if(tooLarge)return;
        if(bytes.size()>maxOcrBytes-output.size()){tooLarge=true;output.clear();if(process.state()!=QProcess::NotRunning)process.kill();return;}
        output+=bytes;
    };
    connect(&process,&QProcess::readyReadStandardOutput,&loop,collect);
    connect(&process,&QProcess::finished,&loop,[&](int code,QProcess::ExitStatus status){
        collect();success=code==0&&status==QProcess::NormalExit;completed=true;loop.quit();
    });
    connect(&process,&QProcess::errorOccurred,&loop,[&](QProcess::ProcessError reason){
        if(reason==QProcess::FailedToStart){completed=true;success=false;loop.quit();}
    });
    connect(&timer,&QTimer::timeout,&loop,[&]{if(!completed){timedOut=true;process.kill();}});
    connect(&progress,&QProgressDialog::canceled,&loop,[&]{if(!completed){cancelled=true;process.kill();}});
    ocrBusy_=true;ocr_->setEnabled(false);progress.show();statusBar()->showMessage(tr("Running local OCR…"));
    process.start();timer.start(30000);
    if(!completed)loop.exec();
    timer.stop();progress.hide();ocrBusy_=false;ocr_->setEnabled(!document_.image().isNull()&&!document_.workspace().busy());
    if(!temporary.remove()){error(tr("Could not clean up the local OCR scratch directory: %1").arg(temporary.path()));return;}
    if(cancelled){statusBar()->showMessage(tr("OCR cancelled"),8000);return;}
    if(timedOut||tooLarge||!success){error(tooLarge?tr("OCR output exceeded the local review limit."):timedOut?tr("Local OCR timed out."):tr("Local OCR failed. Verify Tesseract and the selected installed language data."));return;}
    if(document_.image().cacheKey()!=snapshot.cacheKey()||document_.workspace().busy()){
        error(tr("The workspace changed while OCR ran; discard stale results and retry."));return;
    }
    QString reason;std::vector<OcrWord> words;
    if(!parseOcrTsv(output,snapshot.size(),words,reason)){error(reason);return;}output.clear();
    if(words.empty()){statusBar()->showMessage(tr("No recognized words in this image"),8000);return;}
    std::vector<SensitiveMatch> suggestions;QString suggestionError;
    findSensitiveMatches(words,snapshot.size(),suggestions,suggestionError);
    const auto review=reviewOcr(this,snapshot,words,suggestions,suggestionError);
    if(document_.image().cacheKey()!=snapshot.cacheKey()||document_.workspace().busy()){
        error(tr("The workspace changed; review results were not applied."));return;
    }
    if(review.saveIndexedSnapshot){saveLibrarySnapshot(review.reviewedText);return;}
    if(review.additions.empty())return;
    if(!document_.addAnnotations(review.additions,reason)){error(reason);return;}
    scrollAnchorValid_=false;unsaved_=true;updateWorkspace(tr("Reviewed OCR annotations added; undo restores the previous workspace"));
}
void MainWindow::exportImage(){
    if(document_.workspace().busy()||document_.image().isNull()||!approveHiddenCoverExport())return;
    QString selected;
    auto path=QFileDialog::getSaveFileName(this,tr("Export flattened image"),QStringLiteral("capture.png"),
        tr("PNG (*.png);;JPEG (*.jpg);;BMP (*.bmp);;WebP (*.webp);;TIFF (*.tiff)"),&selected,QFileDialog::DontConfirmOverwrite);
    if(path.isEmpty())return;
    if(QFileInfo(path).suffix().isEmpty()){
        if(selected.startsWith("JPEG"))path+=".jpg";else if(selected.startsWith("BMP"))path+=".bmp";else if(selected.startsWith("WebP"))path+=".webp";else if(selected.startsWith("TIFF"))path+=".tiff";else path+=".png";
    }
    const bool exists=QFileInfo::exists(path);
    if(exists&&QMessageBox::question(this,tr("Replace file?"),tr("Replace the existing image?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    QString reason;if(!document_.exportImage(path,exists,reason)){error(reason);return;}
    if(!projectWorkspace_&&document_.annotations().empty())unsaved_=false;
    updateWorkspace(tr("Flattened image exported locally; editable project remains separate"));
}
void MainWindow::exportSecurePng(){
    if(document_.workspace().busy()||document_.image().isNull())return;
    QString reason;const auto sanitized=document_.secureRedactionImage(reason);
    if(sanitized.isNull()){error(reason);return;}
    QDialog preview(this);preview.setWindowTitle(tr("Review redacted PNG"));preview.resize(900,600);
    auto* layout=new QVBoxLayout(&preview);
    auto* info=new QLabel(tr("Review every pixel before sharing. Visible solid covers are applied before sampling effects and again last. Blur and pixelation are not secure. The private project and its original remain unchanged."));
    info->setWordWrap(true);layout->addWidget(info);
    auto* canvas=new Canvas(&preview);canvas->setImage(sanitized);layout->addWidget(canvas,1);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&preview,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&preview,&QDialog::reject);
    if(preview.exec()!=QDialog::Accepted)return;
    auto path=QFileDialog::getSaveFileName(this,tr("Save redacted PNG"),QStringLiteral("redacted.png"),tr("PNG (*.png)"),nullptr,QFileDialog::DontConfirmOverwrite);
    if(path.isEmpty())return;if(QFileInfo(path).suffix().isEmpty())path+=".png";
    const bool exists=QFileInfo::exists(path);
    if(exists&&QMessageBox::question(this,tr("Replace file?"),tr("Replace the existing PNG?"),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
    if(!document_.exportSecurePng(path,exists,reason)){error(reason);return;}
    statusBar()->showMessage(tr("Redacted PNG exported locally; private project unchanged"),8000);
}
void MainWindow::copyImage(){if(!document_.workspace().busy()&&!document_.image().isNull()&&approveHiddenCoverExport()){QApplication::clipboard()->setImage(document_.image());statusBar()->showMessage(tr("Copied to system clipboard"),8000);}}
}
