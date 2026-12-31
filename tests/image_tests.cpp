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
    bool tolerantUsed=true;
    auto merged=appendScrollFrame(longImage.copy(0,0,16,40),longImage.copy(0,20,16,44),error,StitchAxis::Vertical,true,&tolerantUsed);
    check(merged.size()==longImage.size()&&merged==longImage&&!tolerantUsed,"exact scrolling merge reports exact match");
    auto sparseBase=longImage.copy(0,0,16,40);
    auto sparseNext=longImage.copy(0,20,16,44);
    sparseNext.setPixel(3,5,qRgb(220,15,90));
    bool sparseTolerantUsed=false;
    const auto sparseMerged=appendScrollFrame(sparseBase,sparseNext,error,StitchAxis::Vertical,true,&sparseTolerantUsed);
    check(sparseMerged.size()==longImage.size()&&sparseMerged==longImage&&sparseTolerantUsed,"sparse overlap change uses flagged high-confidence tolerant join");
    check(appendScrollFrame(sparseBase,sparseNext,error).isNull(),"local file append remains exact-only by default");
    QImage blank(16,40,QImage::Format_ARGB32);blank.fill(Qt::white);
    check(appendScrollFrame(blank,blank,error).isNull(),"ambiguous scrolling merge refused");
    const auto repeatedFrame=longImage.copy(0,0,16,40);
    check(appendScrollFrame(repeatedFrame,repeatedFrame,error).isNull(),"near-identical full-frame repeat is not mistaken for a tolerant scroll");
    QImage periodicA(16,64,QImage::Format_ARGB32),periodicB(16,64,QImage::Format_ARGB32);
    for(int y=0;y<64;++y){const int a=(y%4)*50,b=((y+2)%4)*50;for(int x=0;x<16;++x){periodicA.setPixel(x,y,qRgb(a,a,a));periodicB.setPixel(x,y,qRgb(b,b,b));}}
    check(appendScrollFrame(periodicA,periodicB,error).isNull(),"phase-shifted repeating content remains ambiguous and is refused");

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
    auto badSchema=bytes;check(badSchema.contains(R"("schema":1)"),"schema fixture found");badSchema.replace(R"("schema":1)",R"("schema":5)");reject(badSchema,"unsupported schema rejected");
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
    auto sparseWideBase=wide.copy(0,0,60,40);
    auto sparseWideNext=wide.copy(36,0,60,40);
    sparseWideNext.setPixel(5,10,qRgba(1,2,3,4));
    bool horizontalTolerantUsed=false;
    const auto tolerantHorizontal=appendScrollFrame(sparseWideBase,sparseWideNext,error,StitchAxis::Horizontal,true,&horizontalTolerantUsed);
    check(tolerantHorizontal==wide&&horizontalTolerantUsed,"horizontal sparse overlap uses flagged tolerant join");
    check(appendScrollFrame(sparseWideBase,sparseWideNext,error,StitchAxis::Horizontal).isNull(),"horizontal local file append remains exact-only by default");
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
    // Advanced layers and schema 2. All imagery and metadata are synthetic.
    QImage sheet(120,100,QImage::Format_ARGB32);sheet.fill(Qt::white);
    ImageDocument advanced;check(advanced.setImage(sheet,error),"advanced annotation fixture");
    Annotation pen{EditTool::Pen,QPoint(10,10),QPoint(60,20),Qt::blue,4,{},true,{QPoint(10,10),QPoint(30,30),QPoint(60,20)}};
    check(advanced.addAnnotation(pen,error)&&advanced.image().pixelColor(30,30)==QColor(Qt::blue),"freehand stroke renders through internal vertex");
    check(advanced.original()==sheet,"freehand preserves immutable original");
    auto invalidStroke=pen;invalidStroke.points[1]=QPoint(-1,20);
    check(!advanced.addAnnotation(invalidStroke,error)&&advanced.annotations().size()==1,"out of bounds path rejected");
    invalidStroke=pen;invalidStroke.points.assign(maxStrokePoints+1,QPoint(10,10));invalidStroke.points.back()=pen.to;
    check(!advanced.addAnnotation(invalidStroke,error),"overlong path refused");
    invalidStroke=pen;invalidStroke.points.back()=QPoint(61,20);
    check(!advanced.addAnnotation(invalidStroke,error),"path endpoint mismatch refused");
    auto marker=pen;marker.tool=EditTool::Marker;marker.color=Qt::red;
    check(advanced.addAnnotation(marker,error),"marker layer renders translucent stroke");
    Annotation callout{EditTool::Callout,QPoint(12,35),QPoint(100,70),Qt::blue,3,QStringLiteral("Fixture label"),true};
    check(advanced.addAnnotation(callout,error),"editable callout rendered");
    Annotation stepA{EditTool::Step,QPoint(20,85),QPoint(20,85),Qt::blue,3,QStringLiteral("9"),true};
    auto stepB=stepA;stepB.from=stepB.to=QPoint(90,85);stepB.text=QStringLiteral("7");
    check(advanced.addAnnotation(stepA,error)&&advanced.addAnnotation(stepB,error),"step markers rendered");
    check(advanced.moveAnnotation(3,4,error)&&advanced.renumberSteps(error)&&advanced.annotations()[3].text=="1"&&advanced.annotations()[4].text=="2","renumber steps in layer order");
    check(advanced.undo()&&advanced.annotations()[3].text=="7"&&advanced.annotations()[4].text=="9","renumber is one undo operation");
    check(advanced.redo(),"renumber redo");
    stepA.text="0";check(!advanced.addAnnotation(stepA,error),"invalid step marker rejected");
    const auto newProject=dir.filePath(QStringLiteral("advanced.capsnap"));
    check(advanced.saveProject(newProject,false,error),"schema 2 project saved");
    ImageDocument advancedReopen;
    check(advancedReopen.openProject(newProject,error)&&advancedReopen.annotations()[0].points==pen.points&&
          advancedReopen.annotations()[2].text==callout.text,"advanced layer data roundtrip");
    check(advancedReopen.image().convertToFormat(QImage::Format_ARGB32)==advanced.image().convertToFormat(QImage::Format_ARGB32),"advanced composite same-host roundtrip");
    QFile newFile(newProject);check(newFile.open(QIODevice::ReadOnly),"read schema2 fixture");const auto newBytes=newFile.readAll();newFile.close();
    check(newBytes.contains(R"("schema":2)")&&newBytes.contains(R"("points":)"),"schema2 encodes bounded paths");
    auto brokenPath=newBytes;check(brokenPath.contains(R"("schema":2)"),"schema field found");
    brokenPath.replace(R"("schema":2)",R"("schema":1)");
    QFile mismatch(dir.filePath(QStringLiteral("schema-mismatch.capsnap")));
    check(mismatch.open(QIODevice::WriteOnly),"write schema mismatch fixture");mismatch.write(brokenPath);mismatch.close();
    check(!advancedReopen.openProject(mismatch.fileName(),error)&&advancedReopen.annotations()[0].points==pen.points,"schema 1 refuses advanced objects and preserves document");
    auto invalidMoved=pen;for(auto& point:invalidMoved.points)point+=QPoint(2,3);invalidMoved.from=invalidMoved.points.front();invalidMoved.to=invalidMoved.points.back();
    check(advanced.updateAnnotation(0,invalidMoved,error)&&advanced.annotations()[0].from==QPoint(12,13),"stroke translation editable");
    check(advanced.undo()&&advanced.annotations()[0].points==pen.points,"stroke translation undo");

    ImageDocument effects;check(effects.setImage(sheet,error),"effect fixture");
    Annotation focus{EditTool::Spotlight,QPoint(30,30),QPoint(70,70),Qt::red,12,{},true};
    check(effects.addAnnotation(focus,error)&&effects.image().pixelColor(40,40)==QColor(Qt::white)&&effects.image().pixelColor(4,4).red()<255,"spotlight leaves interior unchanged and dims outside");
    Annotation filled{EditTool::FilledRectangle,QPoint(10,10),QPoint(25,25),Qt::green,4,{},true};
    check(effects.addAnnotation(filled,error)&&effects.image().pixelColor(15,15)==QColor(Qt::green),"filled rectangle is editable");
    filled.tool=EditTool::FilledEllipse;filled.from=QPoint(75,35);filled.to=QPoint(110,65);
    check(effects.addAnnotation(filled,error)&&effects.image().pixelColor(92,50)==QColor(Qt::green),"filled ellipse is editable");
    ImageDocument softened;QImage checker(32,32,QImage::Format_ARGB32);
    for(int y=0;y<32;++y)for(int x=0;x<32;++x)checker.setPixelColor(x,y,(x+y)%2?Qt::black:Qt::white);
    check(softened.setImage(checker,error),"blur fixture");
    Annotation blur{EditTool::Blur,QPoint(4,4),QPoint(27,27),Qt::black,4,{},true};
    check(softened.addAnnotation(blur,error)&&softened.image().pixelColor(12,12)!=checker.pixelColor(12,12)&&softened.image().pixelColor(0,0)==checker.pixelColor(0,0),"soft blur changes only selected region");
    auto rowCut=editImage(wide,EditTool::CutRows,QPoint(0,5),QPoint(10,9),Qt::red,1);
    auto colCut=editImage(wide,EditTool::CutColumns,QPoint(5,0),QPoint(9,10),Qt::red,1);
    check(rowCut.size()==QSize(96,35)&&rowCut.pixel(3,4)==wide.pixel(3,4)&&rowCut.pixel(3,5)==wide.pixel(3,10),"cut rows preserves exact alpha and joins edges");
    check(colCut.size()==QSize(91,40)&&colCut.pixel(4,3)==wide.pixel(4,3)&&colCut.pixel(5,3)==wide.pixel(10,3),"cut columns preserves exact alpha and joins edges");
    check(editImage(wide,EditTool::CutRows,QPoint(0,0),QPoint(1,39),Qt::red,1).isNull(),"cut whole dimension rejected");
    auto framed=addImageFrame(wide,3,4,Qt::blue,error);
    check(framed.size()==QSize(110,54)&&framed.pixel(17,17)==wide.pixel(10,10)&&framed.pixelColor(4,4)==QColor(Qt::blue),"border shadow frame preserves source pixels");
    check(addImageFrame(wide,-1,4,Qt::blue,error).isNull(),"invalid border refused");

    // A magnifying lens before a cover can duplicate source pixels outside the cover in
    // ordinary preview. Secure export masks the base before running that effect.
    QImage sensitive(64,64,QImage::Format_ARGB32);sensitive.fill(Qt::white);
    sensitive.setText(QStringLiteral("fixture-sensitive"),QStringLiteral("synthetic metadata"));
    for(int y=18;y<=25;++y)for(int x=18;x<=25;++x)sensitive.setPixelColor(x,y,Qt::red);
    ImageDocument privacy;check(privacy.setImage(sensitive,error),"secure export fixture");
    check(privacy.secureRedactionImage(error).isNull(),"secure export requires solid cover");
    Annotation lens{EditTool::Magnify,QPoint(8,8),QPoint(40,40),Qt::blue,1,{},true};
    Annotation mask{EditTool::Redact,QPoint(18,18),QPoint(25,25),Qt::black,4,{},true};
    check(privacy.addAnnotation(lens,error)&&privacy.addAnnotation(mask,error),"magnify and solid cover added");
    const auto hasRed=[](const QImage& image){
        for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x){
            const auto c=image.pixelColor(x,y);if(c.red()>200&&c.green()<80&&c.blue()<80)return true;
        }return false;
    };
    check(hasRed(privacy.image()),"ordinary render can expose enlarged earlier pixels");
    const auto safe=privacy.secureRedactionImage(error);
    check(!safe.isNull()&&!hasRed(safe)&&safe.pixelColor(20,20)==QColor(Qt::black),"cover applied before lens and last");
    const auto securePath=dir.filePath(QStringLiteral("redacted.png"));
    check(privacy.exportSecurePng(securePath,false,error)&&!privacy.exportSecurePng(securePath,false,error),"secure PNG explicit no overwrite");
    QImage decodedSecure(securePath);
    check(!decodedSecure.isNull()&&!decodedSecure.textKeys().contains(QStringLiteral("fixture-sensitive"))&&!hasRed(decodedSecure)&&decodedSecure.pixelColor(20,20)==QColor(Qt::black),"secure PNG reopened without source text metadata or red pixels");
    check(privacy.original().pixelColor(20,20)==QColor(Qt::red)&&privacy.annotations().size()==2,"secure PNG does not modify private original");
    mask.visible=false;check(privacy.updateAnnotation(1,mask,error)&&privacy.secureRedactionImage(error).isNull(),"hidden privacy layer blocks secure export");
    check(!privacy.exportSecurePng(dir.filePath(QStringLiteral("redacted.jpg")),false,error),"secure export rejects non-PNG");

}
