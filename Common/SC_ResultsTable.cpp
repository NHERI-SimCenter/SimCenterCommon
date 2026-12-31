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

#include "SC_ResultsTable.h"
#include <QHeaderView>

SC_ResultsTable::SC_ResultsTable(const QStringList &headings,
                                 const QList<QStringList> &rows,
                                 const QList<int> &textColumns,
                                 QWidget *parent)
  : QTableWidget(rows.size(), headings.size(), parent)
{
    QHeaderView *header = this->horizontalHeader();

    this->setHorizontalHeaderLabels(headings);
    header->setStyleSheet("QHeaderView { font-weight: bold; }");
    header->setHighlightSections(false);
    this->verticalHeader()->setVisible(false);

    this->setEditTriggers(QAbstractItemView::NoEditTriggers);
    this->setSelectionBehavior(QAbstractItemView::SelectRows);
    this->setAlternatingRowColors(true);
    this->setShowGrid(false);   // only vertical lines
    this->setStyleSheet("QTableWidget::item { border-right: 1px solid lightgray; }");

    for (int col = 0; col < headings.size(); col++) {
        Qt::Alignment alignment = Qt::AlignVCenter;
        alignment |= textColumns.contains(col) ? Qt::AlignLeft : Qt::AlignRight;

        this->horizontalHeaderItem(col)->setTextAlignment(alignment);
        for (int row = 0; row < rows.size(); row++) {
            QTableWidgetItem *item = new QTableWidgetItem(rows[row].value(col));
            item->setTextAlignment(alignment);
            this->setItem(row, col, item);
        }
    }

    // columns fill the width of the table, but if there are too many for all to be as wide
    // as the widest one needs, the table scrolls
    this->resizeColumnsToContents();
    int widest = 0;
    for (int col = 0; col < headings.size(); col++)
        widest = qMax(widest, this->columnWidth(col));
    header->setMinimumSectionSize(widest);
    header->setSectionResizeMode(QHeaderView::Stretch);
}

SC_ResultsTable::~SC_ResultsTable()
{

}
