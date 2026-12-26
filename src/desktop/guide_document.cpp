#include "desktop/guide_document.hpp"
#include "core/workspace.hpp"
#include <QBuffer>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QFontMetrics>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>
#include <algorithm>
#include <utility>
namespace capsnag {
namespace {
constexpr qint64 maxFileBytes=192LL*1024*1024;
constexpr quint32 maxManifestBytes=256*1024;
const QByteArray magic("CAPGUID1",8);
quint64 pixels(QSize s){return quint64(s.width())*quint64(s.height());}
bool validPath(const QString& path,const QString& suffix,bool writing,bool replace,QString& error){
    const QFileInfo info(path);
    if(path.isEmpty()||info.suffix().compare(suffix,Qt::CaseInsensitive)!=0||info.isSymLink()||
       (info.exists()&&!info.isFile())||(!writing&&(!info.isFile()||!info.isReadable()))||
       (writing&&info.exists()&&!replace)){
        error=QStringLiteral("Choose a permitted local file with the correct extension; links and unapproved replacement are refused.");return false;
    }
    return true;
}
bool integer(const QJsonObject& o,const QString& key,int min,int max,int& result){
    const auto v=o.value(key);if(!v.isDouble())return false;
    const auto d=v.toDouble();if(d<min||d>max)return false;
    result=int(d);return double(result)==d;
}
bool validMarker(QPoint point,QSize size){
    return point==QPoint(-1,-1)||(point.x()>=0&&point.y()>=0&&point.x()<size.width()&&point.y()<size.height());
}
QImage freshOpaque(const QImage& source){
    QImage image(source.size(),QImage::Format_RGB32);
    if(image.isNull())return {};
    image.fill(Qt::white);
    QPainter p(&image);if(!p.isActive())return {};
    auto copy=source;copy.setDevicePixelRatio(1);
    p.drawImage(QPoint(0,0),copy);p.end();return image;
}
bool finish(QSaveFile& file,const QString& path,bool replace,QString& error){
    if(QFileInfo(path).isSymLink()||(!replace&&QFileInfo::exists(path))){
        file.cancelWriting();error=QStringLiteral("Destination changed while writing; no replacement performed.");return false;
    }
    if(!file.commit()){error=file.errorString();return false;}return true;
}
}
bool SequenceGate::start(int maximum){
    if(running_||maximum<1||maximum>maxGuideSteps)return false;
    maximum_=maximum;captured_=0;running_=true;return true;
}
bool SequenceGate::admitFrame() noexcept {
    if(!canCapture())return false;
    ++captured_;if(captured_>=maximum_)stop();return true;
}
quint64 guidePixels(const GuideDocument& guide){
    quint64 count=0;for(const auto& step:guide.steps)count+=pixels(step.image.size());return count;
}
bool validGuideText(const QString& text,int maximum,bool singleLine){
    if(text.size()>maximum||text.contains(QChar(u'\0'))||text.contains(QChar(u'\r')))return false;
    if(singleLine)return !text.trimmed().isEmpty()&&!text.contains(QChar(u'\n'))&&!text.contains(QChar(u'\t'));
    return text.count(QChar(u'\n'))<=20;
}
bool validateGuide(const GuideDocument& guide,QString& error,bool allowEmpty){
    error.clear();
    if(!validGuideText(guide.title,maxGuideTitle,true)||
       (guide.layout!=GuideLayout::Illustrated&&guide.layout!=GuideLayout::InstructionFirst)||
       (!allowEmpty&&guide.steps.empty())||guide.steps.size()>maxGuideSteps){
        error=QStringLiteral("Guide needs a valid title, layout and 1–32 steps.");return false;
    }
    quint64 total=0;
    for(const auto& step:guide.steps){
        if(step.image.isNull()||!acceptableDimensions(step.image.width(),step.image.height())||
           step.image.format()!=QImage::Format_RGB32||!validGuideText(step.description,maxGuideDescription,false)||
           !validMarker(step.marker,step.image.size())){
            error=QStringLiteral("Invalid guide image, description or marker.");return false;
        }
        total+=pixels(step.image.size());
        if(total>maxGuidePixels){error=QStringLiteral("Guide exceeds the combined 32 Mi-pixel limit.");return false;}
    }
    return true;
}
bool appendGuideStep(GuideDocument& guide,const QImage& image,const QString& description,QString& error){
    error.clear();
    if(!validateGuide(guide,error,true))return false;
    if(image.isNull()||!acceptableDimensions(image.width(),image.height())||
       guide.steps.size()>=maxGuideSteps||pixels(image.size())>maxGuidePixels-guidePixels(guide)||
       !validGuideText(description,maxGuideDescription,false)){
        error=QStringLiteral("Step is invalid or exceeds the guide's count, text or combined pixel limit.");return false;
    }
    auto clean=freshOpaque(image);
    if(clean.isNull()){error=QStringLiteral("Could not allocate flattened guide image.");return false;}
    guide.steps.push_back({std::move(clean),description,{-1,-1}});return true;
}
bool moveGuideStep(GuideDocument& guide,int from,int to){
    if(from<0||to<0||std::size_t(from)>=guide.steps.size()||std::size_t(to)>=guide.steps.size()||from==to)return false;
    auto step=std::move(guide.steps[std::size_t(from)]);
    guide.steps.erase(guide.steps.begin()+from);
    guide.steps.insert(guide.steps.begin()+to,std::move(step));return true;
}
bool writeGuideFile(const QString& path,const GuideDocument& guide,bool replace,QString& error){
    if(!validPath(path,QStringLiteral("capguide"),true,replace,error)||!validateGuide(guide,error))return false;
    std::vector<QByteArray> data;QJsonArray steps;qint64 total=12;
    for(const auto& step:guide.steps){
        QByteArray bytes;QBuffer buffer(&bytes);buffer.open(QIODevice::WriteOnly);
        QImageWriter png(&buffer,"png");
        // Re-flatten on output, so even model images constructed by other callers cannot carry metadata.
        const auto clean=freshOpaque(step.image);
        if(clean.isNull()||!png.write(clean)||bytes.isEmpty()||bytes.size()>maxFileBytes-total){
            error=QStringLiteral("Could not encode bounded guide image.");return false;
        }
        total+=bytes.size();
        steps.append(QJsonObject{{QStringLiteral("description"),step.description},{QStringLiteral("width"),clean.width()},
            {QStringLiteral("height"),clean.height()},{QStringLiteral("pngBytes"),int(bytes.size())},
            {QStringLiteral("markerX"),step.marker.x()},{QStringLiteral("markerY"),step.marker.y()}});
        data.push_back(std::move(bytes));
    }
    const auto manifest=QJsonDocument(QJsonObject{{QStringLiteral("schema"),1},{QStringLiteral("title"),guide.title},
        {QStringLiteral("layout"),int(guide.layout)},{QStringLiteral("steps"),steps}}).toJson(QJsonDocument::Compact);
    if(manifest.isEmpty()||manifest.size()>maxManifestBytes||manifest.size()>maxFileBytes-total){
        error=QStringLiteral("Guide metadata or file exceeds limit.");return false;
    }
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
    QDataStream stream(&file);stream.setByteOrder(QDataStream::BigEndian);
    if(file.write(magic)!=magic.size()){file.cancelWriting();error=QStringLiteral("Could not write guide header.");return false;}
    stream<<quint32(manifest.size());
    if(stream.status()!=QDataStream::Ok||file.write(manifest)!=manifest.size()){
        file.cancelWriting();error=QStringLiteral("Could not write guide manifest.");return false;
    }
    for(const auto& bytes:data)if(file.write(bytes)!=bytes.size()){
        file.cancelWriting();error=QStringLiteral("Could not write complete guide image.");return false;
    }
    return finish(file,path,replace,error);
}
bool readGuideFile(const QString& path,GuideDocument& guide,QString& error){
    error.clear();if(!validPath(path,QStringLiteral("capguide"),false,false,error))return false;
    QFile file(path);if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}
    const auto bad=[&]{error=QStringLiteral("Invalid, oversized, truncated or unsupported guide file.");return false;};
    if(file.size()<12||file.size()>maxFileBytes||file.read(8)!=magic)return bad();
    quint32 length=0;QDataStream stream(&file);stream.setByteOrder(QDataStream::BigEndian);stream>>length;
    if(stream.status()!=QDataStream::Ok||!length||length>maxManifestBytes||length>file.size()-12)return bad();
    const auto manifest=file.read(length);QJsonParseError parse;
    const auto json=QJsonDocument::fromJson(manifest,&parse);
    if(manifest.size()!=length||parse.error!=QJsonParseError::NoError||!json.isObject())return bad();
    const auto object=json.object();int schema=0,layout=0;
    const auto title=object.value(QStringLiteral("title")),steps=object.value(QStringLiteral("steps"));
    if(object.size()!=4||!integer(object,QStringLiteral("schema"),1,1,schema)||
       !integer(object,QStringLiteral("layout"),0,1,layout)||!title.isString()||
       !validGuideText(title.toString(),maxGuideTitle,true)||!steps.isArray()||
       steps.toArray().isEmpty()||steps.toArray().size()>maxGuideSteps)return bad();
    struct Record {QString description;QSize size;int length;QPoint marker;};
    std::vector<Record> records;quint64 allPixels=0;qint64 allBytes=12+length;
    for(const auto v:steps.toArray()){
        if(!v.isObject())return bad();const auto o=v.toObject();
        int w=0,h=0,n=0,x=0,y=0;const auto d=o.value(QStringLiteral("description"));
        if(o.size()!=6||!d.isString()||!validGuideText(d.toString(),maxGuideDescription,false)||
           !integer(o,QStringLiteral("width"),1,maxImageSide,w)||!integer(o,QStringLiteral("height"),1,maxImageSide,h)||
           !acceptableDimensions(w,h)||!integer(o,QStringLiteral("pngBytes"),1,int(maxFileBytes),n)||
           !integer(o,QStringLiteral("markerX"),-1,w-1,x)||!integer(o,QStringLiteral("markerY"),-1,h-1,y)||
           !validMarker(QPoint(x,y),QSize(w,h)))return bad();
        allBytes+=n;allPixels+=pixels(QSize(w,h));
        if(allBytes>file.size()||allPixels>maxGuidePixels)return bad();
        records.push_back({d.toString(),QSize(w,h),n,QPoint(x,y)});
    }
    if(allBytes!=file.size())return bad();
    GuideDocument parsed;parsed.title=title.toString();parsed.layout=static_cast<GuideLayout>(layout);
    for(const auto& rec:records){
        auto bytes=file.read(rec.length);if(bytes.size()!=rec.length)return bad();
        QBuffer buffer(&bytes);buffer.open(QIODevice::ReadOnly);QImageReader png(&buffer,"png");
        png.setAutoTransform(false);
        if(png.size()!=rec.size)return bad();
        const auto raw=png.read();if(raw.size()!=rec.size||!appendGuideStep(parsed,raw,rec.description,error))return bad();
        parsed.steps.back().marker=rec.marker;
    }
    if(!file.atEnd()||!validateGuide(parsed,error))return bad();
    guide=std::move(parsed);return true;
}
bool exportGuidePdf(const QString& path,const GuideDocument& guide,bool replace,QString& error){
    error.clear();if(!validPath(path,QStringLiteral("pdf"),true,replace,error)||!validateGuide(guide,error))return false;
    QSaveFile file(path);file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
    bool painted=true;
    {
        QPdfWriter pdf(&file);pdf.setResolution(96);pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setPageMargins(QMarginsF(15,15,15,15),QPageLayout::Millimeter);
        pdf.setTitle(QStringLiteral("CapSnagit guide"));pdf.setCreator(QStringLiteral("CapSnagit"));
        QPainter p(&pdf);if(!p.isActive()){file.cancelWriting();error=QStringLiteral("Could not create PDF painter.");return false;}
        const int width=pdf.width(),height=pdf.height();
        const int wrap=Qt::AlignLeft|Qt::AlignTop|Qt::TextWordWrap|Qt::TextWrapAnywhere;
        auto font=[&](int size,bool bold=false){QFont f;f.setPixelSize(size);f.setBold(bold);p.setFont(f);};
        for(std::size_t i=0;i<guide.steps.size();++i){
            if(i&&!pdf.newPage()){painted=false;break;}
            const auto& step=guide.steps[i];
            p.setPen(QColor(QStringLiteral("#182839")));font(24,true);
            const int titleH=p.boundingRect(QRect(0,0,width,200),wrap,guide.title).height();
            const int labelY=titleH+12;
            p.drawText(QRect(0,0,width,titleH+2),wrap,guide.title);
            font(16,true);p.setPen(QColor(QStringLiteral("#23566B")));
            p.drawText(QRect(0,labelY,width,28),Qt::AlignLeft|Qt::AlignVCenter,QStringLiteral("Step %1 of %2").arg(i+1).arg(guide.steps.size()));
            const int top=labelY+40,bottom=height-32;
            font(16);p.setPen(QColor(QStringLiteral("#182839")));
            const int descH=step.description.isEmpty()?0:p.boundingRect(QRect(0,0,width,height),wrap,step.description).height()+8;
            const int gap=descH?14:0,imageH=bottom-top-descH-gap;
            if(titleH>150||imageH<120){painted=false;error=QStringLiteral("Guide text is too long for the page layout; shorten the title or description.");break;}
            const bool first=guide.layout==GuideLayout::InstructionFirst;
            const int imageY=top+(first?descH+gap:0);
            if(descH)p.drawText(QRect(0,first?top:top+imageH+gap,width,descH),wrap,step.description);
            const QSize fitted=step.image.size().scaled(QSize(width,imageH),Qt::KeepAspectRatio);
            if(fitted.isEmpty()){painted=false;break;}
            const QRect imageRect((width-fitted.width())/2,imageY,fitted.width(),fitted.height());
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const auto clean=freshOpaque(step.image);if(clean.isNull()){painted=false;break;}
            p.drawImage(imageRect,clean);
            if(step.marker!=QPoint(-1,-1)){
                const QPointF at(imageRect.x()+(step.marker.x()+.5)*imageRect.width()/step.image.width(),
                    imageRect.y()+(step.marker.y()+.5)*imageRect.height()/step.image.height());
                p.save();p.setClipRect(imageRect);p.setRenderHint(QPainter::Antialiasing);
                p.setBrush(Qt::NoBrush);p.setPen(QPen(Qt::white,5));p.drawEllipse(at,10,10);
                p.setPen(QPen(QColor(QStringLiteral("#B73B2E")),3));p.drawEllipse(at,10,10);p.restore();
            }
            p.setPen(QColor(QStringLiteral("#52636C")));font(12);
            p.drawText(QRect(0,height-22,width,20),Qt::AlignRight|Qt::AlignVCenter,QStringLiteral("%1 / %2").arg(i+1).arg(guide.steps.size()));
        }
        if(!p.end())painted=false;
    }
    if(!painted){file.cancelWriting();if(error.isEmpty())error=QStringLiteral("Could not render all guide pages.");return false;}
    return finish(file,path,replace,error);
}
}
