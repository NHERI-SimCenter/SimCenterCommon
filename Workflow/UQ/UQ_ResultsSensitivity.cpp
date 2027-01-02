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

#include "UQ_ResultsSensitivity.h"

#include <QBarCategoryAxis>
#include <QBarSeries>
#include <QBarSet>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QTextStream>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QValueAxis>
#include <QVBoxLayout>

#include <algorithm>

UQ_ResultsSensitivity::UQ_ResultsSensitivity(QWidget *parent)
  : UQ_ResultsGeneral(parent)
{

}

UQ_ResultsSensitivity::~UQ_ResultsSensitivity()
{

}

QWidget *
UQ_ResultsSensitivity::createSummary(const QJsonValue &summary)
{
    const QJsonArray outputs = summary.toArray();

    //
    // names of the inputs. Qt sorts the entries of an object by name, so use the order they have
    // in the table of model runs; the place of a group, name1,name2, is that of its first variable
    //

    QStringList names = outputs.at(0).toObject()["firstOrder"].toObject().keys();
    QStringList headings;
    for (const QJsonValue &heading : results["data"].toObject()["modelRuns"].toObject()["headings"].toArray())
        headings << heading.toString();
    std::stable_sort(names.begin(), names.end(), [&](const QString &a, const QString &b) {
        return headings.indexOf(a.section(',', 0, 0)) < headings.indexOf(b.section(',', 0, 0));
    });
    combs = names;
    ncomb = combs.size();

    //
    // names and indices of the outputs: the main ones, and then the total ones
    //

    QoInames.clear();
    sobols.clear();
    nAggQoI = 0;
    for (const QJsonValue &value : outputs) {
        const QJsonObject output = value.toObject();
        QString name = output["name"].toString();
        QoInames.push_back(name);
        if (name.startsWith("[aggregated]"))
            nAggQoI++;

        QVector<double> sobols_vec;
        for (const char *key : {"firstOrder", "total"}) {
            const QJsonObject indices = output[key].toObject();
            for (const QString &comb : combs)
                sobols_vec.push_back(indices[comb].toDouble(qQNaN()));   // NaN if there is none
        }
        sobols.push_back(sobols_vec);
    }
    nQoI = QoInames.size() - nAggQoI;

    //
    // information on the analysis, not all engines provide it
    //

    const QJsonObject status = results["status"].toObject();
    elaps = status["elapsedTime"].toVariant().toString();

    const QJsonObject pca = status["pca"].toObject();
    performedPCA = pca.isEmpty() ? "no" : "yes";
    PCAncomp = pca["numComponents"].toVariant().toString();
    PCAvarRatio = pca["varianceRatio"].toVariant().toString();

    QScrollArea *sa = new QScrollArea;
    gsaGraph(*&sa);
    return sa;
}

