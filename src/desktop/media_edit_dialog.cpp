#include "desktop/media_edit_dialog.hpp"
#include "desktop/media_edit.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QEventLoop>
#include <QFileDialog>
#include <QFile>
#include <QPixmap>
#include <QSize>
#include <utility>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QVBoxLayout>
#include <cmath>
namespace capsnag {
void showMediaEditor(QWidget* parent){
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Local video editor"));dialog.resize(780,620);
    auto* layout=new QVBoxLayout(&dialog);
    auto* intro=new QLabel(QObject::tr("Create a separate local output from selected media. Originals are never changed. Use a trusted, separately installed FFmpeg and FFprobe pair (H.264/AAC, GIF and PNG encoders); no tools are downloaded."));
    intro->setWordWrap(true);layout->addWidget(intro);
    auto* form=new QFormLayout;layout->addLayout(form);
    auto* ff=new QLineEdit(QStandardPaths::findExecutable("ffmpeg"));ff->setReadOnly(true);
    auto* fp=new QLineEdit(QStandardPaths::findExecutable("ffprobe"));fp->setReadOnly(true);
    auto toolRow=[&](QLineEdit* field,const QString& title){
        auto* row=new QWidget;auto* l=new QHBoxLayout(row);l->setContentsMargins(0,0,0,0);l->addWidget(field,1);
        auto* browse=new QPushButton(QObject::tr("Choose…"));l->addWidget(browse);
        QObject::connect(browse,&QPushButton::clicked,&dialog,[&,field,title]{
            const auto p=QFileDialog::getOpenFileName(&dialog,title,field->text());if(!p.isEmpty())field->setText(p);
        });return row;
    };
    form->addRow(QObject::tr("Encoder"),toolRow(ff,QObject::tr("Choose trusted FFmpeg")));
    form->addRow(QObject::tr("Probe"),toolRow(fp,QObject::tr("Choose trusted FFprobe")));
    auto* operation=new QComboBox;
    for(auto item:{std::pair<MediaOperation,const char*>{MediaOperation::Trim,"Keep range (trim)"},{MediaOperation::Remove,"Remove range"},
                   {MediaOperation::Combine,"Join clips in order"},{MediaOperation::Gif,"Animated GIF"},{MediaOperation::Still,"Extract still frame"},
                   {MediaOperation::NoiseReduce,"Reduce audio background noise"},{MediaOperation::Slideshow,"Video from stills + optional narration"}})
        operation->addItem(QObject::tr(item.second),int(item.first));
    form->addRow(QObject::tr("Operation"),operation);
    auto* files=new QListWidget;files->setSelectionMode(QAbstractItemView::SingleSelection);files->setAccessibleName(QObject::tr("Ordered media inputs"));
    layout->addWidget(files,1);
    auto* buttons=new QHBoxLayout;layout->addLayout(buttons);
    auto* add=new QPushButton(QObject::tr("Add files…"));auto* remove=new QPushButton(QObject::tr("Remove"));auto* up=new QPushButton(QObject::tr("Move up"));auto* down=new QPushButton(QObject::tr("Move down"));auto* inspect=new QPushButton(QObject::tr("Inspect selected clip"));
    for(auto* b:{add,remove,up,down,inspect})buttons->addWidget(b);
    auto* options=new QFormLayout;layout->addLayout(options);
    auto spin=[](double val,double min,double max){auto* s=new QDoubleSpinBox;s->setDecimals(3);s->setRange(min,max);s->setValue(val);s->setSuffix(QObject::tr(" s"));return s;};
    auto* start=spin(0,0,3600);auto* end=spin(5,0,3600);auto* slides=spin(3,0.5,60);
    options->addRow(QObject::tr("Range start / still timestamp"),start);options->addRow(QObject::tr("Range end"),end);options->addRow(QObject::tr("Seconds per still"),slides);
    auto* resolution=new QComboBox;resolution->addItem("1280 × 720",QSize(1280,720));resolution->addItem("1920 × 1080",QSize(1920,1080));resolution->addItem("640 × 360",QSize(640,360));
    auto* fps=new QComboBox;for(int n:{15,24,30})fps->addItem(QString::number(n),n);fps->setCurrentIndex(2);
    options->addRow(QObject::tr("MP4 resolution"),resolution);options->addRow(QObject::tr("MP4 frames per second"),fps);
    auto* gifSize=new QComboBox;for(int n:{320,480,640})gifSize->addItem(QString::number(n),n);gifSize->setCurrentIndex(1);
    auto* gifFps=new QComboBox;for(int n:{8,12,15})gifFps->addItem(QString::number(n),n);gifFps->setCurrentIndex(1);
    options->addRow(QObject::tr("GIF maximum dimension"),gifSize);options->addRow(QObject::tr("GIF frames per second"),gifFps);
    auto* sound=new QCheckBox(QObject::tr("Keep audio (insert silence for clips without audio)"));sound->setChecked(true);options->addRow(sound);
    auto* narration=new QLineEdit;narration->setReadOnly(true);
    auto* narrationRow=new QWidget;auto* nr=new QHBoxLayout(narrationRow);nr->setContentsMargins(0,0,0,0);nr->addWidget(narration,1);
    auto* chooseNarration=new QPushButton(QObject::tr("Choose audio…"));auto* clearNarration=new QPushButton(QObject::tr("Clear"));nr->addWidget(chooseNarration);nr->addWidget(clearNarration);options->addRow(QObject::tr("Optional narration file"),narrationRow);
    auto* status=new QLabel(QObject::tr("Choose an operation and local files."));status->setWordWrap(true);layout->addWidget(status);
    auto* actions=new QHBoxLayout;layout->addLayout(actions);
    auto* preview=new QPushButton(QObject::tr("Preview frame…"));auto* exportButton=new QPushButton(QObject::tr("Export new file…"));auto* close=new QPushButton(QObject::tr("Close"));
    actions->addWidget(preview);actions->addStretch();actions->addWidget(exportButton);actions->addWidget(close);
    auto current=[&]{return MediaOperation(operation->currentData().toInt());};
    auto refresh=[&]{
        auto op=current();const bool slideshow=op==MediaOperation::Slideshow;
        const bool range=op==MediaOperation::Trim||op==MediaOperation::Remove||op==MediaOperation::Gif;
        start->setEnabled(range||op==MediaOperation::Still);end->setEnabled(range);slides->setEnabled(slideshow);
        narrationRow->setEnabled(slideshow);gifSize->setEnabled(op==MediaOperation::Gif);gifFps->setEnabled(op==MediaOperation::Gif);
        resolution->setEnabled(op!=MediaOperation::Still&&op!=MediaOperation::Gif);fps->setEnabled(resolution->isEnabled());
        sound->setEnabled(op!=MediaOperation::Still&&op!=MediaOperation::Gif&&op!=MediaOperation::NoiseReduce);
        if(op==MediaOperation::NoiseReduce)sound->setChecked(true);
        const bool selected=files->currentRow()>=0;inspect->setEnabled(selected&&!slideshow);preview->setEnabled(selected&&!slideshow);
        remove->setEnabled(selected);up->setEnabled(selected&&files->currentRow()>0);down->setEnabled(selected&&files->currentRow()<files->count()-1);
        exportButton->setEnabled(files->count()>0);
    };
    QObject::connect(operation,&QComboBox::currentIndexChanged,&dialog,[&]{refresh();});
    QObject::connect(files,&QListWidget::currentRowChanged,&dialog,[&]{refresh();});
    QObject::connect(add,&QPushButton::clicked,&dialog,[&]{
        const bool slideshow=current()==MediaOperation::Slideshow;
        const auto paths=QFileDialog::getOpenFileNames(&dialog,QObject::tr("Select local media"),{},slideshow?
            QObject::tr("Still images (*.png *.jpg *.jpeg *.bmp *.webp *.tiff *.tif)"):QObject::tr("Video files (*.mp4 *.mov *.m4v *.mkv *.webm)"));
        if(paths.size()+files->count()>int(maxMediaInputs)){QMessageBox::warning(&dialog,QObject::tr("Media inputs"),QObject::tr("Choose no more than 12 inputs."));return;}
        for(const auto& p:paths){auto* item=new QListWidgetItem(QFileInfo(p).fileName(),files);item->setData(Qt::UserRole,p);item->setToolTip(p);}
        if(files->count())files->setCurrentRow(files->count()-1);refresh();
    });
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{delete files->takeItem(files->currentRow());refresh();});
    auto move=[&](int delta){const int old=files->currentRow(),next=old+delta;if(old<0||next<0||next>=files->count())return;auto* item=files->takeItem(old);files->insertItem(next,item);files->setCurrentRow(next);refresh();};
    QObject::connect(up,&QPushButton::clicked,&dialog,[&]{move(-1);});QObject::connect(down,&QPushButton::clicked,&dialog,[&]{move(1);});
    QObject::connect(chooseNarration,&QPushButton::clicked,&dialog,[&]{const auto p=QFileDialog::getOpenFileName(&dialog,QObject::tr("Select previously recorded narration"),{},QObject::tr("Audio files (*.wav *.mp3 *.m4a *.flac *.ogg *.opus)"));if(!p.isEmpty())narration->setText(p);});
    QObject::connect(clearNarration,&QPushButton::clicked,narration,&QLineEdit::clear);
    MediaTools trusted;
    auto tools=[&](MediaTools& out){
        out={ff->text(),fp->text()};QString error;if(!validateMediaTools(out,error)){QMessageBox::warning(&dialog,QObject::tr("Media tool"),error);return false;}
        if(out.encoder!=trusted.encoder||out.probe!=trusted.probe){
            if(QMessageBox::question(&dialog,QObject::tr("Confirm local media tools"),QObject::tr("Use these existing executables? Select only trusted installations. No network or arbitrary command arguments are supplied.\n\n%1\n%2").arg(out.encoder,out.probe),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return false;
            trusted=out;
        }return true;
    };
    auto busy=[&](const QString& title,auto task){
        QProgressDialog progress(title,QObject::tr("Cancel"),0,0,&dialog);progress.setWindowModality(Qt::ApplicationModal);progress.setMinimumDuration(0);progress.show();
        const auto pulse=[&]{QApplication::processEvents(QEventLoop::AllEvents,20);return !progress.wasCanceled();};
        const auto result=task(pulse);progress.close();return result;
    };
    auto selectedPath=[&]{const auto* item=files->currentItem();return item?item->data(Qt::UserRole).toString():QString{};};
    QObject::connect(inspect,&QPushButton::clicked,&dialog,[&]{
        MediaTools t;if(!tools(t))return;MediaDetails details;QString error;const auto path=selectedPath();
        if(busy(QObject::tr("Inspecting local clip…"),[&](const MediaPulse& pulse){return inspectLocalMedia(t,path,false,details,error,pulse);})){
            const auto& i=details.input;end->setValue(i.durationMs/1000.0);start->setValue(0);
            status->setText(QObject::tr("%1 × %2, %3 s, %4, %5").arg(i.width).arg(i.height).arg(i.durationMs/1000.0,0,'f',3).arg(details.videoCodec,i.audio?details.audioCodec:QObject::tr("no audio")));
        }else status->setText(error);
    });
    auto selection=[&]{
        MediaSelection sel;auto& settings=sel.settings;settings.operation=current();
        settings.beginMs=std::llround(start->value()*1000);settings.endMs=std::llround(end->value()*1000);settings.slideMs=std::llround(slides->value()*1000);
        const auto size=resolution->currentData().toSize();settings.width=size.width();settings.height=size.height();settings.fps=fps->currentData().toInt();settings.gifSize=gifSize->currentData().toInt();settings.gifFps=gifFps->currentData().toInt();settings.keepAudio=sound->isChecked();
        for(int i=0;i<files->count();++i)sel.files.push_back(files->item(i)->data(Qt::UserRole).toString());
        if(settings.operation==MediaOperation::Slideshow)sel.narration=narration->text();return sel;
    };
    QObject::connect(preview,&QPushButton::clicked,&dialog,[&]{
        MediaTools t;if(!tools(t))return;QTemporaryDir temp;if(!temp.isValid()){status->setText(QObject::tr("Could not create private frame preview."));return;}
#ifndef Q_OS_WIN
        if(!QFile::setPermissions(temp.path(),QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner)){status->setText(QObject::tr("Could not restrict preview directory."));return;}
#endif
        auto sel=selection();sel.files={selectedPath()};sel.narration.clear();sel.settings.operation=MediaOperation::Still;
        const auto path=temp.filePath("preview.png");QString error;
        if(!busy(QObject::tr("Decoding local preview frame…"),[&](const MediaPulse& pulse){return exportLocalMedia(t,sel,path,error,pulse);})){status->setText(error);return;}
        QDialog sheet(&dialog);sheet.setWindowTitle(QObject::tr("Decoded frame preview"));auto* box=new QVBoxLayout(&sheet);auto* pic=new QLabel;
        const QPixmap image(path);pic->setPixmap(image.scaled(QSize(740,500),Qt::KeepAspectRatio,Qt::SmoothTransformation));box->addWidget(pic);
        auto* done=new QPushButton(QObject::tr("Close"));box->addWidget(done);QObject::connect(done,&QPushButton::clicked,&sheet,&QDialog::accept);sheet.exec();
    });
    QObject::connect(exportButton,&QPushButton::clicked,&dialog,[&]{
        MediaTools t;if(!tools(t))return;auto sel=selection();
        const auto ext=sel.settings.operation==MediaOperation::Gif?QStringLiteral("gif"):sel.settings.operation==MediaOperation::Still?QStringLiteral("png"):QStringLiteral("mp4");
        auto path=QFileDialog::getSaveFileName(&dialog,QObject::tr("Export a new local file"),{},QStringLiteral("%1 (*.%1)").arg(ext),nullptr,QFileDialog::DontConfirmOverwrite);
        if(path.isEmpty())return;if(QFileInfo(path).suffix().isEmpty())path+="."+ext;
        QString error;
        if(busy(QObject::tr("Processing locally…"),[&](const MediaPulse& pulse){return exportLocalMedia(t,sel,path,error,pulse);})){
            status->setText(QObject::tr("Export verified: %1").arg(QFileInfo(path).fileName()));
            if(QMessageBox::question(&dialog,QObject::tr("Review exported media"),QObject::tr("A new local file was created. Open it in the operating system's associated application for playback or visual review?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes)
                if(!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))status->setText(QObject::tr("Export saved; no associated viewer opened."));
        }else{status->setText(error);QMessageBox::warning(&dialog,QObject::tr("Media export not completed"),error);}
    });
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);refresh();dialog.exec();
}
}
