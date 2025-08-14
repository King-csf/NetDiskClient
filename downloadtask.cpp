#include "downloadtask.h"


DownloadTask::DownloadTask() {}

DownloadTask::DownloadTask(FileChunk fileChunk,QString savePath)
{
    this->fileChunk = fileChunk;
    this->savePath = savePath;

    //任务结束自动 delete
    setAutoDelete(true);
}

// void DownloadTask::run()
// {
//     QNetworkAccessManager  manager;

//     QFile f(savePath);
//     if(!f.open(QFile::ReadWrite))  // 使用ReadWrite模式，避免文件被截断
//     {
//         qDebug() << "无法打开文件：" << savePath;
//         return;
//     }

//     qint64 haveWrite = 0;

//     QEventLoop loop;

//     while(haveWrite < fileChunk.chunkSize)
//     {
//         QUrl u(fileChunk.url);
//         QNetworkRequest req(u);

//         // 计算正确的Range请求范围
//         qint64 rangeStart = haveWrite + fileChunk.chunkStart;
//         qint64 rangeEnd = qMin(rangeStart + BUFFER_SIZE - 1,
//                               fileChunk.chunkStart + fileChunk.chunkSize - 1);
        
//         req.setRawHeader("Range", QString("bytes=%1-%2")
//                                     .arg(rangeStart)
//                                     .arg(rangeEnd).toUtf8());
        
//         QNetworkReply *reply = manager.get(req);

//         // 等待请求完成
//         connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
//         loop.exec();

//         // 检查请求结果
//         if (reply->error() != QNetworkReply::NoError)
//         {
//             qDebug() << "发送数据块失败, chunkId:" << fileChunk.chunkId << ", error:" << reply->errorString();
//         }
//         else
//         {
//             // 修复文件写入位置：应该是chunkStart+haveWrite，而不是chunkSize+haveWrite
//             f.seek(fileChunk.chunkStart + haveWrite);
//             auto data = reply->readAll();
//             qint64 written = f.write(data);
//             if (written != data.size())
//             {
//                 qDebug() << "文件写入不完整, chunkId:" << fileChunk.chunkId;
//             }
//             haveWrite += data.size();
//             qDebug() << "chunkId:" << fileChunk.chunkId << "已写入:" << haveWrite << "/" << fileChunk.chunkSize;
//         }

//         reply->deleteLater();

//     }
    
//     f.close();
//     qDebug() << "下载任务完成, chunkId:" << fileChunk.chunkId
//              << "     写入：" << haveWrite;
// }

void DownloadTask::run()
{
    QNetworkAccessManager manager;

    QFile f(savePath);
    if (!f.open(QFile::ReadWrite)) {
        qDebug() << "无法打开文件：" << savePath;
        return;
    }

    qint64 haveWrite = 0;
    QEventLoop loop;

    while (haveWrite < fileChunk.chunkSize)
    {
        QUrl u(fileChunk.url);
        QNetworkRequest req(u);

        qint64 rangeStart = haveWrite + fileChunk.chunkStart;
        qint64 rangeEnd = qMin(rangeStart + BUFFER_SIZE - 1,
                               fileChunk.chunkStart + fileChunk.chunkSize - 1);

        // 显式构造 QByteArray 避免不必要的隐式转换
        QByteArray rangeHeader = QByteArray("bytes=") +
                                 QByteArray::number(rangeStart) + "-" +
                                 QByteArray::number(rangeEnd);
        req.setRawHeader("Range", rangeHeader);

        QNetworkReply *reply = manager.get(req);

        connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();

        // 读取状态与头，先保存 body（注意：对大文件这样会一次性读很多数据，视情况可改为分块读取）
        QByteArray body = reply->readAll();
        int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray contentRange = reply->rawHeader("Content-Range");
        QVariant contentLengthVar = reply->header(QNetworkRequest::ContentLengthHeader);
        qint64 contentLength = contentLengthVar.isValid() ? contentLengthVar.toLongLong() : -1;

        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "发送数据块失败, chunkId:" << fileChunk.chunkId
                     << ", error:" << reply->errorString()
                     << ", httpStatus:" << httpStatus;
            // 这里可以加重试逻辑或直接 break/return，本例只是记录并退出循环
            reply->deleteLater();
            break;
        }

        // 如果服务器正确返回 206 或者有 Content-Range 头：常规处理
        if (httpStatus == 206 || contentRange.startsWith("bytes")) {
            qint64 canWrite = qMin<qint64>(body.size(), fileChunk.chunkSize - haveWrite);
            f.seek(fileChunk.chunkStart + haveWrite);
            qint64 written = f.write(body.constData(), canWrite);
            if (written != canWrite) {
                qDebug() << "文件写入不完整, chunkId:" << fileChunk.chunkId
                         << ", expect:" << canWrite << ", wrote:" << written;
            }
            haveWrite += canWrite;
            if (body.size() > canWrite) {
                qDebug() << "注意：服务器返回的数据大于本次需要的字节数，已截断多余部分.";
            }
        }
        // 如果服务器返回 200（整包），做一个保守的 fallback：尝试从 body 中取我们需要的片段
        else if (httpStatus == 200 && body.size() > 0) {
            // 仅在 body 看起来像是整文件的情况下才尝试（最常见的情况）
            // 我们假设 body[0] 对应文件的偏移 0
            qint64 offsetInBody = rangeStart; // 需要的区间在整文件中的偏移
            if (offsetInBody < body.size()) {
                qint64 avail = body.size() - offsetInBody;
                qint64 need = fileChunk.chunkSize - haveWrite;
                qint64 canWrite = qMin(avail, need);
                f.seek(fileChunk.chunkStart + haveWrite);
                qint64 written = f.write(body.constData() + offsetInBody, canWrite);
                if (written != canWrite) {
                    qDebug() << "文件写入不完整 (fallback), chunkId:" << fileChunk.chunkId;
                }
                haveWrite += canWrite;
                qDebug() << "fallback: 从整包中截取并写入:" << canWrite << "bytes";
            } else {
                qDebug() << "服务器返回整包但 body 小于期望偏移，无法从 body 中抽取正确片段。chunkId:" << fileChunk.chunkId;
                // 建议中止或重试；本例中中止
                reply->deleteLater();
                break;
            }
        }
        else {
            qDebug() << "服务器未返回期望的分片响应 (status:"
                     << httpStatus << "), chunkId:" << fileChunk.chunkId
                     << ", Content-Range:" << contentRange
                     << ", Content-Length:" << contentLength;
            // 不要盲目写入 body —— 更安全的做法是重试或回退为单线程下载整个文件
            reply->deleteLater();
            break;
        }

        qDebug() << "chunkId:" << fileChunk.chunkId << "已写入:" << haveWrite << "/" << fileChunk.chunkSize;

        reply->deleteLater();
    }

    f.close();
    qDebug() << "下载任务完成, chunkId:" << fileChunk.chunkId
             << "     写入：" << haveWrite;
}
