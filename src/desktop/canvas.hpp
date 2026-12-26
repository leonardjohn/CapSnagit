#pragma once
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QWidget>
#include <functional>
class QPaintEvent;
class QMouseEvent;
namespace capsnag {
class Canvas final : public QWidget {
public:
    explicit Canvas(QWidget* parent=nullptr);
    void setImage(const QImage& image);
    void setSelectionRectangle(const QRect& region);
    std::function<void(QPoint,QPoint)> onSelection;
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
private:
    QRect displayRect() const;
    QPoint imagePoint(QPoint point) const;
    QImage image_;
    bool dragging_=false;
    QPoint from_, to_;
    QRect selection_;
};
}
