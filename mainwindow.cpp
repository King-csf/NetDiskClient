#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "filetrans.h"

QString mainwindow::userRootFilePath = "";
QString mainwindow::account = "";
QVector<QString> mainwindow::curFilePath = QVector<QString>();

mainwindow::mainwindow(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::mainwindow)
{

}

mainwindow::~mainwindow()
{
    delete ui;
}

mainwindow::mainwindow(QString userRootFilePath,QString account,QWidget *parent )
    : QWidget(parent)
    , ui(new Ui::mainwindow)
{
    ui->setupUi(this);

    filetrans = new FileTrans(4);
    manager = new QNetworkAccessManager(this);

    this->userRootFilePath = account;
    this->curFilePath.push_back(account);
    filetrans->curFilePath.push_back(account);

    ui->listWidget->setCurrentRow(0);
    ui->listWidget->setBaseSize(QSize(10,10));

    parsePageFileName(userRootFilePath);
    curFileList = firstFileList;
    initTableView();
    auto threadPool = QThreadPool::globalInstance();
    threadPool->setMaxThreadCount(4);
}

void mainwindow::initTableView()
{
    // 创建模型
    model = new QStandardItemModel(this);
    model->setHorizontalHeaderLabels({"文件名", "大小", "修改时间"});

    ui->treeView->setModel(model);  // 用 QTreeView
    ui->treeView->setRootIsDecorated(false); // 去掉树形展开箭头
    ui->treeView->setItemsExpandable(false);
    ui->treeView->setAllColumnsShowFocus(true);

    // 设置列宽模式
    ui->treeView->header()->setSectionResizeMode(QHeaderView::Interactive);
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

    // 填充数据
    for(auto it = firstFileList.begin(); it!= firstFileList.end();it++)
    {
        QList<QStandardItem*> row;
        row << new QStandardItem(QIcon(":/new/prefix1/image/文件.png"),it->fileName)
            << new QStandardItem(it->fileSize)
            << new QStandardItem(it->lastModTime)
            ;
        model->appendRow(row);
    }

}

void mainwindow::parsePageFileName(QString fileName)
{
    //解析json格式
     json j = json::parse(fileName.toStdString());

     for (const auto &item : j)
    {

        FileInfo f;
        f.fileName = QString::fromStdString(item["filename"].get<std::string>());
        f.fileSize = QString::fromStdString(item["size"].get<std::string>());
        f.lastModTime = QString::fromStdString(item["time"].get<std::string>());

        firstFileList.push_back(f);

    }

}

void mainwindow::sendCreateDirReq(QString dirName)
{
    QNetworkRequest request(QUrl("http://192.168.111.200:8888/createDir"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    QJsonObject json;
    json["dirName"] = getCurInDir(curFilePath) + dirName;
    QByteArray jsonData = QJsonDocument(json).toJson();

    QNetworkReply *reply = manager->post(request, jsonData);
    qDebug() << "jsonData : " << jsonData;

    connect(reply, &QNetworkReply::finished, this, [this,dirName](){
        //qDebug() << "回复成功";
        QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());

        if (reply->error() == QNetworkReply::NoError)
        {
            QByteArray response = reply->readAll();
            qDebug() << "Response:" << response;
            //创建成功
            if(response.toStdString() != "createDir failed")
            {
                flushListView(dirName,QString::fromStdString(response.toStdString()));
            }
            //失败
            else
            {
                QMessageBox::critical(
                    this,                      // 父窗口指针（可为 nullptr）
                    "错误",                    // 标题
                    "文件夹创建失败"            // 内容
                    );
                return;

            }

        }
        else
        {
            qDebug() << "Error:" << reply->errorString();
        }
        reply->deleteLater();
    });
}

void mainwindow::flushListView(QString fileName, QString lastTime)
{
    FileInfo f;
    f.fileName = fileName;
    f.fileSize = "-";
    f.lastModTime = lastTime;

    curFileList.push_back(f);
    QList<QStandardItem*> row;
    row << new QStandardItem(QIcon(":/new/prefix1/image/文件.png"),f.fileName)
        << new QStandardItem(f.fileSize)
        << new QStandardItem(f.lastModTime);
    model->appendRow(row);
}

QString mainwindow::getCurInDir(QVector<QString> curFilePath)
{
    QString path;
    for(auto dir : curFilePath) {
        path += dir + "/";
    }
    return path;
}

QString mainwindow::getUserRootFilePath()
{
    return userRootFilePath;
}

QVector<QString> mainwindow::getCurFilePath()
{
    return curFilePath;
}


//新建文件夹
void mainwindow::on_pushButton_2_clicked()
{
    CreateDirDialog  createDirDlg ;
    if(createDirDlg.exec() == QDialog::Accepted)
    {
        QString dirName = createDirDlg.getEditLineText();
        for(auto it : curFileList)
        {
            //文件夹已经存在
            if(it.fileName == dirName)
            {
                QMessageBox::critical(
                    this,                      // 父窗口指针（可为 nullptr）
                    "错误",                    // 标题
                    "文件夹已经存在"  // 内容
                    );
                return;
            }
        }

        sendCreateDirReq(dirName);
    }
}

//上传文件
void mainwindow::on_pushButton_clicked()
{
    //打开文件对话框
    // QFileDialog fdialog;
    // fdialog.setFileMode(QFileDialog::ExistingFiles);
    // fdialog.setNameFilter("*.cpp *.c *.h");
    // fdialog.exec();
    // QStringList slist = fdialog.selectedFiles();

    QString filePath = QFileDialog::getOpenFileName(this,"选择文件","/home","全部(*.*))");
    if( filePath.isEmpty() || filePath == "" )
    {
        return;
    }

    qDebug() << filePath;

    filetrans->reInit(filePath);
    //分片完成放入线程池
    connect(filetrans,&FileTrans::splitFinish,this,[this](){
        auto threadPool = QThreadPool::globalInstance();
        
        for(auto & chunk:this->filetrans->fileChunkList)
        {
            auto task = new ThreadTask(chunk);
            threadPool->start(task);
        }

    });

}

