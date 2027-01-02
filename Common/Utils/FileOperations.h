#ifndef FILEOPERATIONS_H
#define FILEOPERATIONS_H

#include <QString>
#include <QByteArray>
#include <QJsonObject>

namespace SCUtils {

  QString getAppWorkDir();
  bool recursiveCopy(const QString &sourcePath, const QString &destPath);
  bool isSafeToRemoveRecursivily(const QString &directoryPath);
  bool copyAndOverwrite(const QString &source, const QString &destination, bool overwrite = true);

  // as QJsonDocument::toJson(), but with many numbers of an array on a line, not one
  QByteArray toJson(const QJsonObject &json);

  //
  // some needed functionality for obtaining filepaths when loading input file from a remote application run or run shared with a user
  //   
  
  void setInputFileDir(const QString &path);
  QString getInputFileDir();
  QString getFilePath(const QString filename);
}


#endif // FILEOPERATIONS_H
