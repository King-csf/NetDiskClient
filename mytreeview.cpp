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
            menu.addAction(QIcon(":/new/prefix1/image/下载.png"),"下载",[=](){
                QModelIndex fileIndex = this->model()->index(index.row(), 0);
                auto fileName = fileIndex.data();
                qDebug() << fileName;
            });
            menu.addAction(QIcon(":/new/prefix1/image/删除.png"),"删除",[=](){

            });
            menu.exec(viewport()->mapToGlobal(event->pos()));
        }
    }
    QTreeView::mousePressEvent(event);
}
