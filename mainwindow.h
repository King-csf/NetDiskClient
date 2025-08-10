#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QWidget>
 #include <QStandardItemModel>
#include <QList>
#include <QJsonObject>
#include <QJsonArray>
#include "json.hpp"
#include "fileinfo.h"
#include <QVector>
#include "createdirdialog.h"
#include <QtHttpServer/QHttpServer>
#include <QNetworkRequest>
#include <QJsonObject>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QMessageBox>
#include <QFileDialog>
#include <QThreadPool>
#include "threadtask.h"
#include <QMap>


class FileTrans;

using json = nlohmann::json;

namespace Ui {
class mainwindow;
}

class mainwindow : public QWidget
{
    Q_OBJECT

public:
    explicit mainwindow(QWidget *parent = nullptr);
    ~mainwindow();
    explicit mainwindow(QString userRootFilePath,QString account,QWidget *parent = nullptr);

    void initTableView();
    //获取用户首页的文件
    void parsePageFileName(QString fileName);
    //发送请求
    void sendCreateDirReq(QString dirName);

    void flushListView(QString fileName,QString lastTime);
    //获取当前所在文件夹的字符串
    QString getCurInDir(QVector<QString> curFilePath);
    void getCurFileList(); //获取文件列表
    void reSetFileList(); //重新显示文件列表


    static QString getUserRootFilePath();
    static QVector<QString> getCurFilePath();


private slots:
    void on_pushButton_2_clicked();

    void on_pushButton_clicked();

    void on_treeView_doubleClicked(const QModelIndex &index);

    void on_toolButton_clicked();

signals:
    void getCurFileListFinish(QString path);

private:
    Ui::mainwindow *ui;
    QStandardItemModel* model;

    QNetworkAccessManager *manager;

    //QVector<FileInfo> firstFileList;
    QVector<FileInfo> curFileList;
    QVector<FileInfo> lastFileList;

    static QString userRootFilePath;//用户根目录
    static QVector<QString> curFilePath;  //当前所在目录
    QString curPath;
    static QString account; // 账号

    FileTrans * filetrans;

    QMap<QString,int> uploadList;
};


#endif // MAINWINDOW_H
