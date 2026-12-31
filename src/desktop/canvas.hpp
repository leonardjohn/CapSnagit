#pragma once
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QWidget>
#include <functional>
#include <vector>
class QPaintEvent;
class QMouseEvent;
class QKeyEvent;
class QFocusEvent;
namespace capsnag {
class Canvas final : public QWidget {
public:
    explicit Canvas(QWidget* parent=nullptr);
    void setImage(const QImage& image);
    void setSelectionRectangle(const QRect& region);
    void setSelectionHandles(QPoint from,QPoint to,bool enabled);
    void setZoomPercent(int percent);
    void setStrokeMode(bool active);
    void setMultiSelectEnabled(bool active);
    std::function<void(QPoint,QPoint)> onSelection;
    // Mouse selection callback carries modifiers for additive/toggle layer selection.
    std::function<void(QPoint,QPoint,int)> onSelectionWithModifiers;
    std::function<void(bool,QPoint)> onAnchorDrag;
    std::function<void(std::vector<QPoint>)> onStroke;
    std::function<void(QPoint, QPoint, bool)> onKeyboardPosition;
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void focusInEvent(QFocusEvent*) override;
    void focusOutEvent(QFocusEvent*) override;
private:
    QRect displayRect() const;
    QPoint imagePoint(QPoint point) const;
    QImage image_;
    int zoomPercent_=0;
    void updateMinimum();
    bool dragging_=false;
    int selectionModifiers_=0;
    bool multiSelectEnabled_=false;
    QPoint from_, to_;
    bool strokeMode_=false;
    std::vector<QPoint> strokePoints_;
    void appendStrokePoint(QPoint point);
    void cancelGesture();
    bool canEdit() const;
    QPointF widgetPoint(QPoint pixel) const;
    void updateKeyboardDescription();
    void reportKeyboardPosition();
    QPoint keyboardPoint_;
    QPoint keyboardAnchor_;
    bool keyboardSelecting_=false;
    QRect selection_;
    bool anchorDragging_=false,anchorStart_=false,selectionHandles_=false;
    QPoint handleFrom_,handleTo_;
};
}
