#include "filetrans.h"


FileTrans::FileTrans()
{
    manager = new QNetworkAccessManager(this);
    isResumeMode = false;
}

FileTrans::FileTrans(int threadNum)
{
    this->threadNum = threadNum;
    manager = new QNetworkAccessManager(this);
    isResumeMode = false;
}

FileTrans::FileTrans(const QString &filename, const QString &filePath, 
                     const QString &url, qint64 size, int threadNum,
                     const QVector<qint64> &chunkProgress)
{
    this->filename = filename;
    this->filePath = filePath;
    this->url = url;
    this->size = size;
    this->threadNum = threadNum;
    this->resumeProgress = chunkProgress;
    this->isResumeMode = !chunkProgress.isEmpty();
    
    manager = new QNetworkAccessManager(this);
}



void FileTrans::splitFile()
{
    //获取上次传输进度
    QUrl u(url);
    QNetworkRequest req(u);
    req.setRawHeader("FileName",QByteArray::fromStdString(filename.toStdString()));

    req.setRawHeader("File-Size",QByteArray::number(size));
    req.setRawHeader("Thread-Num",QByteArray::number(threadNum));
    qDebug() << req.headers();
    QNetworkReply *reply = manager->get(req);

    connect(reply, &QNetworkReply::finished, this, [this](){
        QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
        
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "获取上传进度失败:" << reply->errorString();
            qDebug() << "URL:" << reply->url().toString();
            // 即使网络请求失败，也继续进行文件分片
        }
        
        auto respones =  reply->readAll();
        qDebug() << "服务器响应:" << respones;
        //未传输过
        if(respones.toStdString() == "NO Record")
        {
            // 如果是断点续传模式，使用本地进度
            if (isResumeMode && !resumeProgress.isEmpty()) {
                splitFileWithResume();
            } else {
                // 正常分片
                for(int i = 0; i < this->threadNum;i++)
                {
                    FileChunk filechunk{
                            i,
                            this->filename,
                            this->url,
                        this->filePath,
                        this->size/this->threadNum * i,
                        this->size/this->threadNum,
                        this->size,
                        0
                };
                if(i == this->threadNum - 1)
                {
                    filechunk.chunkSize = this->size - this->size/this->threadNum * i;
                }

                fileChunkList.push_back(filechunk);
                qDebug() << "[DEBUG]fileChunkList: " << fileChunkList.size();
            }
        }
        else
        {
            // 服务器有记录，解析进度信息
            parseServerProgress(respones);
        }

        emit splitFinish();
    });
}

void FileTrans::setUrl()
{
    url = "http://192.168.111.200:8888/upload/";
    for(QString& str : curFilePath)
    {
        url += str + "/";
    }
    url += filename;
}

void FileTrans::reInit(QString filePath)
{
    this->filePath = filePath;
    getFilenameFromPath();
    setUrl();
    splitFile();
}

void FileTrans::getFilenameFromPath()
{
    filename = QFileInfo(filePath).fileName();
    size = QFileInfo(filePath).size();
}

void FileTrans::setResumeProgress(const QVector<qint64> &progress)
{
    resumeProgress = progress;
    isResumeMode = !progress.isEmpty();
}

void FileTrans::getUploadProgressFromServer()
{
    QUrl u(url);
    QNetworkRequest req(u);
    req.setRawHeader("FileName", QByteArray::fromStdString(filename.toStdString()));
    req.setRawHeader("File-Size", QByteArray::number(size));
    req.setRawHeader("Thread-Num", QByteArray::number(threadNum));
    
    QNetworkReply *reply = manager->get(req);
    
    connect(reply, &QNetworkReply::finished, this, [this, reply](){
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "获取服务器进度失败:" << reply->errorString();
            // 使用本地进度继续
            if (isResumeMode) {
                splitFileWithResume();
            } else {
                splitFile();
            }
        } else {
            auto response = reply->readAll();
            parseServerProgress(response);
        }
        reply->deleteLater();
    });
}

