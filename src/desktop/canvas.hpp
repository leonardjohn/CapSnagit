#pragma once
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QWidget>
#include <functional>
#include <vector>
class QPaintEvent;
class QMouseEvent;
namespace capsnag {
class Canvas final : public QWidget {
public:
    explicit Canvas(QWidget* parent=nullptr);
    void setImage(const QImage& image);
    void setSelectionRectangle(const QRect& region);
    void setZoomPercent(int percent);
    void setStrokeMode(bool active);
    std::function<void(QPoint,QPoint)> onSelection;
    std::function<void(std::vector<QPoint>)> onStroke;
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
private:
    QRect displayRect() const;
    QPoint imagePoint(QPoint point) const;
    QImage image_;
    int zoomPercent_=0;
    void updateMinimum();
    bool dragging_=false;
    QPoint from_, to_;
    bool strokeMode_=false;
    std::vector<QPoint> strokePoints_;
    void appendStrokePoint(QPoint point);
    QRect selection_;
};
}
