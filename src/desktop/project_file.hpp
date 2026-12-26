#pragma once
#include "desktop/annotation.hpp"
namespace capsnag {
struct ProjectData {
    QImage original,base;
    std::vector<Annotation> layers;
};
bool writeProjectFile(const QString& path,const ProjectData& project,bool replace,QString& error);
bool readProjectFile(const QString& path,ProjectData& project,QString& error);
}
