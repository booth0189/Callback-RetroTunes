#include "playlists.h"
#include "library.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegExp>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>
#include <algorithm>

Playlists::Playlists(Library *library, QObject *parent)
    : QObject(parent), m_library(library)
{
}

QString Playlists::directory() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::MusicLocation) + "/Playlists";
    QDir().mkpath(dir);
    return dir;
}

QString Playlists::sanitize(const QString &name)
{
    QString n = name.trimmed();
    n.replace(QRegExp("[/\\\\:*?\"<>|]"), "_");
    if (n.startsWith('.'))
        n.prepend('_');
    return n.left(120);
}

QString Playlists::fileFor(const QString &name) const
{
    QDir d(directory());
    const QString base = sanitize(name);
    if (base.isEmpty())
        return QString();
    if (d.exists(base + ".m3u8"))
        return d.absoluteFilePath(base + ".m3u8");
    if (d.exists(base + ".m3u"))
        return d.absoluteFilePath(base + ".m3u");
    return QString();
}

QString Playlists::newFileFor(const QString &name) const
{
    return QDir(directory()).absoluteFilePath(sanitize(name) + ".m3u8");
}

QStringList Playlists::parseM3u(const QString &file)
{
    QStringList out;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    const QString baseDir = QFileInfo(file).absolutePath();
    QTextStream ts(&f);
    ts.setCodec("UTF-8");
    while (!ts.atEnd()) {
        QString line = ts.readLine().trimmed();
        if (line.startsWith(QChar(0xFEFF)))
            line.remove(0, 1);
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        if (line.startsWith("file://")) {
            line = QUrl(line).toLocalFile();
        } else if (!QDir::isAbsolutePath(line)) {
            line.replace('\\', '/');
            line = QDir::cleanPath(baseDir + "/" + line);
        }
        out << line;
    }
    return out;
}

bool Playlists::write(const QString &name, const QStringList &paths)
{
    QString file = fileFor(name);
    if (file.isEmpty())
        file = newFileFor(name);
    QSaveFile f(file);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    QTextStream ts(&f);
    ts.setCodec("UTF-8");
    ts << "#EXTM3U\n";
    for (const QString &p : paths) {
        const QVariantMap m = m_library->mapForPath(p);
        const qint64 secs = qint64(m.value("duration").toDouble() / 1000);
        ts << "#EXTINF:" << (secs > 0 ? secs : -1) << "," << m.value("artist").toString() << " - "
           << m.value("title").toString() << "\n";
        ts << p << "\n";
    }
    ts.flush();
    const bool ok = f.commit();
    if (ok)
        emit changed();
    return ok;
}

QStringList Playlists::names() const
{
    QDir d(directory());
    QStringList files = d.entryList(QStringList() << "*.m3u" << "*.m3u8", QDir::Files);
    QStringList out;
    for (const QString &f : files) {
        const QString n = QFileInfo(f).completeBaseName();
        if (!out.contains(n))
            out << n;
    }
    std::sort(out.begin(), out.end(), [](const QString &a, const QString &b) {
        return QString::localeAwareCompare(a.toLower(), b.toLower()) < 0;
    });
    return out;
}

QVariantList Playlists::list() const
{
    QVariantList out;
    for (const QString &n : names()) {
        QVariantMap m;
        m.insert("kind", "playlist");
        m.insert("title", n);
        const int c = parseM3u(fileFor(n)).size();
        m.insert("count", c);
        m.insert("subtitle", c == 1 ? uiText("1 nummer", "1 song") : uiText("%1 nummers", "%1 songs").arg(c));
        out << m;
    }
    return out;
}

bool Playlists::exists(const QString &name) const { return !fileFor(name).isEmpty(); }

QStringList Playlists::paths(const QString &name) const
{
    const QString f = fileFor(name);
    return f.isEmpty() ? QStringList() : parseM3u(f);
}

QVariantList Playlists::tracks(const QString &name) const
{
    return m_library->tracksForPaths(paths(name));
}

bool Playlists::create(const QString &name)
{
    if (sanitize(name).isEmpty() || exists(name))
        return false;
    return write(name, QStringList());
}

bool Playlists::rename(const QString &oldName, const QString &newName)
{
    const QString from = fileFor(oldName);
    if (from.isEmpty() || sanitize(newName).isEmpty() || exists(newName))
        return false;
    const QString to = QDir(directory()).absoluteFilePath(sanitize(newName) + "." + QFileInfo(from).suffix());
    const bool ok = QFile::rename(from, to);
    if (ok)
        emit changed();
    return ok;
}

bool Playlists::remove(const QString &name)
{
    const QString f = fileFor(name);
    if (f.isEmpty())
        return false;
    const bool ok = QFile::remove(f);
    if (ok)
        emit changed();
    return ok;
}

int Playlists::addTracks(const QString &name, const QStringList &newPaths)
{
    QStringList p = paths(name);
    p << newPaths;
    return write(name, p) ? newPaths.size() : 0;
}

bool Playlists::removeAt(const QString &name, int index)
{
    QStringList p = paths(name);
    if (index < 0 || index >= p.size())
        return false;
    p.removeAt(index);
    return write(name, p);
}

bool Playlists::move(const QString &name, int from, int to)
{
    QStringList p = paths(name);
    if (from < 0 || from >= p.size() || to < 0 || to >= p.size() || from == to)
        return false;
    p.move(from, to);
    return write(name, p);
}
