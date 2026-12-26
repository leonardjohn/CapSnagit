#include "desktop/main_window.hpp"
#include "desktop/canvas.hpp"
#include "desktop/capture_dialogs.hpp"
#include "desktop/capture_support.hpp"
#include "desktop/capture_library.hpp"
#include "desktop/library_dialog.hpp"
#include "desktop/edit_operations.hpp"
#include "desktop/layer_dialog.hpp"
#include <algorithm>
#ifdef CAPSNAGIT_RECORDING
#include "desktop/recording_dialog.hpp"
#endif
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColorDialog>
#include <QCloseEvent>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <memory>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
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
#include <vector>
#include <QPushButton>
#include <QScreen>
#include <QSpinBox>
#include <QStatusBar>
#include <QTimer>
#include <QTransform>
#include <QVBoxLayout>

namespace capsnag {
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
          {EditTool::Rectangle,"Rectangle"},{EditTool::Ellipse,"Ellipse"},{EditTool::Line,"Line"},
          {EditTool::Highlight,"Highlight"},{EditTool::Text,"Text"},{EditTool::Pixelate,"Pixelate"},
          {EditTool::Redact,"Solid cover"},{EditTool::Crop,"Crop"}})
        tool_->addItem(tr(entry.second),int(entry.first));
    stroke_=new QSpinBox; stroke_->setRange(1,24); stroke_->setValue(4); stroke_->setAccessibleName(tr("Stroke width"));
    auto* color=new QPushButton(tr("Color…"));
    delay_=new QSpinBox; delay_->setRange(0,30); delay_->setSuffix(tr(" s")); delay_->setAccessibleName(tr("Capture delay"));
    tools->addWidget(new QLabel(tr("Tool"))); tools->addWidget(tool_); tools->addWidget(new QLabel(tr("Width"))); tools->addWidget(stroke_); tools->addWidget(color);
    tools->addStretch(); tools->addWidget(new QLabel(tr("Capture delay"))); tools->addWidget(delay_);
    column->addLayout(tools);
    preview_=new Canvas; column->addWidget(preview_,1);
    details_=new QLabel; column->addWidget(details_);
    setCentralWidget(root);
    auto* file=menuBar()->addMenu(tr("File"));
    file->addAction(tr("Open image…"),this,&MainWindow::importImage,QKeySequence::Open);
    file->addAction(tr("Export image…"),this,&MainWindow::exportImage,QKeySequence::SaveAs);
    openProject_=file->addAction(tr("Open editable project…"),this,&MainWindow::openProject);
    saveProject_=file->addAction(tr("Save editable project as…"),this,[this]{saveProject();},QKeySequence::Save);
    file->addSeparator();
    saveLibrary_=file->addAction(tr("Save flattened snapshot to library…"),this,&MainWindow::saveToLibrary);
    openLibrary_=file->addAction(tr("Browse local library…"),this,&MainWindow::openLibrary);
#ifdef CAPSNAGIT_RECORDING
    auto* record=menuBar()->addMenu(tr("Recording"));
    auto* recordDisplay=record->addAction(tr("Record display (experimental)…"),this,[this]{
        if(document_.workspace().busy()||availability_!=CaptureAvailability::Experimental)return;
        RecordingDialog dialog(this); dialog.exec();
    });
    recordDisplay->setEnabled(availability_==CaptureAvailability::Experimental);
#endif
    auto* captureMenu=menuBar()->addMenu(tr("Capture"));
    displayAction_=captureMenu->addAction(tr("Selected display…"),this,&MainWindow::captureDisplay);
    regionAction_=captureMenu->addAction(tr("Region on selected display…"),this,[this]{captureScreen(CaptureMode::Region);});
    allAction_=captureMenu->addAction(tr("All displays (logical scale)"),this,[this]{captureScreen(CaptureMode::AllDisplays);});
    repeatAction_=captureMenu->addAction(tr("Repeat last region"),this,[this]{captureScreen(CaptureMode::RepeatRegion);});
#ifdef CAPSNAGIT_RECORDING
    windowAction_=captureMenu->addAction(tr("Selected window…"),this,&MainWindow::captureWindow);
