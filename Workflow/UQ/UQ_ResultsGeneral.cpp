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

#include "UQ_ResultsGeneral.h"
#include <ResultsDataChart.h>
#include <SC_ResultsTable.h>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QPushButton>
#include <QRegularExpression>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>

UQ_ResultsGeneral::UQ_ResultsGeneral(QWidget *parent)
  : UQ_ResultsGeneral(QString(), parent)
{

}

UQ_ResultsGeneral::UQ_ResultsGeneral(const QString &theMainTable, QWidget *parent)
  : UQ_Results(parent), mainTable(theMainTable)
{
    tabWidget = new QTabWidget(this);
    layout->addWidget(tabWidget, 1);

    otherTablesButton = new QPushButton(tr("Show All Tables"), this);
    otherTablesButton->setCheckable(true);
    otherTablesButton->setVisible(false);
    layout->addWidget(otherTablesButton, 0, Qt::AlignRight);
    connect(otherTablesButton, &QPushButton::toggled, this, &UQ_ResultsGeneral::showOtherTables);
}

UQ_ResultsGeneral::~UQ_ResultsGeneral()
{

}

void
UQ_ResultsGeneral::clear(void)
{
    otherTablesButton->setChecked(false);   // removes the other tables
    otherTablesButton->setVisible(false);
    otherTables.clear();

    while (tabWidget->count() > 0) {
        QWidget *theWidget = tabWidget->widget(0);
        tabWidget->removeTab(0);
        delete theWidget;
    }
    results = QJsonObject();
}

int
UQ_ResultsGeneral::processResults(QString &dirName)
{
    this->clear();

    //
    // read uq_results.json
    //

    QString fileName = QDir(dirName).filePath("uq_results.json");
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        errorMessage(QString("No results: could not open ") + fileName);
        return -1;
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();
    if (!doc.isObject()) {
        errorMessage(QString("No results: could not read ") + fileName + ", " + parseError.errorString());
        return -1;
    }

    //
    // did the analysis work, a message can also come with good results, e.g. a warning
    //

    QJsonObject fileContents = doc.object();
    QJsonObject status = fileContents["status"].toObject();
    QString message = status["message"].toString();
    if (status["state"].toString() != "completed") {
        errorMessage(QString("The UQ analysis failed: ") + message);
        return -1;
    }
    if (!message.isEmpty())
        infoMessage(message);

    results = fileContents;
    this->showResults();
    statusMessage(tr("Results Displayed"));

    return 0;
}

void
UQ_ResultsGeneral::showResults(void)
{
    tabWidget->addTab(this->createSummary(results["summary"]), tr("Summary"));

    // a tab for each table, or for the main one with a button to show the others
    QStringList tables = results["data"].toObject().keys();
    if (tables.removeOne(mainTable)) {
        this->addTable(mainTable);
        otherTables = tables;
        otherTablesButton->setVisible(!otherTables.isEmpty());
    } else {
        for (const QString &name : tables)
            this->addTable(name);
    }
}

void
UQ_ResultsGeneral::addTable(const QString &name)
{
    // the tab is named after the table: modelRuns -> Model Runs
    static const QRegularExpression beforeCapital("(?<=[a-z0-9])(?=[A-Z])");
    QString title = name;
    title.replace(beforeCapital, " ");
    if (!title.isEmpty())
        title[0] = title[0].toUpper();
    tabWidget->addTab(new ResultsDataChart(results["data"].toObject()[name].toObject()), title);
}

void
UQ_ResultsGeneral::showOtherTables(bool show)
{
    if (show) {
        for (const QString &name : otherTables)
            this->addTable(name);
    } else {
        // they are the last tabs
        for (int i = 0; i < otherTables.size(); i++) {
            QWidget *theWidget = tabWidget->widget(tabWidget->count() - 1);
            tabWidget->removeTab(tabWidget->count() - 1);
            delete theWidget;
        }
    }
    otherTablesButton->setText(show ? tr("Hide Other Tables") : tr("Show All Tables"));
}

//
// default summary: a table with a row for each entry of summary, and a column for each value.
// An entry in which the value is itself an object, e.g. a value for each input, gets a column for each
//

static QString
toText(const QJsonValue &value)
{
    if (value.isDouble())
        return QString::number(value.toDouble());
    if (value.isBool())
        return value.toBool() ? "true" : "false";
    if (value.isArray()) {
        QStringList items;
        for (const QJsonValue &item : value.toArray())
            items << toText(item);
        return items.join(", ");
    }
    if (value.isString())
        return value.toString();
    return "-";   // null or not there: the value is not defined
}

QWidget *
UQ_ResultsGeneral::createSummary(const QJsonValue &summary)
{
    // one object instead of a list is a table with one row
    QJsonArray entries = summary.isObject() ? QJsonArray{summary} : summary.toArray();

    //
    // the values of each row, and the headings in the order they are first seen
    // Qt sorts the entries of an object by name, so the usual ones are put first
    //

    static const QStringList usualOrder = {"name", "mean", "stdDev", "skewness", "kurtosis"};

    QStringList headings;
    QList<QJsonObject> rows;
    for (const QJsonValue &value : entries) {
        const QJsonObject entry = value.toObject();

        QStringList keys;
        for (const QString &key : usualOrder)
            if (entry.contains(key))
                keys << key;
        for (const QString &key : entry.keys())
            if (!usualOrder.contains(key))
                keys << key;

        QJsonObject row;
        for (const QString &key : keys) {
            QString heading = QString(key).replace('_', ' ');   // e.g. best_value
            if (entry[key].isObject()) {
                const QJsonObject inner = entry[key].toObject();
                for (const QString &innerKey : inner.keys()) {
                    QString innerHeading = heading + " " + innerKey;
                    row[innerHeading] = inner[innerKey];
                    if (!headings.contains(innerHeading))
                        headings << innerHeading;
                }
            } else {
                row[heading] = entry[key];
                if (!headings.contains(heading))
                    headings << heading;
            }
        }
        rows << row;
    }

    // what is shown: headings with a capital, and the values as text
    QStringList labels;
    QList<int> textColumns;
    for (int col = 0; col < headings.size(); col++) {
        labels << headings[col].left(1).toUpper() + headings[col].mid(1);
        if (rows[0][headings[col]].isString())
            textColumns << col;
    }

    QList<QStringList> texts;
    for (const QJsonObject &row : rows) {
        QStringList text;
        for (const QString &heading : headings)
            text << toText(row[heading]);
        texts << text;
    }

    return new SC_ResultsTable(labels, texts, textColumns);
}

bool
UQ_ResultsGeneral::outputToJSON(QJsonObject &jsonObject)
{
    if (results.isEmpty())
        jsonObject["resultType"] = "NONE";

    for (auto it = results.begin(); it != results.end(); ++it)
        jsonObject[it.key()] = it.value();

    return true;
}

bool
UQ_ResultsGeneral::inputFromJSON(QJsonObject &jsonObject)
{
    this->clear();

    // no "data" if there were no results, or if saved before uq_results.json was used
    if (!jsonObject["data"].isObject())
        return true;

    results = jsonObject;
    this->showResults();

    return true;
}
