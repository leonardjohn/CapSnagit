#pragma once
#include <QString>
class QWidget;
namespace capsnag {
QString defaultLibraryRoot();
QString restoreLibraryBackup(QWidget* parent,QString& error);
QString browseLibrary(QWidget* parent,const QString& root,QString& error);
}
