#include "eventlog.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QVariantMap>

namespace {
const int MaxLines = 150;
EventLog *instance = nullptr;
}

EventLog::EventLog(QObject *parent)
    : QObject(parent)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    m_file = dir + QStringLiteral("/logboek.txt");
    QFile f(m_file);
    if (f.open(QIODevice::ReadOnly))
        m_lines = QString::fromUtf8(f.readAll()).split('\n', QString::SkipEmptyParts);
    instance = this;
}

EventLog::~EventLog()
{
    instance = nullptr;
}

void EventLog::note(const char *code, const QString &extra)
{
    if (instance)
        instance->add(QString::fromLatin1(code), extra);
}

void EventLog::add(const QString &code, const QString &extra)
{
    QString safe = extra;
    safe.replace('\n', ' ').replace('\t', ' ');
    m_lines.append(QDateTime::currentDateTime().toString(QStringLiteral("dd-MM HH:mm:ss"))
                   + '\t' + code + '\t' + safe);
    while (m_lines.size() > MaxLines)
        m_lines.removeFirst();
    save();
    emit changed();
}

QVariantList EventLog::entries() const
{
    QVariantList out;
    for (int i = m_lines.size() - 1; i >= 0; --i) {
        const QStringList p = m_lines.at(i).split('\t');
        QVariantMap m;
        m["time"] = p.value(0);
        m["code"] = p.value(1);
        m["extra"] = p.value(2);
        out.append(m);
    }
    return out;
}

void EventLog::clear()
{
    m_lines.clear();
    save();
    emit changed();
}

void EventLog::save() const
{
    QFile f(m_file);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(m_lines.join('\n').toUtf8());
}
