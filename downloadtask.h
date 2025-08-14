#ifndef DOWNLOADTASK_H
#define DOWNLOADTASK_H

#include <QRunnable>
#include <QObject>
#include "filetrans.h"
#include <QFile>
#include "config.h"
#include <QEventLoop>


class DownloadTask : public QObject,public QRunnable
{
    Q_OBJECT
public:
    DownloadTask();
    DownloadTask(FileChunk fileChunk,QString savePath);
    void run() override;

    FileChunk fileChunk;
    QString savePath;


};

#endif // DOWNLOADTASK_H
