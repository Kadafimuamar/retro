#pragma once
#include <QObject>
#include <QString>

// One console. Mirrors an entry of library.json's "collections".
class Collection : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString shortName READ shortName CONSTANT)
    Q_PROPERTY(QString name      READ name      CONSTANT)
    Q_PROPERTY(int     year      READ year      CONSTANT)
    Q_PROPERTY(QString date      READ date      CONSTANT)
    Q_PROPERTY(QString note      READ note      CONSTANT)
    Q_PROPERTY(QString abbr      READ abbr      CONSTANT)
    Q_PROPERTY(QString brand     READ brand     CONSTANT)
    Q_PROPERTY(bool    addon     READ addon     CONSTANT)
    Q_PROPERTY(qreal   ratio     READ ratio     CONSTANT)
    Q_PROPERTY(QString icon      READ icon      CONSTANT)
    Q_PROPERTY(int     order     READ order     CONSTANT)
    Q_PROPERTY(QString blocked   READ blocked   CONSTANT)
    Q_PROPERTY(int     count     READ count     NOTIFY countChanged)

public:
    explicit Collection(const QJsonObject& json, QObject* parent = nullptr);

    QString shortName() const { return m_shortName; }
    QString name() const      { return m_name; }
    int     year() const      { return m_year; }
    QString date() const      { return m_date; }
    QString note() const      { return m_note; }
    QString abbr() const      { return m_abbr; }
    QString brand() const     { return m_brand; }
    bool    addon() const     { return m_addon; }
    qreal   ratio() const     { return m_ratio; }
    QString icon() const      { return m_icon; }
    int     order() const     { return m_order; }
    QString blocked() const   { return m_blocked; }
    int     count() const     { return m_count; }
    void    setCount(int n);

signals:
    void countChanged();

private:
    QString m_shortName, m_name, m_note, m_abbr, m_brand, m_icon, m_blocked, m_date;
    int m_year = 0, m_order = 0, m_count = 0;
    bool m_addon = false;
    qreal m_ratio = 1.0;
};
