#include "desktop/image_document.hpp"
#include "desktop/editor_tools.hpp"
#include "desktop/project_file.hpp"
#include "desktop/image_storage.hpp"
#include "desktop/local_output.hpp"
#include <algorithm>
#include <set>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QSaveFile>
#include <QPainter>
#include <QByteArray>
#include <utility>

namespace capsnag {
namespace {
bool writeFlattenedImage(const QImage& image,const QString& path,const QByteArray& format,bool allowReplace,QString& error){
    const QFileInfo destination(path);
    if (destination.isSymLink() || (destination.exists() && !destination.isFile())) {
        error=QStringLiteral("Cannot export to a symbolic link or non-file destination."); return false;
    }
    if (destination.exists() && !allowReplace) {
        error=QStringLiteral("The destination already exists."); return false;
    }
    QImage flattened(image.size(),QImage::Format_ARGB32);
    if (flattened.isNull()) { error=QStringLiteral("Not enough image memory."); return false; }
    flattened.fill(Qt::transparent);
    QPainter painter(&flattened);
    if(!painter.isActive()){error=QStringLiteral("Could not prepare flattened export.");return false;}
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(QPoint(0,0),image);
    if(!painter.end()){error=QStringLiteral("Could not finalize flattened export.");return false;}
    return writeLocalOutput(path,allowReplace,[&](QSaveFile& file,QString& failure){
        QImageWriter writer(&file,format);
        if(!writer.write(flattened)){failure=writer.errorString();return false;}
        return true;
    },error);
}
}
bool ImageDocument::setImage(QImage image, QString& error) {
    error.clear();
    if (!validRasterStorage(image)) {
        error = QStringLiteral("Image is empty or exceeds the pixel or 256 MiB raster-storage limit.");
        return false;
    }
    if(image.devicePixelRatio()!=1.0)image.setDevicePixelRatio(1.0);
    if(!validRasterStorage(image)){error=QStringLiteral("Could not prepare the image.");return false;}
    workspace_.acceptImage(image.width(),image.height());
    image_ = std::move(image);
    original_ = image_;
    state_={image_,{}};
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
HistoryUsage ImageDocument::historyUsage(const std::vector<State>& stack){
    HistoryUsage usage{stack.size(),0};
    std::set<qint64> images;
    for(const auto& item:stack){
        if(images.insert(item.base.cacheKey()).second)usage.estimatedBytes+=std::uint64_t(item.base.sizeInBytes());
        usage.estimatedBytes+=std::uint64_t(item.layers.size())*sizeof(Annotation);
        for(const auto& layer:item.layers)
            usage.estimatedBytes+=2*std::uint64_t(layer.text.size())+
                std::uint64_t(layer.points.size())*sizeof(QPoint)+std::uint64_t(layer.asset.size());
    }
    return usage;
}
void ImageDocument::remember(std::vector<State>& stack,const State& state) {
    if(!validRasterStorage(state.base)||std::uint64_t(state.base.sizeInBytes())>maxHistoryBytes){stack.clear();return;}
    stack.push_back(state);
    while(!stack.empty()&&(stack.size()>maxHistoryStates||historyUsage(stack).estimatedBytes>maxHistoryBytes))
        stack.erase(stack.begin());
}
bool ImageDocument::indexValid(int index,std::size_t count){return index>=0&&std::size_t(index)<count;}
bool ImageDocument::commit(State state,QString& error){
    auto rendered=renderAnnotations(state.base,state.layers,error);
    if(rendered.isNull())return false;
    remember(undo_,state_);redo_.clear();
    state_=std::move(state);image_=std::move(rendered);
    workspace_.acceptImage(image_.width(),image_.height());return true;
}
bool ImageDocument::apply(QImage image, QString& error) {
    error.clear();
    if(image_.isNull()||!validRasterStorage(image)){
        error=QStringLiteral("Edit produced invalid dimensions or excessive raster storage.");return false;
    }
    if(image.devicePixelRatio()!=1)image.setDevicePixelRatio(1);
    return commit(State{std::move(image),{}},error);
}
bool ImageDocument::addAnnotation(Annotation a,QString& error){
    std::vector<Annotation> batch;batch.push_back(std::move(a));return addAnnotations(std::move(batch),error);
}
bool ImageDocument::addAnnotations(std::vector<Annotation> additions,QString& error){
    if(additions.empty()||state_.layers.size()>maxAnnotations||additions.size()>std::size_t(maxAnnotations)-state_.layers.size()){
        error=QStringLiteral("Selection would exceed the 100-layer limit or contains no layers.");return false;
    }
    auto next=state_;for(auto& a:additions)next.layers.push_back(std::move(a));
    return commit(std::move(next),error);
}
bool ImageDocument::updateAnnotation(int index,Annotation a,QString& error){
    if(!indexValid(index,state_.layers.size())){error=QStringLiteral("Invalid annotation index.");return false;}
    auto next=state_;next.layers[std::size_t(index)]=std::move(a);return commit(std::move(next),error);
}
bool ImageDocument::translateAnnotations(const std::vector<int>& selection,QPoint delta,int grid,QString& error){
    auto next=state_;
    if(!translateAnnotationGroup(next.layers,selection,next.base.size(),delta,grid,error))return false;
    return commit(std::move(next),error);
}
bool ImageDocument::alignAnnotations(const std::vector<int>& selection,LayerAlign align,QString& error){
    auto next=state_;
    if(!alignAnnotationGroup(next.layers,selection,next.base.size(),align,error))return false;
    return commit(std::move(next),error);
}
bool ImageDocument::removeAnnotation(int index,QString& error){
    if(!indexValid(index,state_.layers.size())){error=QStringLiteral("Invalid annotation index.");return false;}
    auto next=state_;next.layers.erase(next.layers.begin()+index);return commit(std::move(next),error);
}
bool ImageDocument::moveAnnotation(int index,int destination,QString& error){
    if(!indexValid(index,state_.layers.size())||!indexValid(destination,state_.layers.size())){
        error=QStringLiteral("Invalid annotation order.");return false;
    }
    if(index==destination){error.clear();return true;}
    auto next=state_;auto layer=next.layers[std::size_t(index)];
    next.layers.erase(next.layers.begin()+index);next.layers.insert(next.layers.begin()+destination,std::move(layer));
    return commit(std::move(next),error);
}
bool ImageDocument::renumberSteps(QString& error){
    auto next=state_;int number=0;
    for(auto& layer:next.layers)if(layer.tool==EditTool::Step)layer.text=QString::number(++number);
    if(!number){error=QStringLiteral("No numbered step markers.");return false;}
    return commit(std::move(next),error);
}
QImage ImageDocument::secureRedactionImage(QString& error) const{return renderSecureRedaction(state_.base,state_.layers,error);}
bool ImageDocument::step(std::vector<State>& from,std::vector<State>& to){
    if(from.empty())return false;
    QString error;auto rendered=renderAnnotations(from.back().base,from.back().layers,error);
    if(rendered.isNull())return false;
    remember(to,state_);state_=std::move(from.back());from.pop_back();image_=std::move(rendered);
    workspace_.acceptImage(image_.width(),image_.height());return true;
}
bool ImageDocument::undo(){return step(undo_,redo_);}
bool ImageDocument::redo(){return step(redo_,undo_);}
bool ImageDocument::restoreOriginal(QString& error){return apply(original_,error);}
bool ImageDocument::saveProject(const QString& path,bool allowReplace,QString& error) const{
    return writeProjectFile(path,ProjectData{original_,state_.base,state_.layers},allowReplace,error);
}
bool ImageDocument::openProject(const QString& path,QString& error){
    ProjectData project;if(!readProjectFile(path,project,error))return false;
    auto rendered=renderAnnotations(project.base,project.layers,error);
    if(rendered.isNull())return false;
    original_=std::move(project.original);state_={std::move(project.base),std::move(project.layers)};
    image_=std::move(rendered);undo_.clear();redo_.clear();
    workspace_.acceptImage(image_.width(),image_.height());return true;
}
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
    return writeFlattenedImage(image_,path,format,allowReplace,error);
}
bool ImageDocument::exportSecurePng(const QString& path,bool allowReplace,QString& error) const{
    error.clear();
    if(QFileInfo(path).suffix().compare(QStringLiteral("png"),Qt::CaseInsensitive)!=0){
        error=QStringLiteral("Secure redaction export supports PNG only.");return false;
    }
    const auto sanitized=secureRedactionImage(error);if(sanitized.isNull())return false;
    return writeFlattenedImage(sanitized,path,"png",allowReplace,error);
}
}
