#ifndef MYTREEVIEW_H
#define MYTREEVIEW_H

#include <QObject>
#include <QTreeView>
#include <QMenu>
#include <QMouseEvent>

class MyTreeView : public QTreeView
{
    Q_OBJECT
public:
    MyTreeView();
    explicit MyTreeView(QWidget *parent = nullptr);
    void mousePressEvent(QMouseEvent *event) override;
};

#endif // MYTREEVIEW_H
