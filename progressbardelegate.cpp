#include "progressbardelegate.h"

ProgressBarDelegate::ProgressBarDelegate() {}

void ProgressBarDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    if (index.column() != 1) {   // 第 1 列（大小列）画进度
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }

    int progress = index.data(Qt::UserRole + 1).toInt(); // 0~100
    QString text = index.data(Qt::DisplayRole).toString(); // 原内容

    QStyleOptionProgressBar bar;
    bar.rect = option.rect.adjusted(2, 2, -2, -2);
    bar.minimum = 0;
    bar.maximum = 100;
    bar.progress = progress;
    bar.text = QString("%1 (%2%)").arg(text).arg(progress);
    bar.textVisible = true;

    QApplication::style()->drawControl(QStyle::CE_ProgressBar, &bar, painter);
}

QSize ProgressBarDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    return QSize(200, 30);   // 行高
}

bool ProgressBarDelegate::editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (event->type() == QEvent::MouseButtonRelease && index.column() == 2) {
        QRect btnRect = option.rect.adjusted(option.rect.width() - 65, 2, -2, -2);
        auto* me = static_cast<QMouseEvent*>(event);
        if (btnRect.contains(me->pos())) {
            bool paused = index.data(Qt::UserRole + 2).toBool();
            model->setData(index, !paused, Qt::UserRole + 2);
            emit pauseToggled(index.row(), !paused);
            return true;
        }
    }
    return false;
}
