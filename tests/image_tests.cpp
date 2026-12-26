#include "desktop/image_document.hpp"
#include "desktop/edit_operations.hpp"
#include "desktop/capture_support.hpp"
#include "desktop/capture_library.hpp"
#include "desktop/capture_presets.hpp"
#include <QDateTime>
#include <QGuiApplication>
#include <QDataStream>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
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
    QGuiApplication app(argc, argv);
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

    ImageDocument layered;
    check(layered.setImage(source,error),"layered document set");
    Annotation cover{EditTool::Redact,QPoint(2,2),QPoint(12,12),Qt::black,4,{},true};
    Annotation highlight{EditTool::Highlight,QPoint(2,2),QPoint(12,12),Qt::red,4,{},true};
    check(layered.addAnnotation(cover,error)&&layered.image().pixelColor(4,4)==QColor(Qt::black),"editable solid cover rendered");
    check(layered.original()==source&&layered.base()==source,"original and base unchanged by layer");
    check(layered.addAnnotation(highlight,error)&&layered.annotations().size()==2&&layered.image().pixelColor(4,4)!=QColor(Qt::black),"second layer composites above first");
    check(layered.moveAnnotation(0,1,error)&&layered.image().pixelColor(4,4)==QColor(Qt::black),"layer reorder changes composite");
    cover.visible=false;
    check(layered.updateAnnotation(1,cover,error)&&layered.image().pixelColor(4,4)!=QColor(Qt::black),"layer visibility changes composite");
    check(layered.undo()&&layered.annotations()[1].visible&&layered.image().pixelColor(4,4)==QColor(Qt::black),"layer visibility undo");
    check(layered.redo()&&!layered.annotations()[1].visible,"layer visibility redo");
    auto recolored=highlight;recolored.color=Qt::blue;recolored.from=QPoint(14,14);recolored.to=QPoint(20,20);
    check(layered.updateAnnotation(0,recolored,error)&&layered.image().pixelColor(4,4)==source.pixelColor(4,4),"layer geometry and color edited");
    auto invalid=recolored;invalid.to=QPoint(999,999);
    check(!layered.updateAnnotation(0,invalid,error)&&layered.annotations()[0].to==QPoint(20,20),"invalid annotation leaves valid state");
    check(!layered.moveAnnotation(0,8,error),"invalid reorder rejected");
    check(layered.removeAnnotation(0,error)&&layered.annotations().size()==1,"delete layer");
    check(layered.undo()&&layered.annotations().size()==2,"undo deletion");
    const auto compositeBefore=layered.image().convertToFormat(QImage::Format_ARGB32);
    const auto projectPath=dir.filePath(QStringLiteral("layers.capsnap"));
    check(layered.saveProject(projectPath,false,error),"write editable project");
    check(!layered.saveProject(projectPath,false,error),"project overwrite rejected");
    check(!layered.saveProject(dir.filePath(QStringLiteral("wrong.png")),false,error),"project extension checked");
    ImageDocument project;
    check(project.openProject(projectPath,error),"editable project reopens");
    check(project.original().convertToFormat(QImage::Format_ARGB32)==source&&project.base().convertToFormat(QImage::Format_ARGB32)==source,"project preserves original and base pixels");
    check(project.annotations().size()==2&&!project.annotations()[1].visible&&project.annotations()[0].color==QColor(Qt::blue),"project preserves layer order visibility and color");
    check(project.image().convertToFormat(QImage::Format_ARGB32)==compositeBefore,"project reconstructs composite");
    check(!project.canUndo()&&!project.canRedo(),"session history not persisted");
    auto flattened=editImage(project.image(),EditTool::Crop,QPoint(1,1),QPoint(15,20),Qt::red,1);
    check(project.apply(flattened,error)&&project.annotations().empty()&&project.base().size()==QSize(15,20),"raster crop creates derived base");
    check(project.undo()&&project.annotations().size()==2&&project.base().size()==source.size(),"undo raster bake restores objects");
    check(project.redo()&&project.annotations().empty(),"redo raster bake");
    Annotation line{EditTool::Line,QPoint(1,1),QPoint(5,5),Qt::green,2,{},true};
    check(project.addAnnotation(line,error),"annotation on derived base");
    const auto derivedPath=dir.filePath(QStringLiteral("derived.capsnap"));
    check(project.saveProject(derivedPath,false,error),"project with distinct derived bitmap saved");
    ImageDocument derived;
    check(derived.openProject(derivedPath,error)&&derived.original().size()==source.size()&&derived.base().size()==QSize(15,20)&&derived.annotations().size()==1,"distinct original and base restored");
    check(derived.restoreOriginal(error)&&derived.annotations().empty()&&derived.image().convertToFormat(QImage::Format_ARGB32)==source,"restore immutable original after reopening");
    const auto unchanged=project.image();
    QFile good(projectPath);check(good.open(QIODevice::ReadOnly),"read valid project fixture");auto bytes=good.readAll();good.close();
    auto reject=[&](QByteArray data,const char* label){
        const auto broken=dir.filePath(QStringLiteral("broken.capsnap"));
        QFile f(broken);check(f.open(QIODevice::WriteOnly|QIODevice::Truncate),"write malformed fixture");f.write(data);f.close();
        check(!project.openProject(broken,error)&&project.image()==unchanged&&project.annotations().size()==1,label);
    };
    auto badMagic=bytes;badMagic[0]='X';reject(badMagic,"unknown magic rejected");
    reject(bytes.chopped(5),"truncated project rejected");
    reject(bytes+QByteArray("extra"),"trailing data rejected");
    auto badLength=bytes;badLength[8]=char(255);reject(badLength,"excessive manifest length rejected");
    auto badSchema=bytes;check(badSchema.contains(R"("schema":1)"),"schema fixture found");badSchema.replace(R"("schema":1)",R"("schema":2)");reject(badSchema,"unsupported schema rejected");
    auto badTool=bytes;check(badTool.contains("highlight"),"tool fixture found");badTool.replace("highlight","invalidxx");reject(badTool,"unknown annotation type rejected");
    check(layered.saveProject(projectPath,true,error),"authorized project replacement");

    ImageDocument words;
    QImage paper(220,100,QImage::Format_ARGB32);paper.fill(Qt::white);
    check(words.setImage(paper,error),"text fixture base");
    Annotation label{EditTool::Text,QPoint(5,50),QPoint(5,50),Qt::black,5,QStringLiteral("Local text"),true};
    check(words.addAnnotation(label,error)&&words.image().convertToFormat(QImage::Format_ARGB32)!=paper,"editable text rendered");
    label.text=QStringLiteral("Changed");
    check(words.updateAnnotation(0,label,error),"text property changed");
    const auto wordsPath=dir.filePath(QStringLiteral("text.capsnap"));
    check(words.saveProject(wordsPath,false,error),"text project saved");
    check(project.openProject(wordsPath,error)&&project.annotations()[0].text==label.text,"editable text roundtrip");
    check(project.image().convertToFormat(QImage::Format_ARGB32)==words.image().convertToFormat(QImage::Format_ARGB32),"text same-host render roundtrip");
    ImageDocument limit;
    check(limit.setImage(source,error),"layer count fixture");
    for(int i=0;i<maxAnnotations;++i)if(!limit.addAnnotation(line,error))check(false,"100 layer limit fill");
    check(limit.annotations().size()==maxAnnotations&&!limit.addAnnotation(line,error),"layer count bound enforced");

    QImage wide(96,40,QImage::Format_ARGB32);
    for(int y=0;y<wide.height();++y)for(int x=0;x<wide.width();++x)wide.setPixel(x,y,qRgba(x,y,(x*y)%251,(x+y)%256));
    const auto horizontal=appendScrollFrame(wide.copy(0,0,60,40),wide.copy(36,0,60,40),error,StitchAxis::Horizontal);
    check(horizontal==wide,"horizontal overlap reconstructs exact alpha pixels");
    auto wrongHeight=wide.copy(36,0,60,39);
    check(appendScrollFrame(wide.copy(0,0,60,40),wrongHeight,error,StitchAxis::Horizontal).isNull(),"horizontal unequal heights refused");
    QImage uniform(60,40,QImage::Format_ARGB32);uniform.fill(Qt::white);
    check(appendScrollFrame(uniform,uniform,error,StitchAxis::Horizontal).isNull(),"horizontal duplicate or ambiguous content refused");
    QImage changedFrame=wide.copy(36,0,60,40);changedFrame.setPixel(1,1,qRgb(251,251,251));
    check(appendScrollFrame(wide.copy(0,0,60,40),changedFrame,error,StitchAxis::Horizontal).isNull(),"horizontal mismatched overlap rejected");

    const auto presetPath=dir.filePath(QStringLiteral("settings/capture-presets.json"));
    std::vector<CapturePreset> presets;
    check(loadPresets(presetPath,presets,error)&&presets.size()==2,"missing settings use safe defaults");
    check(!QFileInfo::exists(presetPath)&&presets[0].functionKey==0,"defaults do not write file or enable shortcut");
    const CapturePreset fixed{QStringLiteral("Capture fixture"),PresetKind::FixedRegion,7,QRect(3,5,24,32),PresetOutput::ExportPrompt,8};
    presets.push_back(fixed);
    check(savePresets(presetPath,presets,error),"local presets saved atomically");
    std::vector<CapturePreset> reopenedPresets;
    check(loadPresets(presetPath,reopenedPresets,error)&&reopenedPresets.size()==3,"local presets reopen");
    const auto& p=reopenedPresets[2];
    check(p.name==fixed.name&&p.kind==fixed.kind&&p.delay==7&&p.region==fixed.region&&p.output==fixed.output&&p.functionKey==8,"fixed region preset fields roundtrip");
    auto conflict=presets;conflict[0].functionKey=8;
    check(!savePresets(presetPath,conflict,error),"duplicate global chord rejected");
    conflict=presets;conflict[0].name=QStringLiteral("REGION");
    check(!savePresets(presetPath,conflict,error),"case insensitive duplicate name rejected");
    conflict=presets;conflict[2].region=QRect(32760,0,24,32);
    check(!savePresets(presetPath,conflict,error),"out of bounds fixed preset rejected");
    check(loadPresets(presetPath,reopenedPresets,error)&&reopenedPresets.size()==3&&reopenedPresets[2].region==fixed.region,"failed settings changes preserve prior file");
    QFile malformedPreset(presetPath);check(malformedPreset.open(QIODevice::WriteOnly|QIODevice::Truncate),"create invalid preset fixture");
    malformedPreset.write(R"({"schema":2,"presets":[]})");malformedPreset.close();
    check(!loadPresets(presetPath,reopenedPresets,error)&&reopenedPresets.size()==3,"unknown settings schema preserves prior model");
    check(savePresets(presetPath,{},error)&&loadPresets(presetPath,reopenedPresets,error)&&reopenedPresets.empty(),"explicitly empty preset list persists");
}
