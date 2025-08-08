#ifndef THREADTASK_H
#define THREADTASK_H

#include <QRunnable>
#include "filetrans.h"
#include  <QFile>
#include <QMessageBox>
#include <QEventLoop>


class ThreadTask : public QRunnable
{
public:
    ThreadTask();
    ThreadTask(FileChunk fileChunk);
    ~ThreadTask();

    FileChunk fileChunk;

    void run () override;
};

#endif // THREADTASK_H
