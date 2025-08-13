#include "downloadtask.h"

DownloadTask::DownloadTask() {}

DownloadTask::DownloadTask(FileChunk fileChunk,QString savePath)
{
    this->fileChunk = fileChunk;
    this->savePath = savePath;

    //任务结束自动 delete
    setAutoDelete(true);
}

void DownloadTask::run()
{
    QNetworkAccessManager  manager;

    QFile f(savePath);
    if(!f.open(QFile::ReadWrite))  // 使用ReadWrite模式，避免文件被截断
    {
        qDebug() << "无法打开文件：" << savePath;
        return;
    }

    qint64 haveWrite = 0;

    QEventLoop loop;

    while(haveWrite < fileChunk.chunkSize)
    {
        QUrl u(fileChunk.url);
        QNetworkRequest req(u);

        // 计算正确的Range请求范围
        qint64 rangeStart = haveWrite + fileChunk.chunkStart;
        qint64 rangeEnd = qMin(rangeStart + BUFFER_SIZE - 1, 
                              fileChunk.chunkStart + fileChunk.chunkSize - 1);
        
        req.setRawHeader("Range", QString("bytes=%1-%2")
                                    .arg(rangeStart)
                                    .arg(rangeEnd).toUtf8());
        
        QNetworkReply *reply = manager.get(req);

        // 等待请求完成
        connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();

        // 检查请求结果
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "发送数据块失败, chunkId:" << fileChunk.chunkId << ", error:" << reply->errorString();
        } else {
            // 修复文件写入位置：应该是chunkStart+haveWrite，而不是chunkSize+haveWrite
            f.seek(fileChunk.chunkStart + haveWrite);
            auto data = reply->readAll();
            qint64 written = f.write(data);
            if (written != data.size()) {
                qDebug() << "文件写入不完整, chunkId:" << fileChunk.chunkId;
            }
            haveWrite += data.size();
            qDebug() << "chunkId:" << fileChunk.chunkId << "已写入:" << haveWrite << "/" << fileChunk.chunkSize;
        }

        reply->deleteLater();

    }
    
    f.close();
    qDebug() << "下载任务完成, chunkId:" << fileChunk.chunkId;
}
