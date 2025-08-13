#ifndef MYTREEVIEW_H
#define MYTREEVIEW_H

#include <QObject>
#include <QTreeView>
#include <QMenu>
#include <QMouseEvent>
#include <QFileDialog>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include "json.hpp"
#include "config.h"
#include "filetrans.h"
#include "downloadtask.h"
#include <QThreadPool>

using json = nlohmann::json;

class MyTreeView : public QTreeView
{
    Q_OBJECT
public:
    MyTreeView();
    explicit MyTreeView(QWidget *parent = nullptr);
    void mousePressEvent(QMouseEvent *event) override;

    QVector<QString> curDirPath;


    QString getRightBtnFilePath(const QString& fileName);
    QString getDownloadFileInfo(const QString& fileName,const QString & savePath );
    void splitFile(QString fileName,QString savePath ,qint64 size);

    QNetworkAccessManager  manager;
};

#endif // MYTREEVIEW_H
