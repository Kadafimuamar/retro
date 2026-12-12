#pragma once
#include <QObject>
#include <QSet>
#include <QVariantMap>
#include <QTimer>

// The key/value store the interface keeps its own state in — which
// console you were on, the sort mode, hand-set covers. Pegasus called
// this api.memory; this is the same idea with the file somewhere you
// can read it.
class Memory : public QObject {
    Q_OBJECT
public:
    explicit Memory(const QString& path, QObject* parent = nullptr);
    ~Memory() override;

    Q_INVOKABLE bool has(const QString& key) const;
    Q_INVOKABLE QVariant get(const QString& key) const;
    Q_INVOKABLE void set(const QString& key, const QVariant& value);
    Q_INVOKABLE void unset(const QString& key);

    void load();
    void flush();

signals:
    void saveFailed();

private:
    void scheduleFlush();

    QString m_path;
    QVariantMap m_values;
    QSet<QString> m_pending;
    QTimer m_flushTimer;
};
