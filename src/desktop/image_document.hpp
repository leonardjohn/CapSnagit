#pragma once
#include "core/workspace.hpp"
#include <QImage>
#include <QString>
#include <vector>
namespace capsnag {
class ImageDocument {
public:
    bool load(const QString& path, QString& error);
    bool setImage(QImage image, QString& error);
    bool apply(QImage image, QString& error);
    bool undo();
    bool redo();
    bool restoreOriginal(QString& error);
    bool canUndo() const noexcept { return !undo_.empty(); }
    bool canRedo() const noexcept { return !redo_.empty(); }
    bool exportPng(const QString& path, bool allowReplace, QString& error) const;
    bool exportImage(const QString& path, bool allowReplace, QString& error) const;
    const QImage& image() const noexcept { return image_; }
    Workspace& workspace() noexcept { return workspace_; }
    const Workspace& workspace() const noexcept { return workspace_; }
private:
    static void remember(std::vector<QImage>& stack,const QImage& image);
    QImage image_, original_;
    std::vector<QImage> undo_, redo_;
    Workspace workspace_;
};
}
