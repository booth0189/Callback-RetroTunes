#include "playqueue.h"
#include "library.h"

#include <QDateTime>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>
#include <random>

namespace {
std::mt19937 &rng()
{
    static std::mt19937 gen(uint32_t(QDateTime::currentMSecsSinceEpoch() & 0xffffffff));
    return gen;
}
}

// De standaardplek van QSettings (~/.config/org.retrotunes/) ligt buiten de sandbox;
// wat daar wordt opgeslagen is na het afsluiten weg. Deze map blijft wel bewaard.
static QString settingsFile()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + "/queue.ini";
}

PlayQueue::PlayQueue(Library *library, QObject *parent)
    : QObject(parent), m_library(library)
{
    load();
}

QString PlayQueue::currentPath() const
{
    if (m_pos < 0 || m_pos >= m_items.size())
        return QString();
    return m_items.at(m_pos);
}

QUrl PlayQueue::currentUrl() const
{
    const QString p = currentPath();
    return p.isEmpty() ? QUrl() : QUrl::fromLocalFile(p);
}

void PlayQueue::shuffleItems(int keepIndex)
{
    if (m_items.isEmpty()) {
        m_pos = 0;
        return;
    }
    if (keepIndex < 0 || keepIndex >= m_items.size())
        keepIndex = int(std::uniform_int_distribution<int>(0, m_items.size() - 1)(rng()));
    const QString cur = m_items.at(keepIndex);
    QStringList rest = m_items;
    rest.removeAt(keepIndex);
    std::shuffle(rest.begin(), rest.end(), rng());
    m_items = QStringList() << cur << rest;
    m_pos = 0;
}

void PlayQueue::setShuffle(bool on)
{
    if (on == m_shuffle)
        return;
    m_shuffle = on;
    const QString cur = currentPath();
    if (on) {
        m_original = m_items;
        shuffleItems(m_pos);
    } else {
        m_items = m_original;
        const int i = m_items.indexOf(cur);
        m_pos = i >= 0 ? i : 0;
    }
    emit shuffleChanged();
    emit queueChanged();
    emit currentChanged();
    save();
}

void PlayQueue::setRepeatMode(int mode)
{
    if (mode < RepeatOff || mode > RepeatOne || mode == m_repeat)
        return;
    m_repeat = mode;
    emit repeatModeChanged();
    save();
}

void PlayQueue::cycleRepeat()
{
    setRepeatMode((m_repeat + 1) % 3);
}

void PlayQueue::play(const QStringList &paths, int startIndex, bool shuffle)
{
    m_original = paths;
    m_items = paths;
    const bool changed = (m_shuffle != shuffle);
    m_shuffle = shuffle;
    if (shuffle) {
        shuffleItems(startIndex);
    } else {
        m_pos = qBound(0, startIndex, qMax(0, m_items.size() - 1));
    }
    m_savedPosition = 0;
    if (changed)
        emit shuffleChanged();
    emit queueChanged();
    emit currentChanged();
    save();
}

void PlayQueue::playNext(const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    if (m_items.isEmpty()) {
        play(paths, 0, false);
        return;
    }
    const QString cur = currentPath();
    for (int i = 0; i < paths.size(); ++i)
        m_items.insert(m_pos + 1 + i, paths.at(i));
    int oi = m_original.indexOf(cur);
    if (oi < 0)
        oi = m_original.size() - 1;
    for (int i = 0; i < paths.size(); ++i)
        m_original.insert(oi + 1 + i, paths.at(i));
    emit queueChanged();
    save();
}

void PlayQueue::append(const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    if (m_items.isEmpty()) {
        play(paths, 0, false);
        return;
    }
    m_items << paths;
    m_original << paths;
    emit queueChanged();
    save();
}

bool PlayQueue::next(bool automatic)
{
    Q_UNUSED(automatic)
    if (m_items.isEmpty())
        return false;
    if (m_pos + 1 < m_items.size()) {
        ++m_pos;
    } else if (m_repeat != RepeatOff) {
        if (m_shuffle && m_items.size() > 1) {
            // Nieuwe willekeurige volgorde voor de volgende ronde,
            // zonder hetzelfde nummer direct te herhalen.
            const QString last = currentPath();
            shuffleItems(-1);
            if (m_items.first() == last)
                m_items.move(0, m_items.size() - 1);
            emit queueChanged();
        }
        m_pos = 0;
    } else {
        return false;
    }
    m_savedPosition = 0;
    emit currentChanged();
    save();
    return true;
}

bool PlayQueue::previous()
{
    if (m_items.isEmpty())
        return false;
    if (m_pos > 0)
        --m_pos;
    else if (m_repeat != RepeatOff)
        m_pos = m_items.size() - 1;
    else
        return false;
    m_savedPosition = 0;
    emit currentChanged();
    save();
    return true;
}

void PlayQueue::jumpTo(int index)
{
    if (index < 0 || index >= m_items.size())
        return;
    m_pos = index;
    m_savedPosition = 0;
    emit currentChanged();
    save();
}

void PlayQueue::removeAt(int index)
{
    if (index < 0 || index >= m_items.size())
        return;
    const QString path = m_items.at(index);
    m_items.removeAt(index);
    m_original.removeOne(path);
    bool currentMoved = false;
    if (index < m_pos) {
        --m_pos;
    } else if (index == m_pos) {
        if (m_pos >= m_items.size())
            m_pos = qMax(0, m_items.size() - 1);
        currentMoved = true;
    }
    emit queueChanged();
    if (currentMoved)
        emit currentChanged();
    save();
}

void PlayQueue::clear()
{
    m_items.clear();
    m_original.clear();
    m_pos = 0;
    m_savedPosition = 0;
    emit queueChanged();
    emit currentChanged();
    save();
}

QVariantList PlayQueue::items() const
{
    QVariantList out = m_library->tracksForPaths(m_items);
    for (int i = 0; i < out.size(); ++i) {
        QVariantMap m = out.at(i).toMap();
        m.insert("isCurrent", i == m_pos);
        out[i] = m;
    }
    return out;
}

void PlayQueue::savePosition(qint64 ms)
{
    m_savedPosition = ms;
    QSettings s(settingsFile(), QSettings::IniFormat);
    s.setValue("queue/positionMs", ms);
}

void PlayQueue::save()
{
    QSettings s(settingsFile(), QSettings::IniFormat);
    s.setValue("queue/items", m_items);
    s.setValue("queue/original", m_original);
    s.setValue("queue/pos", m_pos);
    s.setValue("queue/shuffle", m_shuffle);
    s.setValue("queue/repeat", m_repeat);
    s.setValue("queue/positionMs", m_savedPosition);
}

void PlayQueue::load()
{
    QSettings s(settingsFile(), QSettings::IniFormat);
    m_items = s.value("queue/items").toStringList();
    m_original = s.value("queue/original").toStringList();
    if (m_original.size() != m_items.size())
        m_original = m_items;
    m_pos = qBound(0, s.value("queue/pos").toInt(), qMax(0, m_items.size() - 1));
    m_shuffle = s.value("queue/shuffle", false).toBool();
    m_repeat = qBound(0, s.value("queue/repeat", 0).toInt(), 2);
    m_savedPosition = s.value("queue/positionMs", 0).toLongLong();
}
