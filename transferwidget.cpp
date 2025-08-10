#include "transferwidget.h"
#include "ui_transferwidget.h"

TransferWidget::TransferWidget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::TransferWidget)
{
    ui->setupUi(this);
    model = new QStandardItemModel(this);
    model->setHorizontalHeaderLabels({"文件名","已传输", "总大小", "进度"});

    ui->treeView->setModel(model);  // 用 QTreeView
    ui->treeView->setRootIsDecorated(false); // 去掉树形展开箭头
    ui->treeView->setItemsExpandable(false);
    ui->treeView->setAllColumnsShowFocus(true);
    // 设置列宽模式
    ui->treeView->header()->setSectionResizeMode(QHeaderView::Stretch);
    //无法编辑
    ui->treeView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    // 点击后文字不会被省略/消失
    ui->treeView->setTextElideMode(Qt::ElideNone);
    ui->treeView->setSelectionMode(QAbstractItemView::NoSelection);

    // 隐藏网格线
    ui->treeView->setStyleSheet(
        "QTreeView::item { border: none; }"
        "QTreeView::branch { border: none; }"
        );

    ui->treeView->setItemDelegateForColumn(3, new ProgressBarDelegate(ui->treeView));

}

TransferWidget::~TransferWidget()
{
    delete ui;
}

void TransferWidget::initTransList()
{
    for(auto it = transferList.begin(); it != transferList.end(); it++)
    {
        QList<QStandardItem*> row;
        row << new QStandardItem(it->filename)
            << new QStandardItem(0)
            << new QStandardItem(it->size)
            << new QStandardItem("0%");
            ;
        model->appendRow(row);
    }
}

void TransferWidget::addTranserFile(FileTrans *fileTrans)
{
    TransferInfo transInfo{
        .filename = fileTrans->filename,
        .filePath = fileTrans->filePath,
        .url = fileTrans->url,
        .threadNum = fileTrans->threadNum,
        .size = fileTrans->size
    };

    transferList[transInfo.filename] = transInfo;

    QList<QStandardItem*> row;
    row << new QStandardItem(transInfo.filename)
        << new QStandardItem(0)
        << new QStandardItem(transInfo.size)
        << new QStandardItem("0%");
    ;
    model->appendRow(row);
}
