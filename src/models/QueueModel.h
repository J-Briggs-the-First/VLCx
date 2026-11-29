#pragma once

// QueueModel - the play queue as a list model for the queue panel (brief §6: "a queue that plays
// things automatically", separate from saved playlists). Moves and removals are reported as row
// operations, not resets, so drag-to-reorder in the view isn't interrupted.

#include <QAbstractListModel>
#include <QPointer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "engine/VlcPlayer.h"

class QueueModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(VlcPlayer *player READ player WRITE setPlayer NOTIFY playerChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles { TitleRole = Qt::UserRole + 1, UrlRole, CurrentRole, NumberRole };

    explicit QueueModel(QObject *parent = nullptr);

    VlcPlayer *player() const { return m_player; }
    void setPlayer(VlcPlayer *player);
    int count() const { return int(m_items.size()); }

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE bool remove(int row);
    Q_INVOKABLE void play(int row);
    Q_INVOKABLE QList<QUrl> urls() const;

signals:
    void playerChanged();
    void countChanged();

private:
    void reload();
    void refreshCurrent();

    QPointer<VlcPlayer> m_player;
    QVariantList m_items;    // snapshot of player->queueItems()
    int m_current = -1;
    bool m_editing = false;  // our own edit is in progress: skip the reset it triggers
};
