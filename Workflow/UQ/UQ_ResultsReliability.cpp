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

#include "UQ_ResultsReliability.h"
#include <MyTableWidget.h>

#include <QDebug>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonObject>
#include <QScrollArea>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QScatterSeries>
#include <QValueAxis>
#include <QVBoxLayout>

#include <cmath>
#include <limits>

#define NUM_DIVISIONS 10

UQ_ResultsReliability::UQ_ResultsReliability(QWidget *parent)
  : UQ_ResultsGeneral(parent), spreadsheet(NULL), chart(NULL),
    numSpreadsheetRows(0), numSpreadsheetCols(0), col1(0), col2(0), mLeft(true)
{

}

UQ_ResultsReliability::~UQ_ResultsReliability()
{

}

QWidget *
UQ_ResultsReliability::createSummary(const QJsonValue &summary)
{
    //
    // chart above the table
    //

    chart = new QChart();
    QChartView *chartView = new QChartView(chart);
    chart->setAnimationOptions(QChart::AllAnimations);
    chartView->setRenderHint(QPainter::Antialiasing);
    chartView->chart()->legend()->hide();

    spreadsheet = new MyTableWidget();
    QScrollArea *sa = new QScrollArea;
    sa->setWidgetResizable(true);
    sa->setLineWidth(0);
    sa->setFrameShape(QFrame::NoFrame);
    sa->setWidget(spreadsheet);

    QWidget *summaryWidget = new QWidget();
    QVBoxLayout *summaryLayout = new QVBoxLayout(summaryWidget);
    summaryLayout->addWidget(chartView);
    summaryLayout->addWidget(sa);

    //
    // three columns for each output, with a row for each level
    //

    const QJsonArray outputs = summary.toArray();

    theHeadings.clear();
    numSpreadsheetRows = 0;
    for (const QJsonValue &value : outputs) {
        const QJsonObject output = value.toObject();
        QString name = output["name"].toString();
        theHeadings << name << "Probability level: " + name << "Reliability index: " + name;
        numSpreadsheetRows = qMax(numSpreadsheetRows, int(output["responseLevel"].toArray().size()));
    }
    numSpreadsheetCols = theHeadings.size();

    spreadsheet->setColumnCount(numSpreadsheetCols);
    spreadsheet->setRowCount(numSpreadsheetRows);

    int col = 0;
    for (const QJsonValue &value : outputs) {
        const QJsonObject output = value.toObject();
        for (const char *key : {"responseLevel", "probability", "reliabilityIndex"}) {
            const QJsonArray values = output[key].toArray();
            for (int row = 0; row < numSpreadsheetRows; row++) {
                // empty if the method does not provide it
                QString text;
                if (values.at(row).isDouble())
                    text = QString::number(values.at(row).toDouble(), 'e', 10);
                spreadsheet->setItem(row, col, new QTableWidgetItem(text));
            }
            col++;
        }
    }

    spreadsheet->setHorizontalHeaderLabels(theHeadings);
    spreadsheet->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    for (int i = 0; i < numSpreadsheetCols; i++)
        spreadsheet->horizontalHeaderItem(i)->setToolTip(theHeadings[i]);

    connect(spreadsheet, SIGNAL(cellPressed(int,int)), this, SLOT(onSpreadsheetCellClicked(int,int)));
    this->onSpreadsheetCellClicked(0,1);

    return summaryWidget;
}

void UQ_ResultsReliability::onSpreadsheetCellClicked(int row, int col)
{
    if (numSpreadsheetRows == 0)
        return;

    qDebug() << "row,col " << row << " " << col;
    mLeft = spreadsheet->wasLeftKeyPressed();

    // leave alone if pressed i first column
    if (col == 0)
        return;
    else
        //col2 = col;
        if (col%3 == 1) {
            col2 = col-1;
            col1 = col;
        } else if (col%3 == 2) {
            col2 = col-2;
            col1 = col;
        } else {
            col2 = col;
            col1 = col+1;
        }
    //
    // remove old
    //

    chart->removeAllSeries();

    QAbstractAxis *oldAxisX=chart->axisX();
    if (oldAxisX != 0)
        chart->removeAxis(oldAxisX);
    QAbstractAxis *oldAxisY=chart->axisY();
    if (oldAxisY != 0)
        chart->removeAxis(oldAxisY);

    //
    // create new line series & plot
    //

    int rowCount = spreadsheet->rowCount();


    double minX=std::numeric_limits<double>::infinity();
    double maxX=-std::numeric_limits<double>::infinity();
    double minY=std::numeric_limits<double>::infinity();
    double maxY=-std::numeric_limits<double>::infinity();

    if (rowCount>1)     {
        QLineSeries *series= new QLineSeries;
        for (int i=0; i<rowCount; i++) {
            QTableWidgetItem *itemY = spreadsheet->item(i,col1);
            QTableWidgetItem *itemX = spreadsheet->item(i,col2);

            // not all methods provide both levels and indices
            if (itemX->text().isEmpty() || itemY->text().isEmpty())
                continue;

            double value1 = itemX->text().toDouble();
            double value2 = itemY->text().toDouble();
            if (value1 > maxX) maxX = value1;
            if (value1 < minX) minX = value1;
            if (value2 > maxY) maxY = value2;
            if (value2 < minY) minY = value2;
            series->append(value1, value2);
        }
        if (series->count() == 0) {
            delete series;
            return;
        }
        chart->addSeries(series);
       // series->setName("CDF");


        // if value is constant, adjust axes
        double axisMargin;
        if (minX==maxX) {
            axisMargin=abs(maxX-minX)*0.1;
            minX=minX-axisMargin;
            maxX=maxX+axisMargin;
        }
        if (minY==maxY) {
            axisMargin=abs(maxY-minY)*0.1;
            minY=minY-axisMargin;
            maxY=maxY+axisMargin;
        }

        QValueAxis *axisX = new QValueAxis();
        QValueAxis *axisY = new QValueAxis();

        axisX->setRange(minX, maxX);
        axisY->setRange(minY, maxY);


        axisX->setTitleText(theHeadings.at(col2));
        axisY->setTitleText(theHeadings.at(col1));

        axisY->setTickCount(5);
        axisX->setTickCount(NUM_DIVISIONS+1);

        chart->setAxisX(axisX, series);
        chart->setAxisY(axisY, series);

    } else {
        QScatterSeries *series= new QScatterSeries;
        QTableWidgetItem *itemY = spreadsheet->item(0,col1);
        QTableWidgetItem *itemX = spreadsheet->item(0,col2);
        double value1 = itemX->text().toDouble();
        double value2 = itemY->text().toDouble();
        series->append(value1, value2);
        chart->addSeries(series);
        series->setName("CDF");

        QValueAxis *axisX = new QValueAxis();
        QValueAxis *axisY = new QValueAxis();
        axisX->setRange(value1-abs(value1)*0.2, value1+abs(value1)*0.2);
        axisY->setRange(0., 1.);
    }
}
