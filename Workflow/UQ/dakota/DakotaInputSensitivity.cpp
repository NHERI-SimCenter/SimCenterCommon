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

#include "DakotaInputSensitivity.h"
#include <UQ_ResultsSensitivity.h>
#include <RandomVariablesContainer.h>


#include <QPushButton>
#include <QScrollArea>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QDebug>
#include <QFileDialog>
#include <QPushButton>

#include <iostream>
#include <sstream>
#include <fstream>
#include <time.h>


#include <QIntValidator>
#include <LatinHypercubeInputWidget.h>

DakotaInputSensitivity::DakotaInputSensitivity(QWidget *parent)
: UQ_Engine(parent),uqSpecific(0)
{
    layout = new QVBoxLayout();
    mLayout = new QVBoxLayout();

    //
    // create layout for selection box for method type to layout
    //

    QHBoxLayout *methodLayout= new QHBoxLayout;
    QLabel *label1 = new QLabel();
    label1->setText(QString("Method"));
    samplingMethod = new QComboBox();
    samplingMethod->setMaximumWidth(260);
    samplingMethod->setMinimumWidth(260);
    samplingMethod->addItem(tr("LHS"));
    samplingMethod->addItem(tr("Monte Carlo"));

    samplingMethod->addItem(tr("Binned LHS"));
    samplingMethod->addItem(tr("Polynomial Chaos Expansion"));

    methodLayout->addWidget(label1);
    methodLayout->addWidget(samplingMethod,2);
    methodLayout->addStretch(1);

    mLayout->addLayout(methodLayout);

    //
    // order of the polynomial, only for Polynomial Chaos Expansion
    //

    orderWidget = new QWidget();
    QHBoxLayout *orderLayout = new QHBoxLayout(orderWidget);
    orderLayout->setContentsMargins(0,0,0,0);
    polynomialOrder = new QLineEdit("3");
    polynomialOrder->setValidator(new QIntValidator(1, 20, polynomialOrder));
    polynomialOrder->setToolTip("Specify the order of the polynomial that is fitted to the samples");
    polynomialOrder->setMaximumWidth(200);
    orderLayout->addWidget(new QLabel("Polynomial Order"));
    orderLayout->addWidget(polynomialOrder);
    orderLayout->addStretch(1);
    mLayout->addWidget(orderWidget);

    //
    // all methods have number of samples and seed
    //

    theSamples = new LatinHypercubeInputWidget();
    mLayout->addWidget(theSamples);
    layout->addLayout(mLayout);

    methodNote = new QLabel();
    methodNote->setStyleSheet("color: gray");
    layout->addWidget(methodNote);

    layout->addStretch(2);

    this->setLayout(layout);

    connect(samplingMethod, &QComboBox::currentTextChanged, this, &DakotaInputSensitivity::onMethodChanged);
    onMethodChanged(samplingMethod->currentText());
}

void DakotaInputSensitivity::onMethodChanged(QString text)
{
    orderWidget->setVisible(text == "Polynomial Chaos Expansion");

    if (text == "Binned LHS")
        methodNote->setText("[Note] Expected number of FEM calls = #Samples. Main indices only, no total ones");
    else if (text == "Polynomial Chaos Expansion")
        methodNote->setText("[Note] Expected number of FEM calls = #Samples. For a smooth response. The polynomial has (#RVs+Order)!/(#RVs!×Order!) terms,\n"
                            "use at least twice as many samples. Not for correlated or discrete random variables");
    else
        methodNote->setText("[Note] Expected number of FEM calls = (#Samples)×(#RVs+2)");
}

DakotaInputSensitivity::~DakotaInputSensitivity()
{

}

int 
DakotaInputSensitivity::getMaxNumParallelTasks(void){
  return theSamples->getNumberTasks();
}

void DakotaInputSensitivity::clear(void)
{

}


bool
DakotaInputSensitivity::outputToJSON(QJsonObject &jsonObject)
{
    bool result = true;

    QJsonObject uq;
    uq["method"]=samplingMethod->currentText();
    theSamples->outputToJSON(uq);
    if (samplingMethod->currentText() == "Polynomial Chaos Expansion")
        uq["polynomialOrder"]=polynomialOrder->text().toInt();

    jsonObject["samplingMethodData"]=uq;

    return result;
}


bool
DakotaInputSensitivity::inputFromJSON(QJsonObject &jsonObject)
{
  bool result = false;
  this->clear();

  //
  // get sampleingMethodData, if not present it's an error
  //
  
  if (jsonObject.contains("samplingMethodData")) {
      QJsonObject uq = jsonObject["samplingMethodData"].toObject();
      if (uq.contains("method")) {
          QString method =uq["method"].toString();
          int index = samplingMethod->findText(method);
          if (index == -1) {
              return false;
          }
          samplingMethod->setCurrentIndex(index);
          if (uq.contains("polynomialOrder"))
              polynomialOrder->setText(QString::number(uq["polynomialOrder"].toInt()));
          result = theSamples->inputFromJSON(uq);
          if (result == false)
              return result;
      }
  }

  return result;
}


int DakotaInputSensitivity::processResults(QString &filenameResults, QString &filenameTab) {
    Q_UNUSED(filenameResults);
    Q_UNUSED(filenameTab);
    return 0;
}

UQ_Results *
DakotaInputSensitivity::getResults(void) {

  return new UQ_ResultsSensitivity();
}

void
DakotaInputSensitivity::setRV_Defaults(void) {
  RandomVariablesContainer *theRVs = RandomVariablesContainer::getInstance();
  QString classType = "Uncertain";
  QString engineType = "Dakota";
  
  theRVs->setDefaults(engineType, classType, Normal);
}

QString
DakotaInputSensitivity::getMethodName(void){
  return QString("sensitivity");
}
