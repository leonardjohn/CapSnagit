#pragma once
#include <QSaveFile>
#include <QString>
#include <functional>
namespace capsnag {
// Writer fills an already-open device. It must not commit/close it.
// New outputs are staged privately and published without replacing a late collision.
using LocalOutputWriter=std::function<bool(QSaveFile&,QString&)>;
bool writeLocalOutput(const QString& path,bool allowReplace,const LocalOutputWriter& writer,QString& error);
}
