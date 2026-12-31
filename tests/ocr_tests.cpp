#include "desktop/ocr.hpp"
#include "desktop/image_document.hpp"
#include "desktop/capture_library.hpp"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QFile>
#include <algorithm>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* name){if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}std::cout<<"PASS: "<<name<<'\n';}
static QByteArray record(int line,int word,int x,int y,int width,int height,const QByteArray& text,const QByteArray& confidence="96.25"){
    const auto num=[](int n){return QByteArray::number(n);};
    return QByteArray("5\t1\t1\t1\t")+num(line)+"\t"+num(word)+"\t"+num(x)+"\t"+num(y)+"\t"+num(width)+"\t"+num(height)+"\t"+confidence+"\t"+text+"\n";
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    const QByteArray header("level\tpage_num\tblock_num\tpar_num\tline_num\tword_num\tleft\ttop\twidth\theight\tconf\ttext\n");
    QByteArray tsv=header+"1\t1\t0\t0\t0\t0\t0\t0\t320\t300\t-1\t\n";
    tsv+=record(1,1,10,10,145,15,"user@example.invalid");
    tsv+=record(2,1,10,30,35,15,"4111");tsv+=record(2,2,50,30,35,15,"1111");
    tsv+=record(2,3,90,30,35,15,"1111");tsv+=record(2,4,130,30,35,15,"1111");
    tsv+=record(3,1,10,50,20,15,"+1");tsv+=record(3,2,35,50,35,15,"(202)");tsv+=record(3,3,75,50,80,15,"555-0114");
    tsv+=record(4,1,10,70,40,15,"token:");tsv+=record(4,2,55,70,170,15,"exampleSyntheticValue");
    tsv+=record(5,1,10,90,120,15,"123-45-6789");
    tsv+=record(6,1,10,110,120,15,"000-12-3456");
    tsv+=record(7,1,10,130,240,15,"GB82WEST12345698765432");
    tsv+=record(8,1,10,150,240,15,"GB82WEST12345698765433");
    QByteArray githubToken=QByteArray::fromHex("6768705f");githubToken+=QByteArray(36,'A');
    tsv+=record(9,1,10,170,250,15,githubToken);
    const QByteArray awsKey=QByteArray::fromHex("414b4941494f53464f444e4e374558414d504c45");
    tsv+=record(10,1,10,190,220,15,awsKey);
    tsv+=record(11,1,10,210,260,15,"AIzaAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
    tsv+=record(12,1,10,230,80,15,"-----BEGIN");
    tsv+=record(12,2,95,230,60,15,"PRIVATE");
    tsv+=record(12,3,160,230,80,15,"KEY-----");
    const QByteArray stripeKey=QByteArray("sk_live_")+QByteArray(24,'A');
    const QByteArray jwtToken=QByteArray("eyJ")+QByteArray(12,'A')+"."+QByteArray(12,'B')+"."+QByteArray(12,'C');
    tsv+=record(13,1,10,250,260,15,stripeKey);
    tsv+=record(14,1,10,270,290,15,jwtToken);
    QString error;std::vector<OcrWord> words;
    check(validOcrLanguage(QStringLiteral("eng+chi_sim"))&&!validOcrLanguage(QStringLiteral("eng;cmd"))&&
          !validOcrLanguage(QStringLiteral("eng\n"))&&!validOcrLanguage(QStringLiteral("a+b+c+d+e")),"installed OCR language code validation");
    check(parseOcrTsv(tsv,QSize(320,300),words,error)&&words.size()==22,"TSV word rows parse");
    check(words[0].box==QRect(10,10,145,15)&&words[0].confidence==96.25,"word geometry and confidence retained");
    const auto plain=ocrPlainText(words);
    check(plain.contains(QStringLiteral("4111 1111 1111 1111\n+1 (202) 555-0114")),"readable OCR lines reconstruct");
    auto crlf=tsv;crlf.replace("\n","\r\n");crlf.prepend("\xef\xbb\xbf");
    check(parseOcrTsv(crlf,QSize(320,300),words,error)&&words.size()==22,"CRLF and UTF-8 BOM accepted");
    std::vector<SensitiveMatch> matches;
    check(findSensitiveMatches(words,QSize(320,300),matches,error)&&matches.size()==13,"synthetic email, card, phone, SSN, IBAN and credential suggestions");
    auto find=[&](const QString& kind){return std::find_if(matches.begin(),matches.end(),[&](const SensitiveMatch& m){return m.kind==kind;});};
    auto card=find(QStringLiteral("Possible card number"));
    check(card!=matches.end()&&card->box==QRect(8,28,159,19),"multiword card match expands union box");
    auto token=find(QStringLiteral("Labeled secret"));
    check(token!=matches.end()&&token->box==QRect(53,68,174,19),"labeled secret value only suggested");
    check(find(QStringLiteral("Possible SSN"))!=matches.end(),"formatted US SSN candidate suggested");
    check(find(QStringLiteral("Possible IBAN"))!=matches.end(),"MOD-97-valid IBAN candidate suggested");
    check(find(QStringLiteral("GitHub token"))!=matches.end(),"GitHub token prefix candidate suggested");
    check(find(QStringLiteral("AWS access key ID"))!=matches.end(),"AWS access-key identifier candidate suggested");
    check(find(QStringLiteral("Google API key"))!=matches.end(),"Google API key candidate suggested");
    check(find(QStringLiteral("Private-key header"))!=matches.end(),"private-key PEM header candidate suggested");
    check(find(QStringLiteral("Stripe live secret key"))!=matches.end(),"Stripe live key candidate suggested");
    check(find(QStringLiteral("JWT-like token"))!=matches.end(),"JWT-like token candidate suggested");
    check(std::none_of(matches.begin(),matches.end(),[](const SensitiveMatch& m){return (m.kind==QStringLiteral("Possible SSN")&&m.text==QStringLiteral("000-12-3456"))||(m.kind==QStringLiteral("Possible IBAN")&&m.text==QStringLiteral("GB82WEST12345698765433"));}),
          "invalid SSN groups and IBAN check digits are rejected");
    check(paddedOcrBox(QRect(0,0,1,1),QSize(320,160))==QRect(0,0,3,3),"padding clipped to physical image");
    auto reject=[&](QByteArray bad,const char* label){check(!parseOcrTsv(bad,QSize(320,160),words,error)&&words.size()==22,label);};
    reject(QByteArray("not tsv"),"invalid OCR header preserves existing model");
    reject(header+record(1,1,310,10,20,10,"fixture"),"out of bounds OCR geometry rejected");
    reject(header+record(1,1,1,1,8,8,"fixture","101"),"confidence outside range rejected");
    reject(header+record(1,1,1,1,8,8,"fixture","nan"),"nonfinite confidence rejected");
    reject(header+record(1,1,1,1,8,8,QByteArray("\xff",1)),"invalid UTF-8 rejected");
    reject(QByteArray(maxOcrBytes+1,'x'),"oversized OCR data rejected");
    auto tooMany=header;for(int i=1;i<=maxOcrWords+1;++i)tooMany+=record(1,i,1,1,10,10,"fixture");
    reject(tooMany,"word cap rejected");
    std::vector<OcrWord> many;
    for(int i=0;i<maxOcrMatches+1;++i)many.push_back({1,1,i+1,1,QRect(5,i*3,100,1),90.,QStringLiteral("fixture@example.invalid")});
    check(!findSensitiveMatches(many,QSize(320,500),matches,error)&&matches.size()==13,"suggestion cap fails without replacing previous model");

    QTemporaryDir dir;check(dir.isValid(),"temporary directory");
    QImage paper(64,48,QImage::Format_ARGB32);paper.fill(Qt::white);
    for(int y=10;y<20;++y)for(int x=10;x<30;++x)paper.setPixelColor(x,y,Qt::red);
    ImageDocument doc;check(doc.setImage(paper,error),"text patch fixture");
    Annotation patch{EditTool::TextPatch,QPoint(8,8),QPoint(31,21),Qt::white,3,{},true};
    Annotation cover{EditTool::Redact,QPoint(40,10),QPoint(50,20),Qt::black,4,{},true};
    check(doc.addAnnotations({patch,cover},error)&&doc.annotations().size()==2&&doc.image().pixelColor(15,15)==QColor(Qt::white)&&doc.image().pixelColor(45,15)==QColor(Qt::black),"review batch applies editable removal and cover");
    check(doc.original()==paper&&doc.undo()&&doc.annotations().empty()&&doc.image().pixelColor(15,15)==QColor(Qt::red),"atomic undo restores source and all layers");
    check(doc.redo()&&doc.annotations().size()==2,"atomic redo");
    auto invalid=cover;invalid.to=QPoint(1000,1000);
    check(!doc.addAnnotations({cover,invalid},error)&&doc.annotations().size()==2,"invalid batch leaves previous workspace untouched");
    patch.text=QStringLiteral("Changed");check(doc.updateAnnotation(0,patch,error),"editable text replacement");
    const auto project=dir.filePath(QStringLiteral("patched.capsnap"));
    check(doc.saveProject(project,false,error),"text patch project saved");
    ImageDocument reopened;check(reopened.openProject(project,error)&&reopened.annotations()[0].tool==EditTool::TextPatch&&reopened.annotations()[0].text==patch.text,"schema2 text patch roundtrip");

    const auto root=dir.filePath(QStringLiteral("catalog"));QString indexedId,ordinaryId;
    {
        CaptureLibrary library(root);check(library.open(error),"OCR catalog open");
        check(library.add(paper,QStringLiteral("Indexed fixture"),{},indexedId,error,QStringLiteral("Reviewed unique searchable words")),"explicit OCR text indexed");
        check(library.add(paper,QStringLiteral("Plain fixture"),{},ordinaryId,error),"ordinary snapshot saved without OCR index");
        check(!library.add(paper,QStringLiteral("Invalid fixture"),{},ordinaryId,error,QString(65537,QChar(u'x'))),"oversized index rejected");
        check(library.entries(QStringLiteral("searchable"),false,false,error).isEmpty(),"OCR search disabled by default");
        auto found=library.entries(QStringLiteral("SEARCHABLE"),false,false,error,true);
        check(found.size()==1&&found.first().id==indexedId&&found.first().indexed,"explicit OCR search finds index");
    }
    {
        CaptureLibrary library(root);check(library.open(error),"OCR catalog reopens");
        check(library.entries(QStringLiteral("searchable"),false,false,error,true).size()==1,"OCR index persists");
        check(library.clearOcrText(indexedId,error)&&library.entries(QStringLiteral("searchable"),false,false,error,true).isEmpty(),"clear individual OCR index");
        check(library.imagePath(indexedId,error).size()>0,"clearing index retains media");
        QString another;
        check(library.add(paper,QStringLiteral("Trash fixture"),{},another,error,QStringLiteral("reviewed retained text"))&&library.setTrashed(another,true,error),"indexed trashed fixture");
        check(library.clearAllOcrText(error)&&library.entries(QStringLiteral("retained"),false,true,error,true).isEmpty(),"clear all OCR indexes includes trash");
        check(library.entries({},false,true,error).size()==1&&!library.entries({},false,true,error).first().indexed,"clearing indexes retains trashed metadata");
    }
    // Build an independent version-1 database fixture and exercise in-place migration.
    const auto legacyRoot=dir.filePath(QStringLiteral("legacy"));check(QDir().mkpath(legacyRoot),"legacy directory");
    const QString connection=QStringLiteral("legacy-fixture");
    {
        QSqlDatabase database=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection);
        database.setDatabaseName(QDir(legacyRoot).filePath(QStringLiteral("catalog.sqlite")));
        check(database.open(),"legacy SQLite fixture open");
        QSqlQuery q(database);
        check(q.exec(QStringLiteral("CREATE TABLE captures(id TEXT PRIMARY KEY,title TEXT NOT NULL,tags TEXT NOT NULL,created_utc TEXT NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,favorite INTEGER NOT NULL DEFAULT 0,trashed INTEGER NOT NULL DEFAULT 0)"))&&
              q.exec(QStringLiteral("INSERT INTO captures VALUES('11111111-1111-1111-1111-111111111111','Legacy fixture','tag','2026-01-01T00:00:00Z',64,48,0,0)"))&&
              q.exec(QStringLiteral("PRAGMA user_version=1")),"legacy schema fixture inserted");
        q.finish();database.close();
    }
    QSqlDatabase::removeDatabase(connection);
    {
        CaptureLibrary library(legacyRoot);check(library.open(error),"version-1 catalog migrates");
        auto found=library.entries(QStringLiteral("Legacy"),false,false,error,true);
        check(found.size()==1&&found.first().title==QStringLiteral("Legacy fixture")&&!found.first().indexed,"migration preserves legacy metadata without creating OCR content");
        QString id;check(library.add(paper,QStringLiteral("Post migration"),{},id,error,QStringLiteral("Migration indexed fixture")),"index works after migration");
        check(library.entries(QStringLiteral("indexed"),false,false,error,true).size()==1,"migrated search works");
    }
}
