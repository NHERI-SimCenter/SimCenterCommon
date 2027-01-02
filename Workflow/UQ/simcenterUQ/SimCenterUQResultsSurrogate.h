#ifndef SIMCENTERUQ_RESULTS_Surrogate_H
#define SIMCENTERUQ_RESULTS_Surrogate_H

/* *****************************************************************************
Copyright (c) 2016-2017, The Regents of the University of California (Regents).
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

// Written: fmckenna

/**
 *  Results panel for surrogate modeling: reads and saves uq_results.json as the general panel
 *  does, but has its own summary, with a plot of how well the surrogate fits each output and
 *  buttons to save the model, and one table with the model runs and the predictions.
 */

#include <UQ_ResultsGeneral.h>
#include <QJsonObject>
#include <QString>

class QPushButton;
class QScrollArea;
class ResultsDataChart;

class SimCenterUQResultsSurrogate : public UQ_ResultsGeneral
{
    Q_OBJECT
public:
    explicit SimCenterUQResultsSurrogate(QWidget *parent = 0);
    ~SimCenterUQResultsSurrogate();

    bool inputFromJSON(QJsonObject &jsonObject);
    int processResults(QString &dirName);

public slots:
   void onSaveModelClicked(void);
   void onSaveInfoClicked(void);
   void onSaveXClicked(void);
   void onSaveYClicked(void);

protected:
   void showResults(void);

private:
   QJsonObject runsAndPredictions(void);
   void summarySurrogate(QScrollArea *&summaryLayout);
   bool copyPath(QString sourceDir, QString destinationDir, bool overWriteDirectory);

   QString workingDir;   // where the model is, empty if the results are from a saved file
   QString lastPath;

   QPushButton *saveModelButton;
   QPushButton *saveResultButton;
   QPushButton *saveXButton;
   QPushButton *saveYButton;
   ResultsDataChart *theDataTable;
};

#endif // SIMCENTERUQ_RESULTS_SURROGATE_H
