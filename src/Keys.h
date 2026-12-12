#pragma once
#include <QObject>
#include <QKeyEvent>
#include <QSet>
#include <QHash>

// Which keys mean accept, cancel, filters and so on.
//
// Keyboard only for now; a gamepad layer slots in behind the same
// predicates without the interface knowing the difference.
class Keys : public QObject {
    Q_OBJECT
public:
    explicit Keys(const QString& path, QObject* parent = nullptr);

    Q_INVOKABLE bool isAccept(QObject* event) const;
    Q_INVOKABLE bool isCancel(QObject* event) const;
    Q_INVOKABLE bool isDetails(QObject* event) const;
    Q_INVOKABLE bool isFilters(QObject* event) const;
    Q_INVOKABLE bool isNextPage(QObject* event) const;
    Q_INVOKABLE bool isPrevPage(QObject* event) const;
    Q_INVOKABLE bool isPageUp(QObject* event) const;
    Q_INVOKABLE bool isPageDown(QObject* event) const;

    void load();

private:
    bool matches(const QString& action, QObject* event) const;
    void bind(const QString& action, std::initializer_list<int> keys);

    QString m_path;
    QHash<QString, QSet<int>> m_bindings;
};
