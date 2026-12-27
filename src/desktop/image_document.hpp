#pragma once
#include "core/workspace.hpp"
#include "desktop/annotation.hpp"
#include <QImage>
#include <QString>
#include <vector>
namespace capsnag {
enum class LayerAlign;
constexpr std::size_t maxHistoryStates=20;
constexpr std::uint64_t maxHistoryBytes=96ULL*1024*1024;
struct HistoryUsage {
    std::size_t states=0;
    std::uint64_t estimatedBytes=0;
};
class ImageDocument {
public:
    bool load(const QString& path, QString& error);
    bool setImage(QImage image, QString& error);
    // Raster geometry/stitch operations replace the working bitmap; layers are baked
    // by the caller. The immutable original and prior session snapshot are retained.
    bool apply(QImage image, QString& error);
    bool addAnnotation(Annotation annotation,QString& error);
    bool addAnnotations(std::vector<Annotation> annotations,QString& error);
    bool updateAnnotation(int index,Annotation annotation,QString& error);
    bool removeAnnotation(int index,QString& error);
    bool translateAnnotations(const std::vector<int>& selection,QPoint delta,int snapGrid,QString& error);
    bool alignAnnotations(const std::vector<int>& selection,LayerAlign align,QString& error);
    bool moveAnnotation(int index,int destination,QString& error);
    bool renumberSteps(QString& error);
    QImage secureRedactionImage(QString& error) const;
    bool exportSecurePng(const QString& path,bool allowReplace,QString& error) const;
    bool openProject(const QString& path,QString& error);
    bool saveProject(const QString& path,bool allowReplace,QString& error) const;
    bool undo();
    bool redo();
    bool restoreOriginal(QString& error);
    HistoryUsage undoUsage() const {return historyUsage(undo_);}
    HistoryUsage redoUsage() const {return historyUsage(redo_);}
    bool canUndo() const noexcept { return !undo_.empty(); }
    bool canRedo() const noexcept { return !redo_.empty(); }
    bool exportPng(const QString& path, bool allowReplace, QString& error) const;
    bool exportImage(const QString& path, bool allowReplace, QString& error) const;
    const QImage& image() const noexcept { return image_; }
    const QImage& original() const noexcept { return original_; }
    const QImage& base() const noexcept { return state_.base; }
    const std::vector<Annotation>& annotations() const noexcept { return state_.layers; }
    Workspace& workspace() noexcept { return workspace_; }
    const Workspace& workspace() const noexcept { return workspace_; }
private:
    struct State{QImage base;std::vector<Annotation> layers;};
    static HistoryUsage historyUsage(const std::vector<State>& stack);
    static void remember(std::vector<State>& stack,const State& state);
    static bool indexValid(int index,std::size_t count);
    bool commit(State state,QString& error);
    bool step(std::vector<State>& from,std::vector<State>& to);
    QImage image_, original_;
    State state_;
    std::vector<State> undo_, redo_;
    Workspace workspace_;
};
}
