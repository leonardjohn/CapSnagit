#include "desktop/batch_image.hpp"
#include "desktop/edit_operations.hpp"
#include "core/workspace.hpp"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QTransform>
#include <algorithm>
namespace capsnag {
namespace {
const QStringList formats={"png","jpeg","bmp","webp","tiff"};
bool validOptions(const BatchOptions& o,QString& error){
    error.clear();static const QRegularExpression prefix("^[A-Za-z0-9_-]{1,40}$");
    if(!formats.contains(o.format)||!prefix.match(o.prefix).hasMatch()||o.maxSide<0||o.maxSide>maxImageSide||
       (o.rotation!=0&&o.rotation!=90&&o.rotation!=180&&o.rotation!=270)||o.quality<1||o.quality>100||
       o.border<0||o.border>64||!o.borderColor.isValid()||o.borderColor.alpha()!=255){
        error=QStringLiteral("Invalid batch settings (use a safe name, supported format and bounded transforms).");return false;
    }return true;
}
QString extension(const QString& format){return format=="jpeg"?QStringLiteral("jpg"):format=="tiff"?QStringLiteral("tif"):format;}
bool sourceValid(const QFileInfo& file,QString& error){
    if(!file.isFile()||file.isSymLink()||!file.isReadable()||file.size()<1||file.size()>256LL*1024*1024||file.canonicalFilePath().isEmpty()){
        error=QStringLiteral("Source is not a readable regular still-image file (maximum 256 MiB).");return false;
    }return true;
}
bool existsFolded(const QDir& directory,const QString& leaf){
    QDirIterator entries(directory.absolutePath(),QDir::AllEntries|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot);
    int scanned=0;while(entries.hasNext()){
        entries.next();if(++scanned>100000||entries.fileName().compare(leaf,Qt::CaseInsensitive)==0)return true;
    }return false;
}
bool outputValid(const QString& path,const BatchOptions& o,QString& error){
    const QFileInfo file(path),parent(file.absolutePath());
    if(path.isEmpty()||!file.isAbsolute()||!parent.isDir()||parent.isSymLink()||parent.canonicalFilePath()!=parent.absoluteFilePath()||
       file.suffix()!=extension(o.format)||file.fileName().size()>80||file.isSymLink()||file.exists()||
       existsFolded(QDir(parent.absoluteFilePath()),file.fileName())){
        error=QStringLiteral("Output must be a new path in the selected canonical directory; existing or ambiguous name refused.");return false;
    }return true;
}
}
QStringList supportedBatchFormats(){
    const auto available=QImageWriter::supportedImageFormats();QStringList out;
    for(const auto& format:formats){
        if(available.contains(format.toLatin1())||(format=="jpeg"&&available.contains("jpg"))||(format=="tiff"&&available.contains("tif")))out<<format;
    }return out;
}
bool prepareBatch(const QStringList& inputs,const QString& directory,const BatchOptions& options,std::vector<BatchItem>& items,QString& error){
    if(!validOptions(options,error))return false;
    if(!supportedBatchFormats().contains(options.format)){error=QStringLiteral("Selected encoder is unavailable.");return false;}
    const QFileInfo dest(directory);
    if(inputs.isEmpty()||inputs.size()>maxBatchItems||directory.isEmpty()||!dest.isDir()||dest.isSymLink()||!dest.isWritable()||dest.canonicalFilePath().isEmpty()){
        error=QStringLiteral("Select 1–64 local images and an existing writable destination directory.");return false;
    }
    QDir output(dest.canonicalFilePath());std::vector<BatchItem> planned;QSet<QString> seen;
    for(int i=0;i<inputs.size();++i){
        const QFileInfo source(inputs[i]);
        BatchItem item{source.absoluteFilePath(),output.filePath(options.prefix+"-"+QString::number(i+1).rightJustified(3,'0')+"."+extension(options.format)),{}};
        if(sourceValid(source,item.preflightError)){
            const auto canonical=source.canonicalFilePath().toCaseFolded();
            if(seen.contains(canonical))item.preflightError=QStringLiteral("Duplicate or case-ambiguous source.");
            else if(canonical==item.destination.toCaseFolded())item.preflightError=QStringLiteral("Output would alias source.");
            else outputValid(item.destination,options,item.preflightError);
            seen.insert(canonical);
        }
        planned.push_back(std::move(item));
    }
    items=std::move(planned);return true;
}
QImage transformBatchImage(const QImage& source,const BatchOptions& options,QString& error){
    if(!validOptions(options,error))return {};
    if(source.isNull()||!acceptableDimensions(source.width(),source.height())){error=QStringLiteral("Image exceeds pixel limits.");return {};}
    auto pixels=source.convertToFormat(QImage::Format_ARGB32);if(pixels.isNull()){error=QStringLiteral("Could not allocate image.");return {};}
    pixels.setDevicePixelRatio(1);
    if(options.rotation){
        // Orthogonal rotation is exact nearest-neighbor pixel mapping.
        QTransform transform;transform.rotate(options.rotation);pixels=pixels.transformed(transform,Qt::FastTransformation);
    }
    if(options.maxSide>0&&std::max(pixels.width(),pixels.height())>options.maxSide){
        QSize size=pixels.size();size.scale(options.maxSide,options.maxSide,Qt::KeepAspectRatio);size=size.expandedTo(QSize(1,1));
        pixels=pixels.scaled(size,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    }
    if(pixels.isNull()){error=QStringLiteral("Could not transform image.");return {};}
    // New pixel-only buffer: no inherited text, ICC, original encoding or source path.
    QImage clean(pixels.size(),QImage::Format_ARGB32);
    if(clean.isNull()){error=QStringLiteral("Could not allocate fresh output pixels.");return {};}
    for(int y=0;y<pixels.height();++y){
        const auto* in=reinterpret_cast<const QRgb*>(pixels.constScanLine(y));auto* out=reinterpret_cast<QRgb*>(clean.scanLine(y));
        for(int x=0;x<pixels.width();++x){const auto p=in[x];const int gray=qGray(p);out[x]=qAlpha(p)==0?QRgb(0):options.grayscale?qRgba(gray,gray,gray,qAlpha(p)):p;}
    }
    if(options.border){clean=addImageFrame(clean,options.border,0,options.borderColor,error);if(clean.isNull())return {};}
    if(options.format=="jpeg"||options.format=="bmp"){
        QImage opaque(clean.size(),QImage::Format_RGB32);if(opaque.isNull()){error=QStringLiteral("Could not allocate opaque export.");return {};}
        opaque.fill(Qt::white);{QPainter painter(&opaque);painter.drawImage(0,0,clean);}clean=std::move(opaque);
    }return clean;
}
bool runBatchItem(const BatchItem& item,const BatchOptions& options,QString& error){
    error.clear();if(!item.preflightError.isEmpty()){error=item.preflightError;return false;}
    if(!validOptions(options,error)||!sourceValid(QFileInfo(item.source),error)||!outputValid(item.destination,options,error))return false;
    if(QFileInfo(item.source).canonicalFilePath().compare(item.destination,Qt::CaseInsensitive)==0){error=QStringLiteral("Refusing source alias.");return false;}
    QImageReader reader(item.source);reader.setAutoTransform(true);QImageReader::setAllocationLimit(256);
    const auto format=reader.format().toLower();const auto size=reader.size();
    if((format!="png"&&format!="jpeg"&&format!="jpg"&&format!="bmp"&&format!="webp"&&format!="tiff"&&format!="tif")||
       !acceptableDimensions(size.width(),size.height())||(reader.supportsAnimation()&&reader.imageCount()!=1)){
        error=QStringLiteral("Unsupported or oversized still image; animated inputs are not converted.");return false;
    }
    const auto source=reader.read();if(source.isNull()||!acceptableDimensions(source.width(),source.height())){error=QStringLiteral("Could not decode still image.");return false;}
    auto transformed=transformBatchImage(source,options,error);if(transformed.isNull())return false;
    const auto dest=QFileInfo(item.destination);
    QTemporaryDir stage(QDir(dest.absolutePath()).filePath(".capsnag-batch-XXXXXX"));
    if(!stage.isValid()){error=QStringLiteral("Could not create local staging directory.");return false;}
#ifndef Q_OS_WIN
    if(!QFile::setPermissions(stage.path(),QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner)){
        error=QStringLiteral("Could not protect local staging directory.");return false;
    }
#endif
    const auto staged=QDir(stage.path()).filePath("output."+extension(options.format));
    {QImageWriter writer(staged,options.format.toLatin1());writer.setQuality(options.quality);
        if(!writer.write(transformed)){error=writer.errorString();return false;}}
    {const QFileInfo stagedInfo(staged);QImageReader verify(staged);
        if(stagedInfo.size()<=0||stagedInfo.size()>256LL*1024*1024||verify.size()!=transformed.size()||!verify.canRead()){
            error=QStringLiteral("Encoded output failed size or format validation.");return false;
        }}
#ifndef Q_OS_WIN
    if(!QFile::setPermissions(staged,QFileDevice::ReadOwner|QFileDevice::WriteOwner)){
        error=QStringLiteral("Could not protect new output file.");return false;
    }
#endif
    if(!outputValid(item.destination,options,error))return false;
    // QFile::rename refuses existing destination; same-volume staging limits partial exposure.
    if(!QFile::rename(staged,item.destination)){error=QStringLiteral("Could not publish new output; existing files are not replaced.");return false;}
    return true;
}
}
