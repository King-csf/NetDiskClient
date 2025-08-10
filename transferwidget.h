#ifndef TRANSFERWIDGET_H
#define TRANSFERWIDGET_H

#include <QWidget>
#include <QStandardItemModel>
#include "filetrans.h"
#include <QMap>
#include "progressbardelegate.h"

namespace Ui {
class TransferWidget;
}

class TransferWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TransferWidget(QWidget *parent = nullptr);
    ~TransferWidget();

    void initTransList();
    void addTranserFile(FileTrans* fileTrans);

private:
    Ui::TransferWidget *ui;
    QStandardItemModel* model;
    QMap<QString,TransferInfo> transferList;
};

#endif // TRANSFERWIDGET_H
