#include "desktop/cursor_overlay.hpp"
#include "core/workspace.hpp"
#include <algorithm>
#include <limits>
namespace capsnag {
std::optional<Annotation> sampledPointerMarker(QPoint before,QPoint after,const std::vector<DisplayFrame>& frames,
    bool allDisplays,const std::vector<QRect>& selections,QSize outputSize){
    if(before!=after||!acceptableDimensions(outputSize.width(),outputSize.height())||frames.empty()||frames.size()>16||
       (!allDisplays&&frames.size()!=1)||(allDisplays&&!selections.empty())||selections.size()>16)return {};
    int selected=-1;QRect desktop;
    for(std::size_t i=0;i<frames.size();++i){
        const auto& f=frames[i];const auto geometry=f.logicalGeometry;
        if(f.pixels.isNull()||!acceptableDimensions(f.pixels.width(),f.pixels.height())||
           !acceptableDimensions(geometry.width(),geometry.height())||geometry.x() < -1000000||geometry.x()>1000000||
           geometry.y() < -1000000||geometry.y()>1000000)return {};
        for(std::size_t j=0;j<i;++j)if(geometry.intersects(frames[j].logicalGeometry))return {};
        desktop=i?desktop.united(geometry):geometry;
        if(geometry.contains(before))selected=int(i);
    }
    if(selected<0)return {}; // Pointer is on a different display or a desktop gap.
    const auto& f=frames[std::size_t(selected)];const auto relative=before-f.logicalGeometry.topLeft();
    QPoint point;QRect allowed;int preferred=28;
    if(allDisplays){
        if(!acceptableDimensions(desktop.width(),desktop.height())||desktop.size()!=outputSize)return {};
        point=before-desktop.topLeft();allowed=f.logicalGeometry.translated(-desktop.topLeft());
    }else{
        const auto g=f.logicalGeometry;const auto size=f.pixels.size();
        point=QPoint(int(qint64(relative.x())*size.width()/g.width()),int(qint64(relative.y())*size.height()/g.height()));
        preferred=std::clamp(int(28LL*size.width()/g.width()),12,64);
        const QRect bounds(QPoint(0,0),size);QRect selectedBounds,chosen;
        if(selections.empty()){selectedBounds=bounds;chosen=bounds;}
        else for(std::size_t i=0;i<selections.size();++i){
            const auto r=selections[i];
            if(r.x()<0||r.y()<0||r.width()<1||r.height()<1||r.width()>size.width()||r.height()>size.height()||
               r.x()>size.width()-r.width()||r.y()>size.height()-r.height())return {};
            for(std::size_t j=0;j<i;++j)if(r.intersects(selections[j]))return {};
            selectedBounds=i?selectedBounds.united(r):r;
            if(r.contains(point))chosen=r;
        }
        if(!chosen.isValid()||selectedBounds.size()!=outputSize)return {};
        point-=selectedBounds.topLeft();allowed=chosen.translated(-selectedBounds.topLeft());
    }
    // Keep the marker anchored at the sampled point, entirely within selected
    // pixels. Do not move it to fit an edge or draw over unselected gaps.
    const QRect bounds(QPoint(0,0),outputSize);
    if(!bounds.contains(allowed)||!allowed.contains(point))return {};
    const int side=std::min({preferred,allowed.right()-point.x()+1,allowed.bottom()-point.y()+1});
    if(side<8)return {};
    return Annotation{EditTool::Stamp,point,point+QPoint(side-1,side-1),Qt::black,2,QStringLiteral("cursor-marker"),true};
}
}
