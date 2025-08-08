#include "loginwidget.h"
#include "./ui_loginwidget.h"

loginwidget::loginwidget(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::loginwidget)
{
    ui->setupUi(this);
    manager = new QNetworkAccessManager(this);

}

loginwidget::~loginwidget()
{
    delete ui;
}

void loginwidget::on_login_btn_clicked()
{
    QNetworkRequest request(QUrl("http://192.168.111.200:8888/login"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    QJsonObject json;
    QString account = ui->count_line->text();
    QString password = ui->password_line->text();
    json["account"] = account;
    json["password"] = password;
    QByteArray jsonData = QJsonDocument(json).toJson();

    qDebug() << jsonData;

    QNetworkReply *reply = manager->post(request, jsonData);
    //qDebug() << request.headers();

    connect(reply, &QNetworkReply::finished, this, [this,account](){
        //qDebug() << "回复成功";
        QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());

        if (reply->error() == QNetworkReply::NoError)
        {
            QByteArray response = reply->readAll();
            //qDebug() << "Response:" << response;

            if(response.toStdString() != "login failed") {

                mainwindow * mw = new mainwindow(QString::fromStdString(response.toStdString()),account);
                mw->setAttribute(Qt::WA_DeleteOnClose);
                mw->show();
            }

        }
        else
        {
            qDebug() << "Error:" << reply->errorString();
        }
        reply->deleteLater();
    });
}

