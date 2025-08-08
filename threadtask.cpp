#include "threadtask.h"

ThreadTask::ThreadTask() {}

ThreadTask::ThreadTask(FileChunk fileChunk)
{
    this->fileChunk = fileChunk;

    //任务结束自动 delete
    setAutoDelete(true);
}

ThreadTask::~ThreadTask()
{

}

void ThreadTask::run()
{
    QNetworkAccessManager  manager;
    QUrl u(fileChunk.url);
    QEventLoop loop;               // 事件循环，等待异步完成

    QFile f(fileChunk.filePath);
    if (!f.open(QFile::ReadOnly)) {
        qDebug() << "无法打开文件:" << fileChunk.filePath;
        return;
    }
    f.seek(fileChunk.chunkStart);

    qint64 haveSend = 0;

    while (haveSend < fileChunk.chunkSize)
    {
        char buf[4096];
        int maxReadSize = fileChunk.chunkSize-haveSend > 4096
                              ? 4096 :fileChunk.chunkSize-haveSend;
        qint64 readSize = f.read(buf,maxReadSize);

        if (readSize < 0 )
        {
            //读错误
            qDebug() << "文件读取错误, chunkId:" << fileChunk.chunkId;
            
            //发送错误
            QNetworkRequest req(u);
            req.setRawHeader("Error","ReadError");
            req.setRawHeader("Chunk-Id",QByteArray::number(fileChunk.chunkId));
            QNetworkReply *errorReply = manager.post(req,nullptr);
            
            // 等待错误请求完成
            QObject::connect(errorReply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
            loop.exec();
            
            if (errorReply->error() != QNetworkReply::NoError) {
                qDebug() << "发送错误信息失败:" << errorReply->errorString();
            }
            errorReply->deleteLater();
            break;
        }
        if(readSize == 0)
        {
            continue;
        }
        
        QNetworkRequest req(u);
        req.setRawHeader("Content-Length",QByteArray::number(readSize));
        req.setRawHeader("Chunk-Id",QByteArray::number(fileChunk.chunkId));
        req.setRawHeader("HaveRead",QByteArray::number(haveSend + readSize));
        //req.setRawHeader("begin")
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/octet-stream");

        QByteArray data(buf, readSize);  // 深拷贝数据
        QNetworkReply *reply = manager.post(req, data);
        
        // 等待请求完成
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();
        
        // 检查请求结果
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "发送数据块失败, chunkId:" << fileChunk.chunkId << ", error:" << reply->errorString();
        } else {
            qDebug() << "成功发送块" << readSize << ", chunkId:" << fileChunk.chunkId;
        }
        
        reply->deleteLater();
        haveSend +=readSize;
    }
    
    //发送结束标志
    QNetworkRequest req(u);
    req.setRawHeader("Result","EOF");
    req.setRawHeader("Chunk-Id",QByteArray::number(fileChunk.chunkId));

    QNetworkReply *eofReply = manager.post(req, QByteArray());
    
    // 等待结束请求完成
    QObject::connect(eofReply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    
    if (eofReply->error() != QNetworkReply::NoError) {
        qDebug() << "发送EOF失败, chunkId:" << fileChunk.chunkId << ", error:" << eofReply->errorString();
    } else {
        qDebug() << "成功发送EOF, chunkId:" << fileChunk.chunkId;
    }
    
    eofReply->deleteLater();
    f.close();
}
