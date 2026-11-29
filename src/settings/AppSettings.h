#pragma once

// AppSettings - every user setting, its description and its storage (brief §9, guardrails/05 rule 6).
// One schema drives both the Settings window and the code that applies settings: each entry has a
// category, a plain-language label, an ⓘ description, a type, choices in words (never numeric
// codes), a default, whether it belongs under "Advanced", and when it takes effect.
// Values live in QSettings ("settings/<key>") and are mirrored in `values` (a QQmlPropertyMap), so QML
// bindings such as `AppSettings.values.interface_hideDelay` update the moment a setting changes.

#include <QObject>
#include <QQmlPropertyMap>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class AppSettings : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QQmlPropertyMap *values READ values CONSTANT)
    Q_PROPERTY(QVariantList categories READ categories CONSTANT)   // [{ id, label, icon, group }]
    Q_PROPERTY(QStringList engineArguments READ engineArguments NOTIFY engineArgumentsChanged)
    Q_PROPERTY(QStringList mediaOptions READ mediaOptions NOTIFY mediaOptionsChanged)

public:
    explicit AppSettings(QObject *parent = nullptr);

    QQmlPropertyMap *values() { return &m_values; }
    QVariantList categories() const;

    // Entries of a category, with their current value: [{ key, section, label, description, type, value,
    // default, choices, min, max, step, unit, advanced, applies }]. type: bool | choice | int | text |
    // path | accent | action | folders | shortcuts | modules.
    Q_INVOKABLE QVariantList settings(const QString &category) const;
    Q_INVOKABLE QVariantMap entry(const QString &key) const;
    Q_INVOKABLE QVariant value(const QString &key) const;
    // Validates (known key, right type, a listed choice, in range), stores and notifies. False if refused.
    Q_INVOKABLE bool set(const QString &key, const QVariant &value);
    Q_INVOKABLE void reset(const QString &key);
    Q_INVOKABLE void resetCategory(const QString &category);
    // Settings whose label, description or choices mention every word of `query`: [{ key, category, label, … }]
    Q_INVOKABLE QVariantList search(const QString &query) const;

    // libVLC options that only take effect when the engine starts (VlcPlayer restarts it in place).
    QStringList engineArguments() const;
    // Options added to every item that is opened.
    QStringList mediaOptions() const;

    // For tests: use another settings file.
    void setStorage(const QString &iniPath);

signals:
    void changed(const QString &key);
    void engineArgumentsChanged();
    void mediaOptionsChanged();

private:
    void load();
    QVariant normalized(const QVariantMap &e, const QVariant &v, bool *ok) const;

    QQmlPropertyMap m_values;
    QString m_iniPath;   // empty = the application's QSettings
};
