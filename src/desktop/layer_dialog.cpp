#include "desktop/layer_dialog.hpp"
#include "desktop/image_document.hpp"
#include "desktop/canvas.hpp"
#include <QCheckBox>
#include <QColorDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <utility>
namespace capsnag {
namespace {
bool editLayer(QWidget* parent,Annotation& layer,QSize size){
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Annotation properties"));
    auto* layout=new QFormLayout(&dialog);
    layout->addRow(QObject::tr("Tool"),new QLabel(annotationName(layer.tool)));
    auto spin=[&](const QString& label,int max,int value,int min=0){
        auto* box=new QSpinBox(&dialog);box->setRange(min,max);box->setValue(value);box->setAccessibleName(label);layout->addRow(label,box);return box;
    };
    auto* x1=spin(QObject::tr("Start X (px)"),size.width()-1,layer.from.x());
    auto* y1=spin(QObject::tr("Start Y (px)"),size.height()-1,layer.from.y());
    auto* x2=spin(QObject::tr("End X (px)"),size.width()-1,layer.to.x());
    auto* y2=spin(QObject::tr("End Y (px)"),size.height()-1,layer.to.y());
    auto* width=spin(QObject::tr("Stroke / effect size"),128,layer.thickness,1);
    auto color=layer.color;auto* colorButton=new QPushButton(color.name(QColor::HexArgb));
    layout->addRow(QObject::tr("Color"),colorButton);
    const bool customStamp=layer.tool==EditTool::Stamp&&layer.text=="custom";
    if(layer.tool==EditTool::Stamp)layout->addRow(QObject::tr("Symbol"),new QLabel(layer.text));
    colorButton->setEnabled(!customStamp&&!isPrivacyTool(layer.tool)&&layer.tool!=EditTool::Spotlight);
    width->setEnabled(!customStamp&&layer.tool!=EditTool::Highlight&&layer.tool!=EditTool::Redact&&layer.tool!=EditTool::FilledRectangle);
    QObject::connect(colorButton,&QPushButton::clicked,&dialog,[&]{
        const auto choice=QColorDialog::getColor(color,&dialog,QObject::tr("Annotation color"),layer.tool==EditTool::TextPatch?QColorDialog::ColorDialogOptions{}:QColorDialog::ColorDialogOptions(QColorDialog::ShowAlphaChannel));
        if(choice.isValid()){color=choice;colorButton->setText(choice.name(QColor::HexArgb));}
    });
    auto* text=new QLineEdit(layer.text);text->setMaxLength(maxAnnotationText);
    if(layer.tool==EditTool::Text||layer.tool==EditTool::Callout||layer.tool==EditTool::Step||layer.tool==EditTool::TextPatch){
        layout->addRow(layer.tool==EditTool::Step?QObject::tr("Step number (1–999)"):QObject::tr("Text"),text);
    }else{text->setParent(&dialog);text->hide();}
    if(layer.tool==EditTool::Text||layer.tool==EditTool::Step||isStrokeTool(layer.tool)){
        x2->setEnabled(false);y2->setEnabled(false);
    }
    auto* visible=new QCheckBox(QObject::tr("Visible"));visible->setChecked(layer.visible);layout->addRow(visible);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addRow(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        auto candidate=layer;candidate.from=QPoint(x1->value(),y1->value());
        if(isStrokeTool(layer.tool)){
            const QPoint delta=candidate.from-layer.from;
            candidate.to=layer.to+delta;for(auto& point:candidate.points)point+=delta;
        }else candidate.to=(layer.tool==EditTool::Text||layer.tool==EditTool::Step)?candidate.from:QPoint(x2->value(),y2->value());
        candidate.thickness=width->value();candidate.color=color;candidate.text=text->text();candidate.visible=visible->isChecked();
        QString error;if(!validAnnotation(candidate,size,error)){QMessageBox::warning(&dialog,QObject::tr("Annotation"),error);return;}
        layer=std::move(candidate);dialog.accept();
    });
    return dialog.exec()==QDialog::Accepted;
}
}
bool manageAnnotations(QWidget* parent,ImageDocument& document){
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Editable annotations"));dialog.resize(950,600);
    auto* outer=new QVBoxLayout(&dialog);
    auto* info=new QLabel(QObject::tr("Layers are ordered bottom to top. Properties, order and visibility can be changed independently. Hidden covers do not conceal source pixels."));
    info->setWordWrap(true);outer->addWidget(info);
    auto* row=new QHBoxLayout;outer->addLayout(row,1);
    auto* preview=new Canvas(&dialog);row->addWidget(preview,3);
    auto* panel=new QVBoxLayout;row->addLayout(panel,2);
    auto* list=new QListWidget;list->setAccessibleName(QObject::tr("Annotation layers"));panel->addWidget(list,1);
    auto* properties=new QPushButton(QObject::tr("Edit properties…"));auto* higher=new QPushButton(QObject::tr("Raise layer"));
    auto* lower=new QPushButton(QObject::tr("Lower layer"));auto* visibility=new QPushButton(QObject::tr("Toggle visibility"));
    auto* remove=new QPushButton(QObject::tr("Delete layer"));
    for(auto* b:{properties,higher,lower,visibility,remove})panel->addWidget(b);
    auto* close=new QPushButton(QObject::tr("Done"));outer->addWidget(close);
    bool changed=false;
    auto updateButtons=[&]{
        const int index=list->currentRow(),count=int(document.annotations().size());const bool valid=index>=0&&index<count;
        for(auto* b:{properties,visibility,remove})b->setEnabled(valid);
        higher->setEnabled(valid&&index+1<count);lower->setEnabled(valid&&index>0);
        if(valid)visibility->setText(document.annotations()[std::size_t(index)].visible?QObject::tr("Hide layer"):QObject::tr("Show layer"));
        else visibility->setText(QObject::tr("Toggle visibility"));
    };
    auto refresh=[&](int select){
        list->clear();int i=0;
        for(const auto& a:document.annotations()){
            list->addItem(QObject::tr("%1. %2%3").arg(++i).arg(annotationName(a.tool)).arg(a.visible?QString{}:QObject::tr(" (hidden)")));
        }
        if(select>=0&&select<list->count())list->setCurrentRow(select);
        else if(list->count()>0)list->setCurrentRow(list->count()-1);
        preview->setImage(document.image());updateButtons();
    };
    auto result=[&](bool ok,const QString& error,int selected){if(ok){changed=true;refresh(selected);}else QMessageBox::warning(&dialog,QObject::tr("Annotation"),error);};
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,[&](int){updateButtons();});
    QObject::connect(properties,&QPushButton::clicked,&dialog,[&]{
        const int i=list->currentRow();if(i<0)return;auto a=document.annotations()[std::size_t(i)];
        if(!editLayer(&dialog,a,document.base().size()))return;
        QString error;bool ok=document.updateAnnotation(i,std::move(a),error);result(ok,error,i);
    });
    QObject::connect(higher,&QPushButton::clicked,&dialog,[&]{const int i=list->currentRow();QString error;bool ok=document.moveAnnotation(i,i+1,error);result(ok,error,i+1);});
    QObject::connect(lower,&QPushButton::clicked,&dialog,[&]{const int i=list->currentRow();QString error;bool ok=document.moveAnnotation(i,i-1,error);result(ok,error,i-1);});
    QObject::connect(visibility,&QPushButton::clicked,&dialog,[&]{
        const int i=list->currentRow();if(i<0)return;auto a=document.annotations()[std::size_t(i)];a.visible=!a.visible;
        QString error;bool ok=document.updateAnnotation(i,std::move(a),error);result(ok,error,i);
    });
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{const int i=list->currentRow();QString error;bool ok=document.removeAnnotation(i,error);result(ok,error,i);});
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
    refresh(-1);dialog.exec();return changed;
}
}
