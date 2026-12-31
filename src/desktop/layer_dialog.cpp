#include "desktop/layer_dialog.hpp"
#include "desktop/image_document.hpp"
#include "desktop/canvas.hpp"
#include "desktop/editor_tools.hpp"
#include <QAbstractItemView>
#include <QInputDialog>
#include <algorithm>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFontComboBox>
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
    QComboBox* lineStyle=nullptr;
    if(layer.tool==EditTool::Arrow||layer.tool==EditTool::Line||usesLineStyleSchema(layer.tool)){
        lineStyle=new QComboBox(&dialog);
        lineStyle->setAccessibleName(QObject::tr("Line or arrow style"));
        lineStyle->addItem(QObject::tr("Solid line"),int(EditTool::Line));
        lineStyle->addItem(QObject::tr("Dashed line"),int(EditTool::DashedLine));
        lineStyle->addItem(QObject::tr("Filled arrow"),int(EditTool::Arrow));
        lineStyle->addItem(QObject::tr("Open arrow"),int(EditTool::ArrowOpen));
        lineStyle->addItem(QObject::tr("Double-ended arrow"),int(EditTool::ArrowDouble));
        lineStyle->setCurrentIndex(lineStyle->findData(int(layer.tool)));
        layout->addRow(QObject::tr("Tool"),lineStyle);
    }else layout->addRow(QObject::tr("Tool"),new QLabel(annotationName(layer.tool)));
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
    QFontComboBox* font=nullptr;QComboBox* alignment=nullptr;QCheckBox* bold=nullptr;QCheckBox* italic=nullptr;QCheckBox* underline=nullptr;
    if(usesTextStyleSchema(layer.tool)){
        font=new QFontComboBox(&dialog);font->setAccessibleName(QObject::tr("Annotation font family"));
        if(!layer.fontFamily.isEmpty())font->setCurrentFont(QFont(layer.fontFamily));
        layout->addRow(QObject::tr("Font family"),font);
        alignment=new QComboBox(&dialog);alignment->setAccessibleName(QObject::tr("Text alignment"));
        alignment->addItem(QObject::tr("Left"),0);alignment->addItem(QObject::tr("Center"),1);alignment->addItem(QObject::tr("Right"),2);
        alignment->setCurrentIndex(layer.textAlignment);layout->addRow(QObject::tr("Alignment"),alignment);
        bold=new QCheckBox(QObject::tr("Bold"));bold->setChecked(layer.tool==EditTool::TextPatch?(layer.bold&&!layer.fontFamily.isEmpty()):layer.bold);layout->addRow(bold);
        italic=new QCheckBox(QObject::tr("Italic"));italic->setChecked(layer.italic);layout->addRow(italic);
        underline=new QCheckBox(QObject::tr("Underline"));underline->setChecked(layer.underline);layout->addRow(underline);
    }
    if(layer.tool==EditTool::Text||layer.tool==EditTool::Step||isStrokeTool(layer.tool)||isPolygonTool(layer.tool)){
        x2->setEnabled(false);y2->setEnabled(false);
    }
    auto* visible=new QCheckBox(QObject::tr("Visible"));visible->setChecked(layer.visible);layout->addRow(visible);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addRow(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        auto candidate=layer;candidate.from=QPoint(x1->value(),y1->value());
        if(lineStyle)candidate.tool=static_cast<EditTool>(lineStyle->currentData().toInt());
        if(isStrokeTool(layer.tool)||isPolygonTool(layer.tool)){
            const QPoint delta=candidate.from-layer.from;
            candidate.to=layer.to+delta;for(auto& point:candidate.points)point+=delta;
        }else candidate.to=(layer.tool==EditTool::Text||layer.tool==EditTool::Step)?candidate.from:QPoint(x2->value(),y2->value());
        candidate.thickness=width->value();candidate.color=color;candidate.text=text->text();candidate.visible=visible->isChecked();
        if(font)candidate.fontFamily=font->currentFont().family();
        if(alignment)candidate.textAlignment=alignment->currentData().toInt();
        if(bold)candidate.bold=bold->isChecked();
        if(italic)candidate.italic=italic->isChecked();
        if(underline)candidate.underline=underline->isChecked();
        QString error;if(!validAnnotation(candidate,size,error)){QMessageBox::warning(&dialog,QObject::tr("Annotation"),error);return;}
        layer=std::move(candidate);dialog.accept();
    });
    return dialog.exec()==QDialog::Accepted;
}
}
bool manageAnnotations(QWidget* parent,ImageDocument& document){
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Editable annotations"));dialog.resize(950,660);
    auto* outer=new QVBoxLayout(&dialog);
    auto* info=new QLabel(QObject::tr("Layers are ordered bottom to top. Select several rows with Shift/Ctrl (Command on macOS) to move or align their anchors together. Hidden layers, privacy effects and text patches require individual review."));
    info->setWordWrap(true);outer->addWidget(info);
    auto* row=new QHBoxLayout;outer->addLayout(row,1);
    auto* preview=new Canvas(&dialog);row->addWidget(preview,3);
    auto* panel=new QVBoxLayout;row->addLayout(panel,2);
    auto* list=new QListWidget;list->setAccessibleName(QObject::tr("Annotation layers"));list->setSelectionMode(QAbstractItemView::ExtendedSelection);panel->addWidget(list,1);
    auto* properties=new QPushButton(QObject::tr("Edit properties…"));auto* higher=new QPushButton(QObject::tr("Raise layer"));
    auto* lower=new QPushButton(QObject::tr("Lower layer"));auto* visibility=new QPushButton(QObject::tr("Toggle visibility"));
    auto* remove=new QPushButton(QObject::tr("Delete layer"));
    auto* groupMove=new QPushButton(QObject::tr("Move selected layers…"));
    auto* groupAlign=new QPushButton(QObject::tr("Align selected anchors…"));
    for(auto* b:{properties,higher,lower,visibility,remove,groupMove,groupAlign})panel->addWidget(b);
    auto* close=new QPushButton(QObject::tr("Done"));outer->addWidget(close);
    bool changed=false;
    auto selected=[&]{
        std::vector<int> indices;for(auto* item:list->selectedItems())indices.push_back(list->row(item));
        std::sort(indices.begin(),indices.end());return indices;
    };
    auto single=[&]{const auto indices=selected();return indices.size()==1?indices[0]:-1;};
    auto updateButtons=[&]{
        const auto indices=selected();const int index=single(),count=int(document.annotations().size());
        const bool valid=index>=0&&index<count;
        for(auto* b:{properties,visibility,remove})b->setEnabled(valid);
        higher->setEnabled(valid&&index+1<count);lower->setEnabled(valid&&index>0);
        if(valid)visibility->setText(document.annotations()[std::size_t(index)].visible?QObject::tr("Hide layer"):QObject::tr("Show layer"));
        else visibility->setText(QObject::tr("Toggle visibility"));
        bool group=indices.size()>=2;QRect bounds;
        for(int i:indices){
            if(i<0||i>=count){group=false;continue;}
            const auto& a=document.annotations()[std::size_t(i)];
            if(!a.visible||isPrivacyTool(a.tool)||a.tool==EditTool::TextPatch)group=false;
            const auto b=annotationAnchors(a);bounds=bounds.isNull()?b:bounds.united(b);
        }
        groupMove->setEnabled(group);groupAlign->setEnabled(group);
        preview->setSelectionRectangle(indices.size()>=2?bounds:QRect{});
    };
    auto refresh=[&](const std::vector<int>& selection){
        list->clear();int i=0;
        for(const auto& a:document.annotations()){
            list->addItem(QObject::tr("%1. %2%3").arg(++i).arg(annotationName(a.tool)).arg(a.visible?QString{}:QObject::tr(" (hidden)")));
        }
        if(!selection.empty()){
            for(int index:selection)if(index>=0&&index<list->count())list->item(index)->setSelected(true);
        }else if(list->count()>0)list->setCurrentRow(list->count()-1);
        preview->setImage(document.image());updateButtons();
    };
    auto result=[&](bool ok,const QString& error,const std::vector<int>& selection){
        if(ok){changed=true;refresh(selection);}else QMessageBox::warning(&dialog,QObject::tr("Annotation"),error);
    };
    QObject::connect(list,&QListWidget::itemSelectionChanged,&dialog,updateButtons);
    QObject::connect(properties,&QPushButton::clicked,&dialog,[&]{
        const int i=single();if(i<0)return;auto a=document.annotations()[std::size_t(i)];
        if(!editLayer(&dialog,a,document.base().size()))return;
        QString error;bool ok=document.updateAnnotation(i,std::move(a),error);result(ok,error,{i});
    });
    QObject::connect(higher,&QPushButton::clicked,&dialog,[&]{const int i=single();if(i<0)return;QString error;bool ok=document.moveAnnotation(i,i+1,error);result(ok,error,{i+1});});
    QObject::connect(lower,&QPushButton::clicked,&dialog,[&]{const int i=single();if(i<0)return;QString error;bool ok=document.moveAnnotation(i,i-1,error);result(ok,error,{i-1});});
    QObject::connect(visibility,&QPushButton::clicked,&dialog,[&]{
        const int i=single();if(i<0)return;auto a=document.annotations()[std::size_t(i)];a.visible=!a.visible;
        QString error;bool ok=document.updateAnnotation(i,std::move(a),error);result(ok,error,{i});
    });
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{const int i=single();if(i<0)return;QString error;bool ok=document.removeAnnotation(i,error);result(ok,error,{std::min(i,int(document.annotations().size())-1)});});
    QObject::connect(groupMove,&QPushButton::clicked,&dialog,[&]{
        const auto selection=selected();if(selection.size()<2)return;bool ok=false;
        const int dx=QInputDialog::getInt(&dialog,QObject::tr("Move selected layers"),QObject::tr("Horizontal offset in pixels"),0,-maxImageSide,maxImageSide,1,&ok);if(!ok)return;
        const int dy=QInputDialog::getInt(&dialog,QObject::tr("Move selected layers"),QObject::tr("Vertical offset in pixels"),0,-maxImageSide,maxImageSide,1,&ok);if(!ok)return;
        const QStringList choices={QObject::tr("Off"),QStringLiteral("8"),QStringLiteral("16")};
        const auto choice=QInputDialog::getItem(&dialog,QObject::tr("Move selected layers"),QObject::tr("Snap group top-left anchor to grid"),choices,0,false,&ok);if(!ok)return;
        QString error;const bool moved=document.translateAnnotations(selection,{dx,dy},choice.toInt(),error);result(moved,error,selection);
    });
    QObject::connect(groupAlign,&QPushButton::clicked,&dialog,[&]{
        const auto selection=selected();if(selection.size()<2)return;bool ok=false;
        const QStringList choices={QObject::tr("Left"),QObject::tr("Horizontal center"),QObject::tr("Right"),QObject::tr("Top"),QObject::tr("Vertical center"),QObject::tr("Bottom")};
        const auto choice=QInputDialog::getItem(&dialog,QObject::tr("Align selected anchors"),QObject::tr("Align to selected group bounds"),choices,0,false,&ok);
        if(!ok)return;
        const int index=int(choices.indexOf(choice));if(index<0)return;
        const LayerAlign alignments[]={LayerAlign::Left,LayerAlign::HorizontalCenter,LayerAlign::Right,LayerAlign::Top,LayerAlign::VerticalCenter,LayerAlign::Bottom};
        QString error;const bool aligned=document.alignAnnotations(selection,alignments[index],error);result(aligned,error,selection);
    });
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
    refresh({});dialog.exec();return changed;
}
}
