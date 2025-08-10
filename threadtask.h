#ifndef THREADTASK_H
#define THREADTASK_H

#include <QRunnable>
#include "filetrans.h"
#include  <QFile>
#include <QMessageBox>
#include <QEventLoop>


class ThreadTask : public QObject,public QRunnable
{
    Q_OBJECT
public:
    ThreadTask();
    ThreadTask(FileChunk fileChunk);
    ~ThreadTask();

    FileChunk fileChunk;
    // QNetworkAccessManager*  manager;
    void run () override;
    void sendNextMsg(QUrl u);
    // qint64 haveSend;
    // QFile * f;
signals:
    void chunkFinish(QString url,int chunkId);
};

#endif // THREADTASK_H
