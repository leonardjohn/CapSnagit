#pragma once
#include "desktop/ocr.hpp"
#include "desktop/annotation.hpp"
#include <QImage>
class QWidget;
namespace capsnag {
struct OcrReviewResult {
    std::vector<Annotation> additions;
    bool saveIndexedSnapshot=false;
    QString reviewedText;
};
// No changes occur merely by opening or cancelling review. Clipboard is explicit.
OcrReviewResult reviewOcr(QWidget* parent,const QImage& image,const std::vector<OcrWord>& words,
                          const std::vector<SensitiveMatch>& matches,const QString& suggestionError);
}
