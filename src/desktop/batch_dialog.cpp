#include "desktop/batch_dialog.hpp"
#include "desktop/batch_image.hpp"
#include <QColorDialog>
#include <QComboBox>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>
namespace capsnag {
void showBatchImageDialog(QWidget* parent){
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Batch images locally"));dialog.resize(780,640);
    auto* layout=new QVBoxLayout(&dialog);auto* explanation=new QLabel(QObject::tr("Choose local still images and an existing output directory. New numbered outputs only; existing files and originals are never intentionally replaced. PNG/WebP/TIFF can retain alpha; JPEG/BMP use white. No content is uploaded."));
    explanation->setWordWrap(true);layout->addWidget(explanation);
    auto* inputs=new QListWidget;inputs->setAccessibleName(QObject::tr("Selected source files"));inputs->setSelectionMode(QAbstractItemView::ExtendedSelection);layout->addWidget(inputs,1);
    auto* fileButtons=new QHBoxLayout;auto* add=new QPushButton(QObject::tr("Add images…"));auto* remove=new QPushButton(QObject::tr("Remove selected"));auto* clear=new QPushButton(QObject::tr("Clear list"));
    fileButtons->addWidget(add);fileButtons->addWidget(remove);fileButtons->addWidget(clear);fileButtons->addStretch();layout->addLayout(fileButtons);
    auto* options=new QFormLayout;auto* target=new QPushButton(QObject::tr("Choose destination…"));QString directory;options->addRow(QObject::tr("Output folder"),target);
    auto* format=new QComboBox;format->addItems(supportedBatchFormats());options->addRow(QObject::tr("Output format"),format);
    auto* prefix=new QLineEdit("CapSnagit-batch");prefix->setMaxLength(40);options->addRow(QObject::tr("Output prefix (letters, digits, - _)"),prefix);
    auto* size=new QSpinBox;size->setRange(0,32768);size->setSpecialValueText(QObject::tr("Keep size"));options->addRow(QObject::tr("Maximum long side (no upscale)"),size);
    auto* rotation=new QComboBox;for(int n:{0,90,180,270})rotation->addItem(QObject::tr("%1° clockwise").arg(n),n);options->addRow(QObject::tr("Rotate"),rotation);
    auto* gray=new QCheckBox(QObject::tr("Convert to grayscale"));options->addRow(gray);
    auto* quality=new QSpinBox;quality->setRange(1,100);quality->setValue(90);options->addRow(QObject::tr("Encoder quality (where applicable)"),quality);
    auto* border=new QSpinBox;border->setRange(0,64);options->addRow(QObject::tr("Opaque border width (pixels)"),border);
    auto* colorButton=new QPushButton(QObject::tr("Black"));QColor borderColor=Qt::black;options->addRow(QObject::tr("Border color"),colorButton);
    layout->addLayout(options);
    auto* run=new QPushButton(QObject::tr("Review and run…"));auto* close=new QPushButton(QObject::tr("Close"));auto* controls=new QHBoxLayout;controls->addStretch();controls->addWidget(run);controls->addWidget(close);layout->addLayout(controls);
    QObject::connect(add,&QPushButton::clicked,&dialog,[&]{
        const auto files=QFileDialog::getOpenFileNames(&dialog,QObject::tr("Select local still images"),{},QObject::tr("Images (*.png *.jpg *.jpeg *.bmp *.webp *.tif *.tiff)"));
        if(inputs->count()+files.size()>maxBatchItems){QMessageBox::warning(&dialog,QObject::tr("Batch limit"),QObject::tr("Select at most 64 files."));return;}
        inputs->addItems(files);
    });
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{for(auto* item:inputs->selectedItems())delete item;
    });
    QObject::connect(clear,&QPushButton::clicked,inputs,&QListWidget::clear);
    QObject::connect(target,&QPushButton::clicked,&dialog,[&]{auto path=QFileDialog::getExistingDirectory(&dialog,QObject::tr("Select existing local output folder"),directory);if(!path.isEmpty()){directory=path;target->setText(path);}});
    QObject::connect(colorButton,&QPushButton::clicked,&dialog,[&]{auto color=QColorDialog::getColor(borderColor,&dialog,QObject::tr("Opaque border color"));if(color.isValid()){borderColor=color;borderColor.setAlpha(255);colorButton->setText(color.name());}});
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);
    QObject::connect(run,&QPushButton::clicked,&dialog,[&]{
        BatchOptions o;o.format=format->currentText();o.prefix=prefix->text();o.maxSide=size->value();o.rotation=rotation->currentData().toInt();o.quality=quality->value();o.grayscale=gray->isChecked();o.border=border->value();o.borderColor=borderColor;
        QStringList files;for(int i=0;i<inputs->count();++i)files<<inputs->item(i)->text();
        std::vector<BatchItem> items;QString error;
        if(!prepareBatch(files,directory,o,items,error)){QMessageBox::warning(&dialog,QObject::tr("Batch settings"),error);return;}
        QDialog execution(&dialog);execution.setWindowTitle(QObject::tr("Review planned batch"));execution.resize(860,540);
        auto* column=new QVBoxLayout(&execution);auto* info=new QLabel(QObject::tr("Review each source → destination. Preflight errors will be skipped and reported. Processing can stop between files; a completed output stays saved."));info->setWordWrap(true);column->addWidget(info);
        auto* report=new QPlainTextEdit;report->setReadOnly(true);report->setAccessibleName(QObject::tr("Batch plan and results"));
        for(const auto& item:items){report->appendPlainText(item.source+"\n  → "+item.destination+(item.preflightError.isEmpty()?QString{}:"\n  SKIP: "+item.preflightError));}
        column->addWidget(report,1);auto* buttons=new QHBoxLayout;auto* start=new QPushButton(QObject::tr("Start batch"));auto* stop=new QPushButton(QObject::tr("Cancel"));buttons->addStretch();buttons->addWidget(start);buttons->addWidget(stop);column->addLayout(buttons);
        QTimer timer;timer.setSingleShot(true);std::size_t index=0;int success=0,failures=0;bool running=false;
        auto finish=[&](bool canceled){timer.stop();running=false;start->setEnabled(false);stop->setText(QObject::tr("Close"));
            info->setText(QObject::tr("%1 saved · %2 failed/skipped · %3 not processed%4").arg(success).arg(failures).arg(items.size()-index).arg(canceled?QObject::tr(" · stopped"):QString{}));};
        QObject::connect(&timer,&QTimer::timeout,&execution,[&]{
            if(!running||index>=items.size()){finish(false);return;}
            const auto& item=items[index];QString reason;
            if(runBatchItem(item,o,reason)){++success;report->appendPlainText(QObject::tr("SAVED: %1").arg(item.destination));}
            else{++failures;report->appendPlainText(QObject::tr("FAILED/SKIPPED: %1\n  %2").arg(item.source,reason));}
            ++index;info->setText(QObject::tr("Processed %1 of %2").arg(index).arg(items.size()));
            if(index>=items.size())finish(false);else timer.start(0);
        });
        QObject::connect(start,&QPushButton::clicked,&execution,[&]{running=true;start->setEnabled(false);stop->setText(QObject::tr("Stop after current file"));report->appendPlainText(QObject::tr("Results:"));timer.start(0);});
        QObject::connect(stop,&QPushButton::clicked,&execution,[&]{if(running)finish(true);else execution.reject();});
        execution.exec();timer.stop();
    });
    dialog.exec();
}
}