void FileTrans::parseServerProgress(const QByteArray &response)
{
    qDebug() << "解析服务器进度:" << response;
    
    if (response == "NO Record") {
        // 服务器无记录，使用本地进度或重新开始
        if (isResumeMode && !resumeProgress.isEmpty()) {
            splitFileWithResume();
        } else {
            // 重新开始上传
            for(int i = 0; i < this->threadNum; i++) {
                FileChunk filechunk{
                    i,
                    this->filename,
                    this->url,
                    this->filePath,
                    this->size/this->threadNum * i,
                    this->size/this->threadNum,
                    this->size,
                    0
                };
                if(i == this->threadNum - 1) {
                    filechunk.chunkSize = this->size - this->size/this->threadNum * i;
                }
                fileChunkList.push_back(filechunk);
            }
        }
    } else {
        // 解析JSON格式的进度信息
        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(response, &error);
        
        if (error.error != QJsonParseError::NoError) {
            qDebug() << "JSON解析错误:" << error.errorString();
            // 解析失败，使用本地进度
            if (isResumeMode) {
                splitFileWithResume();
            }
            return;
        }
        
        if (doc.isObject()) {
            QJsonObject jsonObj = doc.object();
            QJsonArray chunksArray = jsonObj["chunks"].toArray();
            
            // 更新本地进度
            resumeProgress.clear();
            resumeProgress.resize(threadNum);
            
            for (const QJsonValue &value : chunksArray) {
                QJsonObject chunkObj = value.toObject();
                int chunkId = chunkObj["chunkId"].toInt();
                qint64 haveTrans = chunkObj["haveTrans"].toVariant().toLongLong();
                
                if (chunkId >= 0 && chunkId < threadNum) {
                    resumeProgress[chunkId] = haveTrans;
                }
            }
            
            isResumeMode = true;
            splitFileWithResume();
        } else if (doc.isArray()) {
            // 处理数组格式的响应
            QJsonArray jsonArray = doc.array();
            if (!jsonArray.isEmpty()) {
                QJsonObject firstObj = jsonArray[0].toObject();
                QJsonArray chunksArray = firstObj["chunks"].toArray();
                
                resumeProgress.clear();
                resumeProgress.resize(threadNum);
                
                for (const QJsonValue &value : chunksArray) {
                    QJsonObject chunkObj = value.toObject();
                    int chunkId = chunkObj["chunkId"].toInt();
                    qint64 haveTrans = chunkObj["haveTrans"].toVariant().toLongLong();
                    
                    if (chunkId >= 0 && chunkId < threadNum) {
                        resumeProgress[chunkId] = haveTrans;
                    }
                }
                
                isResumeMode = true;
                splitFileWithResume();
            }
        }
    }
    
    emit splitFinish();
}

void FileTrans::splitFileWithResume()
{
    qDebug() << "开始断点续传分片";
    
    // 确保进度数组大小正确
    if (resumeProgress.size() != threadNum) {
        resumeProgress.resize(threadNum);
    }
    
    for(int i = 0; i < this->threadNum; i++) {
        qint64 chunkStart = this->size/this->threadNum * i;
        qint64 chunkSize = (i == this->threadNum - 1) ? 
            (this->size - chunkStart) : (this->size/this->threadNum);
        
        qint64 haveTrans = (i < resumeProgress.size()) ? resumeProgress[i] : 0;
        
        // 确保已传输大小不超过分片大小
        if (haveTrans > chunkSize) {
            haveTrans = chunkSize;
        }
        
        FileChunk filechunk{
            i,
            this->filename,
            this->url,
            this->filePath,
            chunkStart,
            chunkSize,
            this->size,
            haveTrans
        };
        
        fileChunkList.push_back(filechunk);
        
        qDebug() << QString("分片 %1: 起始位置=%2, 大小=%3, 已传输=%4")
                    .arg(i).arg(chunkStart).arg(chunkSize).arg(haveTrans);
    }
    
    qDebug() << "断点续传分片完成，共" << fileChunkList.size() << "个分片";
}
