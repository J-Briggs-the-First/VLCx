#pragma once

// Hotkeys - every keyboard shortcut, remappable (brief §9: "bring the hotkeys out in their own
// dialogue"). Defaults are VLC's own keys (guardrails/04). `keys` maps action ids (with '_' instead of
// '-') to key sequences, so QML can write `Shortcut { sequence: Hotkeys.keys.play_pause }` and follow
// changes live. Changes persist in QSettings ("hotkeys/<id>").

#include <QObject>
#include <QQmlPropertyMap>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Hotkeys : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QQmlPropertyMap *keys READ keys CONSTANT)
    // The same, written for people ("Ctrl+↑"): menus and tooltips bind to these.
    Q_PROPERTY(QQmlPropertyMap *labels READ labels CONSTANT)

public:
    explicit Hotkeys(QObject *parent = nullptr);

    QQmlPropertyMap *keys() { return &m_keys; }
    QQmlPropertyMap *labels() { return &m_labels; }

    // [{ id, label, group, key, defaultKey, display }] in a stable order, grouped.
    Q_INVOKABLE QVariantList actions() const;
    // The key for an action, written the way menus show it ("Ctrl+↑"), or "" if none.
    Q_INVOKABLE QString label(const QString &id) const;
    // Assigns `sequence` ("" clears). Returns "" on success, or the id of the action that already uses
    // the key (nothing is changed then; use assign() to take it over).
    Q_INVOKABLE QString trySet(const QString &id, const QString &sequence);
    // Assigns, removing the key from any other action that had it.
    Q_INVOKABLE void assign(const QString &id, const QString &sequence);
    Q_INVOKABLE void reset(const QString &id);
    Q_INVOKABLE void resetAll();
    // A sequence string from a captured key press (for the shortcuts dialog), "" for lone modifiers.
    Q_INVOKABLE static QString sequenceFor(int key, int modifiers);
    // Pretty form of a sequence: arrows as ←↑→↓.
    Q_INVOKABLE static QString display(const QString &sequence);

    void setStorage(const QString &iniPath);   // tests

signals:
    void changed(const QString &id);

private:
    void load();
    void store(const QString &id, const QString &sequence);
    static QString mapKey(const QString &id) { QString k = id; return k.replace(QLatin1Char('-'), QLatin1Char('_')); }

    QQmlPropertyMap m_keys;
    QQmlPropertyMap m_labels;
    QString m_iniPath;
};
