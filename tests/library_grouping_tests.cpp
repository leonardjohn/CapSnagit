#include "desktop/capture_library.hpp"
#include "desktop/image_document.hpp"
#include <QGuiApplication>
#include <QFile>
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
using namespace capsnag;
static void check(bool ok,const char* label){
    if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}
    std::cout<<"PASS: "<<label<<'\n';
}
static bool write(const QString& path,const QByteArray& bytes){
    QFile file(path);return file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size();
}
int main(int argc,char** argv){
    QGuiApplication app(argc,argv);QTemporaryDir dir;check(dir.isValid(),"temporary grouping catalog");
    QString error;CaptureLibrary library(dir.filePath("catalog"));
    check(library.open(error),"grouping catalog opened");
    QImage image(100,80,QImage::Format_ARGB32);image.fill(Qt::cyan);
    ImageDocument project;check(project.setImage(image,error),"editable project fixture");
    QString imageId,projectId,recordingId,unassignedId;
    check(library.add(image,"Zulu image",{},imageId,error),"image fixture");
    check(library.addProject(project,"Alpha project",{},projectId,error),"project fixture");
    const auto mp4=dir.filePath("recording.mp4");
    const auto stub=QByteArray::fromHex("00000018667479706d703432000000006d70343269736f6d");
    check(write(mp4,stub),"minimal MP4 header fixture");
    check(library.addRecording(mp4,"Movie recording",{},recordingId,error),"recording fixture");
    check(library.add(image,"Unassigned image",{},unassignedId,error),"unassigned fixture");
    check(library.setGrouping(projectId,"Manual source","Collection A",error)&&
          library.setGrouping(recordingId,"manual source","collection a",error)&&
          library.setGrouping(imageId,"Other source","Collection B",error),
          "manual source and collection labels assigned");
    const auto byCollection=library.entries({},false,false,error,false,LibrarySort::Title,LibraryGroup::Collection);
    check(byCollection.size()==4&&byCollection[0].id==projectId&&byCollection[1].id==recordingId&&
          byCollection[2].id==imageId&&byCollection[3].id==unassignedId,
          "collection grouping is case-insensitive, keeps title order inside groups and places unassigned last");
    const auto bySource=library.entries({},false,false,error,false,LibrarySort::Title,LibraryGroup::Source);
    check(bySource.size()==4&&bySource[0].id==projectId&&bySource[1].id==recordingId&&
          bySource[2].id==imageId&&bySource[3].id==unassignedId,
          "source grouping is case-insensitive, keeps title order inside groups and places unassigned last");
    const auto filtered=library.entries("collection a",false,false,error,false,LibrarySort::Title,LibraryGroup::Collection);
    check(filtered.size()==2&&filtered[0].id==projectId&&filtered[1].id==recordingId,
          "search filtering composes with collection grouping");
    check(library.setGrouping(projectId,QStringLiteral("Mänual source"),QStringLiteral("Äpfel"),error)&&
          library.setGrouping(recordingId,QStringLiteral("mänual source"),QStringLiteral("äPFEL"),error),
          "Unicode group labels updated");
    const auto unicodeGroup=library.entries({},false,false,error,false,LibrarySort::Title,LibraryGroup::Collection);
    check(unicodeGroup.size()==4&&unicodeGroup[0].id==imageId&&unicodeGroup[1].id==projectId&&
          unicodeGroup[2].id==recordingId&&unicodeGroup[3].id==unassignedId,
          "Unicode case-folded labels sort consistently, retain title order within a group and keep unassigned last");
    const auto unicodeSearch=library.entries(QStringLiteral("äpfel"),false,false,error,false,LibrarySort::Title,LibraryGroup::Collection);
    check(unicodeSearch.size()==2&&unicodeSearch[0].id==projectId&&unicodeSearch[1].id==recordingId,
          "Unicode case-insensitive search composes with grouping");
    const auto flat=library.entries({},false,false,error,false,LibrarySort::Title);
    check(flat.size()==4&&flat[0].id==projectId&&flat[1].id==recordingId&&
          flat[2].id==unassignedId&&flat[3].id==imageId,
          "default ungrouped title order remains unchanged");
    check(library.update(projectId,"Alpha project",{},true,error)&&
          library.update(recordingId,"Movie recording",{},true,error),
          "favorite fixtures updated");
    const auto favoriteGroups=library.entries({},true,false,error,false,LibrarySort::Title,LibraryGroup::Collection);
    check(favoriteGroups.size()==2&&favoriteGroups[0].id==projectId&&favoriteGroups[1].id==recordingId,
          "favorite-only filter composes with collection grouping");
    check(library.setTrashed(imageId,true,error),"grouped item moved to trash");
    const auto trashedGroups=library.entries({},false,true,error,false,LibrarySort::Title,LibraryGroup::Collection);
    check(trashedGroups.size()==1&&trashedGroups[0].id==imageId,
          "trash filter composes with collection grouping");
    const auto favoriteSourceGroups=library.entries({},true,false,error,false,LibrarySort::Title,LibraryGroup::Source);
    check(favoriteSourceGroups.size()==2&&favoriteSourceGroups[0].id==projectId&&favoriteSourceGroups[1].id==recordingId,
          "favorite-only filter composes with source grouping");
    return 0;
}
