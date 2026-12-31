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
    QImage base(100,100,QImage::Format_ARGB32);base.fill(Qt::white);
    Annotation a{EditTool::Rectangle,{10,10},{20,20},Qt::red,2,{},true};
    Annotation b{EditTool::Rectangle,{15,15},{25,25},Qt::blue,2,{},true};
    check(hitAnnotation({a,b},QSize(100,100),{15,18})==1,"topmost visible outline hit");
    b.visible=false;check(hitAnnotation({a,b},QSize(100,100),{10,18})==0,"hidden layer skipped");
    check(hitAnnotation({a,b},QSize(100,100),{99,99})==-1,"miss");
    check(hitAnnotation({a},QSize(100,100),{15,15})==-1,"transparent rectangle interior is not a hit");
    Annotation diagonal{EditTool::Line,{10,10},{90,90},Qt::red,2,{},true};
    check(hitAnnotation({diagonal},QSize(100,100),{50,50})==0,"diagonal line geometry hit");
    check(hitAnnotation({diagonal},QSize(100,100),{10,90})==-1,"diagonal line bounding-box false positive rejected");
    Annotation ellipse{EditTool::Ellipse,{10,10},{50,50},Qt::red,2,{},true};
    check(hitAnnotation({ellipse},QSize(100,100),{30,30})==-1&&hitAnnotation({ellipse},QSize(100,100),{30,10})==0,
          "ellipse outline hit excludes transparent center");
    Annotation filledEllipse{EditTool::FilledEllipse,{10,10},{50,50},Qt::red,2,{},true};
    check(hitAnnotation({filledEllipse},QSize(100,100),{30,30})==0,"filled ellipse interior hit");
    Annotation customFilledRect{EditTool::Rectangle,{10,10},{90,90},Qt::red,2,{},true};customFilledRect.fillStyle=1;
    check(hitAnnotation({customFilledRect},QSize(100,100),{50,50})==0,"custom-filled outline rectangle hits its interior");
    Annotation emptyFilledRect{EditTool::FilledRectangle,{10,10},{90,90},Qt::red,2,{},true};emptyFilledRect.fillStyle=0;
    check(hitAnnotation({emptyFilledRect},QSize(100,100),{50,50})==-1&&hitAnnotation({emptyFilledRect},QSize(100,100),{10,50})==0,"no-fill rectangle selects only its outline");
    Annotation customFilledEllipse{EditTool::Ellipse,{10,10},{90,90},Qt::red,2,{},true};customFilledEllipse.fillStyle=1;
    check(hitAnnotation({customFilledEllipse},QSize(100,100),{50,50})==0&&hitAnnotation({customFilledEllipse},QSize(100,100),{10,10})==-1,"custom-filled ellipse follows its true interior");
    Annotation polygon{EditTool::Polygon,{10,10},{10,10},Qt::red,3,{},true,{{10,10},{90,10},{70,80},{10,10}}};
    check(validAnnotation(polygon,QSize(100,100),error),"closed polygon path validates");
    const auto polygonImage=renderAnnotations(base,{polygon},error);
    check(!polygonImage.isNull()&&polygonImage!=base,"outline polygon renders");
    check(hitAnnotation({polygon},QSize(100,100),{50,10})==0&&hitAnnotation({polygon},QSize(100,100),{50,40})==-1,
          "outline polygon hit excludes interior");
    auto customFilledPolygon=polygon;customFilledPolygon.fillStyle=1;
    check(hitAnnotation({customFilledPolygon},QSize(100,100),{50,40})==0,"custom-filled outline polygon hits its interior");
    auto filledPolygon=polygon;filledPolygon.tool=EditTool::FilledPolygon;
    const auto filledPolygonImage=renderAnnotations(base,{filledPolygon},error);
    check(!filledPolygonImage.isNull()&&hitAnnotation({filledPolygon},QSize(100,100),{50,40})==0,
          "filled polygon renders and hits interior");
    auto crossing=polygon;crossing.points={{10,10},{90,90},{10,90},{90,10},{10,10}};
    check(!validAnnotation(crossing,QSize(100,100),error),"self-intersecting polygon rejected");
    ImageDocument polygonDoc;check(polygonDoc.setImage(base,error)&&polygonDoc.addAnnotation(polygon,error),"polygon document created");
    const auto polygonPath=dir.filePath("polygon.capsnap");
    check(polygonDoc.saveProject(polygonPath,false,error),"polygon schema 2 project saved");
    ImageDocument polygonReopened;
    check(polygonReopened.openProject(polygonPath,error)&&polygonReopened.annotations().size()==1&&
          polygonReopened.annotations()[0].points==polygon.points,"polygon path project roundtrip");
    QFile polygonFile(polygonPath);check(polygonFile.open(QIODevice::ReadOnly),"read polygon project");
    const auto polygonBytes=polygonFile.readAll();polygonFile.close();
    check(polygonBytes.contains(R"("schema":2)"),"polygon uses existing schema 2 points field");
    Annotation gradientRect{EditTool::Rectangle,{10,10},{90,90},Qt::red,2,{},true};
    gradientRect.fillStyle=2;gradientRect.fillColor2=Qt::blue;
    const auto gradientImage=renderAnnotations(base,{gradientRect},error);
    const auto gradientStart=gradientImage.isNull()?QColor():gradientImage.pixelColor(20,20);
    const auto gradientEnd=gradientImage.isNull()?QColor():gradientImage.pixelColor(80,80);
    check(!gradientImage.isNull()&&gradientStart.red()>gradientStart.blue()&&gradientEnd.blue()>gradientEnd.red(),"linear gradient transitions between selected fill colors");
    Annotation hatchRect{EditTool::FilledRectangle,{10,10},{90,90},Qt::red,2,{},true};hatchRect.fillStyle=3;
    const auto hatchImage=renderAnnotations(base,{hatchRect},error);
    Annotation solidRect=hatchRect;solidRect.fillStyle=1;
    const auto solidImage=renderAnnotations(base,{solidRect},error);
    check(!hatchImage.isNull()&&!solidImage.isNull()&&hatchImage!=solidImage,"hatch fill differs from solid fill");
    auto noFillRect=solidRect;noFillRect.fillStyle=0;
    const auto noFillImage=renderAnnotations(base,{noFillRect},error);
    check(!noFillImage.isNull()&&noFillImage.pixelColor(50,50)==Qt::white,"no-fill leaves shape interior unchanged");
    auto gradientPolygon=polygon;gradientPolygon.fillStyle=2;gradientPolygon.color=Qt::red;gradientPolygon.fillColor2=Qt::green;
    const auto gradientPolygonImage=renderAnnotations(base,{gradientPolygon},error);
    const auto polygonGradientStart=gradientPolygonImage.isNull()?QColor():gradientPolygonImage.pixelColor(50,20);
    const auto polygonGradientEnd=gradientPolygonImage.isNull()?QColor():gradientPolygonImage.pixelColor(65,65);
    check(!gradientPolygonImage.isNull()&&polygonGradientStart.red()>polygonGradientStart.green()&&polygonGradientEnd.green()>polygonGradientEnd.red(),"gradient fill applies to polygon geometry");
    auto invalidFillStyle=solidRect;invalidFillStyle.fillStyle=4;
    auto unexpectedSecondary=solidRect;unexpectedSecondary.fillColor2=Qt::blue;
    check(!validAnnotation(invalidFillStyle,QSize(100,100),error)&&!validAnnotation(unexpectedSecondary,QSize(100,100),error),"unsupported fill styles and unexpected secondary colors are rejected");
    ImageDocument fillDoc;check(fillDoc.setImage(base,error)&&fillDoc.addAnnotation(gradientRect,error)&&fillDoc.addAnnotation(hatchRect,error),"custom fill layers added");
    auto solidGradient=gradientRect;solidGradient.fillStyle=1;solidGradient.fillColor2=QColor();
    check(fillDoc.updateAnnotation(0,solidGradient,error)&&fillDoc.undo()&&fillDoc.annotations()[0].fillStyle==2&&fillDoc.annotations()[0].fillColor2==QColor(Qt::blue)&&fillDoc.redo()&&fillDoc.annotations()[0].fillStyle==1&&fillDoc.undo(),"fill style and secondary color are undoable and redoable");
    const auto fillProject=dir.filePath("custom-fills.capsnap");check(fillDoc.saveProject(fillProject,false,error),"schema 7 fill project saved");
    QFile fillFile(fillProject);check(fillFile.open(QIODevice::ReadOnly),"read schema 7 project");const auto fillBytes=fillFile.readAll();fillFile.close();
    check(fillBytes.contains(R"("schema":7)")&&fillBytes.contains(R"("fillStyle":2)")&&fillBytes.contains(R"("fillStyle":3)")&&fillBytes.contains(R"("fillColor2":"#ff0000ff")"),"schema 7 stores fill styles and secondary color");
    ImageDocument fillReopened;check(fillReopened.openProject(fillProject,error)&&fillReopened.annotations().size()==2&&fillReopened.annotations()[0].fillStyle==2&&fillReopened.annotations()[0].fillColor2==QColor(Qt::blue)&&fillReopened.annotations()[1].fillStyle==3,"custom fill metadata survives schema 7 roundtrip");
    auto invalidGradient=gradientRect;invalidGradient.fillColor2=QColor();
    auto invalidNonShape=Annotation{EditTool::Line,{10,10},{80,80},Qt::red,2,{},true};invalidNonShape.fillStyle=1;
    check(!validAnnotation(invalidGradient,QSize(100,100),error)&&!validAnnotation(invalidNonShape,QSize(100,100),error),"invalid and non-shape fill metadata is rejected");
    Annotation stroke{EditTool::Pen,{10,10},{20,20},Qt::red,4,{},true,{{10,10},{30,5},{20,20}}};
    check(translateAnnotation(stroke,QSize(100,100),{100,-100},0,error),"bounded move");
    check(stroke.points[1]==QPoint(99,0)&&stroke.from==QPoint(79,5)&&stroke.to==QPoint(89,15),"all stroke points translated equally");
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
    Annotation styledCallout{EditTool::Callout,{10,10},{90,90},Qt::blue,5,"Aligned note",true};
    styledCallout.fontFamily=QStringLiteral("DejaVu Sans");styledCallout.textAlignment=2;styledCallout.bold=false;
    check(validAnnotation(styledCallout,base.size(),error),"text style fields validate");
    const auto styledRender=renderAnnotations(base,{styledCallout},error);
    check(!styledRender.isNull()&&styledRender!=base,"styled callout renders");
    ImageDocument styledDoc;check(styledDoc.setImage(base,error)&&styledDoc.addAnnotation(styledCallout,error),"styled document created");
    const auto styledPath=dir.filePath("styled.capsnap");
    check(styledDoc.saveProject(styledPath,false,error),"schema 5 text style project saved");
    ImageDocument styledReopened;
    check(styledReopened.openProject(styledPath,error)&&styledReopened.annotations().size()==1&&
          styledReopened.annotations()[0].fontFamily==QStringLiteral("DejaVu Sans")&&
          styledReopened.annotations()[0].textAlignment==2&&!styledReopened.annotations()[0].bold,
          "schema 5 text style exact roundtrip");
    QFile styledFile(styledPath);check(styledFile.open(QIODevice::ReadOnly),"read styled project");
    const auto styledBytes=styledFile.readAll();styledFile.close();
    check(styledBytes.contains(R"("schema":5)")&&styledBytes.contains(R"("fontFamily":"DejaVu Sans")"),
          "schema 5 style manifest fields");
    Annotation italicCallout=styledCallout;italicCallout.italic=true;italicCallout.underline=true;
    check(validAnnotation(italicCallout,base.size(),error),"italic and underline metadata validates");
    const auto italicRender=renderAnnotations(base,{italicCallout},error);
    check(!italicRender.isNull()&&italicRender!=styledRender,"italic and underline change rendered glyphs");
    ImageDocument italicDoc;check(italicDoc.setImage(base,error)&&italicDoc.addAnnotation(italicCallout,error),"italic callout document created");
    const auto italicPath=dir.filePath("italic.capsnap");
    check(italicDoc.saveProject(italicPath,false,error),"schema 6 italic project saved");
    QFile italicFile(italicPath);check(italicFile.open(QIODevice::ReadOnly),"read schema 6 project");
    const auto italicBytes=italicFile.readAll();italicFile.close();
    check(italicBytes.contains(R"("schema":6)")&&italicBytes.contains(R"("italic":true)")&&italicBytes.contains(R"("underline":true)"),"schema 6 stores italic and underline");
    ImageDocument italicReopened;
    check(italicReopened.openProject(italicPath,error)&&italicReopened.annotations().size()==1&&italicReopened.annotations()[0].italic&&italicReopened.annotations()[0].underline,"schema 6 italic exact roundtrip");
    auto invalidTextStyle=a;invalidTextStyle.italic=true;
    check(!validAnnotation(invalidTextStyle,base.size(),error),"non-text annotations reject italic metadata");
    Annotation pointText{EditTool::Text,{50,50},{50,50},Qt::black,4,"Align",true};
    pointText.fontFamily=QStringLiteral("DejaVu Sans");pointText.bold=false;
    const auto leftText=renderAnnotations(base,{pointText},error);
    pointText.textAlignment=1;const auto centerText=renderAnnotations(base,{pointText},error);
    pointText.textAlignment=2;const auto rightText=renderAnnotations(base,{pointText},error);
    check(!leftText.isNull()&&!centerText.isNull()&&!rightText.isNull()&&
          leftText!=centerText&&centerText!=rightText,"point text left/center/right alignment changes rendered pixels");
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
