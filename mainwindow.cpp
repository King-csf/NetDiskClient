#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "filetrans.h"
#include <QDir>
#include <QDirIterator>
#include <QStandardPaths>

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

// 文件夹上传按钮点击事件
void mainwindow::on_pushButton_uploadFolder_clicked()
{
    qDebug() << "上传文件夹";
    
    QString folderPath = QFileDialog::getExistingDirectory(this, "选择文件夹", QStandardPaths::writableLocation(QStandardPaths::HomeLocation));
    if (folderPath.isEmpty()) {
        return;
    }
    
    qDebug() << "选择的文件夹:" << folderPath;
    uploadFolder(folderPath);
}

// 上传文件夹的主要方法
void mainwindow::uploadFolder(const QString& folderPath)
{
    QDir dir(folderPath);
    if (!dir.exists()) {
        QMessageBox::warning(this, "错误", "选择的文件夹不存在");
        return;
    }
    
    // 检查文件夹是否为空
    if (dir.isEmpty()) {
        QMessageBox::information(this, "提示", "选择的文件夹为空");
        return;
    }
    
    // 获取文件夹名称作为相对路径的起始
    QString folderName = QFileInfo(folderPath).fileName();
    
    // 显示开始上传的消息
    QMessageBox::information(this, "开始上传", QString("开始上传文件夹: %1").arg(folderName));
    
    // 初始化文件夹上传状态
    folderUploadStatus[folderName] = 0;
    
    // 开始递归上传文件夹中的所有文件
    uploadFilesInFolder(folderPath, folderName);
}

// 递归遍历文件夹并上传所有文件
void mainwindow::uploadFilesInFolder(const QString& folderPath, const QString& relativePath)
{
    QDirIterator iterator(folderPath,
                          QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::NoIteratorFlags);
    
    // 获取根文件夹名称用于状态跟踪
    QString rootFolderName = relativePath.split("/").first();
    
    while (iterator.hasNext())
    {
        QString itemPath = iterator.next();
        QFileInfo fileInfo(itemPath);
        
        if (fileInfo.isDir())
        {
            // 如果是目录，先创建远程目录，然后递归处理
            QString newRelativePath = relativePath + "/" + fileInfo.fileName();
            createRemoteDirectory(newRelativePath);
            uploadFilesInFolder(itemPath, newRelativePath);
        }
        else if (fileInfo.isFile())
        {
            // 增加该文件夹的文件计数
            folderUploadStatus[rootFolderName]++;
            // 如果是文件，创建上传任务
            FileTrans* currentFileTrans = new FileTrans(THREAD_NUM);
            currentFileTrans->curFilePath = filetrans->curFilePath;
            
            // 添加相对路径到当前路径
            QStringList pathParts = relativePath.split("/", Qt::SkipEmptyParts);
            for (const QString& part : pathParts)
            {
                currentFileTrans->curFilePath.append(part);
            }
            
            currentFileTrans->reInit(itemPath);
            uploadList[currentFileTrans->url] = 0;
            
            qDebug() << "上传文件:" << itemPath << "到路径:" << currentFileTrans->url;
            
            // 添加到活跃传输列表
            activeTransfers.append(currentFileTrans);
            transferWidget->addTranserFile(currentFileTrans);
            
            // 连接分片完成信号
            connect(currentFileTrans, &FileTrans::splitFinish, this, [this, currentFileTrans, rootFolderName]() {
                auto threadPool = QThreadPool::globalInstance();
                
                QString currentUrl = currentFileTrans->url;
                QString currentFilename = currentFileTrans->filename;
                
                for (auto& chunk : currentFileTrans->fileChunkList) {
                    auto task = new ThreadTask(chunk);
                    threadPool->start(task);
                    
                    connect(task, &ThreadTask::chunkFinish, this, [this, currentUrl, currentFileTrans, rootFolderName]
                            (QString filename, QString url, int chunkId) {
                        uploadList[url]++;
                        if (uploadList[url] == THREAD_NUM) {
                            qDebug() << "文件上传完成:" << filename;
                            QUrl u(url);
                            QNetworkRequest req(u);
                            req.setRawHeader("Result", "END");
                            this->manager->post(req, nullptr);
                            
                            // 传输完成，清理FileTrans对象
                            activeTransfers.removeOne(currentFileTrans);
                            currentFileTrans->deleteLater();
                            
                            // 减少文件夹中剩余文件计数
                            folderUploadStatus[rootFolderName]--;
                            checkFolderUploadComplete(rootFolderName);
                        }
                    });
                    
                    connect(task, &ThreadTask::chunkSend, this, [this]
                            (QString filename, int chunkId, qint64 chunkSize, qint64 haveSend) {
                        transferWidget->updateProgress(filename, chunkId, chunkSize, haveSend);
                    });
                }
            });
        }
    }
}

// 创建远程目录
void mainwindow::createRemoteDirectory(const QString& dirPath)
{
    // 构建创建目录的请求
    QUrl url("http://127.0.0.1:8888/createDir");
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    
    // 构建当前路径
    QString fullPath = getCurInDir(filetrans->curFilePath) + dirPath;
    
    json j;
    j["dirName"] = fullPath.toStdString();
    
    QByteArray data = QByteArray::fromStdString(j.dump());
    
    QNetworkReply* reply = manager->post(request, data);
    
    connect(reply, &QNetworkReply::finished, this, [this, reply, dirPath]()
            {
        if (reply->error() == QNetworkReply::NoError)
        {
            qDebug() << "成功创建远程目录:" << dirPath;
        } else {
            qDebug() << "创建远程目录失败:" << dirPath << ", 错误:" << reply->errorString();
        }
        reply->deleteLater();
     });
}

// 检查文件夹上传是否完成
void mainwindow::checkFolderUploadComplete(const QString& folderName)
{
    if (folderUploadStatus.contains(folderName) && folderUploadStatus[folderName] <= 0)
    {
        // 文件夹上传完成
        folderUploadStatus.remove(folderName);
        
        QMessageBox::information(this, "上传完成", QString("文件夹 '%1' 上传完成！").arg(folderName));
        qDebug() << "文件夹上传完成:" << folderName;
        
        // 刷新文件列表显示
        if (listWidget)
        {
            listWidget->getCurFileList();
        }
    }
}


//云添加
void mainwindow::on_pushButton_3_clicked()
{
    CloudAddDialog cloudAddDlg;

    if(cloudAddDlg.exec() == QDialog::Accepted)
    {
        QString shareLink = cloudAddDlg.getAddr();
        QString extractCode = cloudAddDlg.getExtractCode();
        //发送服务器复制
        QString curInDir = listWidget->getCurInDir(listWidget->curFilePath);
        QString url = "http://192.168.111.200:8888/shared/"  +curInDir;

        json j;
        j["shareLink"] = shareLink.toStdString();
        j["extractCode"] = extractCode.toStdString();

        QUrl u(url);
        QNetworkRequest req(u);
        auto reply = manager->post(req,j.dump().c_str());

        //结束后提示
        connect(reply,&QNetworkReply::finished,this,[this](){
            auto reply = qobject_cast<QNetworkReply * >(sender());

            if (reply->error() == QNetworkReply::NoError)
            {
                int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                //文件不存在
                if(statusCode == 500)
                {
                    return;
                }

                QMessageBox::information(
                    nullptr,          // 父窗口
                    "信息",           // 标题
                    "添加成功！"      // 内容
                    );
            }
        });
    }
}

