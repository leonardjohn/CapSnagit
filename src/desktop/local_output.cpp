#include "desktop/local_output.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(Q_OS_UNIX)
#include <unistd.h>
#endif
namespace capsnag {
namespace {
bool acceptableDestination(const QString& path,bool allowExisting,QString& error){
    const QFileInfo info(path);
    if(info.isSymLink()||(info.exists()&&(!allowExisting||!info.isFile()))){
        error=QStringLiteral("Destination already exists or is not a regular file; no replacement performed.");return false;
    }
    return true;
}
bool fill(QSaveFile& file,const LocalOutputWriter& writer,QString& error){
    file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
#ifdef Q_OS_UNIX
    if(!file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)){
        file.cancelWriting();error=QStringLiteral("Could not restrict output file permissions.");return false;
    }
#endif
    if(!writer(file,error)){
        file.cancelWriting();if(error.isEmpty())error=QStringLiteral("Could not write complete output.");return false;
    }
    if(file.error()!=QFileDevice::NoError){error=file.errorString();file.cancelWriting();return false;}
    return true;
}
bool publishNew(const QString& source,const QString& destination){
#ifdef Q_OS_WIN
    // Same-volume move. No REPLACE_EXISTING or COPY_ALLOWED flags.
    const auto from=QDir::toNativeSeparators(source).toStdWString();
    const auto to=QDir::toNativeSeparators(destination).toStdWString();
    return MoveFileExW(from.c_str(),to.c_str(),0)!=0;
#elif defined(Q_OS_UNIX)
    // link creates a new directory entry atomically and fails if *any* entry exists.
    // The private staged link is subsequently removed by QTemporaryDir.
    const auto from=QFile::encodeName(source),to=QFile::encodeName(destination);
    return ::link(from.constData(),to.constData())==0;
#else
    Q_UNUSED(source);Q_UNUSED(destination);return false;
#endif
}
}
bool writeLocalOutput(const QString& path,bool allowReplace,const LocalOutputWriter& writer,QString& error){
    error.clear();
    const QFileInfo requested(path),parent(requested.absolutePath());
    const auto directory=parent.canonicalFilePath(),name=requested.fileName();
    if(path.isEmpty()||name.isEmpty()||name=="."||name==".."||directory.isEmpty()||!parent.isDir()||!writer){
        error=QStringLiteral("Choose a file in an existing writable local directory.");return false;
    }
    if(!acceptableDestination(path,allowReplace,error))return false;
    const auto destination=QDir(directory).filePath(name);
    if(!acceptableDestination(destination,allowReplace,error))return false;
    const QFileInfo initial(destination);
    if(allowReplace&&initial.exists()){
        // Replacement is a separate expressly approved path. Recheck after writing.
        QSaveFile file(destination);
        if(!fill(file,writer,error))return false;
        if(!acceptableDestination(destination,true,error)||!QFileInfo::exists(destination)){
            file.cancelWriting();if(error.isEmpty())error=QStringLiteral("Destination changed while writing.");return false;
        }
        if(!file.commit()){error=file.errorString();return false;}
        return true;
    }
    QTemporaryDir stage(QDir(directory).filePath(".capsnag-output-XXXXXX"));
    if(!stage.isValid()){error=QStringLiteral("Could not create a private same-directory staging folder.");return false;}
#ifdef Q_OS_UNIX
    if(!QFile::setPermissions(stage.path(),QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner)){
        error=QStringLiteral("Could not restrict staging folder permissions.");return false;
    }
#endif
    const auto pending=stage.filePath("payload");
    QSaveFile file(pending);
    if(!fill(file,writer,error))return false;
    if(!file.commit()){error=file.errorString();return false;}
    if(!acceptableDestination(destination,false,error)||!publishNew(pending,destination)){
        if(error.isEmpty())error=QStringLiteral("Could not atomically publish a new file; destination collision or unsupported filesystem. No replacement attempted.");
        return false;
    }
    return true;
}
}
