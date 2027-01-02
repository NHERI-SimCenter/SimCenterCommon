#include "FileOperations.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QApplication>
#include <QStandardPaths>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QProcessEnvironment>


namespace SCUtils {

  QString inputFileDir;
  
  QString getAppWorkDir() {

    //
    // appWorkDir is typically in ~/Documents/appName
    //   -- if no Documents place in ~/appName
    //   -- don't want OneDrive or similar!
    //   -- use an env variable if set

    
    // find directory where appName filder to be: standardDocPath

    // check Documents folder
    QString standardDocPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation); 
    if (standardDocPath.contains("OneDrive", Qt::CaseInsensitive)) {
        QString userProfilePath = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
        QDir userDocumentsDir(userProfilePath + QDir::separator() + "Documents");
        // Verify that the local Documents directory exists
        if (userDocumentsDir.exists()) 
            standardDocPath = userDocumentsDir.absolutePath();
        else
	  // use users home dir	  
	  standardDocPath = userProfilePath;
    }

    //
    // check if an env variable is set .. overrides above of course
    //
    
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();        
    QString workDirEnv = env.value("SIMCENTER_WORKDIR","None");
    if (workDirEnv != "None") {
      standardDocPath = workDirEnv;
      qDebug() << "FileOperations: using ENV variable SIMCENTER_WORKDIR: " << workDirEnv;
    }
    
    QString workDirPath = standardDocPath + QDir::separator() + QCoreApplication::applicationName();

    // if the appName dir does not exist, create it
    QDir workDir(workDirPath);
    if (!workDir.exists())
        if (!workDir.mkpath(workDirPath)) {
	  
            qDebug() << QString("Could not create Working Dir: ") << workDirPath;

	    QMessageBox msgBox;
	    msgBox.setIcon(QMessageBox::Critical);
	    QString text = QString("FATAL: The application could not create a folder/directory necessary to run the application. Try creating the following folder on your machine and start again. ") + workDirPath; 
	    msgBox.setText(text);
	    msgBox.setWindowTitle("Fatal Error");
	    QPushButton *exitButton = msgBox.addButton(QMessageBox::Ok);
	    QObject::connect(exitButton, &QPushButton::clicked, qApp, &QApplication::quit);
	    msgBox.exec();	    
	}	    

    return workDirPath;
  }
  
  bool
  compareFiles(const QString &sourcePath, const QString &destPath) {

    // open up files and bytewise compare or create checksunms & compare .. needed before a file copy
    //   -- try bytewise compare as probably quicjest as checksum requires same thing
    //       -- of course the built in method for checksum might be better optimized than mine!

    // function assuming files exist!
    QFile sourceFile(sourcePath);
    QFile destFile(destPath);

    int bufferSize = 4096;
    while (!sourceFile.atEnd() && !destFile.atEnd()) {

      // read chunks ar a time and compare
      QByteArray bufferSource = sourceFile.read(bufferSize);
      QByteArray bufferDest = destFile.read(bufferSize);
      if (bufferSource != bufferDest) {
	// qDebug() << "FileOperations::compareFile: " << sourcePath << " " << destPath << " DIFFERENT";	
	return false;  
      }
    }

    //    qDebug() << "FileOperations::compareFile: " << sourcePath << " " << destPath << " SAME";
    return true;
  }

  bool
  recursiveCopy(const QString &sourcePath, const QString &destPath) {
    
    QDir sourceDir(sourcePath);
    
    // check source dir exists .. otherwise nothing to be copied, so quick return .. probably an error!
    if (!sourceDir.exists()) {
        qDebug() << "FileApplications::recursiveCopy() source directory does not exist:" << sourcePath;
        return false;
    }

    // make sure source directory is not one of main directories
    QString homeDir = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    QString documentsDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString desktopDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QString downloadDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QString appDir = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);    
    if (sourcePath == homeDir ||
	sourcePath == documentsDir ||
	sourcePath == desktopDir ||
	sourcePath == downloadDir ||
	sourcePath == appDir) {
        qWarning() << "FileApplications::recursiveCopy of a user main directory (HOME, Documents, Downloads, Desktop) is requested but NOT permitted";
        return false;
    }
    
    QDir destDir(destPath);

    // if destination directory does not exist, create it
    if (!destDir.exists()) {
        destDir.mkpath(destPath);
	if (!destDir.exists()) { // .. check again
	  qDebug() << "FileApplications::recursiveCopy() dest directory did not exist and unable to create it:" << destDir;
	}
    }

    // Get the list of files in the source directory & copy
    //  - by copy if file already exists compare and make sure they are the same .. if not there straight copy
    foreach (QString fileName, sourceDir.entryList(QDir::Files)) {
        QString srcFilePath = sourceDir.filePath(fileName);
        QString destFilePath = destDir.filePath(fileName);
	  
	if (QFile::exists(destFilePath)) {

	  // code to see if files are the same
	  if (!SCUtils::compareFiles(srcFilePath, destFilePath)) {
	    qDebug() << "FileOperations::recursiveCopy() dest File : " << destFilePath << " already exists and is different from source file:" << srcFilePath;
	    return false;	    
	  }
	  
	} else {
	  // Copy the file from source to destination
	  if (!QFile::copy(srcFilePath, destFilePath)) {
            qDebug() << "FileOperations::recursiveCopy() Failed to copy file:" << srcFilePath;
            return false;
	  }
	}
    }

    // recursively copy subdirectories
    foreach (QString dirName, sourceDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
      
        QString srcDirPath = sourceDir.filePath(dirName);
        QString destDirPath = destDir.filePath(dirName); // destDir does not need to exist, check at start of this function
	  
        if (!recursiveCopy(srcDirPath, destDirPath)) {
            return false;
        }
    }

    return true;
  }
  
  bool
  isSafeToRemoveRecursivily(const QString &directoryPath) {
  
    // Get information about the directory
    QFileInfo dirInfo(directoryPath);
    
    // Check if the directory exists
    if (!dirInfo.exists() || !dirInfo.isDir()) {
        qWarning() << "The directory does not exist or is not a directory.";
        return false;
    }

    // make sure not one of users main dir
    QString homeDir = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    QString documentsDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QString desktopDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QString downloadDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QString appDir = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);    
    if (directoryPath == homeDir ||
	directoryPath == documentsDir ||
	directoryPath == desktopDir ||
	directoryPath == downloadDir ||
	directoryPath == appDir) {
        qWarning() << "The directory is one of users main directories and is not removable.";
        return false;
    }
    
