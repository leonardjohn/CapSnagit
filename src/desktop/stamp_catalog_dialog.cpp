#include "desktop/stamp_catalog_dialog.hpp"
#include "desktop/stamp_catalog.hpp"
#include "desktop/editor_tools.hpp"
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>
#include <utility>
namespace capsnag {
void manageReusableStamps(QWidget* parent){
    const auto path=defaultStampCatalogPath();StampCatalog catalog;QString error;
    if(!loadStampCatalog(path,catalog,error)){
        QMessageBox::warning(parent,QObject::tr("Reusable stamps unavailable"),error);return;
    }
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Reusable local stamps"));dialog.resize(560,500);
    auto* layout=new QVBoxLayout(&dialog);
    auto* note=new QLabel(QObject::tr("Saved stamps stay in the local application settings as small PNGs. Only save images you intend to keep. Existing project copies are independent, and deleting a catalog item is not secure erasure."));
    note->setWordWrap(true);layout->addWidget(note);
    auto* list=new QListWidget;list->setAccessibleName(QObject::tr("Saved stamp thumbnails"));list->setIconSize(QSize(64,64));layout->addWidget(list,1);
    auto* actions=new QHBoxLayout;layout->addLayout(actions);
    auto* add=new QPushButton(QObject::tr("Add image…"));auto* rename=new QPushButton(QObject::tr("Rename…"));auto* remove=new QPushButton(QObject::tr("Remove"));
    for(auto* button:{add,rename,remove})actions->addWidget(button);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    auto refresh=[&](int selected){
        list->clear();
        for(const auto& stamp:catalog.entries)new QListWidgetItem(QIcon(QPixmap::fromImage(decodeStamp(stamp.png))),stamp.name,list);
        if(selected>=0&&selected<list->count())list->setCurrentRow(selected);
        add->setEnabled(list->count()<maxReusableStamps);rename->setEnabled(list->currentRow()>=0);remove->setEnabled(list->currentRow()>=0);
    };
    auto propose=[&](std::vector<ReusableStamp> candidate,int selected){
        if(!validStampCatalog(candidate,error)){QMessageBox::warning(&dialog,QObject::tr("Reusable stamps"),error);return;}
        catalog.entries=std::move(candidate);refresh(selected);
    };
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,[&](int row){rename->setEnabled(row>=0);remove->setEnabled(row>=0);});
    QObject::connect(add,&QPushButton::clicked,&dialog,[&]{
        const auto file=QFileDialog::getOpenFileName(&dialog,QObject::tr("Choose stamp image"),{},QObject::tr("Images (*.png *.jpg *.jpeg *.bmp *.webp)"));
        if(file.isEmpty())return;
        QByteArray png;
        if(!importStamp(file,png,error)){QMessageBox::warning(&dialog,QObject::tr("Reusable stamps"),error);return;}
        bool ok=false;const auto name=QInputDialog::getText(&dialog,QObject::tr("Name stamp"),QObject::tr("Name (stored locally)"),QLineEdit::Normal,{},&ok).trimmed();
        if(!ok)return;
        auto candidate=catalog.entries;candidate.push_back({name,png});const auto index=int(candidate.size())-1;propose(std::move(candidate),index);
    });
    QObject::connect(rename,&QPushButton::clicked,&dialog,[&]{
        const int i=list->currentRow();if(i<0||i>=int(catalog.entries.size()))return;
        bool ok=false;const auto name=QInputDialog::getText(&dialog,QObject::tr("Rename stamp"),QObject::tr("New name"),QLineEdit::Normal,catalog.entries[std::size_t(i)].name,&ok).trimmed();
        if(!ok)return;
        auto candidate=catalog.entries;candidate[std::size_t(i)].name=name;propose(std::move(candidate),i);
    });
    QObject::connect(remove,&QPushButton::clicked,&dialog,[&]{
        const int i=list->currentRow();if(i<0||i>=int(catalog.entries.size()))return;
        if(QMessageBox::question(&dialog,QObject::tr("Remove catalog stamp"),QObject::tr("Remove this item from the catalog? Existing project copies remain."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        auto candidate=catalog.entries;candidate.erase(candidate.begin()+i);propose(std::move(candidate),-1);
    });
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        if(!saveStampCatalog(path,catalog,error)){QMessageBox::warning(&dialog,QObject::tr("Could not save catalog"),error);return;}
        dialog.accept();
    });
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    refresh(-1);dialog.exec();
}
}
