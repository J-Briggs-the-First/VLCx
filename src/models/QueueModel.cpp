#include "models/QueueModel.h"

QueueModel::QueueModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void QueueModel::setPlayer(VlcPlayer *player)
{
    if (m_player == player)
        return;
    if (m_player)
        disconnect(m_player, nullptr, this, nullptr);
    m_player = player;
    if (m_player) {
        connect(m_player, &VlcPlayer::queueChanged, this, [this] { if (!m_editing) reload(); });
        connect(m_player, &VlcPlayer::mediaChanged, this, [this] { if (!m_editing) reload(); });
        connect(m_player, &VlcPlayer::navigationChanged, this, &QueueModel::refreshCurrent);
    }
    reload();
    emit playerChanged();
}

void QueueModel::reload()
{
    beginResetModel();
    m_items = m_player ? m_player->queueItems() : QVariantList();
    m_current = m_player ? m_player->queueIndex() : -1;
    endResetModel();
    emit countChanged();
}

void QueueModel::refreshCurrent()
{
    if (!m_player || m_editing)
        return;
    const int now = m_player->queueIndex();
    if (now == m_current)
        return;
    const int old = m_current;
    m_current = now;
    if (old >= 0 && old < m_items.size())
        emit dataChanged(index(old), index(old), { CurrentRole });
    if (now >= 0 && now < m_items.size())
        emit dataChanged(index(now), index(now), { CurrentRole });
}

int QueueModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_items.size());
}

QVariant QueueModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return {};
    const QVariantMap item = m_items.at(index.row()).toMap();
    switch (role) {
    case TitleRole: return item.value(QStringLiteral("title"));
    case UrlRole: return item.value(QStringLiteral("url"));
    case CurrentRole: return index.row() == m_current;
    case NumberRole: return index.row() + 1;
    default: return {};
    }
}

QHash<int, QByteArray> QueueModel::roleNames() const
{
    return { { TitleRole, "title" }, { UrlRole, "url" }, { CurrentRole, "isCurrent" }, { NumberRole, "number" } };
}

void QueueModel::move(int from, int to)
{
    const int n = int(m_items.size());
    if (!m_player || from < 0 || to < 0 || from >= n || to >= n || from == to)
        return;
    // Qt's destination index counts positions before the move.
    if (!beginMoveRows({}, from, from, {}, to > from ? to + 1 : to))
        return;
    m_editing = true;
    m_player->moveQueueItem(from, to);
    m_items.move(from, to);
    m_current = m_player->queueIndex();
    m_editing = false;
    endMoveRows();
    emit dataChanged(index(0), index(n - 1), { CurrentRole, NumberRole });
}

bool QueueModel::remove(int row)
{
    if (!m_player || row < 0 || row >= m_items.size() || row == m_current)
        return false;
    beginRemoveRows({}, row, row);
    m_editing = true;
    const bool ok = m_player->removeQueueItem(row);
    if (ok)
        m_items.removeAt(row);
    m_current = m_player->queueIndex();
    m_editing = false;
    endRemoveRows();
    if (!m_items.isEmpty())
        emit dataChanged(index(0), index(int(m_items.size()) - 1), { CurrentRole, NumberRole });
    emit countChanged();
    return ok;
}

void QueueModel::play(int row)
{
    if (m_player)
        m_player->playIndex(row);
}

QList<QUrl> QueueModel::urls() const
{
    QList<QUrl> out;
    for (const QVariant &v : m_items)
        out.append(v.toMap().value(QStringLiteral("url")).toUrl());
    return out;
}
