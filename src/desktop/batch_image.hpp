#pragma once
#include <QColor>
#include <QImage>
#include <QStringList>
#include <vector>
namespace capsnag {
constexpr int maxBatchItems=64;
struct BatchOptions {
    QString format="png",prefix="CapSnagit-batch";
    int maxSide=0,rotation=0,quality=90,border=0;
    bool grayscale=false;
    QColor borderColor=Qt::black;
};
struct BatchItem {QString source,destination,preflightError;};
QStringList supportedBatchFormats();
bool prepareBatch(const QStringList& inputs,const QString& destinationDirectory,const BatchOptions& options,
                  std::vector<BatchItem>& items,QString& error);
QImage transformBatchImage(const QImage& source,const BatchOptions& options,QString& error);
bool runBatchItem(const BatchItem& item,const BatchOptions& options,QString& error);
}
