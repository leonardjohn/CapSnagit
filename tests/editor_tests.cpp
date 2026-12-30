#include "desktop/editor_tools.hpp"
#include "desktop/image_document.hpp"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QImage>
#include <iostream>
#include <cstdlib>
using namespace capsnag;
static void check(bool pass,const char* name){
    if(!pass){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    QTemporaryDir dir;check(dir.isValid(),"temporary folder");
    for(int zoom:{25,50,100,150,200}){
        auto rect=imageDisplayRect(QSize(800,600),QSize(200,100),zoom);
        check(rect.size()==QSize(2*zoom,zoom),"zoom size");
        check(imageCoordinate(rect,QSize(200,100),rect.topLeft())==QPoint(0,0),"map start");
        check(imageCoordinate(rect,QSize(200,100),rect.topLeft()+QPoint(rect.width()/2,rect.height()/2))==QPoint(100,(rect.height()/2)*100/rect.height()),"map center");
        check(imageCoordinate(rect,QSize(200,100),rect.bottomRight()+QPoint(1,1))==QPoint(199,99),"clamp end");
    }
    const auto fit=imageDisplayRect(QSize(824,624),QSize(200,100),0);
    check(fit==QRect(12,112,800,400),"fit and letterbox");
    check(imageDisplayRect(QSize(100,100),QSize(10,10),99).isEmpty(),"invalid zoom");
    check(imageDisplayRect(QSize(100,100),QSize(32768,1),0).height()==1,"thin image stays visible");
    QString error;
    Annotation a{EditTool::Rectangle,{10,10},{20,20},Qt::red,2,{},true};
    Annotation b{EditTool::Rectangle,{15,15},{25,25},Qt::blue,2,{},true};
    check(hitAnnotation({a,b},QSize(100,100),{18,18})==1,"topmost visible hit");
    b.visible=false;check(hitAnnotation({a,b},QSize(100,100),{18,18})==0,"hidden layer skipped");
    check(hitAnnotation({a,b},QSize(100,100),{99,99})==-1,"miss");
    Annotation callout{EditTool::Callout,{12,12},{82,76},Qt::red,4,"Move this explanation",true};
    check(supportsEndpointHandles(EditTool::Callout)&&supportsEndpointHandles(EditTool::Arrow)&&supportsEndpointHandles(EditTool::Line)&&!supportsEndpointHandles(EditTool::Rectangle),"endpoint handles are limited to line, arrow and callout types");
    check(hitAnnotation({callout},QSize(100,100),callout.from)==0&&hitAnnotation({callout},QSize(100,100),callout.to)==0,"callout text anchor and leader target are selectable");
    Annotation leftCallout=callout;leftCallout.textAlignment=0;Annotation rightCallout=callout;rightCallout.textAlignment=2;
    QImage calloutBase(100,100,QImage::Format_ARGB32);calloutBase.fill(Qt::white);
    const auto leftCalloutImage=renderAnnotations(calloutBase,{leftCallout},error);
    const auto rightCalloutImage=renderAnnotations(calloutBase,{rightCallout},error);
    check(!leftCalloutImage.isNull()&&!rightCalloutImage.isNull()&&leftCalloutImage!=rightCalloutImage,"callout alignment changes rendered text placement");
    check(hitAnnotation({leftCallout},QSize(100,100),{90,30})==0,"expanded aligned callout text box remains selectable");
    Annotation stroke{EditTool::Pen,{10,10},{20,20},Qt::red,4,{},true,{{10,10},{30,5},{20,20}}};
    check(translateAnnotation(stroke,QSize(100,100),{100,-100},0,error),"bounded move");
    check(stroke.points[1]==QPoint(99,0)&&stroke.from==QPoint(79,5)&&stroke.to==QPoint(89,15),"all stroke points translated equally");
    Annotation polygon{EditTool::Polygon,{10,10},{10,80},Qt::red,3,{},true,{{10,10},{80,10},{80,80},{10,80}}};
    check(validAnnotation(polygon,QSize(100,100),error)&&isStrokeTool(EditTool::Polygon)&&annotationName(EditTool::Polygon)=="polygon","filled polygon is a validated point-based annotation");
    QImage polygonBase(100,100,QImage::Format_ARGB32);polygonBase.fill(Qt::white);
    const auto polygonImage=renderAnnotations(polygonBase,{polygon},error);
    check(!polygonImage.isNull()&&polygonImage.pixelColor(40,40)==Qt::red&&polygonImage.pixelColor(90,90)==Qt::white,"polygon fills its interior and preserves outside pixels");
    auto shortPolygon=polygon;shortPolygon.points.resize(2);shortPolygon.to=shortPolygon.points.back();
    auto flatPolygon=polygon;flatPolygon.points={{10,10},{40,40},{80,80}};flatPolygon.to=flatPolygon.points.back();
    check(!validAnnotation(shortPolygon,QSize(100,100),error)&&!validAnnotation(flatPolygon,QSize(100,100),error),"polygon rejects fewer than three distinct vertices and zero area");
    ImageDocument polygonDoc;check(polygonDoc.setImage(polygonBase,error)&&polygonDoc.addAnnotation(polygon,error),"polygon added to document");
    const auto polygonProject=dir.filePath("polygon.capsnap");check(polygonDoc.saveProject(polygonProject,false,error),"polygon schema 2 project saved");
    QFile polygonFile(polygonProject);check(polygonFile.open(QIODevice::ReadOnly),"read polygon project");const auto polygonBytes=polygonFile.readAll();polygonFile.close();
    check(polygonBytes.contains(R"("schema":2)"),"polygon reuses existing point-based project schema");
    ImageDocument polygonReopened;check(polygonReopened.openProject(polygonProject,error)&&polygonReopened.annotations().size()==1&&polygonReopened.annotations()[0].tool==EditTool::Polygon&&polygonReopened.annotations()[0].points.size()==4,"polygon geometry survives project roundtrip");
    Annotation gradientRect{EditTool::Rectangle,{10,10},{90,90},Qt::red,2,{},true};gradientRect.fillStyle=2;gradientRect.fillColor2=Qt::blue;
    const auto gradientImage=renderAnnotations(polygonBase,{gradientRect},error);
    const auto gradientStart=gradientImage.pixelColor(20,20),gradientEnd=gradientImage.pixelColor(80,80);
    check(!gradientImage.isNull()&&gradientStart.red()>gradientStart.blue()&&gradientEnd.blue()>gradientEnd.red(),"linear gradient transitions between selected fill colors");
    Annotation hatchRect{EditTool::FilledRectangle,{10,10},{90,90},Qt::red,2,{},true};hatchRect.fillStyle=3;
    const auto hatchImage=renderAnnotations(polygonBase,{hatchRect},error);
    Annotation solidRect=hatchRect;solidRect.fillStyle=1;
    const auto solidImage=renderAnnotations(polygonBase,{solidRect},error);
    check(!hatchImage.isNull()&&!solidImage.isNull()&&hatchImage!=solidImage,"hatch fill differs from solid fill");
    ImageDocument fillDoc;check(fillDoc.setImage(polygonBase,error)&&fillDoc.addAnnotation(gradientRect,error)&&fillDoc.addAnnotation(hatchRect,error),"custom fill layers added");
    const auto fillProject=dir.filePath("custom-fills.capsnap");check(fillDoc.saveProject(fillProject,false,error),"schema 8 fill project saved");
    QFile fillFile(fillProject);check(fillFile.open(QIODevice::ReadOnly),"read schema 8 project");const auto fillBytes=fillFile.readAll();fillFile.close();
    check(fillBytes.contains(R"("schema":8)")&&fillBytes.contains(R"("fillStyle":2)")&&fillBytes.contains(R"("fillStyle":3)")&&fillBytes.contains(R"("fillColor2":"#ff0000ff")"),"schema 8 stores fill styles and secondary color");
    ImageDocument fillReopened;check(fillReopened.openProject(fillProject,error)&&fillReopened.annotations().size()==2&&fillReopened.annotations()[0].fillStyle==2&&fillReopened.annotations()[0].fillColor2==QColor(Qt::blue)&&fillReopened.annotations()[1].fillStyle==3,"custom fill metadata survives schema 8 roundtrip");
    auto invalidGradient=gradientRect;invalidGradient.fillColor2=QColor();
    auto invalidNonShape=Annotation{EditTool::Line,{10,10},{80,80},Qt::red,2,{},true};invalidNonShape.fillStyle=1;
    check(!validAnnotation(invalidGradient,QSize(100,100),error)&&!validAnnotation(invalidNonShape,QSize(100,100),error),"invalid and non-shape fill metadata is rejected");
    check(translateAnnotation(a,QSize(100,100),{7,5},8,error)&&a.from==QPoint(16,16),"snap anchor");
    check(alignAnnotation(a,QSize(100,100),LayerAlign::Right,error)&&a.to.x()==99,"align right");
    check(alignAnnotation(a,QSize(100,100),LayerAlign::VerticalCenter,error)&&a.from.y()==44,"align center");
    const auto prior=a.from;check(!translateAnnotation(a,QSize(100,100),{1,1},7,error)&&a.from==prior,"invalid grid preserves layer");
    QImage synthetic(192,192,QImage::Format_ARGB32);synthetic.fill(Qt::transparent);
    for(int y=48;y<144;++y)for(int x=48;x<144;++x)synthetic.setPixelColor(x,y,QColor("#258c80"));
    synthetic.setText("fixture","private test metadata");
    const auto input=dir.filePath("stamp.png");check(synthetic.save(input),"write synthetic stamp");
    QByteArray bytes;check(importStamp(input,bytes,error)&&bytes.size()<=maxStampPngBytes,"bounded stamp import");
    const auto stamp=decodeStamp(bytes);check(stamp.size()==QSize(96,96)&&stamp.pixelColor(0,0).alpha()==0&&stamp.pixelColor(48,48)==QColor("#258c80"),"stamp dimensions and alpha");
    check(stamp.textKeys().isEmpty(),"stamp strips metadata");
    check(!validStamp("custom",QByteArray("invalid"))&&!validStamp("unknown",{})&&!validStamp("check",bytes),"invalid stamps rejected");
    QImage base(100,100,QImage::Format_ARGB32);base.fill(Qt::white);
    ImageDocument lineDoc;check(lineDoc.setImage(base,error),"line document image");
    Annotation line{EditTool::ArrowDouble,{10,20},{80,60},QColor("#123456"),5,{},true};
    check(lineDoc.addAnnotation(line,error),"editable double-ended arrow added");
    auto movedLine=line;movedLine.from={14,25};
    check(lineDoc.updateAnnotation(0,movedLine,error)&&lineDoc.annotations()[0].from==QPoint(14,25)&&lineDoc.annotations()[0].to==QPoint(80,60),"endpoint update changes only the selected anchor");
    check(lineDoc.undo()&&lineDoc.annotations()[0].from==QPoint(10,20)&&lineDoc.redo()&&lineDoc.annotations()[0].from==QPoint(14,25),"endpoint update is one undoable and redoable edit");
    const auto lineProject=dir.filePath("line-endpoints.capsnap");
    check(lineDoc.saveProject(lineProject,false,error),"endpoint project saved");
    ImageDocument lineReopened;check(lineReopened.openProject(lineProject,error)&&lineReopened.annotations().size()==1&&lineReopened.annotations()[0].tool==EditTool::ArrowDouble&&lineReopened.annotations()[0].from==QPoint(14,25)&&lineReopened.annotations()[0].to==QPoint(80,60)&&lineReopened.annotations()[0].color==QColor("#123456")&&lineReopened.annotations()[0].thickness==5,"endpoint geometry and arrow style survive project roundtrip");
    Annotation textBox{EditTool::Text,{10,10},{90,50},Qt::black,4,"Aligned text",true};textBox.textAlignment=2;
    Annotation leftText=textBox;leftText.textAlignment=0;
    const auto leftTextImage=renderAnnotations(base,{leftText},error);
    const auto rightTextImage=renderAnnotations(base,{textBox},error);
    check(!leftTextImage.isNull()&&!rightTextImage.isNull()&&leftTextImage!=rightTextImage,"text box alignment changes rendered text placement");
    check(hitAnnotation({textBox},base.size(),{85,45})==0,"explicit text box bounds are selectable");
    Annotation alignedCallout=callout;alignedCallout.textAlignment=1;
    ImageDocument textDoc;check(textDoc.setImage(base,error)&&textDoc.addAnnotation(textBox,error)&&textDoc.addAnnotation(alignedCallout,error),"aligned text and callout annotations added");
    auto leftAlignedText=textBox;leftAlignedText.textAlignment=0;
    check(textDoc.updateAnnotation(0,leftAlignedText,error)&&textDoc.undo()&&textDoc.annotations()[0].textAlignment==2&&textDoc.redo()&&textDoc.annotations()[0].textAlignment==0&&textDoc.undo()&&textDoc.annotations()[0].textAlignment==2,"text alignment change is undoable and redoable");
    const auto textProject=dir.filePath("aligned-text.capsnap");
    check(textDoc.saveProject(textProject,false,error),"schema 5 text project saved");
    QFile textFile(textProject);check(textFile.open(QIODevice::ReadOnly),"read schema 5 project");const auto textBytes=textFile.readAll();textFile.close();
    check(textBytes.contains(R"("schema":5)")&&textBytes.contains(R"("textAlignment":2)"),"schema 5 manifest stores text alignment");
    ImageDocument textReopened;check(textReopened.openProject(textProject,error)&&textReopened.annotations().size()==2&&textReopened.annotations()[0].textAlignment==2&&textReopened.annotations()[0].from==QPoint(10,10)&&textReopened.annotations()[0].to==QPoint(90,50)&&textReopened.annotations()[1].textAlignment==1,"text and callout alignment survive schema 5 project roundtrip");
    Annotation fontText=textBox;fontText.fontFamily="Sans Serif";fontText.fontWeight=0;
    Annotation fontCallout=alignedCallout;fontCallout.fontFamily="Serif";fontCallout.fontWeight=1;
    const auto fontTextImage=renderAnnotations(base,{fontText},error);
    check(!fontTextImage.isNull()&&fontTextImage.size()==base.size(),"font family and weight are accepted by the text renderer");
    ImageDocument fontDoc;check(fontDoc.setImage(base,error)&&fontDoc.addAnnotation(fontText,error)&&fontDoc.addAnnotation(fontCallout,error),"font-styled text and callout layers added");
    auto changedFont=fontText;changedFont.fontFamily="Serif";changedFont.fontWeight=1;
    check(fontDoc.updateAnnotation(0,changedFont,error)&&fontDoc.undo()&&fontDoc.annotations()[0].fontFamily=="Sans Serif"&&fontDoc.annotations()[0].fontWeight==0&&fontDoc.redo()&&fontDoc.annotations()[0].fontFamily=="Serif"&&fontDoc.annotations()[0].fontWeight==1&&fontDoc.undo(),"font family and weight changes are undoable and redoable");
    const auto fontProject=dir.filePath("font-styles.capsnap");check(fontDoc.saveProject(fontProject,false,error),"schema 6 font project saved");
    QFile fontFile(fontProject);check(fontFile.open(QIODevice::ReadOnly),"read schema 6 project");const auto fontBytes=fontFile.readAll();fontFile.close();
    check(fontBytes.contains(R"("schema":6)")&&fontBytes.contains(R"("fontFamily":"Sans Serif")")&&fontBytes.contains(R"("fontWeight":0)"),"schema 6 manifest stores font metadata");
    Annotation styledText=fontText;styledText.fontItalic=true;styledText.fontUnderline=true;
    Annotation styledCallout=fontCallout;styledCallout.fontItalic=true;
    const auto styledImage=renderAnnotations(base,{styledText},error);
    check(!styledImage.isNull()&&styledImage!=fontTextImage,"italic and underline change rendered text");
    ImageDocument styleDoc;check(styleDoc.setImage(base,error)&&styleDoc.addAnnotation(styledText,error)&&styleDoc.addAnnotation(styledCallout,error),"italic and underlined layers added");
    const auto styleProject=dir.filePath("font-styles-v7.capsnap");check(styleDoc.saveProject(styleProject,false,error),"schema 7 font style project saved");
    QFile schema7File(styleProject);check(schema7File.open(QIODevice::ReadOnly),"read schema 7 project");const auto styleBytes=schema7File.readAll();schema7File.close();
    check(styleBytes.contains(R"("schema":7)")&&styleBytes.contains(R"("fontItalic":true)")&&styleBytes.contains(R"("fontUnderline":true)"),"schema 7 manifest stores italic and underline");
    ImageDocument styleReopened;check(styleReopened.openProject(styleProject,error)&&styleReopened.annotations().size()==2&&styleReopened.annotations()[0].fontItalic&&styleReopened.annotations()[0].fontUnderline&&styleReopened.annotations()[1].fontItalic&&!styleReopened.annotations()[1].fontUnderline,"italic and underline survive schema 7 roundtrip");
    ImageDocument fontReopened;check(fontReopened.openProject(fontProject,error)&&fontReopened.annotations().size()==2&&fontReopened.annotations()[0].fontFamily=="Sans Serif"&&fontReopened.annotations()[0].fontWeight==0&&fontReopened.annotations()[1].fontFamily=="Serif"&&fontReopened.annotations()[1].fontWeight==1,"font family and weight survive schema 6 roundtrip");
    auto invalidAlignment=Annotation{EditTool::Rectangle,{10,10},{30,30},Qt::red,2,{},true};invalidAlignment.textAlignment=2;
    check(!validAnnotation(invalidAlignment,base.size(),error),"non-text annotations reject text alignment metadata");
    auto invalidFont=Annotation{EditTool::Rectangle,{10,10},{30,30},Qt::red,2,{},true};invalidFont.fontFamily="Sans Serif";
    check(!validAnnotation(invalidFont,base.size(),error),"non-text annotations reject font metadata");
    invalidFont.fontFamily.clear();invalidFont.fontItalic=true;
    check(!validAnnotation(invalidFont,base.size(),error),"non-text annotations reject italic and underline metadata");
    auto longFont=fontText;longFont.fontFamily=QString(129,QLatin1Char('x'));
    auto invalidWeight=fontText;invalidWeight.fontWeight=2;
    auto controlFont=fontText;controlFont.fontFamily=QStringLiteral("Bad\nFont");
    check(!validAnnotation(longFont,base.size(),error)&&!validAnnotation(invalidWeight,base.size(),error)&&!validAnnotation(controlFont,base.size(),error),"font metadata rejects overlong, control-character and unsupported values");
    Annotation invalidPointText{EditTool::Text,{10,10},{10,10},Qt::black,4,"Point text",true};invalidPointText.textAlignment=1;
    check(!validAnnotation(invalidPointText,base.size(),error),"point-text annotations reject explicit box alignment");
    ImageDocument doc;check(doc.setImage(base,error),"document image");
    Annotation custom{EditTool::Stamp,{2,2},{97,97},Qt::red,4,"custom",true,{},bytes};
    check(doc.addAnnotation(custom,error)&&doc.image().pixelColor(50,50)==QColor("#258c80")&&doc.image().pixelColor(2,2)==QColor(Qt::white),"custom stamp rendering");
    Annotation icon{EditTool::Stamp,{10,10},{30,30},Qt::red,4,"check",true};
    check(doc.addAnnotation(icon,error),"vector stamp added");
    for(const auto& id:originalStampIds()){auto layer=icon;layer.text=id;auto rendered=renderAnnotations(base,{layer},error);check(!rendered.isNull()&&rendered!=base,"original symbol rendered");}
    check(doc.undo()&&doc.annotations().size()==1&&doc.redo()&&doc.annotations().size()==2,"stamp undo redo");
    const auto project=dir.filePath("stamps.capsnap");check(doc.saveProject(project,false,error),"schema 3 saved");
    ImageDocument reopened;check(reopened.openProject(project,error)&&reopened.annotations().size()==2&&reopened.annotations()[0].asset==bytes&&reopened.image()==doc.image(),"schema 3 exact roundtrip");
    QFile f(project);check(f.open(QIODevice::ReadOnly),"read project");const auto file=f.readAll();f.close();
    check(file.contains(R"("schema":3)")&&file.contains(R"("stampPng":)"),"schema 3 manifest");
    auto reject=[&](QByteArray malformed,const QString& name){QFile bad(dir.filePath(name));check(bad.open(QIODevice::WriteOnly)&&bad.write(malformed)==malformed.size(),"write bad project fixture");bad.close();check(!reopened.openProject(bad.fileName(),error)&&reopened.annotations()[0].asset==bytes,"bad project preserves current document");};
    auto bad=file;const auto encoded=bytes.toBase64();const auto pos=bad.indexOf(encoded);check(pos>=0,"find stamp base64");bad[pos]='!';reject(bad,"bad-asset.capsnap");
    bad=file;bad.replace(R"("schema":3)",R"("schema":2)");reject(bad,"bad-schema.capsnap");
    a.asset=bytes;check(!validAnnotation(a,base.size(),error),"non-stamp cannot carry asset");
    auto stylesPath=dir.filePath("styles.json");std::vector<EditorStyle> styles={{"Review",QColor("#aa445566"),12},{"Note",Qt::blue,2}},loaded;
    check(saveStyles(stylesPath,styles,error)&&loadStyles(stylesPath,loaded,error)&&loaded.size()==2&&loaded[0].color==styles[0].color&&loaded[0].width==12,"quick style persistence and alpha");
    auto duplicate=styles;duplicate.push_back({"review",Qt::black,2});check(!saveStyles(stylesPath,duplicate,error),"case-insensitive duplicate refused");
    check(loadStyles(stylesPath,loaded,error)&&loaded.size()==2,"failed save preserves styles");
    QFile styleFile(stylesPath);check(styleFile.open(QIODevice::WriteOnly|QIODevice::Truncate),"write malformed styles");styleFile.write(R"({"schema":2,"styles":[]})");styleFile.close();
    check(!loadStyles(stylesPath,loaded,error)&&loaded.size()==2,"unknown style schema preserves model");
    check(styleable(EditTool::Stamp)&&!styleable(EditTool::Redact)&&!styleable(EditTool::Pixelate),"privacy effects not brush styled");
    return 0;
}
