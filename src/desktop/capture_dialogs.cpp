#include "desktop/capture_dialogs.hpp"
#include "desktop/canvas.hpp"
#include "core/workspace.hpp"
#include "desktop/capture_support.hpp"
#include <QListWidget>
#include <QMessageBox>
#include <vector>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>
#include <QApplication>
#ifdef CAPSNAGIT_RECORDING
#include <QCapturableWindow>
#include <QInputDialog>
#include <QMediaCaptureSession>
#include <QVideoFrame>
#include <QVideoSink>
#include <QWindowCapture>
#include <QStringList>
#endif
namespace capsnag {
bool chooseRegion(QWidget* parent,const QImage& source,QRect& region) {
    if(source.isNull())return false;
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Select capture region"));dialog.resize(980,680);
    auto* layout=new QVBoxLayout(&dialog);
    auto* intro=new QLabel(QObject::tr("Drag a region, use Tab to focus the canvas and Enter/Space to start/finish with arrows (Shift: 10 pixels), or enter exact pixel coordinates. Esc cancels an active selection. Confirm the crop to capture."));
    intro->setWordWrap(true);layout->addWidget(intro);
    auto* canvas=new Canvas(&dialog);canvas->setImage(source);layout->addWidget(canvas,1);
    auto* position=new QLabel(QObject::tr("Keyboard position: focus canvas and use arrow keys."));layout->addWidget(position);
    canvas->onKeyboardPosition=[position](QPoint pixel,QPoint,bool){
        position->setText(QObject::tr("Last keyboard pixel: %1, %2").arg(pixel.x()).arg(pixel.y()));
    };
    auto* fields=new QHBoxLayout;
    auto spin=[&](const QString& name,int min,int max,int value){
        fields->addWidget(new QLabel(name));auto* s=new QSpinBox(&dialog);
        s->setRange(min,max);s->setValue(value);s->setAccessibleName(name);fields->addWidget(s);return s;
    };
    auto* x=spin(QObject::tr("X"),0,source.width()-1,0);
    auto* y=spin(QObject::tr("Y"),0,source.height()-1,0);
    auto* w=spin(QObject::tr("Width"),1,source.width(),source.width());
    auto* h=spin(QObject::tr("Height"),1,source.height(),source.height());
    layout->addLayout(fields);
    auto* label=new QLabel;layout->addWidget(label);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    auto refresh=[&]{
        const QRect rect(x->value(),y->value(),w->value(),h->value());
        bool valid=source.rect().contains(rect)&&acceptableDimensions(rect.width(),rect.height());
        canvas->setSelectionRectangle(valid?rect:QRect{});
        label->setText(valid?QObject::tr("%1 × %2 physical pixels").arg(rect.width()).arg(rect.height()):QObject::tr("Region must fit inside this display."));
        buttons->button(QDialogButtonBox::Ok)->setEnabled(valid);
    };
    for(auto* s:{x,y,w,h})QObject::connect(s,qOverload<int>(&QSpinBox::valueChanged),&dialog,[&](int){refresh();});
    canvas->onSelection=[&](QPoint from,QPoint to){auto rect=QRect(from,to).normalized().intersected(source.rect());x->setValue(rect.x());y->setValue(rect.y());w->setValue(rect.width());h->setValue(rect.height());refresh();};
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    refresh();
    if(dialog.exec()!=QDialog::Accepted)return false;
    region=QRect(x->value(),y->value(),w->value(),h->value());
    return source.rect().contains(region)&&region.isValid();
}
QImage chooseMultipleRegions(QWidget* parent,const QImage& source,QString& error,std::vector<QRect>* selected){
    if(selected)selected->clear();
    error.clear();if(source.isNull())return {};
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Compose selected areas"));dialog.resize(1050,700);
    auto* layout=new QVBoxLayout(&dialog);
    auto* notice=new QLabel(QObject::tr("Add 2–16 disjoint regions from the frozen display. The result keeps their physical positions, with transparent gaps. No outside pixels are retained in the new workspace."));
    notice->setWordWrap(true);layout->addWidget(notice);
    auto* preview=new Canvas(&dialog);preview->setImage(source);layout->addWidget(preview,2);
    auto* list=new QListWidget;list->setAccessibleName(QObject::tr("Selected physical pixel regions"));layout->addWidget(list,1);
    auto* buttons=new QHBoxLayout;layout->addLayout(buttons);
    auto* add=new QPushButton(QObject::tr("Add region…"));auto* remove=new QPushButton(QObject::tr("Remove selected"));
    auto* view=new QPushButton(QObject::tr("Preview composition"));auto* accept=new QPushButton(QObject::tr("Use composition"));auto* cancel=new QPushButton(QObject::tr("Cancel"));
    for(auto* b:{add,remove,view,accept,cancel})buttons->addWidget(b);
    std::vector<QRect> regions;QImage result;bool viewing=false;
    auto refresh=[&]{
        list->clear();for(const auto& r:regions)list->addItem(QObject::tr("X %1, Y %2 · %3 × %4").arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height()));
        preview->setImage(source);preview->setSelectionRectangle({});viewing=false;view->setText(QObject::tr("Preview composition"));
        add->setEnabled(regions.size()<16);remove->setEnabled(false);view->setEnabled(regions.size()>=2);accept->setEnabled(regions.size()>=2);
    };
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,[&](int i){
        remove->setEnabled(i>=0&&std::size_t(i)<regions.size());
        if(!viewing)preview->setSelectionRectangle(i>=0&&std::size_t(i)<regions.size()?regions[std::size_t(i)]:QRect{});
    });
    QObject::connect(add,&QPushButton::clicked,&dialog,[&]{
        QRect r;if(!chooseRegion(&dialog,source,r))return;
        for(const auto& existing:regions)if(r.intersects(existing)){QMessageBox::warning(&dialog,QObject::tr("Selected areas"),QObject::tr("Choose a region that does not overlap an existing selection."));return;}
        regions.push_back(r);refresh();list->setCurrentRow(int(regions.size())-1);
    });
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{
        int i=list->currentRow();if(i>=0&&std::size_t(i)<regions.size()){regions.erase(regions.begin()+i);refresh();}
    });
    QObject::connect(view,&QPushButton::clicked,&dialog,[&]{
        if(viewing){refresh();return;}
        QString reason;const auto composed=composeSelectedRegions(source,regions,reason);
        if(composed.isNull()){QMessageBox::warning(&dialog,QObject::tr("Composition"),reason);return;}
        viewing=true;preview->setSelectionRectangle({});preview->setImage(composed);view->setText(QObject::tr("Return to frozen display"));
    });
    QObject::connect(accept,&QPushButton::clicked,&dialog,[&]{
        QString reason;result=composeSelectedRegions(source,regions,reason);
        if(result.isNull()){QMessageBox::warning(&dialog,QObject::tr("Composition"),reason);return;}
        dialog.accept();
    });
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    refresh();if(dialog.exec()!=QDialog::Accepted)return {};
    if(selected)*selected=regions;return result;
}
bool waitCaptureDelay(QWidget* parent,int seconds) {
    if(seconds<=0)return true;
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Capture countdown"));
    auto* layout=new QVBoxLayout(&dialog);auto* label=new QLabel;layout->addWidget(label);
    auto* cancel=new QPushButton(QObject::tr("Cancel capture"));layout->addWidget(cancel);
    int remaining=seconds;
    label->setText(QObject::tr("Capturing in %1 seconds").arg(remaining));
    QTimer timer(&dialog);
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    QObject::connect(&timer,&QTimer::timeout,&dialog,[&]{if(--remaining<=0){dialog.accept();return;}label->setText(QObject::tr("Capturing in %1 seconds").arg(remaining));});
    timer.start(1000);
    return dialog.exec()==QDialog::Accepted;
}
#ifdef CAPSNAGIT_RECORDING
QImage chooseWindowSnapshot(QWidget* parent,int delay,QString& error) {
    error.clear();
    const auto windows=QWindowCapture::capturableWindows();
    if(windows.empty()){error=QObject::tr("No capturable windows were reported by this backend. Verify permission and supported media backend.");return {};}
    QStringList options;for(int i=0;i<windows.size();++i)options<<QObject::tr("%1 — %2").arg(i+1).arg(windows[i].description());
    bool ok=false;auto chosen=QInputDialog::getItem(parent,QObject::tr("Choose window"),QObject::tr("Capture one frame of selected window"),options,0,false,&ok);
    if(!ok)return {};
    const int index=options.indexOf(chosen);
    if(index<0||!windows[index].isValid()){error=QObject::tr("The selected window is no longer available.");return {};}
    if(!waitCaptureDelay(parent,delay))return {};
    if(!windows[index].isValid()){error=QObject::tr("The selected window closed before capture.");return {};}
    QDialog progress(parent);progress.setWindowTitle(QObject::tr("Window screenshot"));
    auto* layout=new QVBoxLayout(&progress);
    layout->addWidget(new QLabel(QObject::tr("Waiting for one window frame…")));
    auto* cancel=new QPushButton(QObject::tr("Cancel"));layout->addWidget(cancel);
    QWindowCapture capture;QMediaCaptureSession session;QVideoSink sink;
    QImage result;bool finished=false;
    capture.setWindow(windows[index]);session.setWindowCapture(&capture);session.setVideoSink(&sink);
    QObject::connect(cancel,&QPushButton::clicked,&progress,&QDialog::reject);
    QObject::connect(&capture,&QWindowCapture::errorOccurred,&progress,[&](QWindowCapture::Error,const QString& text){
        if(finished)return;finished=true;error=text.isEmpty()?QObject::tr("Window capture failed."):text;progress.reject();
    });
    QObject::connect(&sink,&QVideoSink::videoFrameChanged,&progress,[&](const QVideoFrame& frame){
        if(finished||!frame.isValid())return;
        if(!acceptableDimensions(frame.width(),frame.height())){finished=true;error=QObject::tr("Window frame exceeds image limits.");progress.reject();return;}
        const auto image=frame.toImage();if(image.isNull())return;
        finished=true;result=image;progress.accept();
    });
    QTimer::singleShot(10000,&progress,[&]{if(!finished){finished=true;error=QObject::tr("Timed out waiting for a window frame.");progress.reject();}});
    QTimer::singleShot(250,&progress,[&]{if(!finished)capture.start();});
    const auto status=progress.exec();finished=true;capture.stop();
    session.setVideoSink(nullptr);session.setWindowCapture(nullptr);
    if(status!=QDialog::Accepted)return {};
    result.setDevicePixelRatio(1);return result;
}
#endif
}
