#pragma once
#include <QString>
class QWidget;
namespace capsnag {
QString defaultLibraryRoot();
QString browseLibrary(QWidget* parent,const QString& root,QString& error);
}
