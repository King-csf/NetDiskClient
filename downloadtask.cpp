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
    if(!f.open(QFile::WriteOnly))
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

        req.setRawHeader("Range",QByteArray::fromStdString(QString("bytes=%1-%2")
                                                                .arg(haveWrite+fileChunk.chunkStart)
                                                                .arg(haveWrite+fileChunk.chunkStart+BUFFER_SIZE)
                                                                .toStdString()));
          // 深拷贝数据
        QNetworkReply *reply = manager.get(req);

        // 等待请求完成
        connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();

        // 检查请求结果
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "发送数据块失败, chunkId:" << fileChunk.chunkId << ", error:" << reply->errorString();
        } else {
            f.seek(haveWrite+fileChunk.chunkSize);
            auto data = reply->readAll();
            f.write(data);
            haveWrite += data.size();
        }

        reply->deleteLater();

    }
}