void UQ_ResultsSensitivity::gsaGraph(QScrollArea *&sa)
{
    int nQoIall = nQoI + nAggQoI;
    sa->setWidgetResizable(true);
    sa->setLineWidth(0);
    sa->setFrameShape(QFrame::NoFrame);
    QWidget *summary = new QWidget();
    sa->setWidget(summary);
    QVBoxLayout *summaryLayout = new QVBoxLayout();
    summary->setLayout(summaryLayout);

    if (nQoIall<20) {
        for (int nq=0; nq<nQoIall; nq++){
            QGroupBox *groupBox;
            bool useAnimation = true;
            getGroupBox(groupBox, nq, useAnimation);
            summaryLayout->addWidget(groupBox);
        }
    }
    else if (nQoIall<1000 || nAggQoI==0) {
        QComboBox *qoiSelection = new QComboBox(this);
        qoiSelection->setMinimumWidth(minimumSizeHint().width()*1.2);
        qoiSelection->setMaximumWidth(minimumSizeHint().width()*1.2);
        bool useAnimation = true;

        for (int nq=0; nq<nQoIall; nq++)
        {
            qoiSelection->addItem(QoInames[nq]);
        }
        QGroupBox *groupBox;
        getGroupBox(groupBox, 0, useAnimation);
        summaryLayout->addWidget(qoiSelection);
        summaryLayout->addWidget(groupBox);
        QLabel * warningMsg = new QLabel("The component sobol indices can be saved using \"save results\" button");
        warningMsg->setStyleSheet({"color: blue"});
        summaryLayout->addWidget(warningMsg);

        connect(qoiSelection,static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),this,[=](int selec) {
            QLayoutItem  *w = summaryLayout->takeAt(1);
            summaryLayout->removeItem(w);
            delete w->widget();
            delete w;
            //delete summaryLayout->takeAt(1);
            QGroupBox *groupBox;
            getGroupBox(groupBox, selec, useAnimation);
            summaryLayout->insertWidget(1, groupBox);
        });
    } else {
        // Display only aggregated ones...
        QComboBox *qoiSelection = new QComboBox(this);
        qoiSelection->setMinimumWidth(minimumSizeHint().width()*1.2);
        qoiSelection->setMaximumWidth(minimumSizeHint().width()*1.2);
        bool useAnimation = true;

        for (int nq=0; nq<nAggQoI; nq++)
        {
            qoiSelection->addItem(QoInames[nq]);
        }
        QGroupBox *groupBox;
        getGroupBox(groupBox, 0, useAnimation);
        summaryLayout->addWidget(qoiSelection);
        summaryLayout->addWidget(groupBox);

        connect(qoiSelection,static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),this,[=](int selec) {
            QLayoutItem  *w = summaryLayout->takeAt(1);
            summaryLayout->removeItem(w);
            delete w->widget();
            delete w;
            //delete summaryLayout->takeAt(1);
            QGroupBox *groupBox;
            getGroupBox(groupBox, selec, useAnimation);
            summaryLayout->insertWidget(1, groupBox);
        });
    }
    summaryLayout->setContentsMargins(0,0,0,0); // adding back
    summaryLayout->setSpacing(10);
    //summaryLayout->setMargin(10);

    if (!elaps.isEmpty()) {   // not all engines provide it
        QString elapsCutoff = QString::number(elaps.toDouble(), 'f', 1);
        QLabel *elapsLabel = new QLabel(QString("Elapsed time:")+elapsCutoff+QString("s"));
        elapsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        summaryLayout -> addWidget(elapsLabel);
    }

    //
    // PCA summary
    //
    if (performedPCA==QString("yes")) {
        QString PCAratioPerc = QString::number(100*PCAvarRatio.toDouble());
        QLabel *PCALabel = new QLabel(QString("PCA is performed for QoI. "+PCAratioPerc+"% of the total variance is explained by "+PCAncomp+" principal component(s)"));
        PCALabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        summaryLayout -> addWidget(PCALabel);
    }

    //
    // save button
    //

    QPushButton * saveData = new QPushButton("Save Results");
    saveData->setMaximumWidth(150);
    summaryLayout->addWidget(saveData);
    summaryLayout->setAlignment(saveData,Qt::AlignRight);
    connect(saveData,SIGNAL(clicked()),this,SLOT(onSaveButtonClicked()));

    //
    //
    //


    summaryLayout->addStretch();
}

