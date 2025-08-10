#include "filetrans.h"


FileTrans::FileTrans()
{
    manager = new QNetworkAccessManager(this);

}

FileTrans::FileTrans(int threadNum)
{
    this->threadNum = threadNum;
    manager = new QNetworkAccessManager(this);
}

FileTrans::FileTrans(FileTrans &fileTrans)
{
    this->curFilePath = fileTrans.curFilePath;
    this->fileChunkList = fileTrans.fileChunkList;
    this->filePath = fileTrans.filePath;
    this->filename = fileTrans.filename;
    this->size = fileTrans.size;
    this->threadNum = fileTrans.threadNum;
}



void FileTrans::splitFile()
{
    //获取上次传输进度
    QUrl u(url);
    QNetworkRequest req(u);
    req.setRawHeader("FileName",QByteArray::fromStdString(filename.toStdString()));

    req.setRawHeader("File-Size",QByteArray::number(size));
    req.setRawHeader("Thread-Num",QByteArray::number(threadNum));
    qDebug() << req.headers();
    QNetworkReply *reply = manager->get(req);

    connect(reply, &QNetworkReply::finished, this, [this](){
        QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
        auto respones =  reply->readAll();
        //未传输过
        if(respones.toStdString() == "NO Record")
        {
            for(int i = 0; i < this->threadNum;i++)
            {
                if(i == this->threadNum -1)
                {
                    FileChunk filechunk{
                        i,
                        this->filename,
                        this->url,
                        this->filePath,
                        this->size/this->threadNum * i,
                        this->size - this->size/this->threadNum * i,
                        this->size
                    };
                    fileChunkList.push_back(filechunk);
                }
                else
                {
                    FileChunk filechunk{
                        i,
                        this->filename,
                        this->url,
                        this->filePath,
                        this->size/this->threadNum * i,
                        this->size/this->threadNum,
                        this->size
                    };
                    fileChunkList.push_back(filechunk);
                }

            }
        }
        else
        {
            //TODO: 断点续传
        }

        emit splitFinish();
    });
}

void FileTrans::setUrl()
{
    url = "http://192.168.111.200:8888/upload/";
    for(QString& str : curFilePath)
    {
        url += str + "/";
    }
    url += filename;
}

void FileTrans::reInit(QString filePath)
{
    this->filePath = filePath;
    getFilenameFromPath();
    setUrl();
    splitFile();
}

void FileTrans::getFilenameFromPath()
{
    filename = QFileInfo(filePath).fileName();
    size = QFileInfo(filePath).size();
}
