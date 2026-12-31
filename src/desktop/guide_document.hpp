#pragma once
#include <QImage>
#include <QPoint>
#include <QString>
#include <vector>
namespace capsnag {
constexpr int maxGuideSteps=32;
constexpr quint64 maxGuidePixels=32ULL*1024*1024;
constexpr int maxGuideTitle=120;
constexpr int maxGuideDescription=1000;
enum class GuideLayout { Illustrated=0, InstructionFirst=1, Compact=2 };
struct GuideStep {
    QImage image; // Fresh, opaque flattened pixels; never the private editable source.
    QString description;
    QPoint marker{-1,-1}; // Reviewer placement or one click-trigger position; never an event history.
};
struct GuideDocument {
    QString title=QStringLiteral("Untitled guide");
    GuideLayout layout=GuideLayout::Illustrated;
    std::vector<GuideStep> steps;
};
// Gate timer callbacks; a stopped/finished session cannot admit another frame.
class SequenceGate {
public:
    bool start(int maximum);
    void stop() noexcept { running_=false; }
    bool canCapture() const noexcept { return running_&&captured_<maximum_; }
    bool admitFrame() noexcept;
    int captured() const noexcept { return captured_; }
private:
    bool running_=false;
    int maximum_=0,captured_=0;
};
quint64 guidePixels(const GuideDocument& guide);
bool validGuideText(const QString& text,int maximum,bool singleLine);
bool validateGuide(const GuideDocument& guide,QString& error,bool allowEmpty=false);
bool appendGuideStep(GuideDocument& guide,const QImage& image,const QString& description,QString& error);
bool moveGuideStep(GuideDocument& guide,int from,int to);
bool writeGuideFile(const QString& path,const GuideDocument& guide,bool replace,QString& error);
bool readGuideFile(const QString& path,GuideDocument& guide,QString& error);
bool exportGuidePdf(const QString& path,const GuideDocument& guide,bool replace,QString& error);
}
