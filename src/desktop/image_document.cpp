#include "desktop/image_document.hpp"
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QSaveFile>
#include <QPainter>
#include <QByteArray>
#include <utility>

namespace capsnag {
bool ImageDocument::setImage(QImage image, QString& error) {
    error.clear();
    if (image.isNull() || !workspace_.acceptImage(image.width(), image.height())) {
        error = QStringLiteral("Image is empty or exceeds the current pixel limit.");
        return false;
    }
    image.setDevicePixelRatio(1.0);
    image_ = std::move(image);
    original_ = image_;
    undo_.clear(); redo_.clear();
    return true;
}
bool ImageDocument::load(const QString& path, QString& error) {
    error.clear();
    QFileInfo info(path);
    if (!info.isFile() || !info.isReadable() || info.size() > 256LL * 1024 * 1024) {
        error = QStringLiteral("Choose a readable local image smaller than 256 MiB.");
        return false;
    }
    QImageReader::setAllocationLimit(256);
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (!acceptableDimensions(size.width(), size.height())) {
        error = QStringLiteral("Unsupported image or dimensions exceeding the pixel limit.");
        return false;
    }
    const QImage decoded = reader.read();
    if (decoded.isNull()) {
        error = reader.errorString();
        return false;
    }
    return setImage(decoded, error);
}
void ImageDocument::remember(std::vector<QImage>& stack,const QImage& image) {
    constexpr qint64 limit=96LL*1024*1024;
    if (image.isNull() || image.sizeInBytes()>limit) { stack.clear(); return; }
    qint64 bytes=image.sizeInBytes();
    for (const auto& item:stack) bytes+=item.sizeInBytes();
    while (!stack.empty() && (stack.size()>=20 || bytes>limit)) {
        bytes-=stack.front().sizeInBytes(); stack.erase(stack.begin());
    }
    stack.push_back(image);
}
bool ImageDocument::apply(QImage image, QString& error) {
    error.clear();
    if (image_.isNull() || image.isNull() || !acceptableDimensions(image.width(),image.height())) {
        error=QStringLiteral("Edit produced invalid or excessive dimensions."); return false;
    }
    remember(undo_,image_);
    redo_.clear();
    image.setDevicePixelRatio(1.0);
    image_=std::move(image);
    workspace_.acceptImage(image_.width(),image_.height());
    return true;
}
bool ImageDocument::undo() {
    if (undo_.empty()) return false;
    remember(redo_,image_); image_=undo_.back(); undo_.pop_back();
    workspace_.acceptImage(image_.width(),image_.height()); return true;
}
bool ImageDocument::redo() {
    if (redo_.empty()) return false;
    remember(undo_,image_); image_=redo_.back(); redo_.pop_back();
    workspace_.acceptImage(image_.width(),image_.height()); return true;
}
bool ImageDocument::restoreOriginal(QString& error) { return apply(original_,error); }
bool ImageDocument::exportPng(const QString& path, bool allowReplace, QString& error) const {
    if (QFileInfo(path).suffix().compare(QStringLiteral("png"),Qt::CaseInsensitive)!=0) {
        error=QStringLiteral("Choose a PNG filename."); return false;
    }
    return exportImage(path,allowReplace,error);
}
bool ImageDocument::exportImage(const QString& path, bool allowReplace, QString& error) const {
    error.clear();
    if (image_.isNull() || path.isEmpty()) {
        error=QStringLiteral("Choose a filename with an image loaded."); return false;
    }
    QByteArray format=QFileInfo(path).suffix().toLower().toLatin1();
    if (format=="jpeg") format="jpg";
    if (format=="tif") format="tiff";
    if (format!="png" && format!="jpg" && format!="bmp" && format!="webp" && format!="tiff") {
        error=QStringLiteral("Choose PNG, JPEG, BMP, WebP or TIFF."); return false;
    }
    if (!QImageWriter::supportedImageFormats().contains(format)) {
        error=QStringLiteral("The selected image codec is unavailable in this Qt build."); return false;
    }
    const QFileInfo destination(path);
    if (destination.isSymLink() || (destination.exists() && !destination.isFile())) {
        error=QStringLiteral("Cannot export to a symbolic link or non-file destination."); return false;
    }
    if (destination.exists() && !allowReplace) {
        error=QStringLiteral("The destination already exists."); return false;
    }
    QImage flattened(image_.size(),QImage::Format_ARGB32);
    if (flattened.isNull()) { error=QStringLiteral("Not enough image memory."); return false; }
    flattened.fill(Qt::transparent);
    QPainter painter(&flattened);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(QPoint(0,0),image_);
    painter.end();
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) { error=file.errorString(); return false; }
    QImageWriter writer(&file,format);
    if (!writer.write(flattened)) { error=writer.errorString(); file.cancelWriting(); return false; }
    if (!file.commit()) { error=file.errorString(); return false; }
    return true;
}
}
