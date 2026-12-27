#include "desktop/local_image_dialog.hpp"
#include "desktop/canvas.hpp"
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>
namespace capsnag {
bool reviewLocalImageOperation(QWidget* parent,const QImage& source,int remainingLayers,LocalImageResult& result){
    if(source.isNull())return false;
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Local image operations"));dialog.resize(1020,740);
    auto* layout=new QVBoxLayout(&dialog);auto* row=new QHBoxLayout;
    auto* operation=new QComboBox;operation->setAccessibleName(QObject::tr("Local image operation"));
    operation->addItems({QObject::tr("Remove connected background"),QObject::tr("Remove selected object"),QObject::tr("Move selected object"),QObject::tr("Simplify into editable rectangles")});
    auto* selectionMode=new QComboBox;selectionMode->setAccessibleName(QObject::tr("Canvas selection mode"));selectionMode->addItems({QObject::tr("Drag region"),QObject::tr("Click color seed")});
    row->addWidget(operation);row->addWidget(selectionMode);
    auto* tolerance=new QSpinBox;tolerance->setRange(0,64);tolerance->setValue(12);tolerance->setAccessibleName(QObject::tr("Color tolerance"));
    row->addWidget(new QLabel(QObject::tr("Tolerance")));row->addWidget(tolerance);row->addStretch();layout->addLayout(row);
    auto* help=new QLabel(QObject::tr("Choose a bounded region (up to 4 Mi pixels), then click a color seed inside it. Local color connectivity only; not AI or reliable reconstruction. Review preview before applying."));
    help->setWordWrap(true);layout->addWidget(help);
    auto* settings=new QHBoxLayout;
    auto* dx=new QSpinBox;dx->setRange(-source.width(),source.width());dx->setValue(10);dx->setAccessibleName(QObject::tr("Move offset X"));
    auto* dy=new QSpinBox;dy->setRange(-source.height(),source.height());dy->setValue(10);dy->setAccessibleName(QObject::tr("Move offset Y"));
    auto* repair=new QComboBox;repair->setAccessibleName(QObject::tr("Replacement pixels"));repair->addItems({QObject::tr("Transparent repair"),QObject::tr("Opaque repair color")});
    auto* colorButton=new QPushButton(QObject::tr("Choose opaque color…"));QColor background=Qt::white;
    auto* quantum=new QSpinBox;quantum->setRange(8,64);quantum->setValue(32);quantum->setAccessibleName(QObject::tr("Color quantization"));
    auto* minimum=new QSpinBox;minimum->setRange(4,100000);minimum->setValue(64);minimum->setAccessibleName(QObject::tr("Minimum candidate area"));
    auto* xLabel=new QLabel(QObject::tr("ΔX"));auto* yLabel=new QLabel(QObject::tr("ΔY"));auto* qLabel=new QLabel(QObject::tr("Color grouping"));auto* minLabel=new QLabel(QObject::tr("Min pixels"));
    for(auto* widget:std::initializer_list<QWidget*>{xLabel,dx,yLabel,dy,repair,colorButton,qLabel,quantum,minLabel,minimum})settings->addWidget(widget);
    settings->addStretch();layout->addLayout(settings);
    auto* content=new QHBoxLayout;auto* canvas=new Canvas;canvas->setImage(source);content->addWidget(canvas,1);
    auto* list=new QListWidget;list->setAccessibleName(QObject::tr("Detected rectangle candidates"));list->setMaximumWidth(310);content->addWidget(list);layout->addLayout(content,1);
    auto* status=new QLabel;status->setWordWrap(true);layout->addWidget(status);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Apply|QDialogButtonBox::Cancel);
    auto* showSource=new QPushButton(QObject::tr("Return to source selection"));auto* showMask=new QPushButton(QObject::tr("Review color mask"));auto* detect=new QPushButton(QObject::tr("Find rectangle candidates"));auto* preview=new QPushButton(QObject::tr("Preview result"));
    buttons->addButton(showSource,QDialogButtonBox::ActionRole);buttons->addButton(showMask,QDialogButtonBox::ActionRole);buttons->addButton(detect,QDialogButtonBox::ActionRole);buttons->addButton(preview,QDialogButtonBox::ActionRole);
    auto* accept=buttons->button(QDialogButtonBox::Apply);accept->setText(QObject::tr("Apply reviewed result"));accept->setEnabled(false);layout->addWidget(buttons);
    QRect region=source.rect();QPoint seed=region.topLeft();bool picking=true,refreshing=false;
    std::vector<GeometryCandidate> candidates;LocalImageResult pending;
    auto regionText=[&]{return QObject::tr("Region %1 × %2 px at %3,%4 · Seed %5,%6").arg(region.width()).arg(region.height()).arg(region.x()).arg(region.y()).arg(seed.x()).arg(seed.y());};
    auto invalidate=[&]{pending={};accept->setEnabled(false);};
    auto sourceView=[&]{invalidate();picking=true;canvas->setImage(source);canvas->setSelectionRectangle(region);status->setText(regionText());};
    auto clearCandidates=[&]{refreshing=true;candidates.clear();list->clear();refreshing=false;};
    auto inputsChanged=[&]{clearCandidates();sourceView();};
    auto configure=[&]{
        const int mode=operation->currentIndex();const bool moving=mode==2,simplify=mode==3;
        for(auto* item:std::initializer_list<QWidget*>{xLabel,dx,yLabel,dy})item->setVisible(moving);
        repair->setVisible(mode==1||moving);colorButton->setVisible(simplify||((mode==1||moving)&&repair->currentIndex()==1));
        for(auto* item:std::initializer_list<QWidget*>{qLabel,quantum,minLabel,minimum,list})item->setVisible(simplify);
        showMask->setVisible(!simplify);detect->setVisible(simplify);inputsChanged();
    };
    canvas->onSelection=[&](QPoint a,QPoint b){
        if(!picking){status->setText(QObject::tr("Return to source selection before choosing a new region or seed."));return;}
        if(selectionMode->currentIndex()==0){region=QRect(a,b).normalized();seed=region.topLeft();}
        else{if(!region.contains(a)){status->setText(QObject::tr("Seed must be inside the selected region."));return;}seed=a;}
        inputsChanged();if(selectionMode->currentIndex()==1)canvas->setSelectionRectangle(QRect(seed,QSize(1,1)));
    };
    QObject::connect(showSource,&QPushButton::clicked,&dialog,sourceView);
    QObject::connect(operation,&QComboBox::currentIndexChanged,&dialog,[&](int){configure();});
    QObject::connect(repair,&QComboBox::currentIndexChanged,&dialog,[&](int){configure();});
    for(auto* field:{tolerance,quantum,minimum})QObject::connect(field,&QSpinBox::valueChanged,&dialog,[&](int){inputsChanged();});
    for(auto* field:{dx,dy})QObject::connect(field,&QSpinBox::valueChanged,&dialog,[&](int){sourceView();});
    QObject::connect(colorButton,&QPushButton::clicked,&dialog,[&]{
        auto color=QColorDialog::getColor(background,&dialog,QObject::tr("Opaque replacement color"));
        if(color.isValid()){background=color;background.setAlpha(255);sourceView();}
    });
    QObject::connect(list,&QListWidget::itemChanged,&dialog,[&](QListWidgetItem*){if(!refreshing)sourceView();});
    QObject::connect(showMask,&QPushButton::clicked,&dialog,[&]{
        invalidate();QString error;PixelMask mask;
        if(!connectedColorMask(source,region,seed,tolerance->value(),mask,error)){status->setText(error);return;}
        const auto shown=maskPreview(source,mask,error);if(shown.isNull()){status->setText(error);return;}
        canvas->setImage(shown);picking=false;status->setText(QObject::tr("%1 connected pixels highlighted in pink (selection preview only).").arg(mask.count));
    });
    QObject::connect(detect,&QPushButton::clicked,&dialog,[&]{
        invalidate();clearCandidates();QString error;
        if(!simplifyCandidates(source,region,seed,tolerance->value(),quantum->value(),minimum->value(),candidates,error)){status->setText(error);return;}
        refreshing=true;
        for(const auto& c:candidates){
            auto* item=new QListWidgetItem(QObject::tr("%1 × %2 at %3,%4 · %5").arg(c.bounds.width()).arg(c.bounds.height()).arg(c.bounds.x()).arg(c.bounds.y()).arg(c.color.name()),list);
            item->setFlags(item->flags()|Qt::ItemIsUserCheckable);item->setCheckState(Qt::Checked);
        }
        refreshing=false;canvas->setImage(source);picking=true;canvas->setSelectionRectangle(region);
        status->setText(QObject::tr("%1 approximate connected-color rectangles. Uncheck unwanted candidates before preview.").arg(candidates.size()));
    });
    QObject::connect(preview,&QPushButton::clicked,&dialog,[&]{
        invalidate();const int mode=operation->currentIndex();QString error;QImage shown;
        if(mode==3){
            std::vector<GeometryCandidate> selected;
            for(int i=0;i<list->count();++i)if(list->item(i)->checkState()==Qt::Checked)selected.push_back(candidates[std::size_t(i)]);
            if(int(selected.size())+1>remainingLayers){status->setText(QObject::tr("Choose fewer candidates to stay within the 100-layer limit."));return;}
            pending.layers=simplificationLayers(region,background,selected,error);
            if(!pending.layers.empty())shown=renderAnnotations(source,pending.layers,error);
        }else{
            PixelMask mask;if(!connectedColorMask(source,region,seed,tolerance->value(),mask,error)){status->setText(error);return;}
            const QColor fill=mode==0||repair->currentIndex()==0?QColor(Qt::transparent):background;
            pending.raster=mode==2?moveMaskedPixels(source,mask,{dx->value(),dy->value()},fill,error):replaceMaskedPixels(source,mask,fill,error);
            shown=pending.raster;
        }
        if(shown.isNull()){invalidate();status->setText(error.isEmpty()?QObject::tr("Nothing to preview."):error);return;}
        canvas->setImage(shown);picking=false;accept->setEnabled(true);
        status->setText(mode==3?QObject::tr("Review simplified rectangles. Original pixels and hidden details remain in editable project; not secure redaction."):
            QObject::tr("Review result. Transparent pixels use the canvas background; repair is a flat color, not recovered content. Undo and original remain available within document limits."));
    });
    QObject::connect(accept,&QPushButton::clicked,&dialog,[&]{if(!pending.raster.isNull()||!pending.layers.empty())dialog.accept();});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    configure();if(dialog.exec()!=QDialog::Accepted)return false;result=std::move(pending);return true;
}
}
