#pragma once
#include <QByteArray>
#include <QRect>
#include <QSize>
#include <QString>
#include <vector>
namespace capsnag {
constexpr qsizetype maxOcrBytes=4*1024*1024;
constexpr int maxOcrWords=4096;
constexpr int maxOcrWordChars=512;
constexpr int maxOcrMatches=128;
struct OcrWord {
    int block=0,paragraph=0,line=0,word=0;
    QRect box;
    double confidence=0;
    QString text;
};
struct SensitiveMatch {
    QString kind;
    QRect box;
    double confidence=0;
    QString text; // Transient review only; never logged or automatically stored.
};
bool validOcrLanguage(const QString& language);
bool parseOcrTsv(const QByteArray& tsv,QSize imageSize,std::vector<OcrWord>& words,QString& error);
QString ocrPlainText(const std::vector<OcrWord>& words);
QRect paddedOcrBox(QRect box,QSize imageSize);
// Local literal substring/phrase search over reconstructed individual OCR lines.
// Returns padded union of all intersecting word boxes (not glyph rectangles).
bool findLiteralOcrMatches(const std::vector<OcrWord>& words,QSize imageSize,const QString& query,bool caseSensitive,
                           std::vector<SensitiveMatch>& matches,QString& error);
bool findSensitiveMatches(const std::vector<OcrWord>& words,QSize imageSize,std::vector<SensitiveMatch>& matches,QString& error);
}
