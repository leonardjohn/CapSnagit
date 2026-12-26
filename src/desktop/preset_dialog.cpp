#include "desktop/preset_dialog.hpp"
#include "core/workspace.hpp"
#include <QComboBox>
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
#include <QStringList>
#include <algorithm>
#include <utility>
namespace capsnag {
namespace {
bool editOne(QWidget* parent,CapturePreset& p){
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Capture preset"));
    auto* form=new QFormLayout(&dialog);
    auto* name=new QLineEdit(p.name);name->setMaxLength(64);form->addRow(QObject::tr("Name"),name);
    auto* kind=new QComboBox;const auto kinds={PresetKind::Display,PresetKind::Region,PresetKind::FixedRegion,PresetKind::RepeatRegion,PresetKind::AllDisplays,PresetKind::Window};
    const QStringList labels={QObject::tr("Choose display"),QObject::tr("Select region"),QObject::tr("Fixed pixel region"),QObject::tr("Repeat session region"),QObject::tr("All displays"),QObject::tr("Choose window")};
    int index=0;for(auto k:kinds){kind->addItem(labels[index++],int(k));}kind->setCurrentIndex(kind->findData(int(p.kind)));form->addRow(QObject::tr("Capture mode"),kind);
    auto spin=[&](const QString& label,int lo,int hi,int value){auto* s=new QSpinBox;s->setRange(lo,hi);s->setValue(value);s->setAccessibleName(label);form->addRow(label,s);return s;};
    auto* delay=spin(QObject::tr("Delay (seconds)"),0,30,p.delay);
    auto* x=spin(QObject::tr("Region X"),0,maxImageSide-1,std::max(0,p.region.x()));
    auto* y=spin(QObject::tr("Region Y"),0,maxImageSide-1,std::max(0,p.region.y()));
    auto* w=spin(QObject::tr("Region width"),1,maxImageSide,p.region.isValid()?p.region.width():640);
    auto* h=spin(QObject::tr("Region height"),1,maxImageSide,p.region.isValid()?p.region.height():480);
    auto refresh=[&]{const bool fixed=kind->currentData().toInt()==int(PresetKind::FixedRegion);for(auto* s:{x,y,w,h})s->setEnabled(fixed);};
    QObject::connect(kind,qOverload<int>(&QComboBox::currentIndexChanged),&dialog,[&](int){refresh();});refresh();
    auto* output=new QComboBox;output->addItem(QObject::tr("Preview only"),int(PresetOutput::Preview));output->addItem(QObject::tr("Ask to export"),int(PresetOutput::ExportPrompt));output->addItem(QObject::tr("Ask to save to library"),int(PresetOutput::LibraryPrompt));output->setCurrentIndex(output->findData(int(p.output)));form->addRow(QObject::tr("After capture"),output);
    auto* hotkey=new QComboBox;hotkey->addItem(QObject::tr("None"),0);
    for(int f=1;f<=11;++f)hotkey->addItem(QObject::tr("F%1").arg(f),f);
    hotkey->setCurrentIndex(hotkey->findData(p.functionKey));form->addRow(QObject::tr("Global shortcut key"),hotkey);
#ifdef Q_OS_MACOS
    auto* note=new QLabel(QObject::tr("Shortcuts use Command + Shift + function key. Enable them explicitly for each session."));
#else
    auto* note=new QLabel(QObject::tr("Shortcuts use Ctrl + Shift + function key. Enable them explicitly for each session."));
#endif
    note->setWordWrap(true);form->addRow(note);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);form->addRow(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        CapturePreset c{name->text().trimmed(),PresetKind(kind->currentData().toInt()),delay->value(),{},PresetOutput(output->currentData().toInt()),hotkey->currentData().toInt()};
        if(c.kind==PresetKind::FixedRegion)c.region=QRect(x->value(),y->value(),w->value(),h->value());
        QString error;if(!validatePresets({c},error)){QMessageBox::warning(&dialog,QObject::tr("Invalid preset"),error);return;}
        p=std::move(c);dialog.accept();
    });
    return dialog.exec()==QDialog::Accepted;
}
}
bool editCapturePresets(QWidget* parent,std::vector<CapturePreset>& presets,const QString& path){
    auto candidate=presets;QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Capture presets"));dialog.resize(650,450);
    auto* layout=new QVBoxLayout(&dialog);auto* note=new QLabel(QObject::tr("Presets are saved locally. Global shortcuts are disabled until you enable them in this session. Fixed regions prompt you to select a display."));
    note->setWordWrap(true);layout->addWidget(note);auto* list=new QListWidget;list->setAccessibleName(QObject::tr("Saved capture presets"));layout->addWidget(list,1);
    auto* actions=new QHBoxLayout;auto* add=new QPushButton(QObject::tr("Add…"));auto* change=new QPushButton(QObject::tr("Edit…"));auto* remove=new QPushButton(QObject::tr("Delete"));
    for(auto* b:{add,change,remove})actions->addWidget(b);layout->addLayout(actions);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    auto enable=[&]{add->setEnabled(candidate.size()<maxCapturePresets);change->setEnabled(list->currentRow()>=0);remove->setEnabled(list->currentRow()>=0);};
    auto refresh=[&](int selected){list->clear();for(const auto& p:candidate)list->addItem(QObject::tr("%1 — %2, %3s%4").arg(p.name,presetKindName(p.kind)).arg(p.delay).arg(p.functionKey?QObject::tr(", F%1").arg(p.functionKey):QString{}));if(selected>=0&&selected<list->count())list->setCurrentRow(selected);enable();};
    auto commit=[&](std::vector<CapturePreset> next,int selected){QString error;if(!validatePresets(next,error)){QMessageBox::warning(&dialog,QObject::tr("Invalid preset"),error);return;}candidate=std::move(next);refresh(selected);};
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,[&](int){enable();});
    QObject::connect(add,&QPushButton::clicked,&dialog,[&]{CapturePreset p{QObject::tr("New preset")};if(!editOne(&dialog,p))return;auto next=candidate;next.push_back(std::move(p));commit(std::move(next),int(candidate.size()));});
    QObject::connect(change,&QPushButton::clicked,&dialog,[&]{const int i=list->currentRow();if(i<0)return;auto next=candidate;if(editOne(&dialog,next[std::size_t(i)]))commit(std::move(next),i);});
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{const int i=list->currentRow();if(i<0)return;candidate.erase(candidate.begin()+i);refresh(std::min(i,int(candidate.size())-1));});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{QString error;if(!savePresets(path,candidate,error)){QMessageBox::warning(&dialog,QObject::tr("Preset save failed"),error);return;}presets=std::move(candidate);dialog.accept();});
    refresh(0);return dialog.exec()==QDialog::Accepted;
}
}
