#include "desktop/edit_operations.hpp"
#include "desktop/image_document.hpp"
#include "core/workspace.hpp"
#include <QGuiApplication>
#include <QImage>
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace capsnag;
static void check(bool ok,const char* name){
    if(!ok){std::cerr<<"FAIL: "<<name<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<name<<'\n';
}
static QImage scene(int w,int h){
    QImage image(w,h,QImage::Format_ARGB32);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)
        image.setPixel(x,y,qRgba(x,y,(x*17+y*13)%251,1+(x*7+y*11)%255));
    return image;
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);
    QString error;
    const auto source=scene(92,86);
    const std::vector<QImage> original={source.copy(0,0,60,55),source.copy(32,0,60,55),
                                       source.copy(0,31,60,55),source.copy(32,31,60,55)};
    auto tiles=original;tiles[0].setText(QStringLiteral("fixture"),QStringLiteral("private marker"));
    const auto assembled=assembleScrollGrid(tiles,2,2,error);
    check(!assembled.isNull()&&assembled==source&&error.isEmpty(),"2x2 exact pixels and alpha");
    check(assembled.textKeys().isEmpty()&&tiles[0].text(QStringLiteral("fixture"))==QStringLiteral("private marker"),"fresh raster and original metadata intact");
    const auto larger=scene(106,92);
    std::vector<QImage> nine;
    for(int r=0;r<3;++r)for(int c=0;c<3;++c)nine.push_back(larger.copy(c*28,r*24,50,44));
    check(assembleScrollGrid(nine,3,3,error)==larger,"3x3 exact reconstruction");
    const auto four=scene(126,116);
    std::vector<QImage> sixteen;
    for(int r=0;r<4;++r)for(int c=0;c<4;++c)sixteen.push_back(four.copy(c*28,r*24,42,44));
    // The 14-pixel horizontal seam is deliberately below the minimum.
    check(assembleScrollGrid(sixteen,4,4,error).isNull(),"subminimum overlap rejected");
    sixteen.clear();
    const auto maxGrid=scene(134,116);
    for(int r=0;r<4;++r)for(int c=0;c<4;++c)sixteen.push_back(maxGrid.copy(c*28,r*24,50,44));
    check(assembleScrollGrid(sixteen,4,4,error)==maxGrid,"4x4 maximum grid exact reconstruction");
    check(assembleScrollGrid(tiles,1,4,error).isNull()&&assembleScrollGrid(tiles,2,3,error).isNull()&&
          assembleScrollGrid(tiles,std::numeric_limits<int>::max(),2,error).isNull(),"bad shape and count refused before indexing");
    ImageDocument document;
    check(document.setImage(source,error),"prior workspace");
    auto bad=original;bad[1].setPixel(0,0,qRgb(222,222,222));
    check(assembleScrollGrid(bad,2,2,error).isNull()&&error.contains(QStringLiteral("Row 1, column 2")),"horizontal seam mismatch localized");
    bad=original;bad[2].setPixel(0,0,qRgb(222,222,222));
    check(assembleScrollGrid(bad,2,2,error).isNull()&&error.contains(QStringLiteral("Between rows 1 and 2")),"vertical seam mismatch localized");
    bad=original;bad[1]=bad[1].copy(0,0,60,54);
    check(assembleScrollGrid(bad,2,2,error).isNull(),"unequal row heights refused");
    bad=original;bad[3]=bad[3].copy(0,0,58,55);
    check(assembleScrollGrid(bad,2,2,error).isNull()&&error.contains(QStringLiteral("Between rows")),"unequal stitched widths refused");
    bad=original;bad[1]=bad[0];
    check(assembleScrollGrid(bad,2,2,error).isNull(),"repeated full tile refused");
    bad=original;bad[3]=QImage{};
    check(assembleScrollGrid(bad,2,2,error).isNull()&&error.contains(QStringLiteral("Tile 4")),"null tile refused");
    QImage flat(60,55,QImage::Format_ARGB32);flat.fill(Qt::white);
    check(assembleScrollGrid(std::vector<QImage>(4,flat),2,2,error).isNull(),"ambiguous uniform grid refused");
    check(document.image()==source&&document.original()==source&&tiles[1]==original[1],"failures preserve prior workspace and source tiles");
    QImage large(3200,2000,QImage::Format_ARGB32);large.fill(Qt::black);
    std::uint64_t cost=0;
    check(addTileGridInputCost(large,cost,error)&&addTileGridInputCost(large,cost,error),"cost accounting accepts two bounded tiles");
    const auto saved=cost;
    check(!addTileGridInputCost(large,cost,error)&&cost==saved,"cost refusal does not change accumulated cost");
    check(assembleScrollGrid(std::vector<QImage>(4,large),2,2,error).isNull()&&error.contains(QStringLiteral("budget")),"aggregate budget checked before stitching");
    cost=std::numeric_limits<std::uint64_t>::max();
    check(!addTileGridInputCost(flat,cost,error),"overflow-safe aggregate guard");
    return 0;
}
