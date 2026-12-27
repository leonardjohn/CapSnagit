#pragma once
#include <QByteArray>
#include <QString>
#include <vector>
namespace capsnag {
constexpr int maxReusableStamps=24;
struct ReusableStamp { QString name; QByteArray png; };
struct StampCatalog {
    std::vector<ReusableStamp> entries;
    QByteArray revision; // SHA-256 of the loaded file, empty only for an absent file.
};
QString defaultStampCatalogPath();
bool validStampCatalog(const std::vector<ReusableStamp>& entries,QString& error);
bool loadStampCatalog(const QString& path,StampCatalog& catalog,QString& error);
// Cooperating app instances use a lock and an exact revision comparison to
// avoid lost updates. Revision changes only after successful commit.
bool saveStampCatalog(const QString& path,StampCatalog& catalog,QString& error);
}
