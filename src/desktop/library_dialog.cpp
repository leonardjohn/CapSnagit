#include "desktop/library_dialog.hpp"
#include "desktop/capture_library.hpp"
#include <QCheckBox>
#include <QComboBox>
#include <QPixmap>
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QHeaderView>
#include <QFileDialog>
#include <QDateTime>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTableWidget>
#include <QVBoxLayout>
namespace capsnag {
QString defaultLibraryRoot(){
    const auto base=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return base.isEmpty()?QString{}:QDir(base).filePath(QStringLiteral("library"));
}
namespace {
QString newLibraryDirectory(QWidget* parent,const QString& title,const QString& prefix){
    const auto base=QFileDialog::getExistingDirectory(parent,title);
    if(base.isEmpty())return {};
    bool ok=false;const auto name=QInputDialog::getText(parent,title,QObject::tr("New directory name (must not already exist)"),QLineEdit::Normal,prefix+QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss"),&ok);
    if(!ok)return {};
    static const QRegularExpression allowed("\\A[A-Za-z0-9][A-Za-z0-9_. -]{0,100}\\z");
    if(!allowed.match(name).hasMatch()||name.endsWith('.')||name.endsWith(' ')){
        QMessageBox::warning(parent,QObject::tr("Invalid name"),QObject::tr("Use a new simple directory name without a path separator or trailing dot/space."));return {};
    }
    return QDir(base).filePath(name);
}
}
QString restoreLibraryBackup(QWidget* parent,QString& error){
    error.clear();
    const auto source=QFileDialog::getExistingDirectory(parent,QObject::tr("Choose trusted CapSnagit backup directory"));if(source.isEmpty())return {};
    if(QMessageBox::question(parent,QObject::tr("Restore to a new local library?"),QObject::tr("Only restore a backup you trust. SHA-256 checks detect corruption, not malicious replacement. The restored library contains all saved private content, including trash, original pixels and OCR text. Your active library and backup remain in place."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return {};
    const auto target=newLibraryDirectory(parent,QObject::tr("Choose parent for new restored library"),"CapSnagit-restored-");if(target.isEmpty())return {};
    QProgressDialog progress(QObject::tr("Checking and restoring local backup"),QObject::tr("Cancel"),0,100,parent);
    progress.setWindowModality(Qt::WindowModal);progress.setMinimumDuration(0);progress.setAutoClose(false);progress.setValue(0);progress.show();
    const auto ok=CaptureLibrary::restoreBackup(source,target,error,[&](qint64 n,qint64 total){progress.setValue(total>0?int(n*100/total):100);return !progress.wasCanceled();});
    progress.close();return ok?target:QString{};
}
QString browseLibrary(QWidget* parent,const QString& root,QString& error){
    error.clear();CaptureLibrary library(root);if(!library.open(error))return {};
    QDialog dialog(parent);dialog.setWindowTitle(QObject::tr("Local capture library"));dialog.resize(940,540);
    auto* layout=new QVBoxLayout(&dialog);
    auto* location=new QLabel(QObject::tr("Stored locally at: %1").arg(root));location->setTextInteractionFlags(Qt::TextSelectableByMouse);location->setWordWrap(true);layout->addWidget(location);
    auto* filters=new QHBoxLayout;auto* search=new QLineEdit;search->setPlaceholderText(QObject::tr("Search title, tags, source, collection or UTC date"));
    auto* favorites=new QCheckBox(QObject::tr("Favorites"));auto* trash=new QCheckBox(QObject::tr("Trash"));auto* searchOcr=new QCheckBox(QObject::tr("Include saved OCR text"));filters->addWidget(search,1);filters->addWidget(favorites);filters->addWidget(trash);filters->addWidget(searchOcr);auto* sort=new QComboBox;sort->setAccessibleName(QObject::tr("Sort library"));sort->addItems({QObject::tr("Newest"),QObject::tr("Oldest"),QObject::tr("Title"),QObject::tr("Largest image")});filters->addWidget(sort);auto* groupBy=new QComboBox;groupBy->setAccessibleName(QObject::tr("Group library by"));groupBy->addItems({QObject::tr("No grouping"),QObject::tr("Collection"),QObject::tr("Source")});filters->addWidget(groupBy);layout->addLayout(filters);
    auto* table=new QTableWidget(0,9);table->setHorizontalHeaderLabels({QObject::tr("Title"),QObject::tr("Kind"),QObject::tr("Collection"),QObject::tr("Source label"),QObject::tr("Tags"),QObject::tr("Created UTC"),QObject::tr("Dimensions / duration"),QObject::tr("Favorite"),QObject::tr("OCR indexed")});
    table->setSelectionBehavior(QAbstractItemView::SelectRows);table->setSelectionMode(QAbstractItemView::SingleSelection);table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Stretch);table->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Stretch);
    auto* content=new QHBoxLayout;content->addWidget(table,1);
    auto* previewPanel=new QVBoxLayout;content->addLayout(previewPanel);
    auto* thumb=new QLabel(QObject::tr("Select an image snapshot or private project"));thumb->setMinimumSize(200,160);thumb->setMaximumWidth(250);thumb->setWordWrap(true);thumb->setAlignment(Qt::AlignCenter);thumb->setTextFormat(Qt::PlainText);thumb->setAccessibleName(QObject::tr("Selected local media preview"));previewPanel->addWidget(thumb,1);
    auto* previewProject=new QPushButton(QObject::tr("Preview private project"));previewProject->setEnabled(false);previewPanel->addWidget(previewProject);
    auto* previewRecording=new QPushButton(QObject::tr("Preview recording (muted)"));previewRecording->setEnabled(false);previewPanel->addWidget(previewRecording);
    auto* stopPreview=new QPushButton(QObject::tr("Stop preview"));stopPreview->setEnabled(false);previewPanel->addWidget(stopPreview);
    QMediaPlayer recordingPlayer(&dialog);QAudioOutput previewAudio(&dialog);QVideoSink recordingSink(&dialog);
    QSize recordingFrameSize; qint64 recordingDuration=-1; bool recordingPreviewActive=false; int recordingPreviewRow=-1;
    previewAudio.setMuted(true);recordingPlayer.setAudioOutput(&previewAudio);recordingPlayer.setVideoOutput(&recordingSink);
    auto* previewNotice=new QLabel;previewNotice->setWordWrap(true);previewNotice->setMaximumWidth(250);previewPanel->addWidget(previewNotice);
    QObject::connect(&recordingSink,&QVideoSink::videoFrameChanged,&dialog,[&](const QVideoFrame& frame){
        if(!recordingPreviewActive||!frame.isValid())return;
        const auto image=frame.toImage();if(image.isNull())return;
        thumb->setPixmap(QPixmap::fromImage(image).scaled(240,160,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    });
    QObject::connect(&recordingPlayer,&QMediaPlayer::errorOccurred,&dialog,[&](QMediaPlayer::Error,const QString& reason){
        if(!reason.isEmpty())previewNotice->setText(QObject::tr("Local recording preview failed: %1").arg(reason));
        recordingPreviewActive=false;stopPreview->setEnabled(false);
        const int row=table->currentRow();
        if(row>=0&&row==recordingPreviewRow)if(auto* item=table->item(row,6))item->setText(QObject::tr("Unavailable"));
    });
    QObject::connect(&recordingPlayer,&QMediaPlayer::mediaStatusChanged,&dialog,[&](QMediaPlayer::MediaStatus status){
        if(status==QMediaPlayer::EndOfMedia){recordingPreviewActive=false;stopPreview->setEnabled(false);}
    });
    layout->addLayout(content,1);auto* message=new QLabel;message->setWordWrap(true);layout->addWidget(message);auto* storage=new QLabel;storage->setWordWrap(true);layout->addWidget(storage);
    auto* actions=new QHBoxLayout;auto* open=new QPushButton(QObject::tr("Open capture"));auto* edit=new QPushButton(QObject::tr("Edit title / tags"));auto* favorite=new QPushButton(QObject::tr("Toggle favorite"));auto* move=new QPushButton(QObject::tr("Move to trash"));auto* grouping=new QPushButton(QObject::tr("Source / collection…"));auto* close=new QPushButton(QObject::tr("Close"));
    for(auto* b:{open,edit,favorite,move,grouping,close})actions->addWidget(b);layout->addLayout(actions);
    auto* privacyActions=new QHBoxLayout;auto* clearIndex=new QPushButton(QObject::tr("Clear selected OCR text…"));auto* clearAll=new QPushButton(QObject::tr("Clear all OCR text…"));
    auto* purge=new QPushButton(QObject::tr("Purge selected trash…"));auto* recover=new QPushButton(QObject::tr("Recover staged files…"));
    privacyActions->addWidget(clearIndex);privacyActions->addWidget(clearAll);privacyActions->addWidget(purge);privacyActions->addWidget(recover);privacyActions->addStretch();layout->addLayout(privacyActions);
    auto* backup=new QPushButton(QObject::tr("Export verified local backup…"));layout->addWidget(backup);
    QList<LibraryEntry> entries;QString selected;
    auto showError=[&](const QString& reason){message->setText(reason);};
    auto updateButtons=[&]{
        const bool chosen=table->currentRow()>=0&&table->currentRow()<entries.size();
        recordingPreviewActive=false;recordingPreviewRow=-1;recordingPlayer.stop();recordingPlayer.setSource(QUrl());
        recordingFrameSize=QSize();recordingDuration=-1;
        open->setEnabled(chosen&&!trash->isChecked());for(auto* b:{edit,favorite,move,grouping})b->setEnabled(chosen);
        clearIndex->setEnabled(chosen&&entries[table->currentRow()].indexed);purge->setEnabled(chosen&&trash->isChecked());
        move->setText(trash->isChecked()?QObject::tr("Restore"):QObject::tr("Move to trash"));thumb->clear();previewNotice->clear();
        previewProject->setEnabled(chosen&&!trash->isChecked()&&entries[table->currentRow()].kind==LibraryKind::Project);
        previewRecording->setEnabled(chosen&&!trash->isChecked()&&entries[table->currentRow()].kind==LibraryKind::Recording);
        stopPreview->setEnabled(false);
        if(!chosen||trash->isChecked()){thumb->setText(QObject::tr("Select active local media for preview"));return;}
        const auto& e=entries[table->currentRow()];
        if(e.kind!=LibraryKind::Image){thumb->setText(e.kind==LibraryKind::Project?QObject::tr("Private editable project\nPreview explicitly or open capture"):QObject::tr("Local recording\nPreview is muted and stays local"));return;}
        QString reason;const auto image=library.thumbnail(e.id,reason);
        if(image.isNull())thumb->setText(reason);else thumb->setPixmap(QPixmap::fromImage(image));
    };
    auto refresh=[&]{
        QString reason;entries=library.entries(search->text(),favorites->isChecked(),trash->isChecked(),reason,searchOcr->isChecked(),LibrarySort(sort->currentIndex()),LibraryGroup(groupBy->currentIndex()));
        table->clearContents();table->setRowCount(entries.size());
        for(int i=0;i<entries.size();++i){const auto& e=entries[i];const auto kind=e.kind==LibraryKind::Image?QObject::tr("Image"):e.kind==LibraryKind::Project?QObject::tr("Project"):QObject::tr("Recording");
        const QStringList cells={e.title,kind,e.collection,e.sourceLabel,e.tags,e.createdUtc,e.kind==LibraryKind::Recording?QObject::tr("Not probed"):QStringLiteral("%1 × %2").arg(e.width).arg(e.height),e.favorite?QObject::tr("Yes"):QObject::tr("No"),e.indexed?QObject::tr("Yes"):QObject::tr("No")};for(int c=0;c<cells.size();++c)table->setItem(i,c,new QTableWidgetItem(cells[c]));}
        table->clearSelection();table->setCurrentCell(-1,-1);message->setText(reason.isEmpty()?QObject::tr("%1 matches (1000 maximum). Trash is recoverable and retains disk space.").arg(entries.size()):reason);
        LibraryUsage usage;QString storageError;
        if(library.usage(usage,storageError))storage->setText(QObject::tr("Media %1 / 10 GiB · %2 files · %3 missing · %4 orphan · %5 pending · %6 unrecognized. No automatic deletion.")
            .arg(double(usage.bytes)/(1024*1024*1024),0,'f',3).arg(usage.files).arg(usage.missing).arg(usage.orphans).arg(usage.pending).arg(usage.unrecognized));
        else storage->setText(storageError);
        updateButtons();
    };
    auto useRow=[&]()->int{const auto r=table->currentRow();return r>=0&&r<entries.size()?r:-1;};
    auto updateRecordingMetadata=[&]{
        if(!recordingPreviewActive)return;
        const int row=useRow();
        if(row<0||entries[row].kind!=LibraryKind::Recording)return;
        QStringList details;
        if(recordingFrameSize.isValid())details<<QStringLiteral("%1 × %2").arg(recordingFrameSize.width()).arg(recordingFrameSize.height());
        if(recordingDuration>=0)details<<QStringLiteral("%1:%2").arg(recordingDuration/60000,2,10,QChar('0')).arg((recordingDuration/1000)%60,2,10,QChar('0'));
        if(auto* item=table->item(row,6))item->setText(details.isEmpty()?QObject::tr("Probing…"):details.join(QStringLiteral(" · ")));
    };
    QObject::connect(&recordingPlayer,&QMediaPlayer::durationChanged,&dialog,[&](qint64 duration){
        recordingDuration=duration;updateRecordingMetadata();
    });
    QObject::connect(&recordingSink,&QVideoSink::videoFrameChanged,&dialog,[&](const QVideoFrame& frame){
        if(!recordingPreviewActive||!frame.isValid())return;
        recordingFrameSize=frame.size();updateRecordingMetadata();
    });
    QObject::connect(search,&QLineEdit::textChanged,&dialog,[&]{refresh();});QObject::connect(favorites,&QCheckBox::toggled,&dialog,[&]{refresh();});QObject::connect(trash,&QCheckBox::toggled,&dialog,[&]{refresh();});
    QObject::connect(searchOcr,&QCheckBox::toggled,&dialog,[&]{refresh();});QObject::connect(sort,&QComboBox::currentIndexChanged,&dialog,[&](int){refresh();});QObject::connect(groupBy,&QComboBox::currentIndexChanged,&dialog,[&](int){refresh();});
    QObject::connect(table,&QTableWidget::itemSelectionChanged,&dialog,[&]{updateButtons();});
    QObject::connect(previewProject,&QPushButton::clicked,&dialog,[&]{
        const int r=useRow();
        if(r<0||trash->isChecked()||entries[r].kind!=LibraryKind::Project)return;
        thumb->clear();previewNotice->clear();
        QString reason;const auto image=library.projectPreview(entries[r].id,reason);
        if(image.isNull()){thumb->setText(reason);return;}
        thumb->setPixmap(QPixmap::fromImage(image));
        previewNotice->setText(QObject::tr("Visible layers only; not a secure-redaction check. No separate preview file is saved."));
    });
    QObject::connect(previewRecording,&QPushButton::clicked,&dialog,[&]{
        const int r=useRow();if(r<0||trash->isChecked()||entries[r].kind!=LibraryKind::Recording)return;
        QString reason;const auto path=library.mediaPath(entries[r].id,reason);
        if(path.isEmpty()){showError(reason);return;}
        thumb->clear();previewNotice->setText(QObject::tr("Playing a local preview with audio muted. No media is exported or modified."));
        recordingFrameSize=QSize();recordingDuration=-1;recordingPreviewActive=true;recordingPreviewRow=r;
        if(auto* item=table->item(r,6))item->setText(QObject::tr("Probing…"));
        recordingPlayer.setSource(QUrl::fromLocalFile(path));recordingPlayer.play();stopPreview->setEnabled(true);
    });
    QObject::connect(stopPreview,&QPushButton::clicked,&dialog,[&]{recordingPreviewActive=false;recordingPreviewRow=-1;recordingPlayer.stop();recordingPlayer.setSource(QUrl());stopPreview->setEnabled(false);thumb->setText(QObject::tr("Preview stopped."));});
    QObject::connect(open,&QPushButton::clicked,&dialog,[&]{int r=useRow();if(r<0)return;QString reason;selected=library.mediaPath(entries[r].id,reason);if(selected.isEmpty()){showError(reason);return;}dialog.accept();});
    QObject::connect(table,&QTableWidget::cellDoubleClicked,&dialog,[&](int,int){if(open->isEnabled())open->click();});
    QObject::connect(edit,&QPushButton::clicked,&dialog,[&]{int r=useRow();if(r<0)return;bool ok=false;auto e=entries[r];auto title=QInputDialog::getText(&dialog,QObject::tr("Title"),QObject::tr("Title"),QLineEdit::Normal,e.title,&ok);if(!ok)return;auto tags=QInputDialog::getText(&dialog,QObject::tr("Tags"),QObject::tr("Tags (comma separated)"),QLineEdit::Normal,e.tags,&ok);if(!ok)return;QString reason;if(!library.update(e.id,title,tags,e.favorite,reason)){showError(reason);return;}refresh();});
    QObject::connect(favorite,&QPushButton::clicked,&dialog,[&]{int r=useRow();if(r<0)return;auto e=entries[r];QString reason;if(!library.update(e.id,e.title,e.tags,!e.favorite,reason)){showError(reason);return;}refresh();});
    QObject::connect(move,&QPushButton::clicked,&dialog,[&]{int r=useRow();if(r<0)return;auto e=entries[r];QString reason;if(!library.setTrashed(e.id,!e.trashed,reason)){showError(reason);return;}refresh();});
    QObject::connect(grouping,&QPushButton::clicked,&dialog,[&]{
        const int r=useRow();if(r<0)return;const auto e=entries[r];bool ok=false;
        const auto source=QInputDialog::getText(&dialog,QObject::tr("Manual source label"),QObject::tr("Optional source or application label (not automatically collected)"),QLineEdit::Normal,e.sourceLabel,&ok);if(!ok)return;
        const auto collection=QInputDialog::getText(&dialog,QObject::tr("Collection"),QObject::tr("Optional collection name"),QLineEdit::Normal,e.collection,&ok);if(!ok)return;
        QString reason;if(!library.setGrouping(e.id,source,collection,reason)){showError(reason);return;}refresh();
    });
    QObject::connect(purge,&QPushButton::clicked,&dialog,[&]{
        const int r=useRow();if(r<0||!entries[r].trashed)return;
        if(QMessageBox::warning(&dialog,QObject::tr("Permanently purge this entry?"),QObject::tr("Remove the selected trashed item and its owned local media. This cannot be undone and does not guarantee secure erasure. Other files and backups are not removed."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        QString reason;const bool ok=library.purgeTrashed(entries[r].id,reason);refresh();if(!ok)showError(reason);
    });
    QObject::connect(recover,&QPushButton::clicked,&dialog,[&]{
        if(QMessageBox::question(&dialog,QObject::tr("Recover staged files?"),QObject::tr("Restore staged files only where the catalog row still exists and its original media path is empty. Unmatched and conflicting files will be retained for review."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        int recovered=0;QString reason;const bool ok=library.recoverPending(recovered,reason);refresh();showError(ok?QObject::tr("%1 staged files recovered. Unmatched files retained.").arg(recovered):reason);
    });
    QObject::connect(clearIndex,&QPushButton::clicked,&dialog,[&]{const int r=useRow();if(r<0)return;
        if(QMessageBox::question(&dialog,QObject::tr("Clear OCR text?"),QObject::tr("Remove saved OCR text from this catalog entry? The image remains. This is not secure erasure of database files or backups."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        QString reason;if(!library.clearOcrText(entries[r].id,reason)){showError(reason);return;}refresh();});
    QObject::connect(clearAll,&QPushButton::clicked,&dialog,[&]{
        if(QMessageBox::question(&dialog,QObject::tr("Clear ALL OCR text?"),QObject::tr("Remove all saved OCR text, including entries in trash? Images, titles and tags remain. This cannot guarantee secure erasure of database files or backups."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        QString reason;if(!library.clearAllOcrText(reason)){showError(reason);return;}refresh();});
    QObject::connect(backup,&QPushButton::clicked,&dialog,[&]{
        if(QMessageBox::question(&dialog,QObject::tr("Export private library backup?"),QObject::tr("The backup includes originals, hidden layers, trashed media and saved OCR text in plaintext. Choose a trusted local destination. A new directory will be created; no existing backup will be replaced."),QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes)return;
        const auto target=newLibraryDirectory(&dialog,QObject::tr("Choose parent for new backup"),"CapSnagit-backup-");if(target.isEmpty())return;
        QProgressDialog progress(QObject::tr("Copying and checking local library"),QObject::tr("Cancel"),0,100,&dialog);
        progress.setWindowModality(Qt::WindowModal);progress.setMinimumDuration(0);progress.setAutoClose(false);progress.setValue(0);progress.show();
        QString reason;const bool ok=library.exportBackup(target,reason,[&](qint64 n,qint64 total){progress.setValue(total>0?int(n*100/total):100);return !progress.wasCanceled();});
        progress.close();showError(ok?QObject::tr("Verified private backup created at %1").arg(target):reason);
    });
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::reject);
    refresh();return dialog.exec()==QDialog::Accepted?selected:QString{};
}
}
