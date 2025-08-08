#ifndef PROGRESSBARDELEGATE_H
#define PROGRESSBARDELEGATE_H

#include <QStyledItemDelegate>
#include <QPainter>
#include <QEvent>
#include <QMouseEvent>
#include <QApplication>


struct DownloadTask {
    QString fileName;
    qint64 total = 0;
    qint64 received = 0;
    int progress = 0;
    bool paused = false;
};

class ProgressBarDelegate : public QStyledItemDelegate
{
      Q_OBJECT
public:
    ProgressBarDelegate();
    void paint(QPainter* painter,
               const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

    QSize sizeHint(const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override;

    bool editorEvent(QEvent* event, QAbstractItemModel* model,
                     const QStyleOptionViewItem& option,
                     const QModelIndex& index) override;
signals:
    void pauseToggled(int row, bool paused);
};

#endif // PROGRESSBARDELEGATE_H
