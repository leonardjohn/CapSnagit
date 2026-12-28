#include "desktop/ocr.hpp"
#include "desktop/image_document.hpp"
#include <QGuiApplication>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){
    if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    const QSize size(300,200);QString error;
    std::vector<OcrWord> words={
        {1,1,1,1,QRect(5,5,20,10),95,QStringLiteral("[a.b]")},
        {1,1,1,2,QRect(30,5,20,10),80,QStringLiteral("Private")},
        {1,1,1,3,QRect(55,5,20,10),70,QStringLiteral("Note")},
        {1,1,2,1,QRect(5,25,25,10),99,QStringLiteral("Next")},
        {1,1,3,1,QRect(5,45,40,10),88,QStringLiteral("aaaa")},
        {1,1,4,1,QRect(5,65,25,10),91,QStringLiteral("本地文字")},
        {1,1,5,1,QRect(5,85,15,10),91,QStringLiteral("x")},
        {1,1,5,2,QRect(25,85,15,10),91,QStringLiteral("x")},
        {1,1,5,3,QRect(45,85,15,10),91,QStringLiteral("x")}
    };
    std::vector<SensitiveMatch> matches;
    check(findLiteralOcrMatches(words,size,QStringLiteral("private note"),false,matches,error)&&matches.size()==1&&
          matches[0].box==QRect(28,3,49,14)&&matches[0].confidence==70&&matches[0].text==QStringLiteral("Private Note"),"case-insensitive multiword union padded; minimum confidence");
    check(findLiteralOcrMatches(words,size,QStringLiteral("private note"),true,matches,error)&&matches.empty(),"case-sensitive mismatch");
    check(findLiteralOcrMatches(words,size,QStringLiteral(" rivate "),true,matches,error)&&matches.size()==1&&matches[0].box==QRect(28,3,24,14),"trimmed substring selects whole word");
    check(findLiteralOcrMatches(words,size,QStringLiteral("[a.b]"),true,matches,error)&&matches.size()==1&&matches[0].box==QRect(3,3,24,14),"regex metacharacters treated literally");
    check(findLiteralOcrMatches(words,size,QStringLiteral("Note Next"),false,matches,error)&&matches.empty(),"never crosses OCR line");
    check(findLiteralOcrMatches(words,size,QStringLiteral("a"),true,matches,error)&&matches.size()==3,"same word repeated hits deduplicate by box");
    check(findLiteralOcrMatches(words,size,QStringLiteral("文字"),true,matches,error)&&matches.size()==1&&matches[0].box==QRect(3,63,29,14),"Unicode literal inside a word");
    check(findLiteralOcrMatches(words,size,QStringLiteral("x x"),true,matches,error)&&matches.size()==2,"overlapping phrases both detected");
    auto previous=matches;
    check(!findLiteralOcrMatches(words,size,QStringLiteral("x\nx"),true,matches,error)&&
          !findLiteralOcrMatches(words,size,QString(257,QChar(u'x')),true,matches,error)&&
          !findLiteralOcrMatches(words,size,QStringLiteral(" "),true,matches,error)&&matches.size()==previous.size(),"invalid query leaves previous model unchanged");
    auto invalid=words;invalid[0].box=QRect(-1,0,10,10);
    check(!findLiteralOcrMatches(invalid,size,QStringLiteral("x"),false,matches,error)&&matches.size()==previous.size(),"invalid geometry refused");
    std::vector<OcrWord> many;
    for(int i=0;i<maxOcrMatches+1;++i)many.push_back({1,1,i+1,1,QRect(5,i*3,10,1),90,QStringLiteral("x")});
    check(!findLiteralOcrMatches(many,QSize(300,500),QStringLiteral("x"),true,matches,error)&&matches.size()==previous.size(),"distinct region cap fails closed");
    many.clear();
    for(int i=0;i<20;++i)many.push_back({1,1,1,i+1,QRect(5,5,10,10),90,QString(512,QChar(u'x'))});
    check(!findLiteralOcrMatches(many,size,QStringLiteral("x"),true,matches,error)&&matches.size()==previous.size(),"raw occurrence cap even with duplicate geometry");
    QImage base(size,QImage::Format_ARGB32);base.fill(Qt::white);
    ImageDocument doc;check(doc.setImage(base,error),"document fixture");
    check(findLiteralOcrMatches(words,size,QStringLiteral("Private Note"),true,matches,error)&&matches.size()==1&&doc.annotations().empty(),"literal search itself does not create annotations");
    const auto box=matches[0].box;
    check(doc.addAnnotations({Annotation{EditTool::Redact,box.topLeft(),box.bottomRight(),Qt::black,4,{},true}},error)&&
          doc.annotations()[0].text.isEmpty()&&doc.image().pixelColor(35,8)==QColor(Qt::black)&&doc.original()==base,
          "explicit reviewed cover stores geometry not matched text");
    const auto secure=doc.secureRedactionImage(error);
    check(!secure.isNull()&&secure.pixelColor(35,8)==QColor(Qt::black)&&doc.undo()&&doc.image()==base,"secure raster and one undo");
    return 0;
}
