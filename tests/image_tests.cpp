#include "desktop/image_document.hpp"
#include "desktop/edit_operations.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
#include <cstdlib>
using namespace capsnag;
void check(bool ok, const char* name) {
    if (!ok) { std::cerr << "FAIL: " << name << '\n'; std::exit(1); }
    std::cout << "PASS: " << name << '\n';
}
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    check(dir.isValid(), "temporary directory");
    ImageDocument doc;
    QString error;
    const auto path = dir.filePath(QStringLiteral("test.png"));
    check(!doc.exportPng(path, false, error), "empty export rejected");
    QImage source(24, 32, QImage::Format_ARGB32);
    source.fill(qRgba(11, 22, 33, 255));
    check(doc.setImage(source, error), "set image");
    check(doc.exportPng(path, false, error), "export PNG");
    check(!doc.exportPng(path, false, error), "existing file rejected");
    ImageDocument reopened;
    check(reopened.load(path, error), "load encoded PNG");
    check(reopened.image().size() == source.size(), "PNG size roundtrip");
    check(reopened.image().pixel(3, 4) == source.pixel(3, 4), "PNG pixel roundtrip");
    check(!reopened.load(dir.filePath(QStringLiteral("missing.png")), error), "missing image rejected");
    check(reopened.image().size() == source.size(), "failed import preserves prior image");
    QFile bad(dir.filePath(QStringLiteral("bad.png")));
    check(bad.open(QIODevice::WriteOnly), "create malformed fixture");
    bad.write("not a PNG");
    bad.close();
    check(!reopened.load(bad.fileName(), error), "malformed image rejected");
    check(!doc.exportPng(dir.filePath(QStringLiteral("invalid.jpg")), true, error), "non-PNG suffix rejected");
    check(doc.exportPng(path, true, error), "authorized replacement");
    check(!doc.setImage(QImage(), error), "empty image rejected");
    auto changed=editImage(source, EditTool::Redact, QPoint(3,4),QPoint(8,10),Qt::red,4);
    check(!changed.isNull() && changed.pixelColor(4,5)==QColor(Qt::black), "solid cover black pixel");
    check(changed.pixelColor(1,1)==source.pixelColor(1,1), "cover preserves outside pixels");
    check(doc.apply(changed,error),"edit applied");
    check(doc.canUndo() && doc.undo() && doc.image().pixelColor(4,5)==source.pixelColor(4,5),"undo restores original pixel");
    check(doc.canRedo() && doc.redo() && doc.image().pixelColor(4,5)==QColor(Qt::black),"redo restores edited pixel");
    auto cropped=editImage(source, EditTool::Crop,QPoint(2,3),QPoint(9,12),Qt::red,1);
    check(cropped.size()==QSize(8,10),"crop dimensions");
    check(doc.apply(cropped,error)&&doc.workspace().width()==8,"edit dimensions tracked");
    check(doc.restoreOriginal(error)&&doc.image().size()==source.size(),"restore original");
    QImage longImage(16,64,QImage::Format_ARGB32);
    for(int y=0;y<longImage.height();++y)for(int x=0;x<longImage.width();++x)longImage.setPixel(x,y,qRgb(y,x,(y+x)%256));
    auto merged=appendScrollFrame(longImage.copy(0,0,16,40),longImage.copy(0,20,16,44),error);
    check(merged.size()==longImage.size()&&merged==longImage,"exact scrolling merge");
    QImage blank(16,40,QImage::Format_ARGB32);blank.fill(Qt::white);
    check(appendScrollFrame(blank,blank,error).isNull(),"ambiguous scrolling merge refused");
}
