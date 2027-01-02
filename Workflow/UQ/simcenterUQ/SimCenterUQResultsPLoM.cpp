/* *****************************************************************************
Copyright (c) 2016-2026, The Regents of the University of California (Regents).
All rights reserved.

Redistribution and use in source and binary forms, with or without 
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

The views and conclusions contained in the software and documentation are those
of the authors and should not be interpreted as representing official policies,
either expressed or implied, of the FreeBSD Project.

REGENTS SPECIFICALLY DISCLAIMS ANY WARRANTIES, INCLUDING, BUT NOT LIMITED TO, 
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
THE SOFTWARE AND ACCOMPANYING DOCUMENTATION, IF ANY, PROVIDED HEREUNDER IS 
PROVIDED "AS IS". REGENTS HAS NO OBLIGATION TO PROVIDE MAINTENANCE, SUPPORT, 
UPDATES, ENHANCEMENTS, OR MODIFICATIONS.

*************************************************************************** */

#include "SimCenterUQResultsPLoM.h"
#include <SimCenterAppWidget.h>

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QPushButton>
#include <QVBoxLayout>

SimCenterUQResultsPLoM::SimCenterUQResultsPLoM(QWidget *parent)
  : UQ_ResultsGeneral(parent)
{

}

SimCenterUQResultsPLoM::~SimCenterUQResultsPLoM()
{

}

int
SimCenterUQResultsPLoM::processResults(QString &dirName)
{
    runDir = dirName;
    return UQ_ResultsGeneral::processResults(dirName);
}

bool
SimCenterUQResultsPLoM::inputFromJSON(QJsonObject &jsonObject)
{
    runDir.clear();
    return UQ_ResultsGeneral::inputFromJSON(jsonObject);
}

QWidget *
SimCenterUQResultsPLoM::createSummary(const QJsonValue &summary)
{
    QWidget *theWidget = new QWidget();
    QVBoxLayout *theLayout = new QVBoxLayout(theWidget);
    theLayout->setContentsMargins(0,0,0,0);
    theLayout->addWidget(UQ_ResultsGeneral::createSummary(summary), 1);

    QPushButton *saveModelButton = new QPushButton("Save PLoM Model");
    saveModelButton->setEnabled(!runDir.isEmpty());
    connect(saveModelButton, &QPushButton::clicked, this, &SimCenterUQResultsPLoM::onSaveModelClicked);
    theLayout->addWidget(saveModelButton, 0, Qt::AlignRight);

    return theWidget;
}

//
// saves what is needed to use the model again: SurrogatePLoM.h5, dakota.out as a .json file of
// the same name, the model that was run (templatedir), and the training data
//

void
SimCenterUQResultsPLoM::onSaveModelClicked(void)
{
    QString fileName = QFileDialog::getSaveFileName(this, tr("Save Data"), "SurrogatePLoM", tr("H5 File (*.h5)"));
    if (fileName.isEmpty())
        return;
    if (!fileName.endsWith(".h5"))
        fileName += ".h5";

    QString jsonName = fileName.left(fileName.size() - 3) + ".json";
    QDir from(runDir);
    QDir to = QFileInfo(fileName).absoluteDir();

    const QList<QPair<QString, QString>> files = {
        {from.filePath("SurrogatePLoM.h5"), fileName},
        {from.filePath("dakota.out"), jsonName},
        {from.filePath("inputTab.out"), to.filePath("inpFile.in")},
        {from.filePath("outputTab.out"), to.filePath("outFile.in")}
    };

    for (const auto &file : files) {
        QFile::remove(file.second);   // copy() does not overwrite
        if (!QFile::copy(file.first, file.second)) {
            errorMessage(QString("PLoM model not saved: could not copy ") + file.first + " to " + file.second);
            return;
        }
    }

    if (!SimCenterAppWidget::copyPath(from.filePath("templatedir"), to.filePath("templatedir_SIM"), true)) {
        errorMessage(QString("PLoM model not saved: could not copy ") + from.filePath("templatedir"));
        return;
    }

    statusMessage(QString("PLoM model and data saved in ") + to.absolutePath());
}
