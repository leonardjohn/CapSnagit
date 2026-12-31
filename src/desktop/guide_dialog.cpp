#include "desktop/guide_dialog.hpp"
#include "desktop/guide_document.hpp"
#include "desktop/image_document.hpp"
#include "desktop/canvas.hpp"
#include "desktop/capture_support.hpp"
#include "desktop/global_click_capture.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <utility>
namespace capsnag {
namespace {
class GuideEditorDialog final : public QDialog {
public:
    explicit GuideEditorDialog(QWidget* parent):QDialog(parent){}
    std::function<bool()> mayClose;
    void reject() override {if(!mayClose||mayClose())QDialog::reject();}
};
void warn(QWidget* parent,const QString& reason){
    QMessageBox message(QMessageBox::Warning,QObject::tr("Guide"),reason,QMessageBox::Ok,parent);
    message.setTextFormat(Qt::PlainText);message.exec();
}
bool replaceAuthorized(QWidget* parent,const QString& path,bool& replace){
    replace=QFileInfo::exists(path);
    return !replace||QMessageBox::question(parent,QObject::tr("Replace local file?"),QObject::tr("Replace the existing file?"),
        QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes;
}
bool captureGuideSequence(QWidget* editor, QWidget* main,GuideDocument& guide){
    QString error;
    if(!validateGuide(guide,error,true)||guide.steps.size()>=maxGuideSteps||guidePixels(guide)>=maxGuidePixels){
        warn(editor,error.isEmpty()?QObject::tr("Guide has reached its capture limit. Remove a step first."):error);return false;}
    const auto screens=QGuiApplication::screens();
    if(screens.isEmpty()){warn(editor,QObject::tr("No display available."));return false;}
    QStringList names;std::vector<QPointer<QScreen>> guarded;
    for(int i=0;i<screens.size();++i){guarded.push_back(screens[i]);names<<QObject::tr("%1 — %2").arg(i+1).arg(screens[i]->name());}
    bool ok=false;const auto choice=QInputDialog::getItem(editor,QObject::tr("Choose display"),
        QObject::tr("Only the selected display will be captured"),names,0,false,&ok);
    if(!ok)return false;
    const int index=names.indexOf(choice);if(index<0||!guarded[std::size_t(index)]){warn(editor,QObject::tr("Display is no longer available."));return false;}
    const auto screen=guarded[std::size_t(index)];
    const auto geometry=screen->geometry();const qreal dpr=screen->devicePixelRatio();
    if(!screenPermission(error)){warn(editor,error);return false;}
    QDialog controller(nullptr,Qt::Window|Qt::WindowStaysOnTopHint);
    controller.setAttribute(Qt::WA_ShowWithoutActivating);
    controller.setWindowTitle(QObject::tr("CapSnagit capture session"));controller.resize(460,270);
    auto* layout=new QVBoxLayout(&controller);
    auto* notice=new QLabel(QObject::tr("Frames stay local and in memory until reviewed. The controller briefly hides during each capture. Click mode observes only left-click coordinates, never keyboard input or typed text. Keep private content out of the selected display."));
    notice->setWordWrap(true);layout->addWidget(notice);
    auto* mode=new QComboBox;
    mode->addItem(QObject::tr("Manual steps (3-second delay)"));
    mode->addItem(QObject::tr("Periodic frames"));
    mode->addItem(QObject::tr("Click-triggered steps (left-click only)"));
    layout->addWidget(mode);
    auto* row=new QHBoxLayout;layout->addLayout(row);
    auto* interval=new QSpinBox;interval->setRange(2,60);interval->setValue(5);interval->setSuffix(QObject::tr(" s"));interval->setAccessibleName(QObject::tr("Periodic interval"));
    row->addWidget(new QLabel(QObject::tr("Interval")));row->addWidget(interval);
    auto* limit=new QSpinBox;limit->setRange(1,maxGuideSteps-int(guide.steps.size()));limit->setValue(std::min(8,limit->maximum()));limit->setAccessibleName(QObject::tr("Maximum frames"));
    row->addWidget(new QLabel(QObject::tr("Frame limit")));row->addWidget(limit);
    auto* status=new QLabel(QObject::tr("Stopped — nothing is being captured."));status->setWordWrap(true);status->setTextFormat(Qt::PlainText);layout->addWidget(status);
    auto* controls=new QHBoxLayout;layout->addLayout(controls);
    auto* start=new QPushButton(QObject::tr("Start session"));auto* now=new QPushButton(QObject::tr("Capture step"));
    auto* stop=new QPushButton(QObject::tr("Stop and review"));auto* discard=new QPushButton(QObject::tr("Discard"));
    for(auto* b:{start,now,stop,discard})controls->addWidget(b);
    GuideDocument pending=guide;SequenceGate gate;QTimer timer;timer.setSingleShot(true);
    QTimer clickTimer;clickTimer.setSingleShot(true);
    GlobalClickCapture clickCapture;
    QSize expected;
    bool periodic=false,clickMode=false,started=false,clickPending=false;
    QPoint pendingClick(-1,-1);QElapsedTimer clickCooldown;
    auto ended=[&](const QString& reason){
        gate.stop();timer.stop();clickTimer.stop();clickCapture.stop();clickPending=false;
        now->setEnabled(false);status->setText(reason);
    };
    auto frame=[&](QPoint clickPoint=QPoint(-1,-1)){
        if(!gate.canCapture())return;
        if(!screen||screen->geometry()!=geometry||!qFuzzyCompare(screen->devicePixelRatio(),dpr)||!screenPermissionStillGranted(error)){
            ended(error.isEmpty()?QObject::tr("Stopped: display changed or disconnected. Review captured frames."):error);return;
        }
        // The persistent controller is hidden briefly so it cannot contaminate the captured step.
        controller.hide();
        QTimer::singleShot(180,&controller,[&,clickPoint]{
            if(!gate.canCapture()){controller.show();clickPending=false;return;}
            if(!screen||screen->geometry()!=geometry||!qFuzzyCompare(screen->devicePixelRatio(),dpr)||!screenPermissionStillGranted(error)){
                controller.show();ended(error.isEmpty()?QObject::tr("Stopped: display changed or disconnected. Review captured frames."):error);return;
            }
            const auto image=screen->grabWindow(0).toImage();
            controller.show();controller.raise();
            if(image.isNull()||(!expected.isEmpty()&&image.size()!=expected)){
                ended(QObject::tr("Stopped: capture unavailable or frame size changed."));return;
            }
            QPoint marker(-1,-1);
            if(clickPoint!=QPoint(-1,-1)){
                QString mapError;
                const auto mapped=mapLogicalRegionToPixels(QRect(clickPoint,QSize(1,1)),geometry,image.size(),mapError);
                if(!mapped.isValid()){
                    ended(mapError.isEmpty()?QObject::tr("Click position could not be mapped to the captured pixels."):mapError);return;
                }
                marker=mapped.topLeft();
            }
            if(!appendGuideStep(pending,image,QString{},error)){
                ended(error.isEmpty()?QObject::tr("Could not append the captured frame."):error);return;
            }
            if(marker!=QPoint(-1,-1))pending.steps.back().marker=marker;
            expected=image.size();
            if(!gate.admitFrame()){pending.steps.pop_back();ended(QObject::tr("Capture session stopped."));return;}
            clickPending=false;if(clickMode)clickCooldown.restart();
            if(!gate.canCapture()||guidePixels(pending)>=maxGuidePixels){
                ended(QObject::tr("Stopped — frame or pixel limit reached. Review %1 captured frames.").arg(gate.captured()));return;
            }
            if(periodic){
                status->setText(QObject::tr("ACTIVE — %1 frame(s) captured. Next frame in %2 s.").arg(gate.captured()).arg(interval->value()));
                timer.start(interval->value()*1000);
            }else if(clickMode){
                status->setText(QObject::tr("ACTIVE — %1 step(s) captured. Left-click inside the selected display to capture another; click coordinates only are retained.").arg(gate.captured()));
            }else{
                status->setText(QObject::tr("ACTIVE — %1 step(s) captured. Select Capture step when ready.").arg(gate.captured()));
                now->setEnabled(true);
            }
        });
    };
    clickCapture.acceptsPoint=[&](QPoint point){
        return geometry.contains(point)&&!controller.frameGeometry().contains(point);
    };
    clickCapture.onClick=[&](QPoint point){
        if(!clickMode||!gate.canCapture()||clickPending||
           (clickCooldown.isValid()&&clickCooldown.elapsed()<800))return;
        clickPending=true;pendingClick=point;clickCooldown.restart();
        status->setText(QObject::tr("ACTIVE — left click detected. Capturing the step after a short delay…"));
        clickTimer.start(350);
    };
    clickCapture.onUnavailable=[&]{controller.show();controller.raise();ended(QObject::tr("Click listener stopped unexpectedly. Review the steps already captured."));};
    QObject::connect(mode,&QComboBox::currentIndexChanged,&controller,[&](int i){interval->setEnabled(i==1&&!started);});
    QObject::connect(start,&QPushButton::clicked,&controller,[&]{
        if(!gate.start(limit->value()))return;
        periodic=mode->currentIndex()==1;clickMode=mode->currentIndex()==2;
        if(clickMode&&QMessageBox::question(&controller,QObject::tr("Start click-triggered steps?"),
            QObject::tr("CapSnagit will temporarily listen for left-button clicks only while this visible session is active. It records no keystrokes, typed text, button-up events or click history. A click inside the selected display triggers one local in-memory frame and stores only that click position as the step marker. Start only on content you are authorized to capture."),
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes){
            gate.stop();return;
        }
        if(clickMode&&!clickCapture.start(error)){
            gate.stop();status->setText(error);return;
        }
        started=true;start->setEnabled(false);mode->setEnabled(false);interval->setEnabled(false);limit->setEnabled(false);
        if(periodic){
            status->setText(QObject::tr("ACTIVE — next frame in %1 s.").arg(interval->value()));
            timer.start(interval->value()*1000);
        }else if(clickMode){
            status->setText(QObject::tr("ACTIVE — left-click inside the selected display to capture a step. Only click coordinates are observed; no keyboard or text input is collected."));
        }else{
            status->setText(QObject::tr("ACTIVE — use Capture step to take a frame after 3 seconds."));
        }
        now->setEnabled(!periodic&&!clickMode);
    });
    QObject::connect(now,&QPushButton::clicked,&controller,[&]{
        if(!gate.canCapture()||periodic||clickMode||timer.isActive())return;
        now->setEnabled(false);status->setText(QObject::tr("ACTIVE — capturing step in 3 seconds."));timer.start(3000);
    });
    QObject::connect(&timer,&QTimer::timeout,&controller,[&]{frame();});
    QObject::connect(&clickTimer,&QTimer::timeout,&controller,[&]{
        const auto point=pendingClick;
        if(clickMode&&clickPending&&gate.canCapture())frame(point);
        else clickPending=false;
    });
    QObject::connect(stop,&QPushButton::clicked,&controller,[&]{ended(QObject::tr("Stopped — review the captured steps."));controller.accept();});
    QObject::connect(discard,&QPushButton::clicked,&controller,[&]{ended(QObject::tr("Discarded."));controller.reject();});
    now->setEnabled(false);interval->setEnabled(false);
    // Controller is a separate visible window. Hide the full guide and editor, not the session indicator.
    editor->hide();const bool mainVisible=main&&main->isVisible();if(mainVisible)main->hide();
    const bool quitOnLast=QApplication::quitOnLastWindowClosed();QApplication::setQuitOnLastWindowClosed(false);
    const int result=controller.exec();ended(QObject::tr("Session ended."));QApplication::setQuitOnLastWindowClosed(quitOnLast);
    if(mainVisible)main->show();editor->show();editor->raise();editor->activateWindow();
    if(result!=QDialog::Accepted||pending.steps.size()==guide.steps.size())return false;
    guide=std::move(pending);return true;
}
}
void editGuide(QWidget* parent,const ImageDocument& current,CaptureAvailability availability){
    GuideEditorDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Local illustrated guide"));dialog.resize(1120,760);
    GuideDocument guide;bool dirty=false;
    auto* layout=new QVBoxLayout(&dialog);
    auto* info=new QLabel(QObject::tr("Arrange flattened image steps, add instructions and place review markers. Save a private editable guide or export PDF. Review every pixel; ordinary snapshots are not securely redacted."));
    info->setWordWrap(true);layout->addWidget(info);
    auto* header=new QHBoxLayout;layout->addLayout(header);
    auto* title=new QLineEdit(guide.title);title->setMaxLength(maxGuideTitle);title->setAccessibleName(QObject::tr("Guide title"));
    auto* templates=new QComboBox;templates->setAccessibleName(QObject::tr("Guide layout"));
    templates->addItem(QObject::tr("Illustrated — image first"));templates->addItem(QObject::tr("Instruction first"));
    templates->addItem(QObject::tr("Compact — up to two steps per page"));
    header->addWidget(new QLabel(QObject::tr("Title")));header->addWidget(title,2);header->addWidget(templates,1);
    auto* content=new QHBoxLayout;layout->addLayout(content,1);
    auto* left=new QVBoxLayout;content->addLayout(left,1);
    auto* list=new QListWidget;list->setAccessibleName(QObject::tr("Guide steps in order"));left->addWidget(list,1);
    auto* addCurrent=new QPushButton(QObject::tr("Add current workspace"));
    auto* addRedacted=new QPushButton(QObject::tr("Add reviewed redacted workspace"));
    auto* addFile=new QPushButton(QObject::tr("Add local image…"));
    auto* sequence=new QPushButton(QObject::tr("Manual / timed capture session…"));
    auto* up=new QPushButton(QObject::tr("Move up"));auto* down=new QPushButton(QObject::tr("Move down"));auto* remove=new QPushButton(QObject::tr("Remove step"));
    for(auto* button:{addCurrent,addRedacted,addFile,sequence,up,down,remove})left->addWidget(button);
    sequence->setToolTip(availability==CaptureAvailability::Experimental?QObject::tr("Explicit visible local capture session"):QObject::tr("Live capture unavailable on this session; import local image files."));
    auto* right=new QVBoxLayout;content->addLayout(right,3);
    auto* preview=new Canvas(&dialog);right->addWidget(preview,1);
    auto* desc=new QLabel;desc->setTextFormat(Qt::PlainText);desc->setWordWrap(true);desc->setMaximumHeight(130);right->addWidget(desc);
    auto* description=new QPushButton(QObject::tr("Edit step instructions…"));right->addWidget(description);
    auto* markRow=new QHBoxLayout;right->addLayout(markRow);
    auto* marker=new QCheckBox(QObject::tr("Place marker on next image click"));auto* clearMarker=new QPushButton(QObject::tr("Clear marker"));
    markRow->addWidget(marker);markRow->addWidget(clearMarker);
    auto* footer=new QHBoxLayout;layout->addLayout(footer);
    auto* status=new QLabel;status->setTextFormat(Qt::PlainText);footer->addWidget(status,1);
    auto* open=new QPushButton(QObject::tr("Open guide…"));auto* save=new QPushButton(QObject::tr("Save guide…"));auto* pdf=new QPushButton(QObject::tr("Export PDF…"));auto* close=new QPushButton(QObject::tr("Close"));
    for(auto* b:{open,save,pdf,close})footer->addWidget(b);
    auto validIndex=[&]{const int i=list->currentRow();return i>=0&&std::size_t(i)<guide.steps.size();};
    auto showStep=[&]{
        const int i=list->currentRow();const bool has=validIndex();
        marker->setChecked(false);description->setEnabled(has);marker->setEnabled(has);clearMarker->setEnabled(has);remove->setEnabled(has);
        up->setEnabled(has&&i>0);down->setEnabled(has&&std::size_t(i+1)<guide.steps.size());
        if(!has){preview->setImage({});desc->clear();return;}
        const auto& s=guide.steps[std::size_t(i)];preview->setImage(s.image);
        if(s.marker!=QPoint(-1,-1))preview->setSelectionRectangle(QRect(s.marker-QPoint(8,8),QSize(17,17)).intersected(s.image.rect()));
        desc->setText(s.description.isEmpty()?QObject::tr("No instructions yet."):s.description);
    };
    auto refresh=[&](int index){
        QSignalBlocker block(list);list->clear();
        for(std::size_t i=0;i<guide.steps.size();++i){
            const auto& s=guide.steps[i];auto caption=s.description.simplified().left(48);
            list->addItem(QObject::tr("%1 · %2").arg(i+1).arg(caption.isEmpty()?QObject::tr("Image step"):caption));
        }
        if(!guide.steps.empty())list->setCurrentRow(std::clamp(index,0,int(guide.steps.size())-1));
        showStep();
        const bool room=guide.steps.size()<maxGuideSteps&&guidePixels(guide)<maxGuidePixels;
        addCurrent->setEnabled(room&&!current.image().isNull());addRedacted->setEnabled(room&&!current.image().isNull());
        addFile->setEnabled(room);sequence->setEnabled(room&&availability==CaptureAvailability::Experimental);
        save->setEnabled(!guide.steps.empty());pdf->setEnabled(!guide.steps.empty());
        status->setText(QObject::tr("%1 / %2 steps · %3 Mi pixels%4").arg(guide.steps.size()).arg(maxGuideSteps)
            .arg(double(guidePixels(guide))/(1024*1024),0,'f',1).arg(dirty?QObject::tr(" · unsaved"):QString{}));
    };
    auto askDiscard=[&]{
        return !dirty||QMessageBox::question(&dialog,QObject::tr("Unsaved guide"),QObject::tr("Discard unsaved guide changes? Save an editable guide first to keep them."),
            QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Discard;
    };
    dialog.mayClose=askDiscard;
    auto append=[&](const QImage& image){
        QString reason;if(!appendGuideStep(guide,image,{},reason)){warn(&dialog,reason);return;}
        dirty=true;refresh(int(guide.steps.size())-1);
    };
    QObject::connect(title,&QLineEdit::textChanged,&dialog,[&](const QString& value){guide.title=value;dirty=true;status->setText(QObject::tr("Unsaved guide changes"));});
    QObject::connect(templates,&QComboBox::currentIndexChanged,&dialog,[&](int index){guide.layout=static_cast<GuideLayout>(index);dirty=true;status->setText(QObject::tr("Unsaved guide changes"));});
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,[&](int){showStep();});
    QObject::connect(addCurrent,&QPushButton::clicked,&dialog,[&]{
        if(QMessageBox::question(&dialog,QObject::tr("Copy current flattened pixels?"),
            QObject::tr("This may include uncovered or hidden sensitive content. The guide stores only the visible flattened result; use the reviewed redacted option for solid-cover exports. Continue?"),
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes)append(current.image());
    });
    QObject::connect(addRedacted,&QPushButton::clicked,&dialog,[&]{
        QString reason;const auto image=current.secureRedactionImage(reason);if(image.isNull()){warn(&dialog,reason);return;}
        QDialog review(&dialog);review.setWindowTitle(QObject::tr("Review redacted guide step"));review.resize(800,600);
        auto* box=new QVBoxLayout(&review);auto* message=new QLabel(QObject::tr("Review all pixels, including duplicates. This renderer cannot infer missed sensitive content."));message->setWordWrap(true);box->addWidget(message);
        auto* canvas=new Canvas;canvas->setImage(image);box->addWidget(canvas,1);
        auto* buttons=new QHBoxLayout;box->addLayout(buttons);auto* approve=new QPushButton(QObject::tr("Add reviewed pixels"));auto* cancel=new QPushButton(QObject::tr("Cancel"));
        buttons->addWidget(approve);buttons->addWidget(cancel);
        QObject::connect(approve,&QPushButton::clicked,&review,&QDialog::accept);QObject::connect(cancel,&QPushButton::clicked,&review,&QDialog::reject);
        if(review.exec()==QDialog::Accepted)append(image);
    });
    QObject::connect(addFile,&QPushButton::clicked,&dialog,[&]{
        auto path=QFileDialog::getOpenFileName(&dialog,QObject::tr("Choose local image"),{},QObject::tr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.tif *.tiff)"));
        if(path.isEmpty())return;
        ImageDocument image;QString reason;if(!image.load(path,reason)){warn(&dialog,reason);return;}append(image.image());
    });
    QObject::connect(sequence,&QPushButton::clicked,&dialog,[&]{
        if(availability==CaptureAvailability::Experimental&&captureGuideSequence(&dialog,parent,guide)){dirty=true;refresh(int(guide.steps.size())-1);}
    });
    QObject::connect(description,&QPushButton::clicked,&dialog,[&]{
        if(!validIndex())return;auto& s=guide.steps[std::size_t(list->currentRow())];bool ok=false;
        const auto value=QInputDialog::getMultiLineText(&dialog,QObject::tr("Step instructions"),QObject::tr("Up to 1,000 characters and 21 lines"),s.description,&ok);
        if(!ok)return;if(!validGuideText(value,maxGuideDescription,false)){warn(&dialog,QObject::tr("Description exceeds the text limit."));return;}
        s.description=value;dirty=true;refresh(list->currentRow());
    });
    preview->onSelection=[&](QPoint from,QPoint){
        if(!validIndex()||!marker->isChecked())return;
        guide.steps[std::size_t(list->currentRow())].marker=from;dirty=true;refresh(list->currentRow());
    };
    QObject::connect(clearMarker,&QPushButton::clicked,&dialog,[&]{
        if(!validIndex())return;guide.steps[std::size_t(list->currentRow())].marker={-1,-1};dirty=true;refresh(list->currentRow());
    });
    QObject::connect(up,&QPushButton::clicked,&dialog,[&]{const int i=list->currentRow();if(moveGuideStep(guide,i,i-1)){dirty=true;refresh(i-1);}});
    QObject::connect(down,&QPushButton::clicked,&dialog,[&]{const int i=list->currentRow();if(moveGuideStep(guide,i,i+1)){dirty=true;refresh(i+1);}});
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{
        if(!validIndex())return;const int i=list->currentRow();
        if(QMessageBox::question(&dialog,QObject::tr("Remove step?"),QObject::tr("Remove this image from the guide?"),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        guide.steps.erase(guide.steps.begin()+i);dirty=true;refresh(i);
    });
    QObject::connect(open,&QPushButton::clicked,&dialog,[&]{
        if(!askDiscard())return;
        const auto path=QFileDialog::getOpenFileName(&dialog,QObject::tr("Open private guide"),{},QObject::tr("CapSnagit guide (*.capguide)"));
        if(path.isEmpty())return;QString reason;if(!readGuideFile(path,guide,reason)){warn(&dialog,reason);return;}
        const QSignalBlocker b1(title),b2(templates);title->setText(guide.title);templates->setCurrentIndex(int(guide.layout));dirty=false;refresh(0);
    });
    QObject::connect(save,&QPushButton::clicked,&dialog,[&]{
        QString reason;if(!validateGuide(guide,reason)){warn(&dialog,reason);return;}
        auto path=QFileDialog::getSaveFileName(&dialog,QObject::tr("Save private guide"),QStringLiteral("guide.capguide"),
            QObject::tr("CapSnagit guide (*.capguide)"),nullptr,QFileDialog::DontConfirmOverwrite);
        if(path.isEmpty())return;if(QFileInfo(path).suffix().isEmpty())path+=QStringLiteral(".capguide");bool replace=false;
        if(!replaceAuthorized(&dialog,path,replace))return;
        if(!writeGuideFile(path,guide,replace,reason)){warn(&dialog,reason);return;}
        dirty=false;refresh(list->currentRow());status->setText(QObject::tr("Private guide saved locally"));
    });
    QObject::connect(pdf,&QPushButton::clicked,&dialog,[&]{
        QString reason;if(!validateGuide(guide,reason)){warn(&dialog,reason);return;}
        if(QMessageBox::question(&dialog,QObject::tr("Review guide before export"),
            QObject::tr("All visible step images and instructions will be included. Check every step for sensitive information. PDF export is not a secure-redaction certification."),
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        auto path=QFileDialog::getSaveFileName(&dialog,QObject::tr("Export local PDF"),QStringLiteral("guide.pdf"),QObject::tr("PDF (*.pdf)"),nullptr,QFileDialog::DontConfirmOverwrite);
        if(path.isEmpty())return;if(QFileInfo(path).suffix().isEmpty())path+=QStringLiteral(".pdf");bool replace=false;
        if(!replaceAuthorized(&dialog,path,replace))return;
        if(!exportGuidePdf(path,guide,replace,reason)){warn(&dialog,reason);return;}status->setText(QObject::tr("PDF exported locally; private guide is separate"));
    });
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);
    refresh(0);dialog.exec();
}
}
