#include "desktop/caption_dialog.hpp"
#include "desktop/captions.hpp"
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QVBoxLayout>
namespace capsnag {
void showCaptionDialog(QWidget* parent){
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Offline captions and chapters"));dialog.resize(900,720);
    auto* layout=new QVBoxLayout(&dialog);
    auto* notice=new QLabel(QObject::tr("Import a local SRT or transcribe an approved local clip (up to 30 minutes) using your trusted installed FFmpeg, FFprobe, whisper-cli and GGML model. No model is downloaded. Review the text and timing; recognition may be incorrect or hallucinated."));
    notice->setWordWrap(true);layout->addWidget(notice);
    auto* form=new QFormLayout;layout->addLayout(form);
    auto* source=new QLineEdit;auto* ff=new QLineEdit(QStandardPaths::findExecutable("ffmpeg"));auto* fp=new QLineEdit(QStandardPaths::findExecutable("ffprobe"));
    auto* whisper=new QLineEdit(QStandardPaths::findExecutable("whisper-cli"));auto* model=new QLineEdit;
    auto fileRow=[&](QLineEdit* field,const QString& title,const QString& filter){
        field->setReadOnly(true);field->setAccessibleName(title);auto* row=new QWidget;auto* h=new QHBoxLayout(row);h->setContentsMargins(0,0,0,0);h->addWidget(field,1);
        auto* browse=new QPushButton(QObject::tr("Choose…"));h->addWidget(browse);
        QObject::connect(browse,&QPushButton::clicked,&dialog,[&,field,title,filter]{
            const auto path=QFileDialog::getOpenFileName(&dialog,title,field->text(),filter);if(!path.isEmpty())field->setText(path);
        });return row;
    };
    form->addRow(QObject::tr("Audio/video source"),fileRow(source,QObject::tr("Choose local clip"),QObject::tr("Media (*.mp4 *.mov *.m4v *.mkv *.webm *.wav *.mp3 *.m4a *.flac *.ogg *.opus)")));
    form->addRow(QObject::tr("FFmpeg"),fileRow(ff,QObject::tr("Choose trusted FFmpeg"),{}));
    form->addRow(QObject::tr("FFprobe"),fileRow(fp,QObject::tr("Choose trusted FFprobe"),{}));
    form->addRow(QObject::tr("Whisper CLI"),fileRow(whisper,QObject::tr("Choose trusted whisper-cli"),{}));
    form->addRow(QObject::tr("Local model"),fileRow(model,QObject::tr("Choose trusted local GGML model"),QObject::tr("Model files (*.bin *.gguf);;All files (*)")));
    auto* language=new QLineEdit("auto");language->setMaxLength(4);language->setAccessibleName(QObject::tr("Language code"));form->addRow(QObject::tr("Language (auto or code)"),language);
    auto* row=new QHBoxLayout;auto* import=new QPushButton(QObject::tr("Import SRT…"));auto* generate=new QPushButton(QObject::tr("Transcribe locally…"));
    row->addWidget(import);row->addWidget(generate);row->addStretch();layout->addLayout(row);
    auto* status=new QLabel(QObject::tr("Choose an existing subtitle file or local source and tools."));status->setWordWrap(true);layout->addWidget(status);
    auto* review=new QPlainTextEdit;review->setAccessibleName(QObject::tr("Review and edit SRT captions"));review->setPlaceholderText(QObject::tr("SRT cues with sequential indexes and HH:MM:SS,mmm timestamps"));layout->addWidget(review,2);
    auto* chapterRow=new QHBoxLayout;auto* interval=new QSpinBox;interval->setRange(15,600);interval->setValue(60);interval->setSuffix(QObject::tr(" s"));interval->setAccessibleName(QObject::tr("Chapter grouping interval"));
    auto* chapters=new QPushButton(QObject::tr("Suggest chapters from reviewed cues"));chapterRow->addWidget(interval);chapterRow->addWidget(chapters);chapterRow->addStretch();layout->addLayout(chapterRow);
    auto* chapterReview=new QPlainTextEdit;chapterReview->setAccessibleName(QObject::tr("Review chapter excerpts"));chapterReview->setPlaceholderText(QObject::tr("Editable chapter timestamps and excerpts, not generated narrative summaries."));layout->addWidget(chapterReview,1);
    auto* bottom=new QHBoxLayout;auto* srt=new QPushButton(QObject::tr("Export SRT…"));auto* vtt=new QPushButton(QObject::tr("Export WebVTT…"));auto* txt=new QPushButton(QObject::tr("Export chapters TXT…"));auto* close=new QPushButton(QObject::tr("Close"));
    for(auto* b:{srt,vtt,txt,close})bottom->addWidget(b);layout->addLayout(bottom);
    qint64 duration=maxCaptionDurationMs;
    auto fail=[&](const QString& reason){status->setText(reason);};
    auto reviewed=[&](std::vector<CaptionCue>& cues,QString& reason){
        if(!parseSrt(review->toPlainText().toUtf8(),duration,cues,reason)){fail(reason);return false;}return true;
    };
    auto replace=[&](const std::vector<CaptionCue>& cues,qint64 newDuration,const QString& message){
        QString error;const auto data=renderCaptions(cues,CaptionFormat::Srt,60,error);
        if(data.isEmpty()){fail(error);return;}duration=newDuration;review->setPlainText(QString::fromUtf8(data));chapterReview->clear();status->setText(message);
    };
    auto mayReplace=[&]{
        return (review->toPlainText().isEmpty()&&chapterReview->toPlainText().isEmpty())||
            QMessageBox::question(&dialog,QObject::tr("Replace current caption review?"),QObject::tr("Replace this unsaved review? Existing source files and exports remain unchanged."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)==QMessageBox::Yes;
    };
    QObject::connect(import,&QPushButton::clicked,&dialog,[&]{
        if(!mayReplace())return;
        const auto path=QFileDialog::getOpenFileName(&dialog,QObject::tr("Import local SRT"),{},QObject::tr("Subtitles (*.srt)"));if(path.isEmpty())return;
        const QFileInfo info(path);QFile f(path);
        if(!info.isFile()||info.isSymLink()||info.size()<=0||info.size()>maxCaptionBytes||!isAbsoluteMediaPath(info.canonicalFilePath().toUtf8().toStdString())||!f.open(QIODevice::ReadOnly)){
            fail(QObject::tr("Choose a bounded readable local SRT."));return;}
        std::vector<CaptionCue> cues;QString error;
        if(!parseSrt(f.read(maxCaptionBytes+1),maxCaptionDurationMs,cues,error)){fail(error);return;}
        replace(cues,maxCaptionDurationMs,QObject::tr("Imported captions for review. Media timing has not been checked."));
    });
    QObject::connect(generate,&QPushButton::clicked,&dialog,[&]{
        if(source->text().isEmpty()){fail(QObject::tr("Choose an audio or video source."));return;}if(!mayReplace())return;
        CaptionTools tools{{ff->text(),fp->text()},whisper->text(),model->text(),language->text().trimmed().toLower()};QString error;
        if(!validateCaptionTools(tools,error)){fail(error);return;}
        if(QMessageBox::question(&dialog,QObject::tr("Approve trusted local transcription tools?"),
            QObject::tr("These existing programs will receive local audio and a selected model. They run outside CapSnagit's control; use only trusted offline installations. No content is uploaded by CapSnagit.\n\n%1\n%2\n%3\n%4").arg(tools.media.encoder,tools.media.probe,tools.whisper,tools.model),
            QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        QProgressDialog progress(QObject::tr("Preparing audio and transcribing locally (up to 20 minutes)…"),QObject::tr("Cancel"),0,0,&dialog);
        progress.setWindowModality(Qt::ApplicationModal);progress.setMinimumDuration(0);progress.show();
        std::vector<CaptionCue> cues;qint64 clipDuration=0;
        const bool ok=transcribeLocal(tools,source->text(),cues,clipDuration,error,[&]{QApplication::processEvents(QEventLoop::AllEvents,20);return !progress.wasCanceled();});
        progress.close();if(!ok){fail(error);return;}
        replace(cues,clipDuration,QObject::tr("Local transcription complete. Review every cue, sensitive text, and sync with original media before exporting."));
    });
    QObject::connect(chapters,&QPushButton::clicked,&dialog,[&]{
        if(!chapterReview->toPlainText().isEmpty()&&QMessageBox::question(&dialog,QObject::tr("Replace chapter suggestions?"),QObject::tr("Replace your current chapter edits with new extractive excerpts?"),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        std::vector<CaptionCue> cues;QString error;if(!reviewed(cues,error))return;
        const auto text=renderCaptions(cues,CaptionFormat::Chapters,interval->value(),error);if(text.isEmpty()){fail(error);return;}
        chapterReview->setPlainText(QString::fromUtf8(text));status->setText(QObject::tr("Extractive chapter suggestions: edit the timestamps and excerpts to suit the recording."));
    });
    auto publish=[&](CaptionFormat format){
        QByteArray bytes;QString error,filter,extension;
        if(format==CaptionFormat::Chapters){
            const auto text=chapterReview->toPlainText();
            if(text.trimmed().isEmpty()||text.contains(QChar(u'\0'))||text.toUtf8().size()>maxCaptionBytes){fail(QObject::tr("Enter bounded nonempty chapter text."));return;}
            bytes=text.toUtf8();filter=QObject::tr("Text (*.txt)");extension="txt";
        }else{
            std::vector<CaptionCue> cues;if(!reviewed(cues,error))return;
            bytes=renderCaptions(cues,format,interval->value(),error);
            if(bytes.isEmpty()){fail(error);return;}
            if(format==CaptionFormat::Srt){filter=QObject::tr("SubRip (*.srt)");extension="srt";}
            else{filter=QObject::tr("WebVTT (*.vtt)");extension="vtt";}
        }
        if(QMessageBox::question(&dialog,QObject::tr("Export reviewed plaintext?"),QObject::tr("Captions and chapter text may contain private information. Review all content before saving a new local plaintext file."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        const auto path=QFileDialog::getSaveFileName(&dialog,QObject::tr("Export new local text"),{},filter,nullptr,QFileDialog::DontConfirmOverwrite);
        if(path.isEmpty())return;if(QFileInfo(path).suffix().toLower()!=extension){fail(QObject::tr("Use the selected file extension."));return;}
        if(!exportCaptionText(path,bytes,error)){fail(error);return;}status->setText(QObject::tr("Reviewed text saved to new local file."));
    };
    QObject::connect(srt,&QPushButton::clicked,&dialog,[&]{publish(CaptionFormat::Srt);});
    QObject::connect(vtt,&QPushButton::clicked,&dialog,[&]{publish(CaptionFormat::Vtt);});
    QObject::connect(txt,&QPushButton::clicked,&dialog,[&]{publish(CaptionFormat::Chapters);});
    QObject::connect(close,&QPushButton::clicked,&dialog,[&]{if(mayReplace())dialog.reject();});
    dialog.exec();
}
}
