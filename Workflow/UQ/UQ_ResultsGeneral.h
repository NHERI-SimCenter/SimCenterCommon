#ifndef UQ_RESULTS_GENERAL_H
#define UQ_RESULTS_GENERAL_H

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

/**
 *  General results panel for the UQ engines: it shows what is in uq_results.json,
 *  the file every UQ engine writes in the run directory:
 *
 *    status   the message, if the analysis failed
 *    summary  the "Summary" tab, a table with whatever values the engine provides
 *    data     a tab with table and chart for each table the engine provides
 *
 *  The file is described in SimCenterBackendApplications/modules/performUQ/README.md
 *
 *  Nothing here depends on the engine or the type of analysis. For a different summary,
 *  e.g. a chart, write a subclass that overrides createSummary(). One that needs tabs of
 *  its own overrides showResults().
 */

#include <UQ_Results.h>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringList>

class QPushButton;
class QTabWidget;

class UQ_ResultsGeneral : public UQ_Results
{
    Q_OBJECT
public:
    explicit UQ_ResultsGeneral(QWidget *parent = 0);
    // mainTable: name of the table to show, the others are shown if the user asks for them
    explicit UQ_ResultsGeneral(const QString &mainTable, QWidget *parent = 0);
    virtual ~UQ_ResultsGeneral();

    bool outputToJSON(QJsonObject &jsonObject);
    bool inputFromJSON(QJsonObject &jsonObject);

    int processResults(QString &dirName);
    void clear(void);

protected:
    virtual void showResults(void);
    virtual QWidget *createSummary(const QJsonValue &summary);

    QJsonObject results;   // contents of uq_results.json, empty if there are no results
    QTabWidget *tabWidget;

private:
    void addTable(const QString &name);
    void showOtherTables(bool show);

    QPushButton *otherTablesButton;
    QString mainTable;         // empty: all tables are shown
    QStringList otherTables;   // the ones the button shows
};

#endif // UQ_RESULTS_GENERAL_H
