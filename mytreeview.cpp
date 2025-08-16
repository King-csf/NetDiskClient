#include "mytreeview.h"


QMap<QString,TransferInfo> downloadList;
QMap<QString, QVector<int>> downloadMap;

MyTreeView::MyTreeView() {}

MyTreeView::MyTreeView(QWidget *parent)
    : QTreeView(parent)
{

}
void MyTreeView::mousePressEvent(QMouseEvent *event)
{

    if (event->button() == Qt::RightButton) {
        QModelIndex index = indexAt(event->pos());
        if (index.isValid()) {
            QMenu menu;
            menu.addAction(QIcon(":/new/prefix1/image/下载.png"),"下载",[=,this](){

                QModelIndex fileIndex = this->model()->index(index.row(), 0);
                auto fileName = fileIndex.data();
                //qDebug() << fileName;
                //获取文件保存位置
                QString defaultFile = QDir::homePath() + "/" + fileName.toString();
                QString savePath = QFileDialog::getSaveFileName(
                    this,                          // 父窗口
                    tr("保存文件"),                // 标题
                    defaultFile,                   // 默认路径+文件名
                    tr("文本文件 (*.txt);;所有文件 (*)"));  // 过滤器

                QString downFilePath = getRightBtnFilePath(fileName.toString());
                getDownloadFileInfo(fileName.toString(),downFilePath,savePath);
            });
            menu.addAction(QIcon(":/new/prefix1/image/删除.png"),"删除",[=,this](){
                //删除文件
                QModelIndex fileIndex = this->model()->index(index.row(), 0);
                auto fileName = fileIndex.data();
                QString deleFilePath = getRightBtnFilePath(fileName.toString());

                QMessageBox::StandardButton reply;
                reply = QMessageBox::question(nullptr, "确认", "是否确认删除？",
                                              QMessageBox::Yes | QMessageBox::No);
                if (reply == QMessageBox::Yes)
                {
                    deleteFile(deleFilePath);
                }
            });
            menu.exec(viewport()->mapToGlobal(event->pos()));
        }
    }
    QTreeView::mousePressEvent(event);
}

QString MyTreeView::getRightBtnFilePath(const QString& fileName)
{
    QString res;
    for(auto & dir : this->curDirPath)
    {
        qDebug() << "[DEBUG]dir:" << dir;
        res += dir + "/";
    }
    res += fileName;
    return res;
}

QString MyTreeView::getDownloadFileInfo(QString fileName,const QString &filePath,const QString & savePath )
{
    //获取要下载的文件大小信息，分块
    QUrl u("http://192.168.111.200:8888/getDownloadInfo/" + filePath);
    QNetworkRequest req(u);
    qDebug() << "[DEBUG]fileName: " << fileName;
    auto reply = manager.get(req);
    qDebug() << "[DEBUG]:获取下载信息:" << filePath;
    connect(reply, &QNetworkReply::finished,this,[this,filePath,savePath,fileName](){
        //解析回复
        auto reply = qobject_cast<QNetworkReply * >(sender());
        
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "获取下载信息失败:" << reply->errorString();
            reply->deleteLater();
            return;
        }
        
        QString content = QString::fromStdString(reply->readAll().toStdString());
        reply->deleteLater();
        qDebug() << "[DEBUG] json内容：" << content.toStdString();
        json j = json::parse(content.toStdString());

        //不为文件夹
        if(QString::fromStdString(j["isDirectory"].get<std::string>()) == "false")
        {
            qDebug() << "[DEBUG] json内容：" << content.toStdString();
            qint64 size = j["size"].get<uintmax_t>();
            splitFile(fileName,filePath,savePath,size);
        }
    });

    return "";

}

void MyTreeView::splitFile(QString fileName,QString filePath, QString savePath,qint64 size)
{
    // 预先创建指定大小的文件，避免多线程冲突
    QFile preFile(savePath);
    if(preFile.open(QFile::WriteOnly)) {
        preFile.resize(size);  // 预分配文件大小
        preFile.close();
        qDebug() << "文件预分配成功，大小:" << size;
    } else {
        qDebug() << "文件预分配失败:" << savePath;
        return;
    }
    
    qint64 chunkSize = size / THREAD_NUM;
    for(int i = 0; i < THREAD_NUM;i++)
    {
        FileChunk fileChunk{
                i,
                fileName,
                "http://192.168.111.200:8888/download/" + filePath,
                savePath,
                i*chunkSize,
                chunkSize,
                size
        };
        if(i == THREAD_NUM-1)
            fileChunk.chunkSize = size - fileChunk.chunkStart;
        auto task = new DownloadTask(fileChunk,savePath);
        QThreadPool::globalInstance()->start(task);

        //提交进度
        connect(task,&DownloadTask::haveWriteSig,this,[this]
                (const QString &filename, int chunkId, qint64 chunkSize, qint64 haveWrite){
            emit haveWriteSig(filename, chunkId, chunkSize, haveWrite);
        });
    }
    addDownloadList(fileName,filePath,size);
}

void MyTreeView::addDownloadList(QString fileName,QString filePath,qint64 size)
{
    //添加到下载列表
    TransferInfo transferInfo;
    transferInfo.filename = fileName;
    transferInfo.filePath  = filePath;
    transferInfo.url = "http://192.168.111.200:8888/download/" + filePath;
    transferInfo.threadNum = THREAD_NUM;
    transferInfo.size = size;
    for(int i = 0;i < THREAD_NUM;i++)
    {
        transferInfo.chunkSize.push_back(size/THREAD_NUM);
        if(i == THREAD_NUM-1)
        {
            transferInfo.chunkSize[i] = size - i*(size/THREAD_NUM);
        }
    }
    downloadList[fileName] = transferInfo;
    emit haveAddDownloadFile(fileName);
}

void MyTreeView::deleteFile(QString deleFilePath)
{
    QUrl u("http://192.168.111.200:8888/delete/" + deleFilePath);
    QNetworkRequest req(u);
    auto reply = manager.get(req);

    connect(reply, &QNetworkReply::finished,this,[this,deleFilePath](){
        //解析回复
        auto reply = qobject_cast<QNetworkReply * >(sender());

        if (reply->error() == QNetworkReply::NoError)
        {
            int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            //文件不存在
            if(statusCode == 406)
            {
                return;
            }
            auto pos = deleFilePath.toStdString().find_last_of("/");
            auto fileName = QString::fromStdString(deleFilePath.toStdString().substr(pos+1));
            emit haveDelFile(fileName);
        }
    });
}

void MyTreeView::onDownloadCompleted(int chunkId, bool success, qint64 downloadedSize)
{
    // Handle download completion for a specific chunk
    qDebug() << "Chunk" << chunkId << "completed. Success:" << success << "Size:" << downloadedSize;
    // TODO: Update download progress and check if all chunks are completed
}

void MyTreeView::onDownloadProgress(int chunkId, qint64 downloaded, qint64 total)
{
    // Handle download progress for a specific chunk
    qDebug() << "Chunk" << chunkId << "progress:" << downloaded << "/" << total;
    // TODO: Update overall download progress
}
