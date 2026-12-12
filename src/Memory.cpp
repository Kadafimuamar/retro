#include "Memory.h"
#include "StateFile.h"

Memory::Memory(const QString& path, QObject* parent)
    : QObject(parent), m_path(path)
{
    // Writes are coalesced: the interface sets several keys in a row
    // when you move around, and each one does not deserve a file write.
    m_flushTimer.setSingleShot(true);
    m_flushTimer.setInterval(400);
    connect(&m_flushTimer, &QTimer::timeout, this, &Memory::flush);
    load();
}

Memory::~Memory()
{
    flush();
}

void Memory::load()
{
    QJsonObject values;
    if (StateFile::read(m_path, values))
        m_values = values.toVariantMap();
}

void Memory::flush()
{
    if (m_pending.isEmpty())
        return;
    const bool saved = StateFile::update(m_path, [this](QJsonObject& values) {
        for (const QString& key : m_pending) {
            if (m_values.contains(key))
                values.insert(key, QJsonValue::fromVariant(m_values.value(key)));
            else
                values.remove(key);
        }
    });
    if (saved)
        m_pending.clear();
    else
        emit saveFailed();
}

void Memory::scheduleFlush() { m_flushTimer.start(); }

bool Memory::has(const QString& key) const { return m_values.contains(key); }
QVariant Memory::get(const QString& key) const { return m_values.value(key); }

void Memory::set(const QString& key, const QVariant& value)
{
    if (m_values.contains(key) && m_values.value(key) == value)
        return;
    m_values.insert(key, value);
    m_pending.insert(key);
    scheduleFlush();
}

void Memory::unset(const QString& key)
{
    if (m_values.remove(key) > 0) {
        m_pending.insert(key);
        scheduleFlush();
    }
}