#ifndef Q_OS_WIN
    
    // ensure user is owner of dir
    QString owner = dirInfo.owner();
    QString currentUser = QDir::home().dirName();  // This gives the user's home directory name
    QString userName = qgetenv("USER"); // On UNIX-like systems
    if (userName.isEmpty())
        userName = qgetenv("USERNAME"); // On Windows

    return owner == currentUser || owner == userName;

#else
    
    return true;
    
#endif
    
  }

  bool
  copyAndOverwrite(const QString &source, const QString &destination, bool overwrite) {

    //
    // if file exists
    //    - remove if overwrite is true, otherwise just return as leaving well alone
    //

    if (QFile::exists(destination)) {
      if (overwrite == true) {
        if (!QFile::remove(destination)) {
	  qDebug() << "Failed to remove existing file:" << destination;
	  return false;
        }
	
      } else {
	return true;
      }
    }
    
    //
    // now safe to copy file, return fail if fails
    //
    
    if (!QFile::copy(source, destination)) {
      qDebug() << "Failed to copy file from" << source << "to" << destination;
      return false;
    }
    
    return true;
  }


  QByteArray toJson(const QJsonObject &json) {

    const QList<QByteArray> lines = QJsonDocument(json).toJson().split('\n');

    QByteArray text;
    int width = 0;  // of the line of numbers being written, 0 if the last line was something else

    for (const QByteArray &line : lines) {
      QByteArray value = line.trimmed();
      bool isNumber = !value.isEmpty() && (isdigit(value[0]) || value[0] == '-' || value.startsWith("null"));

      if (isNumber && width > 0 && width + value.size() < 90) {
        text += " " + value;
        width += 1 + value.size();
      } else {
        text += (text.isEmpty() ? "" : "\n") + line;
        width = isNumber ? line.size() : 0;
      }
    }
    return text;
  }

  void setInputFileDir(const QString &path) {
    inputFileDir = path;
  }
  
  QString getInputFileDir() {
    return inputFileDir;
  }
  
  QString getFilePath(const QString filename) {

    if (inputFileDir.isEmpty())
      return QString(); // nothing set yet!

    QDir dir(inputFileDir);
    QString fullPath = dir.filePath(filename);

    QFileInfo fInfo(fullPath);
    if (fInfo.exists() && fInfo.isFile()) {
      return fInfo.absoluteFilePath();
    }
    
    return QString(); // not found
  }
}
