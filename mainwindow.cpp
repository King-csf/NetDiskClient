#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "filetrans.h"

QString mainwindow::userRootFilePath = "";
QString mainwindow::account = "";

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

    transferWidget = new TransferWidget(this);
    listWidget = new ListWidget(this);

    ui->stackedWidget->removeWidget(ui->page);
    ui->stackedWidget->removeWidget(ui->page_2);
    ui->stackedWidget->addWidget(listWidget);
    ui->stackedWidget->addWidget(transferWidget);
    ui->stackedWidget->setCurrentIndex(2);
    ui->listWidget->setCurrentRow(0);

    this->userRootFilePath = account;
    filetrans->curFilePath.push_back(account);

    listWidget->userRootFilePath = account;
    listWidget->curFilePath.push_back(account);
    listWidget->filetrans = this->filetrans;

    listWidget->parsePageFileName(userRootFilePath);
    listWidget->initTableView();

    // parsePageFileName(userRootFilePath);
    // //curFileList = firstFileList;
    // initTableView();
    auto threadPool = QThreadPool::globalInstance();
    threadPool->setMaxThreadCount(4);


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


//新建文件夹
void mainwindow::on_pushButton_2_clicked()
{
    qDebug() << "创建文件夹";
    listWidget->CreateDir();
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
    qDebug() << "上传文件";

    QString filePath = QFileDialog::getOpenFileName(this,"选择文件","/home","全部(*.*))");
    if( filePath.isEmpty() || filePath == "" )
    {
        return;
    }

    qDebug() << filePath;

    filetrans->reInit(filePath);
    uploadList[filetrans->url] = 0;
    qDebug() << "url: "<< filetrans->url;
    transferWidget->addTranserFile(filetrans);

    //分片完成放入线程池
    connect(filetrans,&FileTrans::splitFinish,this,[this](){
        auto threadPool = QThreadPool::globalInstance();
        
        for(auto & chunk:this->filetrans->fileChunkList)
        {
            auto task = new ThreadTask(chunk);
            threadPool->start(task);
            connect(task,&ThreadTask::chunkFinish,this,[this](QString url,int chunkId){
                uploadList[url]++;
                if(uploadList[url] == 4)
                {
                    qDebug() << "url : " << url << "发送完成";
                    QUrl u(url);
                    QNetworkRequest req(u);
                    req.setRawHeader("Result","END");
                    this->manager->post(req,nullptr);
                }
            });

            connect(task,&ThreadTask::chunkSend,this,[this]
                    (QString file,int chunkId, qint64 haveSend){

            });
        }

    });


}




void mainwindow::on_listWidget_currentTextChanged(const QString &currentText)
{
    if(currentText == "我的文件")
    {
        ui->stackedWidget->setCurrentIndex(0);
    }
    else if(currentText == "上传")
    {
        ui->stackedWidget->setCurrentIndex(1);
    }
}

