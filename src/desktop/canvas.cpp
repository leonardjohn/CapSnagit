#include "desktop/canvas.hpp"
#include "desktop/edit_operations.hpp"
#include "desktop/editor_tools.hpp"
#include <QPolygonF>
#include <QLineF>
#include <utility>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QAccessible>
#include <QPainter>
#include <QPalette>
#include <algorithm>
namespace capsnag {
Canvas::Canvas(QWidget* parent):QWidget(parent) {
    setMinimumSize(220,180);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    setAccessibleName(tr("Image editing canvas"));
    setCursor(Qt::CrossCursor);
    setFocusPolicy(Qt::StrongFocus);
    setToolTip(tr("Tab to focus canvas. Arrows: 1 pixel; Shift+arrows: 10. Home/End: corners. Enter or Space: start/finish. Escape: cancel."));
    updateKeyboardDescription();
}
bool Canvas::canEdit() const {return !image_.isNull()&&(strokeMode_?bool(onStroke):bool(onSelection));}
void Canvas::cancelGesture(){dragging_=false;draggingEndpoint_=false;endpointDragIndex_=-1;keyboardSelecting_=false;strokePoints_.clear();}
void Canvas::setImage(const QImage& image) {
    const bool sameSize=!image_.isNull()&&image_.size()==image.size();
    image_=image;cancelGesture();selection_=QRect{};endpointHandles_=false;
    if(!sameSize)keyboardPoint_=image_.isNull()?QPoint():QPoint(image_.width()/2,image_.height()/2);
    updateMinimum();updateKeyboardDescription();update();
}
void Canvas::setStrokeMode(bool active){strokeMode_=active;cancelGesture();updateKeyboardDescription();update();}
void Canvas::setMultiSelectEnabled(bool active){multiSelectEnabled_=active;updateKeyboardDescription();}
void Canvas::appendStrokePoint(QPoint point){
    if(strokePoints_.size()>maxStrokePoints)return;
    const auto p=imagePoint(point);
    if(strokePoints_.empty()||strokePoints_.back()!=p)strokePoints_.push_back(p);
}
void Canvas::setSelectionRectangle(const QRect& region){selection_=region;update();}
void Canvas::setEndpointHandles(bool active,QPoint from,QPoint to){endpointHandles_=active;endpointFrom_=from;endpointTo_=to;endpointCurrent_={};updateKeyboardDescription();update();}
void Canvas::updateMinimum(){
    auto minimum=QSize(220,180);
    if(zoomPercent_&& !image_.isNull()){
        const auto scaled=imageDisplayRect(QSize(100,100),image_.size(),zoomPercent_).size();
        minimum=minimum.expandedTo(scaled+QSize(24,24));
    }
    setMinimumSize(minimum);
}
void Canvas::setZoomPercent(int percent){
    zoomPercent_=percent;cancelGesture();updateMinimum();updateKeyboardDescription();update();
}
QRect Canvas::displayRect() const {return imageDisplayRect(size(),image_.size(),zoomPercent_);}
QPoint Canvas::imagePoint(QPoint p) const {return imageCoordinate(displayRect(),image_.size(),p);}
QPointF Canvas::widgetPoint(QPoint pixel) const {
    const auto d=displayRect();
    if(image_.isNull())return {};
    return {d.x()+(pixel.x()+0.5)*d.width()/image_.width(),
            d.y()+(pixel.y()+0.5)*d.height()/image_.height()};
}
void Canvas::updateKeyboardDescription(){
    QString description=toolTip();
    if(!image_.isNull()){
        description+=tr(" Position: %1, %2.").arg(keyboardPoint_.x()).arg(keyboardPoint_.y());
        if(keyboardSelecting_)description+=tr(" Selection started.");
        else if(!canEdit())description+=tr(" Read-only preview.");
        if(endpointHandles_)description+=tr(" Selected line, arrow or callout has draggable anchor handles.");
        if(multiSelectEnabled_&&onSelectionWithModifiers)description+=tr(" Hold Shift and drag to add visible annotation layers to a multi-selection; drag a selected layer to move the group.");
    }
    if(accessibleDescription()!=description){
        setAccessibleDescription(description);
        QAccessibleEvent event(this,QAccessible::DescriptionChanged);
        QAccessible::updateAccessibility(&event);
    }
}
void Canvas::reportKeyboardPosition(){
    updateKeyboardDescription();update();
    if(onKeyboardPosition)onKeyboardPosition(keyboardPoint_,widgetPoint(keyboardPoint_).toPoint(),keyboardSelecting_);
}
void Canvas::focusInEvent(QFocusEvent* event){QWidget::focusInEvent(event);updateKeyboardDescription();update();}
void Canvas::focusOutEvent(QFocusEvent* event){
    cancelGesture();updateKeyboardDescription();update();QWidget::focusOutEvent(event);
}
void Canvas::keyPressEvent(QKeyEvent* event){
    auto modifiers=event->modifiers();modifiers.setFlag(Qt::KeypadModifier,false);
    if(event->key()==Qt::Key_Escape&&draggingEndpoint_){cancelGesture();event->accept();update();return;}
    if(!canEdit()||dragging_||draggingEndpoint_||(modifiers!=Qt::NoModifier&&modifiers!=Qt::ShiftModifier)){
        QWidget::keyPressEvent(event);return;
    }
    const bool shift=modifiers==Qt::ShiftModifier;
    const int step=shift?10:1;
    QPoint next=keyboardPoint_;
    switch(event->key()){
    case Qt::Key_Left:next.rx()-=step;break;
    case Qt::Key_Right:next.rx()+=step;break;
    case Qt::Key_Up:next.ry()-=step;break;
    case Qt::Key_Down:next.ry()+=step;break;
    case Qt::Key_Home:next=QPoint(0,0);break;
    case Qt::Key_End:next=QPoint(image_.width()-1,image_.height()-1);break;
    case Qt::Key_Escape:
        if(!keyboardSelecting_){QWidget::keyPressEvent(event);return;}
        cancelGesture();event->accept();reportKeyboardPosition();return;
    case Qt::Key_Return:case Qt::Key_Enter:case Qt::Key_Space:
        if(shift||!canEdit()){QWidget::keyPressEvent(event);return;}
        event->accept();
        if(event->isAutoRepeat())return;
        if(!keyboardSelecting_){
            keyboardSelecting_=true;keyboardAnchor_=keyboardPoint_;strokePoints_.clear();
            if(strokeMode_)strokePoints_.push_back(keyboardPoint_);
            reportKeyboardPosition();return;
        }
        {
            auto points=std::move(strokePoints_);
            const auto anchor=keyboardAnchor_,end=keyboardPoint_;
            cancelGesture();reportKeyboardPosition();
            if(strokeMode_&&onStroke)onStroke(std::move(points));
            else if(onSelection)onSelection(anchor,end);
        }
        return;
    default:QWidget::keyPressEvent(event);return;
    }
    next.setX(std::clamp(next.x(),0,image_.width()-1));
    next.setY(std::clamp(next.y(),0,image_.height()-1));
    event->accept();
    if(next==keyboardPoint_)return;
    // Refuse additional stroke points at the limit, rather than silently clipping a path.
    if(keyboardSelecting_&&strokeMode_){
        if(strokePoints_.size()>=maxStrokePoints)return;
        strokePoints_.push_back(next);
    }
    keyboardPoint_=next;reportKeyboardPosition();
}
void Canvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(),palette().color(QPalette::Base));
    if (image_.isNull()) {
        p.setPen(palette().color(QPalette::Text));
        p.drawText(rect().adjusted(10,10,-10,-10),Qt::AlignCenter|Qt::TextWordWrap,tr("Open an image or capture a display to start editing."));
        return;
    }
    const auto d=displayRect();
    p.setRenderHint(QPainter::SmoothPixmapTransform,true);
    p.drawImage(d,image_);
    if(!dragging_&&!keyboardSelecting_&&selection_.isValid()){
        const QRectF selected(d.x()+double(selection_.x())*d.width()/image_.width(),
            d.y()+double(selection_.y())*d.height()/image_.height(),
            double(selection_.width())*d.width()/image_.width(),
            double(selection_.height())*d.height()/image_.height());
        p.setPen(QPen(QColor("#1597c5"),2,Qt::DashLine));p.setBrush(Qt::NoBrush);p.drawRect(selected);
    }
    if(endpointHandles_&&onEndpointMoved){
        const QPointF first=widgetPoint(endpointFrom_),second=widgetPoint(endpointTo_);
        p.setPen(QPen(QColor("#102a43"),2));p.setBrush(QColor("#ffffff"));
        if(draggingEndpoint_){const QPointF live(endpointCurrent_);p.drawLine(endpointDragIndex_==0?live:first,endpointDragIndex_==1?live:second);}
        p.drawEllipse(first,6,6);p.drawEllipse(second,6,6);
        p.setBrush(QColor("#1597c5"));p.drawEllipse(first,3,3);p.drawEllipse(second,3,3);
    }
    if(dragging_&&strokeMode_){
        p.setPen(QPen(QColor("#1597c5"),2,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        QPolygonF path;path.reserve(int(strokePoints_.size()));
        for(const auto point:strokePoints_)path.append(QPointF(d.x()+double(point.x())*d.width()/image_.width(),d.y()+double(point.y())*d.height()/image_.height()));
        p.drawPolyline(path);
    }else if (dragging_) {
        p.setPen(QPen(QColor("#1597c5"),2,Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRect(from_,to_).normalized().intersected(d));
        p.drawLine(from_,to_);
    }
    if(hasFocus()&&!dragging_&&!draggingEndpoint_){
        p.setBrush(Qt::NoBrush);
        const auto pos=widgetPoint(keyboardPoint_);
        if(keyboardSelecting_){
            const auto start=widgetPoint(keyboardAnchor_);
            auto drawGesture=[&]{
                if(strokeMode_){QPolygonF path;for(const auto point:strokePoints_)path.append(widgetPoint(point));p.drawPolyline(path);}
                else{p.drawRect(QRectF(start,pos).normalized());p.drawLine(start,pos);}
            };
            p.setPen(QPen(Qt::black,3));drawGesture();
            p.setPen(QPen(Qt::white,1,Qt::DashLine));drawGesture();
        }
        auto drawFocus=[&]{
            p.drawRect(d.adjusted(0,0,-1,-1));
            if(canEdit()){p.drawLine(pos+QPointF(-7,0),pos+QPointF(7,0));
            p.drawLine(pos+QPointF(0,-7),pos+QPointF(0,7));}
        };
        p.setPen(QPen(Qt::black,3));drawFocus();
        p.setPen(QPen(Qt::white,1));drawFocus();
    }
}
void Canvas::mousePressEvent(QMouseEvent* e) {
    const QPoint point=e->position().toPoint();
    if(e->button()!=Qt::LeftButton||!displayRect().contains(point))return;
    setFocus(Qt::MouseFocusReason);cancelGesture();
    if(!strokeMode_&&endpointHandles_&&onEndpointMoved){
        const QPointF a=widgetPoint(endpointFrom_),b=widgetPoint(endpointTo_);
        const double da=QLineF(QPointF(point),a).length(),db=QLineF(QPointF(point),b).length();
        if(std::min(da,db)<=11.0){draggingEndpoint_=true;endpointDragIndex_=da<=db?0:1;endpointCurrent_=point;update();return;}
    }
    if(strokeMode_?!onStroke:!onSelection)return;
    dragging_=true;selectionAdditive_=e->modifiers().testFlag(Qt::ShiftModifier);from_=to_=point;keyboardPoint_=imagePoint(from_);updateKeyboardDescription();
    strokePoints_.clear();if(strokeMode_)appendStrokePoint(from_);update();
}
void Canvas::mouseMoveEvent(QMouseEvent* e) {
    if(draggingEndpoint_){endpointCurrent_=e->position().toPoint();update();return;}
    if(!dragging_)return;
    to_=e->position().toPoint();if(strokeMode_)appendStrokePoint(to_);update();
}
void Canvas::mouseReleaseEvent(QMouseEvent* e) {
    if(e->button()!=Qt::LeftButton)return;
    if(draggingEndpoint_){const int index=endpointDragIndex_;const QPoint point=imagePoint(e->position().toPoint());cancelGesture();update();if(onEndpointMoved)onEndpointMoved(index,point);return;}
    if(!dragging_)return;
    dragging_=false;to_=e->position().toPoint();keyboardPoint_=imagePoint(to_);updateKeyboardDescription();update();
    if(strokeMode_&&onStroke){appendStrokePoint(to_);auto points=std::move(strokePoints_);strokePoints_.clear();onStroke(std::move(points));}
    else if(onSelectionWithModifiers){const bool additive=selectionAdditive_;selectionAdditive_=false;onSelectionWithModifiers(imagePoint(from_),imagePoint(to_),additive);}
    else if(onSelection)onSelection(imagePoint(from_),imagePoint(to_));
}
}
