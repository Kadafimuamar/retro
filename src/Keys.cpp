#include "Keys.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QMetaObject>

Keys::Keys(const QString& path, QObject* parent)
    : QObject(parent), m_path(path)
{
    bind(QStringLiteral("accept"),   { Qt::Key_Return, Qt::Key_Enter });
    bind(QStringLiteral("cancel"),   { Qt::Key_Escape, Qt::Key_Backspace });
    bind(QStringLiteral("details"),  { Qt::Key_I });
    // T, not F. F is what the dock has always advertised for
    // favourite, and binding both to the same key left the favourite
    // branch in Shell unreachable — filters answered first and
    // returned. Nothing noticed until a controller needed the two to
    // be separate buttons.
    bind(QStringLiteral("filters"),  { Qt::Key_T });
    bind(QStringLiteral("prevPage"), { Qt::Key_Q });
    bind(QStringLiteral("nextPage"), { Qt::Key_E });
    bind(QStringLiteral("pageUp"),   { Qt::Key_PageUp });
    bind(QStringLiteral("pageDown"), { Qt::Key_PageDown });
    load();
}

void Keys::bind(const QString& action, std::initializer_list<int> keys)
{
    QSet<int> set;
    for (int k : keys)
        set.insert(k);
    m_bindings.insert(action, set);
}

void Keys::load()
{
    QFile f(m_path);
    if (!QFileInfo(f).isFile() || !f.open(QIODevice::ReadOnly))
        return;
    constexpr qint64 limit = 64 * 1024;
    const QByteArray data = f.read(limit + 1);
    const QJsonDocument doc = data.size() <= limit ? QJsonDocument::fromJson(data) : QJsonDocument();
    if (!doc.isObject())
        return;
    const QJsonObject o = doc.object();
    for (const QString& action : o.keys()) {
        if (!m_bindings.contains(action))
            continue;
        QSet<int> set;
        for (const QJsonValue& v : o.value(action).toArray()) {
            const int key = v.toInt();
            if (key > 0)
                set.insert(key);
        }
        if (!set.isEmpty())
            m_bindings.insert(action, set);
    }
}

bool Keys::matches(const QString& action, QObject* event) const
{
    if (!event)
        return false;
    const QVariant key = event->property("key");
    if (!key.isValid())
        return false;
    return m_bindings.value(action).contains(key.toInt());
}

bool Keys::isAccept(QObject* e) const   { return matches(QStringLiteral("accept"), e); }
bool Keys::isCancel(QObject* e) const   { return matches(QStringLiteral("cancel"), e); }
bool Keys::isDetails(QObject* e) const  { return matches(QStringLiteral("details"), e); }
bool Keys::isFilters(QObject* e) const  { return matches(QStringLiteral("filters"), e); }
bool Keys::isNextPage(QObject* e) const { return matches(QStringLiteral("nextPage"), e); }
bool Keys::isPrevPage(QObject* e) const { return matches(QStringLiteral("prevPage"), e); }
bool Keys::isPageUp(QObject* e) const   { return matches(QStringLiteral("pageUp"), e); }
bool Keys::isPageDown(QObject* e) const { return matches(QStringLiteral("pageDown"), e); }
