#include "desktop/image_document.hpp"
#include "desktop/edit_operations.hpp"
#include "desktop/capture_support.hpp"
#include "desktop/capture_library.hpp"
#include <QDateTime>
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

    QImage red(8,8,QImage::Format_ARGB32); red.fill(Qt::red); red.setDevicePixelRatio(2);
    QImage blue(4,4,QImage::Format_ARGB32); blue.fill(Qt::blue);
    auto region=cropExactRegion(longImage,QRect(2,3,5,6),error);
    check(region.size()==QSize(5,6)&&region.pixel(0,0)==longImage.pixel(2,3),"exact region preserves physical pixels");
    check(cropExactRegion(longImage,QRect(-1,0,3,3),error).isNull(),"negative crop rejected");
    check(cropExactRegion(longImage,QRect(15,0,2,2),error).isNull(),"out of bounds crop rejected");
    auto composite=composeLogicalDisplays({{QRect(-4,-2,4,4),red},{QRect(2,0,4,4),blue}},error);
    check(composite.size()==QSize(10,6)&&composite.devicePixelRatio()==1,"mixed scale and negative origin composition");
    check(composite.pixelColor(0,0)==QColor(Qt::red)&&composite.pixelColor(6,2)==QColor(Qt::blue),"composition placement");
    check(composite.pixelColor(4,2).alpha()==0,"display gaps transparent");
    check(composeLogicalDisplays({{QRect(0,0,4,4),red},{QRect(3,3,4,4),blue}},error).isNull(),"overlapping display rejected");
    check(composeLogicalDisplays({{QRect(0,0,4,4),red},{QRect(1000000,0,4,4),blue}},error).isNull(),"oversized composite rejected");
    check(composeLogicalDisplays({},error).isNull(),"empty display list rejected");

    QString id;
    const auto libraryRoot=dir.filePath(QStringLiteral("library"));
    {
        CaptureLibrary library(libraryRoot);
        check(library.open(error),"local SQLite catalog opened");
        check(!library.add(source,QStringLiteral(" "),{},id,error),"empty catalog title rejected");
        check(library.add(source,QStringLiteral("Screen Example"),QStringLiteral("fixture"),id,error)&&!id.isEmpty(),"local snapshot saved");
        QString second;
        check(library.add(blue,QStringLiteral("Other"),{},second,error),"snapshot with empty tags saved");
        auto found=library.entries(QStringLiteral("EXAMPLE"),false,false,error);
        check(error.isEmpty()&&found.size()==1&&found.first().id==id&&found.first().width==24,"case insensitive catalog title search");
        check(library.entries(QStringLiteral("FIXTURE"),false,false,error).size()==1,"catalog tags search");
        check(library.entries(found.first().createdUtc.left(10),false,false,error).size()==2,"catalog date search");
        check(library.update(id,QStringLiteral("Renamed"),QStringLiteral("updated"),true,error),"metadata and favorite updated");
        check(library.entries({},true,false,error).size()==1,"favorite filtering");
        check(library.imagePath(QStringLiteral("../escape"),error).isEmpty(),"media path traversal rejected");
        ImageDocument stored;
        check(stored.load(library.imagePath(id,error),error)&&stored.image().pixel(3,4)==source.pixel(3,4),"catalog image roundtrip");
        check(library.setTrashed(id,true,error)&&library.entries({},false,true,error).size()==1,"reversible trash");
        check(library.imagePath(id,error).isEmpty(),"trashed image cannot open");
    }
    {
        CaptureLibrary library(libraryRoot);
        check(library.open(error),"catalog reopens");
        auto trashed=library.entries({},false,true,error);
        check(trashed.size()==1&&trashed.first().id==id&&trashed.first().favorite&&trashed.first().title==QStringLiteral("Renamed"),"catalog state persisted");
        check(library.setTrashed(id,false,error)&&!library.imagePath(id,error).isEmpty(),"restore snapshot from trash");
        check(library.entries(QStringLiteral("UPDATED"),true,false,error).size()==1,"restored metadata searchable");
    }
}
