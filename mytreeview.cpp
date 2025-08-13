#include "mytreeview.h"

MyTreeView::MyTreeView() {}

MyTreeView::MyTreeView(QWidget *parent)
    : QTreeView(parent)
{

}
void MyTreeView::mousePressEvent(QMouseEvent *event)
{

    if (event->button() == Qt::RightButton) {
        QModelIndex index = indexAt(event->pos());
        if (index.isValid()) {
            QMenu menu;
            menu.addAction(QIcon(":/new/prefix1/image/下载.png"),"下载",[=,this](){

                QModelIndex fileIndex = this->model()->index(index.row(), 0);
                auto fileName = fileIndex.data();
                //qDebug() << fileName;
                //获取文件保存位置
                QString defaultFile = QDir::homePath() + "/" + fileName.toString();
                QString savePath = QFileDialog::getSaveFileName(
                    this,                          // 父窗口
                    tr("保存文件"),                // 标题
                    defaultFile,                   // 默认路径+文件名
                    tr("文本文件 (*.txt);;所有文件 (*)"));  // 过滤器

                QString downFilePath = getRightBtnFilePath(fileName.toString());
                getDownloadFileInfo(downFilePath,savePath);
            });
            menu.addAction(QIcon(":/new/prefix1/image/删除.png"),"删除",[=](){

            });
            menu.exec(viewport()->mapToGlobal(event->pos()));
        }
    }
    QTreeView::mousePressEvent(event);
}

QString MyTreeView::getRightBtnFilePath(const QString& fileName)
{
    QString res;
    for(auto & dir : this->curDirPath)
    {
        qDebug() << "[DEBUG]dir:" << dir;
        res += dir + "/";
    }
    res += fileName;
    return res;
}

QString MyTreeView::getDownloadFileInfo(const QString &fileName,const QString & savePath )
{
    //获取要下载的文件大小信息，分块


    QUrl u("http://192.168.111.200:8888/getDownloadInfo/" + fileName);
    QNetworkRequest req(u);
    qDebug() << "[DEBUG]fileName: " << fileName;
    auto reply = manager.get(req);
    qDebug() << "[DEBUG]:获取下载信息:" << fileName;
    connect(reply, &QNetworkReply::finished,this,[this,fileName,savePath](){
        //解析回复
        auto reply = qobject_cast<QNetworkReply * >(sender());
        QString content = QString::fromStdString(reply->readAll().toStdString());
        qDebug() << "[DEBUG] json内容：" << content.toStdString();
        json j = json::parse(content.toStdString());

        //不为文件夹
        if(QString::fromStdString(j["isDirectory"].get<std::string>()) == "false")
        {
            qDebug() << "[DEBUG] json内容：" << content.toStdString();
            qint64 size = j["size"].get<uintmax_t>();
            splitFile(fileName,savePath,size);
        }
    });

    return "";

}

void MyTreeView::splitFile(QString fileName, QString savePath,qint64 size)
{
    qint64 chunkSize = size / THREAD_NUM;
    for(int i = 0; i < THREAD_NUM;i++)
    {
        FileChunk fileChunk{
                i,
                fileName,
                "http://192.168.111.200:8888/download/" + fileName,
                savePath,
                i*chunkSize,
                chunkSize,
                size
        };
        if(i == THREAD_NUM-1)
            fileChunk.chunkSize = size - fileChunk.chunkStart;
        auto task = new DownloadTask(fileChunk,savePath);
        QThreadPool::globalInstance()->start(task);
    }
}
