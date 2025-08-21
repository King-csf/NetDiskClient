#ifndef FILETRANS_H
#define FILETRANS_H

#include <QObject>
#include <QTcpSocket>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QFileInfo>
#include "json.hpp"

using json = nlohmann::json;

typedef struct TransferInfo{
    QString filename;
    QString filePath;
    QString savePath;
    QString url;
    int threadNum;
    QVector<qint64> chunkSize;
    QVector<qint64> haveTrans;
    qint64 size;
}TransferInfo;

typedef struct FileChunk{
    int chunkId;
    QString filename;
    QString url;
    QString filePath;
    qint64 chunkStart;
    qint64 chunkSize;
    qint64 size;
    qint64 haveTrans;
}FileChunk;

class FileTrans : public QObject
{
    Q_OBJECT
public:
    FileTrans();
    FileTrans(int threadNum);
    FileTrans(FileTrans& fileTrans);

    QVector<QString> curFilePath;
    QString filename;
    QString filePath;
    QString url;
    int threadNum;
    qint64 size;
    QNetworkAccessManager * manager;

    QVector<FileChunk> fileChunkList;
    void getFilenameFromPath();
    void setUrl();
    void reInit(QString filePath);
    //文件分片
    void splitFile();
signals:
    void splitFinish();
};

#endif // FILETRANS_H
