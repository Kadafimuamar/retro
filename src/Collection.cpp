#include "Collection.h"
#include <QJsonObject>

Collection::Collection(const QJsonObject& j, QObject* parent)
    : QObject(parent)
    , m_shortName(j.value("shortname").toString())
    , m_name(j.value("name").toString())
    , m_note(j.value("note").toString())
    , m_abbr(j.value("abbr").toString())
    , m_brand(j.value("brand").toString())
    , m_icon(j.value("icon").toString())
    , m_blocked(j.value("blocked").toString())
    , m_date(j.value("date").toString())
    , m_year(qBound(0, j.value("year").toInt(), 9999))
    , m_order(j.value("order").toInt())
    , m_count(qMax(0, j.value("count").toInt()))
    , m_addon(j.value("addon").toBool())
    , m_ratio(qBound(0.4, j.value("ratio").toDouble(1.0), 3.0))
{}

void Collection::setCount(int n)
{
    if (m_count == n)
        return;
    m_count = n;
    emit countChanged();
}
