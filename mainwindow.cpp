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
    // 清理所有活跃的传输对象
    for(FileTrans* trans : activeTransfers) {
        if(trans) {
            trans->deleteLater();
        }
    }
    activeTransfers.clear();
    
    delete ui;
}

mainwindow::mainwindow(QString userRootFilePath,QString account,QWidget *parent )
    : QWidget(parent)
    , ui(new Ui::mainwindow)
{
    ui->setupUi(this);

    filetrans = new FileTrans(THREAD_NUM);
    manager = new QNetworkAccessManager(this);

    transferWidget = new TransferWidget(this);
    listWidget = new ListWidget(this);
    downloadWidget =  new TransferWidget(this);

    ui->stackedWidget->removeWidget(ui->page);
    ui->stackedWidget->removeWidget(ui->page_2);
    ui->stackedWidget->addWidget(listWidget);
    ui->stackedWidget->addWidget(transferWidget);
    ui->stackedWidget->addWidget(downloadWidget);
    ui->stackedWidget->setCurrentIndex(2);
    ui->listWidget->setCurrentRow(0);

    //有文件下载时，添加进度
    connect(this->listWidget,&ListWidget::haveAddDownloadFile,this,[this](QString fileName){
        this->downloadWidget->addDowloadFile(fileName);

    });
    //提交进度
    connect(this->listWidget,&ListWidget::haveWriteSig,this,[this]
            (const QString &filename, int chunkId, qint64 chunkSize, qint64 haveWrite){
                this->downloadWidget->updateProgress(filename, chunkId, chunkSize, haveWrite);
            });
    // //删除文件
    // connect(this->listWidget,&ListWidget::haveDelFile,this,[this]
    //         (QString filename){

    //         });

    this->userRootFilePath = account;
    filetrans->curFilePath.push_back(account);

    listWidget->userRootFilePath = account;
    listWidget->addCurFilePath(account);
    listWidget->filetrans = this->filetrans;

    listWidget->parsePageFileName(userRootFilePath);
    listWidget->initTableView();

    // parsePageFileName(userRootFilePath);
    // //curFileList = firstFileList;
    // initTableView();
    auto threadPool = QThreadPool::globalInstance();
    threadPool->setMaxThreadCount(THREAD_NUM);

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
    qDebug() << "上传文件";

    QString filePath = QFileDialog::getOpenFileName(this,"选择文件","/home","全部(*.*)))");
    if( filePath.isEmpty() || filePath == "" )
    {
        return;
    }

    qDebug() << filePath;

    // 为每个文件创建独立的FileTrans对象
    FileTrans* currentFileTrans = new FileTrans(THREAD_NUM);
    currentFileTrans->curFilePath = filetrans->curFilePath; // 复制当前路径
    currentFileTrans->reInit(filePath);
    uploadList[currentFileTrans->url] = 0;
    qDebug() << "url: "<< currentFileTrans->url;
    
    // 添加到活跃传输列表
    activeTransfers.append(currentFileTrans);
    
    transferWidget->addTranserFile(currentFileTrans);

    //分片完成放入线程池
    connect(currentFileTrans,&FileTrans::splitFinish,this,[this, currentFileTrans](){
        auto threadPool = QThreadPool::globalInstance();
        
        // 捕获当前FileTrans对象，确保每个文件使用独立的对象
        QString currentUrl = currentFileTrans->url;
        QString currentFilename = currentFileTrans->filename;
        
        for(auto & chunk : currentFileTrans->fileChunkList)
        {
            auto task = new ThreadTask(chunk);
            threadPool->start(task);
            connect(task,&ThreadTask::chunkFinish,this,[this, currentUrl, currentFileTrans]
                    (QString filename,QString url,int chunkId){
                uploadList[url]++;
                if(uploadList[url] == THREAD_NUM)
                {
                    qDebug() << "url : " << url << "发送完成";
                    QUrl u(url);
                    QNetworkRequest req(u);
                    req.setRawHeader("Result","END");
                    this->manager->post(req,nullptr);
                    
                    // 传输完成，清理FileTrans对象
                    activeTransfers.removeOne(currentFileTrans);
                    currentFileTrans->deleteLater();
                    qDebug() << "FileTrans对象已标记删除: " << filename;
                }
            });

            connect(task,&ThreadTask::chunkSend,this,[this]
                    (QString filename,int chunkId, qint64 chunkSize,qint64 haveSend){
                // 使用独立的文件名和块ID更新进度
                transferWidget->updateProgress(filename, chunkId, chunkSize, haveSend);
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
    else if(currentText == "下载")
    {
        ui->stackedWidget->setCurrentIndex(2);
    }
}