void
UQ_ResultsSensitivity::getGroupBox(QGroupBox *&groupBox, int nq, bool useAnimation) {

    //QStringList theTableHeadings;
    //theTableHeadings << "Random Variable" << "Main" << "Total";

    QGridLayout * trainingDataLayout = NULL;
    QString h(QoInames[nq]+" Sobol' Indices");
    groupBox = new QGroupBox(h);

    trainingDataLayout = new QGridLayout();
    QLabel *l1 = new QLabel("Random Variable");
    QLabel *l2 = new QLabel("Main");
    QLabel *l3 = new QLabel("Total");
    trainingDataLayout->addWidget(l1, 0,0);
    trainingDataLayout->addWidget(l2, 0,1);
    trainingDataLayout->addWidget(l3, 0,2);



    QFont font;
    font.setBold(true);
    font.setPixelSize(12);

    l1->setMaximumHeight(25);
    l1->setMinimumHeight(25);
    l1->setAlignment(Qt::AlignCenter);
    l1->setFont(font);

    l2->setMaximumHeight(25);
    l2->setMinimumHeight(25);
    l2->setAlignment(Qt::AlignCenter);
    l2->setFont(font);

    l3->setMaximumHeight(25);
    l3->setMinimumHeight(25);
    l3->setAlignment(Qt::AlignCenter);
    l3->setFont(font);

    groupBox->setLayout(trainingDataLayout);

    QBarSet *set0 = new QBarSet("Main");
    QBarSet *set1 = new QBarSet("Total");

    // an index the method does not give is a - in the table and has no bar
    auto toText = [](double value) { return qIsNaN(value) ? QString("-") : QString::number(value,'f', 3); };

    for (int nc=0; nc<ncomb; nc++) {
        QLabel *e1 = new QLabel(combs[nc]); e1->setAlignment(Qt::AlignCenter);
        QLineEdit *e2 = new QLineEdit(toText(sobols[nq][nc])); e2->setReadOnly(true);  e2->setAlignment(Qt::AlignRight);
        QLineEdit *e3 = new QLineEdit(toText(sobols[nq][nc+ncomb])); e3->setReadOnly(true); e3->setAlignment(Qt::AlignRight);
        e1->setMaximumWidth(100);
        e2->setMaximumWidth(100);
        e3->setMaximumWidth(100);

        e1->setMinimumWidth(100);
        e2->setMinimumWidth(100);
        e3->setMinimumWidth(100);

        trainingDataLayout->addWidget(e1, nc+1,0);
        trainingDataLayout->addWidget(e2, nc+1,1);
        trainingDataLayout->addWidget(e3, nc+1,2);
        trainingDataLayout->setColumnStretch(1,0);
        trainingDataLayout->setColumnStretch(2,0);
        trainingDataLayout->setColumnStretch(3,1);

        *set0 << (qIsNaN(sobols[nq][nc]) ? 0.0 : sobols[nq][nc]);
        *set1 << (qIsNaN(sobols[nq][nc+ncomb]) ? 0.0 : sobols[nq][nc+ncomb]);
        //*set0 << 2;
        //*set1 << 3;
     }

    QBarSeries *series = new QBarSeries();
    series->append(set0);
    series->append(set1);

    QChart *chartSobol = new QChart();
    chartSobol->addSeries(series);
    //chart->setTitle("");
    if (useAnimation){
     chartSobol->setAnimationOptions(QChart::SeriesAnimations);
    }
    QStringList categories;
    foreach (const QString str, combs) {
        categories << str;
    }

    QBarCategoryAxis *axisX = new QBarCategoryAxis();
    axisX->append(categories);


    chartSobol->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    QValueAxis *axisY = new QValueAxis();
    axisY->setRange(0.0, 1.05);
    axisY->setTickType(QValueAxis::TickType::TicksDynamic);
    axisY->setTickInterval(0.5);
    axisY->setTickAnchor(0.0);
    chartSobol->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    chartSobol->setMargins(QMargins(10,10,10,10));
    chartSobol->setBackgroundRoundness(0);
    chartSobol->setMinimumHeight(120);
    if (ncomb<5) {
        //chartSobol->setMaximumWidth(400);
    }


    QChartView *chartView = new QChartView(chartSobol);
    chartView->setRenderHint(QPainter::Antialiasing);

    chartSobol->legend()->setVisible(true);
    chartSobol->legend()->setAlignment(Qt::AlignRight);
    trainingDataLayout->addWidget(chartView, 0,3,ncomb+1,1);
    trainingDataLayout->setSpacing(5);
    //trainingDataLayout->setMargin(10);
    trainingDataLayout->setColumnStretch(0 | 1 | 2, 1);

}

void
UQ_ResultsSensitivity::onSaveButtonClicked(void) {

            QString fileName = QFileDialog::getSaveFileName(this,
                                                            tr("Save Data"), "/sensitivityResults",
                                                            tr("output (*.out)"));
            QFile file(fileName);
            if (file.open(QIODevice::WriteOnly))
            {
                QTextStream stream(&file);

                stream << "QoIName" << "\t" ;
                for (int nc = 0; nc<ncomb ; nc++) {
                    stream << "\t" << "Sm(" << combs[nc] << ")";
                }
                for (int nc = 0; nc<ncomb ; nc++) {
                    stream << "\t" << "St(" << combs[nc] << ")";
                }
                stream << "\n";

                 for (int nq=0; nq< nQoI+nAggQoI; nq++) {
                     stream << QoInames[nq]<< "\t";
                     for (int nc=0; nc< ncomb; nc++) {
                         stream << QString::number(sobols[nq][nc],'f', 3) << "\t" ;
                     }
                     for (int nc=0; nc<ncomb; nc++) {
                         stream << QString::number(sobols[nq][nc+ncomb],'f', 3) << "\t" ;
                     }
                     stream << "\n";
                 }
            file.close();
            }
            statusMessage("Sobol indices saved at "+ fileName);
}
