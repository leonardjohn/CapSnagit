#include "desktop/ocr_dialog.hpp"
#include "desktop/canvas.hpp"
#include <QApplication>
#include <QClipboard>
#include <QCheckBox>
#include <QColorDialog>
#include <QDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>
namespace capsnag {
OcrReviewResult reviewOcr(QWidget* parent,const QImage& image,const std::vector<OcrWord>& words,
                          const std::vector<SensitiveMatch>& matches,const QString& suggestionError){
    OcrReviewResult result;
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Local OCR review"));dialog.resize(1060,650);
    auto* layout=new QVBoxLayout(&dialog);
    auto* guidance=new QLabel(QObject::tr("OCR text and confidence are estimates. Select a word to see its pixels. Check sensitive-data suggestions manually; no text is copied, stored, or covered automatically."));
    guidance->setWordWrap(true);layout->addWidget(guidance);
    auto* row=new QHBoxLayout;layout->addLayout(row,1);
    auto* canvas=new Canvas(&dialog);canvas->setImage(image);row->addWidget(canvas,3);
    auto* tabs=new QTabWidget;row->addWidget(tabs,2);
    auto* textTab=new QWidget;auto* textLayout=new QVBoxLayout(textTab);
    auto* reviewed=new QPlainTextEdit(ocrPlainText(words));reviewed->setAccessibleName(QObject::tr("Recognized text, editable for review"));textLayout->addWidget(reviewed,1);
    auto* copy=new QPushButton(QObject::tr("Copy reviewed text"));auto* save=new QPushButton(QObject::tr("Save snapshot + reviewed text to library…"));
    textLayout->addWidget(copy);textLayout->addWidget(save);tabs->addTab(textTab,QObject::tr("Text"));
    auto* wordTab=new QWidget;auto* wordLayout=new QVBoxLayout(wordTab);
    auto* wordList=new QListWidget;wordList->setAccessibleName(QObject::tr("Recognized words and confidence"));
    for(const auto& w:words){
        auto* item=new QListWidgetItem(QObject::tr("%1  ·  %2%").arg(w.text).arg(w.confidence,0,'f',1),wordList);
        item->setToolTip(QObject::tr("X %1, Y %2; %3 × %4 pixels").arg(w.box.x()).arg(w.box.y()).arg(w.box.width()).arg(w.box.height()));
    }
    wordLayout->addWidget(wordList,1);
    auto* coverWord=new QPushButton(QObject::tr("Cover selected word"));auto* patchWord=new QPushButton(QObject::tr("Replace / remove selected word…"));
    wordLayout->addWidget(coverWord);wordLayout->addWidget(patchWord);tabs->addTab(wordTab,QObject::tr("Words"));
    auto* matchTab=new QWidget;auto* matchLayout=new QVBoxLayout(matchTab);
    auto* warning=new QLabel(suggestionError.isEmpty()?
        QObject::tr("Possible matches only: emails, phone-like numbers, Luhn-valid card numbers, formatted SSNs, checksum-valid IBANs, common GitHub/AWS/Google/Stripe credentials, JWT-like tokens, private-key headers and labeled secrets. All start unchecked. Check only the regions you want covered; review missed and incorrect matches too."):
        suggestionError);
    warning->setWordWrap(true);matchLayout->addWidget(warning);
    auto* suggestions=new QListWidget;suggestions->setAccessibleName(QObject::tr("Sensitive-data suggestions"));
    for(const auto& m:matches){
        auto* item=new QListWidgetItem(QObject::tr("%1: %2 (%3%)").arg(m.kind,m.text).arg(m.confidence,0,'f',1),suggestions);
        item->setFlags(item->flags()|Qt::ItemIsUserCheckable);item->setCheckState(Qt::Unchecked);
    }
    matchLayout->addWidget(suggestions,1);
    auto* selectedCovers=new QPushButton(QObject::tr("Apply checked solid covers"));matchLayout->addWidget(selectedCovers);tabs->addTab(matchTab,QObject::tr("Sensitive review"));
    auto* findTab=new QWidget;auto* findLayout=new QVBoxLayout(findTab);
    auto* findNote=new QLabel(QObject::tr("Find literal text within individual OCR lines. A substring selects the whole recognized word box; phrases may span words on one line. Matches are estimates and are never automatically covered or stored."));
    findNote->setWordWrap(true);findLayout->addWidget(findNote);
    auto* query=new QLineEdit;query->setMaxLength(256);query->setPlaceholderText(QObject::tr("Enter text or a phrase"));query->setAccessibleName(QObject::tr("Literal OCR search"));findLayout->addWidget(query);
    auto* exactCase=new QCheckBox(QObject::tr("Match case"));findLayout->addWidget(exactCase);
    auto* findButton=new QPushButton(QObject::tr("Find text"));findButton->setEnabled(false);findLayout->addWidget(findButton);
    auto* findStatus=new QLabel(QObject::tr("Search only in the recognized text."));findStatus->setWordWrap(true);findLayout->addWidget(findStatus);
    auto* literalList=new QListWidget;literalList->setAccessibleName(QObject::tr("Literal search matches"));findLayout->addWidget(literalList,1);
    auto* literalCovers=new QPushButton(QObject::tr("Apply checked solid covers"));literalCovers->setEnabled(false);findLayout->addWidget(literalCovers);
    tabs->addTab(findTab,QObject::tr("Find text"));
    std::vector<SensitiveMatch> literalMatches;
    auto* close=new QPushButton(QObject::tr("Close"));layout->addWidget(close);
    auto refreshButtons=[&]{
        const int index=wordList->currentRow();const bool hasWord=index>=0&&std::size_t(index)<words.size();
        coverWord->setEnabled(hasWord);patchWord->setEnabled(hasWord);
        bool checked=false;for(int i=0;i<suggestions->count();++i)if(suggestions->item(i)->checkState()==Qt::Checked){checked=true;break;}
        selectedCovers->setEnabled(checked);
        bool literalChecked=false;for(int i=0;i<literalList->count();++i)if(literalList->item(i)->checkState()==Qt::Checked){literalChecked=true;break;}
        literalCovers->setEnabled(literalChecked);
    };
    auto previewSelection=[&]{
        QRect box;
        if(tabs->currentWidget()==wordTab){const int i=wordList->currentRow();if(i>=0&&std::size_t(i)<words.size())box=words[std::size_t(i)].box;}
        else if(tabs->currentWidget()==matchTab){const int i=suggestions->currentRow();if(i>=0&&std::size_t(i)<matches.size())box=matches[std::size_t(i)].box;}
        else if(tabs->currentWidget()==findTab){const int i=literalList->currentRow();if(i>=0&&std::size_t(i)<literalMatches.size())box=literalMatches[std::size_t(i)].box;}
        canvas->setSelectionRectangle(box);refreshButtons();
    };
    QObject::connect(wordList,&QListWidget::currentRowChanged,&dialog,[&](int){previewSelection();});
    QObject::connect(suggestions,&QListWidget::currentRowChanged,&dialog,[&](int){previewSelection();});
    QObject::connect(suggestions,&QListWidget::itemChanged,&dialog,[&](QListWidgetItem*){refreshButtons();});
    QObject::connect(literalList,&QListWidget::currentRowChanged,&dialog,[&](int){previewSelection();});
    QObject::connect(literalList,&QListWidget::itemChanged,&dialog,[&](QListWidgetItem*){refreshButtons();});
    auto resetFind=[&]{
        literalMatches.clear();literalList->clear();findButton->setEnabled(!query->text().trimmed().isEmpty());
        findStatus->setText(QObject::tr("Search changed. Find again before applying covers."));previewSelection();
    };
    QObject::connect(query,&QLineEdit::textChanged,&dialog,[&](const QString&){resetFind();});
    QObject::connect(exactCase,&QCheckBox::toggled,&dialog,[&](bool){resetFind();});
    QObject::connect(findButton,&QPushButton::clicked,&dialog,[&]{
        resetFind();QString reason;
        if(!findLiteralOcrMatches(words,image.size(),query->text(),exactCase->isChecked(),literalMatches,reason)){
            findStatus->setText(reason);return;
        }
        for(const auto& match:literalMatches){
            auto* item=new QListWidgetItem(QObject::tr("%1 (%2%)").arg(match.text).arg(match.confidence,0,'f',1),literalList);
            item->setFlags(item->flags()|Qt::ItemIsUserCheckable);item->setCheckState(Qt::Unchecked);
        }
        findStatus->setText(QObject::tr("%1 distinct word regions. Select a match to view its box, and check only those to cover.").arg(literalMatches.size()));
        refreshButtons();
    });
    QObject::connect(tabs,&QTabWidget::currentChanged,&dialog,[&](int){previewSelection();});
    QObject::connect(copy,&QPushButton::clicked,&dialog,[&]{QApplication::clipboard()->setText(reviewed->toPlainText());copy->setText(QObject::tr("Copy reviewed text again"));});
    QObject::connect(save,&QPushButton::clicked,&dialog,[&]{
        const auto text=reviewed->toPlainText();
        if(text.trimmed().isEmpty()||text.size()>65536){QMessageBox::warning(&dialog,QObject::tr("Local OCR index"),QObject::tr("Review and limit indexed text to 65,536 characters."));return;}
        result.saveIndexedSnapshot=true;result.reviewedText=text;dialog.accept();
    });
    auto cover=[&](QRect box){
        if(!box.isValid()||box.topLeft()==box.bottomRight())return false;
        result.additions.push_back(Annotation{EditTool::Redact,box.topLeft(),box.bottomRight(),Qt::black,4,{},true});
        return true;
    };
    QObject::connect(coverWord,&QPushButton::clicked,&dialog,[&]{
        const int i=wordList->currentRow();if(i<0||std::size_t(i)>=words.size())return;
        if(!cover(paddedOcrBox(words[std::size_t(i)].box,image.size())))return;
        dialog.accept();
    });
    QObject::connect(selectedCovers,&QPushButton::clicked,&dialog,[&]{
        result.additions.clear();
        for(int i=0;i<suggestions->count();++i)if(suggestions->item(i)->checkState()==Qt::Checked)
            if(!cover(matches[std::size_t(i)].box)){result.additions.clear();QMessageBox::warning(&dialog,QObject::tr("Review covers"),QObject::tr("A selected region is invalid."));return;}
        if(!result.additions.empty())dialog.accept();
    });
    QObject::connect(literalCovers,&QPushButton::clicked,&dialog,[&]{
        result.additions.clear();
        for(int i=0;i<literalList->count();++i)if(literalList->item(i)->checkState()==Qt::Checked){
            if(std::size_t(i)>=literalMatches.size()||!cover(literalMatches[std::size_t(i)].box)){
                result.additions.clear();QMessageBox::warning(&dialog,QObject::tr("Review covers"),QObject::tr("A selected literal region is invalid."));return;
            }
        }
        if(!result.additions.empty())dialog.accept();
    });
    QObject::connect(patchWord,&QPushButton::clicked,&dialog,[&]{
        const int i=wordList->currentRow();if(i<0||std::size_t(i)>=words.size())return;
        const auto& word=words[std::size_t(i)];const auto box=paddedOcrBox(word.box,image.size());
        if(!box.isValid()||box.topLeft()==box.bottomRight())return;
        bool ok=false;const auto replacement=QInputDialog::getText(&dialog,QObject::tr("Replace recognized word"),
            QObject::tr("Replacement text (empty = remove; original remains private)"),QLineEdit::Normal,word.text,&ok);
        if(!ok)return;if(replacement.size()>maxAnnotationText){QMessageBox::warning(&dialog,QObject::tr("Text patch"),QObject::tr("Replacement is too long."));return;}
        const auto sample=image.pixelColor(std::clamp(box.x()-1,0,image.width()-1),std::clamp(box.y()-1,0,image.height()-1));
        auto background=QColorDialog::getColor(sample,&dialog,QObject::tr("Choose replacement background color"));
        if(!background.isValid())return;background.setAlpha(255);
        result.additions.push_back({EditTool::TextPatch,box.topLeft(),box.bottomRight(),background,std::clamp(word.box.height()/4,1,128),replacement,true});
        dialog.accept();
    });
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);
    refreshButtons();
    if(dialog.exec()!=QDialog::Accepted)return {};
    return result;
}
}