#endif
    auto* edit=menuBar()->addMenu(tr("Edit"));
    undo_=edit->addAction(tr("Undo"),this,[this]{if(document_.undo()){unsaved_=true;updateWorkspace(tr("Undo"));}},QKeySequence::Undo);
    redo_=edit->addAction(tr("Redo"),this,[this]{if(document_.redo()){unsaved_=true;updateWorkspace(tr("Redo"));}},QKeySequence::Redo);
    layers_=edit->addAction(tr("Manage annotation layers…"),this,&MainWindow::manageLayers);
    edit->addAction(tr("Copy image"),this,&MainWindow::copyImage,QKeySequence::Copy);
    rotate_=edit->addAction(tr("Rotate 90°"),this,&MainWindow::rotate);
    resize_=edit->addAction(tr("Resize proportionally…"),this,&MainWindow::resizeImage);
    restore_=edit->addAction(tr("Restore original"),this,[this]{
        if(!document_.annotations().empty()&&QMessageBox::question(this,tr("Restore original?"),tr("Restore original pixels and remove all current layers? Undo may recover them within the session limit."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        QString reason; if(document_.restoreOriginal(reason)){unsaved_=true;updateWorkspace(tr("Original restored"));} else error(reason);
    });
    append_=edit->addAction(tr("Append scrolling frame…"),this,&MainWindow::appendFrame);
    ocr_=edit->addAction(tr("Extract text (local Tesseract)…"),this,&MainWindow::extractText);
    statusBar()->addPermanentWidget(new QLabel(tr("Local workspace · 0.3.0 preview")));
    connect(import_,&QPushButton::clicked,this,&MainWindow::importImage);
    connect(capture_,&QPushButton::clicked,this,&MainWindow::captureDisplay);
    connect(copy_,&QPushButton::clicked,this,&MainWindow::copyImage);
    connect(export_,&QPushButton::clicked,this,&MainWindow::exportImage);
    connect(color,&QPushButton::clicked,this,[this]{ const auto selected=QColorDialog::getColor(color_,this);if(selected.isValid())color_=selected; });
    preview_->onSelection=[this](QPoint from,QPoint to){applySelection(from,to);};
    updateWorkspace(tr("Ready"));
    if(availability_!=CaptureAvailability::Experimental) capture_->setToolTip(tr("Capture unavailable here. Wayland portal support is planned; use local image import."));
}
void MainWindow::updateWorkspace(const QString& message) {
    const auto& state=document_.workspace();
    const bool idle=!state.busy(), has=idle&&state.hasImage();
    import_->setEnabled(idle); capture_->setEnabled(idle&&availability_==CaptureAvailability::Experimental);
    const bool canCapture=idle&&availability_==CaptureAvailability::Experimental;
    for(auto* action:{displayAction_,regionAction_,allAction_,windowAction_})if(action)action->setEnabled(canCapture);
    repeatAction_->setEnabled(canCapture&&!lastRegionScreen_.isNull()&&lastRegion_.isValid());
    saveProject_->setEnabled(has);openProject_->setEnabled(idle);layers_->setEnabled(has&&!document_.annotations().empty());
    saveLibrary_->setEnabled(has);openLibrary_->setEnabled(idle);
    copy_->setEnabled(has); export_->setEnabled(has); tool_->setEnabled(has); stroke_->setEnabled(has);
    undo_->setEnabled(has&&document_.canUndo()); redo_->setEnabled(has&&document_.canRedo());
    for(auto* action:{rotate_,resize_,restore_,append_})action->setEnabled(has);
    ocr_->setEnabled(has&&!ocrBusy_);
    details_->setText(state.hasImage()?tr("%1 × %2 pixels · %3 layers · %4").arg(state.width()).arg(state.height()).arg(document_.annotations().size()).arg(unsaved_?tr("Unsaved changes"):tr("Saved / opened")):tr("No image loaded"));
    if(availability_==CaptureAvailability::PortalRequired)details_->setText(details_->text()+tr(" · Wayland display capture unavailable"));
    preview_->setImage(document_.image()); statusBar()->showMessage(message,8000);
}
void MainWindow::closeEvent(QCloseEvent* event){
    if(document_.workspace().busy()||!approveReplaceDocument()){event->ignore();return;}event->accept();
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
    unsaved_=false;projectWorkspace_=false;updateWorkspace(tr("Image opened locally"));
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
    unsaved_=false;projectWorkspace_=true;updateWorkspace(tr("Editable project reopened locally"));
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
    const bool hidden=std::any_of(layers.begin(),layers.end(),[](const Annotation& a){return !a.visible&&(a.tool==EditTool::Redact||a.tool==EditTool::Pixelate);});
    return !hidden||QMessageBox::warning(this,tr("Hidden privacy effect"),
        tr("This image has a hidden cover or pixelation layer. Its pixels will be visible in the flattened output. Continue only after reviewing the image."),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes;
}
void MainWindow::saveToLibrary(){
    if(document_.workspace().busy()||document_.image().isNull()||!approveHiddenCoverExport())return;
    bool ok=false;auto title=QInputDialog::getText(this,tr("Save local snapshot"),tr("Title (flattened pixels only)"),QLineEdit::Normal,tr("Capture"),&ok);if(!ok)return;
    auto tags=QInputDialog::getText(this,tr("Tags"),tr("Optional comma-separated tags"),QLineEdit::Normal,{},&ok);if(!ok)return;
    CaptureLibrary library(defaultLibraryRoot());QString reason,id;
    if(!library.open(reason)||!library.add(document_.image(),title,tags,id,reason)){error(reason);return;}
    statusBar()->showMessage(tr("Flattened snapshot saved to local library"),8000);
}
void MainWindow::openLibrary(){
    if(document_.workspace().busy())return;
    QString reason;auto path=browseLibrary(this,defaultLibraryRoot(),reason);
    if(path.isEmpty()){if(!reason.isEmpty())error(reason);return;}
    if(!approveReplaceDocument())return;
    if(!document_.load(path,reason)){error(reason);return;}
    unsaved_=false;projectWorkspace_=false;updateWorkspace(tr("Opened flattened library snapshot"));
}
void MainWindow::captureDisplay(){captureScreen(CaptureMode::Display);}
void MainWindow::captureScreen(CaptureMode mode) {
    if(document_.workspace().busy()||availability_!=CaptureAvailability::Experimental||!approveReplaceDocument())return;
    QString reason;
    if(!screenPermission(reason)){error(reason);return;}
    const auto screens=QGuiApplication::screens();
    if(screens.isEmpty()){error(tr("No display available."));return;}
    struct Source { QPointer<QScreen> screen; QRect geometry; qreal dpr; };
    std::vector<Source> sources;
    if(mode==CaptureMode::AllDisplays){
        if(screens.size()>16){error(tr("Too many displays; select a single display."));return;}
        for(auto* screen:screens)sources.push_back({screen,screen->geometry(),screen->devicePixelRatio()});
        if(QMessageBox::question(this,tr("Capture all displays?"),tr("All active displays will be captured and resampled to logical desktop coordinates. Choose Yes only if every display is safe to capture."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    }else if(mode==CaptureMode::RepeatRegion){
        if(lastRegionScreen_.isNull()||lastRegionScreen_->geometry()!=lastScreenGeometry_||!qFuzzyCompare(lastRegionScreen_->devicePixelRatio(),lastDpr_)){
            error(tr("Display geometry or scale changed. Select a new region."));return;
        }
        sources.push_back({lastRegionScreen_,lastScreenGeometry_,lastDpr_});
    }else{
        const auto choices=screens;
        QStringList options;
        for(int i=0;i<choices.size();++i)options<<tr("%1 — %2 (%3 × %4 logical)").arg(i+1).arg(choices[i]->name()).arg(choices[i]->size().width()).arg(choices[i]->size().height());
        // Hold guarded pointers across the modal picker so a hot-unplug cannot leave a raw dangling pointer.
        for(auto* screen:choices)sources.push_back({screen,screen->geometry(),screen->devicePixelRatio()});
        bool ok=false;
        const auto item=QInputDialog::getItem(this,tr("Choose display"),tr("Display"),options,0,false,&ok);
        if(!ok)return;const int index=options.indexOf(item);if(index<0)return;
        const auto selected=sources.at(std::size_t(index));sources={selected};
    }
    if(!document_.workspace().beginCapture())return;
    updateWorkspace(tr("Preparing capture…"));hide();
    if(!waitCaptureDelay(this,delay_->value())){document_.workspace().endCapture();show();updateWorkspace(tr("Capture canceled"));return;}
    QTimer::singleShot(350,this,[this,sources,mode]{
        QString reason;QImage result;std::vector<DisplayFrame> frames;quint64 accumulated=0;
        bool valid=true;
        if(mode==CaptureMode::AllDisplays&&QGuiApplication::screens().size()!=int(sources.size())){reason=tr("Display topology changed. Capture again.");valid=false;}
        if(valid)for(const auto& source:sources){
            if(!source.screen||source.screen->geometry()!=source.geometry||!qFuzzyCompare(source.screen->devicePixelRatio(),source.dpr)){
                reason=tr("Display disconnected or geometry changed.");valid=false;break;
            }
            auto pixels=source.screen->grabWindow(0).toImage();
            if(pixels.isNull()||!acceptableDimensions(pixels.width(),pixels.height())){
                reason=tr("Capture unavailable or image exceeds limits. Check screen permissions.");valid=false;break;
            }
            accumulated+=quint64(pixels.width())*quint64(pixels.height());
            if(accumulated>maxImagePixels){reason=tr("Capture exceeds combined memory limit.");valid=false;break;}
            pixels.setDevicePixelRatio(1);
            frames.push_back({source.geometry,pixels});
        }
        if(valid)result=mode==CaptureMode::AllDisplays?composeLogicalDisplays(frames,reason):frames.front().pixels;
        show();raise();activateWindow();
        if(!result.isNull()&&mode==CaptureMode::Region){
            QRect chosen;
            if(!chooseRegion(this,result,chosen)){document_.workspace().endCapture();updateWorkspace(tr("Region capture canceled"));return;}
            const auto size=result.size();
            auto cropped=cropExactRegion(result,chosen,reason);
            if(!cropped.isNull()){lastRegionScreen_=sources.front().screen;lastRegion_=chosen;lastScreenGeometry_=sources.front().geometry;lastFrameSize_=size;lastDpr_=sources.front().dpr;}
            result=cropped;
        }else if(!result.isNull()&&mode==CaptureMode::RepeatRegion){
            if(result.size()!=lastFrameSize_){result=QImage{};reason=tr("Physical frame size changed. Select a new region.");}
            else result=cropExactRegion(result,lastRegion_,reason);
        }
        const bool success=!result.isNull()&&document_.setImage(result,reason);
        document_.workspace().endCapture();
        if(!success){updateWorkspace(tr("Capture failed"));error(reason.isEmpty()?tr("Capture unavailable."):reason);return;}
        unsaved_=true;projectWorkspace_=false;updateWorkspace(mode==CaptureMode::AllDisplays?tr("Logical-scale display composite — review before sharing"):tr("Capture complete — review before sharing"));
    });
}
void MainWindow::captureWindow(){
#ifdef CAPSNAGIT_RECORDING
    if(document_.workspace().busy()||availability_!=CaptureAvailability::Experimental||!approveReplaceDocument())return;
    QString reason;if(!screenPermission(reason)){error(reason);return;}
    if(!document_.workspace().beginCapture())return;updateWorkspace(tr("Select a window…"));
    const auto image=chooseWindowSnapshot(this,delay_->value(),reason);
    const bool success=!image.isNull()&&document_.setImage(image,reason);
    document_.workspace().endCapture();
    if(success){unsaved_=true;projectWorkspace_=false;updateWorkspace(tr("Window snapshot — review before sharing"));}
    else{updateWorkspace(reason.isEmpty()?tr("Window capture canceled"):tr("Window capture failed"));if(!reason.isEmpty())error(reason);}
#endif
}
void MainWindow::applySelection(QPoint from,QPoint to) {
    if(document_.workspace().busy()||document_.image().isNull())return;
    const auto tool=static_cast<EditTool>(tool_->currentData().toInt());
    QString text;
    if(tool==EditTool::Text){bool ok=false;text=QInputDialog::getText(this,tr("Text annotation"),tr("Text"),QLineEdit::Normal,{},&ok);if(!ok||text.isEmpty())return;}
    if(tool==EditTool::Crop){
        auto cropped=editImage(document_.image(),tool,from,to,color_,stroke_->value(),text);
        if(!cropped.isNull())editResult(std::move(cropped),tr("Image cropped"));
        return;
    }
    Annotation annotation{tool,from,to,color_,stroke_->value(),text,true};
    if(tool==EditTool::Text)annotation.to=from;
    QString reason;
    if(!document_.addAnnotation(std::move(annotation),reason)){error(reason);return;}
    unsaved_=true;updateWorkspace(tool==EditTool::Redact?tr("Editable solid cover; private project retains source pixels"):tr("Editable annotation added"));
}
void MainWindow::editResult(QImage image,const QString& message){
    if(!approveFlatten())return;
    QString reason;if(!document_.apply(std::move(image),reason)){error(reason);return;}unsaved_=true;updateWorkspace(message);
}
void MainWindow::rotate(){if(document_.image().isNull())return;QTransform transform;transform.rotate(90);editResult(document_.image().transformed(transform),tr("Rotated 90°"));}
void MainWindow::resizeImage(){
    const auto& image=document_.image(); if(image.isNull())return;
    bool ok=false;const int width=QInputDialog::getInt(this,tr("Resize image"),tr("Width in pixels"),image.width(),1,maxImageSide,1,&ok);if(!ok)return;
    const int height=qMax(1,qRound(double(image.height())*width/image.width()));
    if(!acceptableDimensions(width,height)){error(tr("Requested dimensions exceed image limits."));return;}
    editResult(image.scaled(width,height,Qt::IgnoreAspectRatio,Qt::SmoothTransformation),tr("Image resized"));
}
void MainWindow::appendFrame(){
    if(document_.image().isNull())return;
    const auto path=QFileDialog::getOpenFileName(this,tr("Choose next overlapping frame"),{},tr("Images (*.png *.jpg *.bmp *.webp)"));if(path.isEmpty())return;
    ImageDocument frame;QString reason;
    if(!frame.load(path,reason)){error(reason);return;}
    const auto merged=appendScrollFrame(document_.image(),frame.image(),reason);
    if(merged.isNull()){error(reason);return;}
    editResult(merged,tr("Exact overlapping frame appended"));
}
void MainWindow::extractText(){
    if(document_.image().isNull()||ocrBusy_)return;
    const auto program=QStandardPaths::findExecutable(QStringLiteral("tesseract"));
    if(program.isEmpty()){error(tr("Install trusted Tesseract OCR and its English language data locally first. CapSnagit will not download or upload anything."));return;}
    auto temporary=std::make_shared<QTemporaryDir>();
    if(!temporary->isValid()){error(tr("Could not create local OCR scratch directory."));return;}
    const auto source=temporary->filePath(QStringLiteral("ocr.png"));
    if(!document_.image().save(source,"PNG")){error(tr("Could not write OCR input."));return;}
    auto* process=new QProcess(this);
    process->setProgram(program);
    process->setArguments({source,QStringLiteral("stdout"),QStringLiteral("-l"),QStringLiteral("eng")});
    ocrBusy_=true;ocr_->setEnabled(false);statusBar()->showMessage(tr("Running local OCR…"));
    connect(process,&QProcess::finished,this,[this,process,temporary](int code,QProcess::ExitStatus status){
        Q_UNUSED(temporary);
        const auto output=process->readAllStandardOutput().left(1024*1024);
        ocrBusy_=false;ocr_->setEnabled(!document_.image().isNull());process->deleteLater();
        if(code!=0||status!=QProcess::NormalExit){error(tr("Local OCR failed or timed out. Check Tesseract and English language data."));return;}
        bool ok=false;
        const auto text=QInputDialog::getMultiLineText(this,tr("Recognized text"),tr("Review and select text (OCR may contain errors). Choose OK to copy."),QString::fromUtf8(output),&ok);
        if(ok){QApplication::clipboard()->setText(text);statusBar()->showMessage(tr("Reviewed OCR text copied explicitly"),8000);}
    });
    connect(process,&QProcess::errorOccurred,this,[this,process,temporary](QProcess::ProcessError code){
        Q_UNUSED(temporary);
        if(code!=QProcess::FailedToStart)return;
        ocrBusy_=false;ocr_->setEnabled(!document_.image().isNull());process->deleteLater();
        error(tr("Local OCR executable could not start."));
    });
    QTimer::singleShot(30000,process,[process]{if(process->state()!=QProcess::NotRunning)process->kill();});
    process->start();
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
void MainWindow::copyImage(){if(!document_.workspace().busy()&&!document_.image().isNull()&&approveHiddenCoverExport()){QApplication::clipboard()->setImage(document_.image());statusBar()->showMessage(tr("Copied to system clipboard"),8000);}}
}
