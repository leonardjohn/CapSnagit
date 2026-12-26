#include "desktop/canvas.hpp"
#include "desktop/edit_operations.hpp"
#include <QPolygonF>
#include <utility>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <algorithm>
namespace capsnag {
Canvas::Canvas(QWidget* parent):QWidget(parent) {
    setMinimumSize(220,180);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
    setAccessibleName(tr("Image editing canvas"));
    setCursor(Qt::CrossCursor);
}
void Canvas::setImage(const QImage& image) { image_=image; dragging_=false; strokePoints_.clear(); selection_=QRect{}; update(); }
void Canvas::setStrokeMode(bool active){strokeMode_=active;dragging_=false;strokePoints_.clear();update();}
void Canvas::appendStrokePoint(QPoint point){
    if(strokePoints_.size()>maxStrokePoints)return;
    const auto p=imagePoint(point);
    if(strokePoints_.empty()||strokePoints_.back()!=p)strokePoints_.push_back(p);
}
void Canvas::setSelectionRectangle(const QRect& region){selection_=region;update();}
QRect Canvas::displayRect() const {
    if (image_.isNull()) return {};
    const QRect room=rect().adjusted(12,12,-12,-12);
    if (room.width()<=0 || room.height()<=0) return {};
    QSize size=image_.size(); size.scale(room.size(),Qt::KeepAspectRatio);
    return QRect(QPoint(room.center().x()-size.width()/2,room.center().y()-size.height()/2),size);
}
QPoint Canvas::imagePoint(QPoint p) const {
    const auto d=displayRect();
    if (d.isEmpty() || image_.isNull()) return {};
    return QPoint(std::clamp(int((qint64(p.x()-d.x())*image_.width())/d.width()),0,image_.width()-1),
                  std::clamp(int((qint64(p.y()-d.y())*image_.height())/d.height()),0,image_.height()-1));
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
    if(!dragging_&&selection_.isValid()){
        const QRectF selected(d.x()+double(selection_.x())*d.width()/image_.width(),
            d.y()+double(selection_.y())*d.height()/image_.height(),
            double(selection_.width())*d.width()/image_.width(),
            double(selection_.height())*d.height()/image_.height());
        p.setPen(QPen(QColor("#1597c5"),2,Qt::DashLine));p.setBrush(Qt::NoBrush);p.drawRect(selected);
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
}
void Canvas::mousePressEvent(QMouseEvent* e) {
    if (e->button()!=Qt::LeftButton || (strokeMode_?!onStroke:!onSelection) || !displayRect().contains(e->position().toPoint())) return;
    dragging_=true; from_=to_=e->position().toPoint();
    strokePoints_.clear();if(strokeMode_)appendStrokePoint(from_);update();
}
void Canvas::mouseMoveEvent(QMouseEvent* e) {
    if (!dragging_) return;
    to_=e->position().toPoint();if(strokeMode_)appendStrokePoint(to_);update();
}
void Canvas::mouseReleaseEvent(QMouseEvent* e) {
    if (!dragging_ || e->button()!=Qt::LeftButton) return;
    dragging_=false; to_=e->position().toPoint(); update();
    if(strokeMode_&&onStroke){appendStrokePoint(to_);auto points=std::move(strokePoints_);strokePoints_.clear();onStroke(std::move(points));}
    else if (onSelection) onSelection(imagePoint(from_),imagePoint(to_));
}
}
