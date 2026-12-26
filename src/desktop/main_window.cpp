#include "desktop/main_window.hpp"
#include "desktop/canvas.hpp"
#include "desktop/edit_operations.hpp"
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
#ifdef CAPSNAGIT_RECORDING
    auto* record=menuBar()->addMenu(tr("Recording"));
    auto* recordDisplay=record->addAction(tr("Record display (experimental)…"),this,[this]{
        if(document_.workspace().busy()||availability_!=CaptureAvailability::Experimental)return;
        RecordingDialog dialog(this); dialog.exec();
    });
    recordDisplay->setEnabled(availability_==CaptureAvailability::Experimental);
#endif
    auto* edit=menuBar()->addMenu(tr("Edit"));
    undo_=edit->addAction(tr("Undo"),this,[this]{if(document_.undo()){unsaved_=true;updateWorkspace(tr("Undo"));}},QKeySequence::Undo);
    redo_=edit->addAction(tr("Redo"),this,[this]{if(document_.redo()){unsaved_=true;updateWorkspace(tr("Redo"));}},QKeySequence::Redo);
    edit->addAction(tr("Copy image"),this,&MainWindow::copyImage,QKeySequence::Copy);
    rotate_=edit->addAction(tr("Rotate 90°"),this,&MainWindow::rotate);
    resize_=edit->addAction(tr("Resize proportionally…"),this,&MainWindow::resizeImage);
    restore_=edit->addAction(tr("Restore original"),this,[this]{
        QString reason; if(document_.restoreOriginal(reason)){unsaved_=true;updateWorkspace(tr("Original restored"));} else error(reason);
    });
    append_=edit->addAction(tr("Append scrolling frame…"),this,&MainWindow::appendFrame);
    ocr_=edit->addAction(tr("Extract text (local Tesseract)…"),this,&MainWindow::extractText);
    statusBar()->addPermanentWidget(new QLabel(tr("Local workspace · 0.1.0 preview")));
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
    copy_->setEnabled(has); export_->setEnabled(has); tool_->setEnabled(has); stroke_->setEnabled(has);
    undo_->setEnabled(has&&document_.canUndo()); redo_->setEnabled(has&&document_.canRedo());
    for(auto* action:{rotate_,resize_,restore_,append_})action->setEnabled(has);
    ocr_->setEnabled(has&&!ocrBusy_);
    details_->setText(state.hasImage()?tr("%1 × %2 pixels · %3 · drag to apply selected tool").arg(state.width()).arg(state.height()).arg(unsaved_?tr("Not exported"):tr("Opened")):tr("No image loaded"));
    if(availability_==CaptureAvailability::PortalRequired)details_->setText(details_->text()+tr(" · Wayland display capture unavailable"));
    preview_->setImage(document_.image()); statusBar()->showMessage(message,8000);
}
void MainWindow::closeEvent(QCloseEvent* event){
    if(!approveReplaceDocument()){event->ignore();return;}event->accept();
}
void MainWindow::error(const QString& message){statusBar()->showMessage(message,10000);QMessageBox::warning(this,tr("CapSnagit"),message);}
bool MainWindow::approveReplaceDocument() {
    if(!unsaved_)return true;
    return QMessageBox::question(this,tr("Replace current image?"),tr("This workspace contains unexported changes. Replace it?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes;
}
void MainWindow::importImage(){
    if(document_.workspace().busy()||!approveReplaceDocument())return;
    const auto path=QFileDialog::getOpenFileName(this,tr("Open local image"),{},tr("Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp *.tif *.tiff);;All files (*)"));
    if(path.isEmpty())return;
    QString reason;
    if(!document_.load(path,reason)){error(reason);return;}
    unsaved_=false;updateWorkspace(tr("Image opened locally"));
}
void MainWindow::captureDisplay() {
    if(document_.workspace().busy()||availability_!=CaptureAvailability::Experimental||!approveReplaceDocument())return;
    const auto screens=QGuiApplication::screens();
    if(screens.isEmpty()){error(tr("No display available."));return;}
    QStringList options;
    for(int i=0;i<screens.size();++i)options<<tr("%1 — %2 (%3 × %4)").arg(i+1).arg(screens[i]->name()).arg(screens[i]->size().width()).arg(screens[i]->size().height());
    bool ok=false;
    const auto item=QInputDialog::getItem(this,tr("Choose display"),tr("Display"),options,0,false,&ok);
    if(!ok)return;
    const int index=options.indexOf(item);
    if(index<0||!document_.workspace().beginCapture())return;
    QPointer<QScreen> screen=screens[index];
    updateWorkspace(tr("Capturing selected display…"));hide();
    QTimer::singleShot(350+delay_->value()*1000,this,[this,screen]{
        QString reason;bool success=false;
        if(screen){const auto pixels=screen->grabWindow(0);if(!pixels.isNull())success=document_.setImage(pixels.toImage(),reason);}
        document_.workspace().endCapture();show();raise();activateWindow();
        if(!success){updateWorkspace(tr("Capture failed"));error(reason.isEmpty()?tr("Capture unavailable. Check permissions or display connection."):reason);return;}
        unsaved_=true;updateWorkspace(tr("Display captured — verify image before sharing"));
    });
}
void MainWindow::applySelection(QPoint from,QPoint to) {
    if(document_.workspace().busy()||document_.image().isNull())return;
    const auto tool=static_cast<EditTool>(tool_->currentData().toInt());
    QString text;
    if(tool==EditTool::Text){bool ok=false;text=QInputDialog::getText(this,tr("Text annotation"),tr("Text"),QLineEdit::Normal,{},&ok);if(!ok||text.isEmpty())return;}
    const auto image=editImage(document_.image(),tool,from,to,color_,stroke_->value(),text);
    if(!image.isNull())editResult(image,tool==EditTool::Redact?tr("Solid cover applied; private history retains source pixels"):tr("Edit applied"));
}
void MainWindow::editResult(QImage image,const QString& message){QString reason;if(!document_.apply(std::move(image),reason)){error(reason);return;}unsaved_=true;updateWorkspace(message);}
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
    if(document_.workspace().busy()||document_.image().isNull())return;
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
    unsaved_=false;updateWorkspace(tr("Flattened image exported locally"));
}
void MainWindow::copyImage(){if(!document_.image().isNull()){QApplication::clipboard()->setImage(document_.image());statusBar()->showMessage(tr("Copied to system clipboard"),8000);}}
}
