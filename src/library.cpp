#include "library.h"
#include "coverfinder.h"
#include "coverprovider.h"
#include "tagreader.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <algorithm>

namespace {

// Alleen gebruikt vanaf de hoofdthread
bool s_english = false;

QString sortKey(const QString &s)
{
    QString k = s.trimmed().toLower();
    if (k.startsWith(QLatin1String("the ")))
        k = k.mid(4);
    return k;
}

bool lessByKey(const QString &a, const QString &b)
{
    return QString::localeAwareCompare(sortKey(a), sortKey(b)) < 0;
}

QString unknownArtist() { return uiText("Onbekende artiest", "Unknown artist"); }
QString unknownAlbum() { return uiText("Onbekend album", "Unknown album"); }
QString unknownGenre() { return uiText("Onbekend genre", "Unknown genre"); }

bool isInside(const QString &path, const QString &folder)
{
    return path.startsWith(folder.endsWith('/') ? folder : folder + '/');
}

QString fromStd(const std::string &s) { return QString::fromUtf8(s.data(), int(s.size())); }

} // namespace

QString uiText(const char *nl, const char *en)
{
    return QString::fromUtf8(s_english ? en : nl);
}

bool Library::english() const { return s_english; }

void Library::setEnglish(bool english)
{
    if (s_english == english)
        return;
    s_english = english;
    emit englishChanged();
    emit libraryChanged();
}

// ------------------------------------------------------------------ Track

QString Track::displayTitle() const
{
    if (!title.isEmpty())
        return title;
    return QFileInfo(path).completeBaseName();
}

QString Track::displayArtist() const { return artist.isEmpty() ? unknownArtist() : artist; }
QString Track::displayAlbum() const { return album.isEmpty() ? unknownAlbum() : album; }
QString Track::groupArtist() const
{
    if (!albumArtist.isEmpty())
        return albumArtist;
    return displayArtist();
}

// ------------------------------------------------------------- ScanThread

ScanThread::ScanThread(const QStringList &roots, const QHash<QString, Track> &cache, QObject *parent)
    : QThread(parent), progress(0), m_roots(roots), m_cache(cache)
{
}

void ScanThread::run()
{
    QSet<QString> seen;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const QString &root : m_roots) {
        QDirIterator it(root, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            if (isInterruptionRequested())
                return;
            const QString path = it.next();
            if (!Library::isAudioFile(path))
                continue;
            const QFileInfo fi = it.fileInfo();
            const QString canonical = fi.canonicalFilePath().isEmpty() ? path : fi.canonicalFilePath();
            if (seen.contains(canonical))
                continue;
            seen.insert(canonical);

            const qint64 mtime = fi.lastModified().toMSecsSinceEpoch();
            const qint64 size = fi.size();
            auto cached = m_cache.constFind(path);
            if (cached != m_cache.constEnd() && cached->mtime == mtime && cached->size == size) {
                result.append(*cached);
            } else {
                Track t;
                t.path = path;
                t.mtime = mtime;
                t.size = size;
                t.added = (cached != m_cache.constEnd() && cached->added > 0) ? cached->added : now;
                tags::Info info;
                if (tags::read(QFile::encodeName(path).toStdString(), info, nullptr)) {
                    t.title = fromStd(info.title);
                    t.artist = fromStd(info.artist);
                    t.album = fromStd(info.album);
                    t.albumArtist = fromStd(info.albumArtist);
                    t.genre = fromStd(info.genre);
                    t.year = info.year;
                    t.track = info.track;
                    t.disc = info.disc;
                    t.durationMs = info.durationMs;
                    t.hasCover = info.hasCover;
                }
                result.append(t);
            }
            progress.fetchAndAddRelaxed(1);
        }
    }
}

// ---------------------------------------------------------------- Library

Library::Library(QObject *parent) : QObject(parent)
{
    loadSettings();
    loadCache();
    loadStats();
    QTimer::singleShot(0, this, SLOT(rescan()));
}

Library::~Library()
{
    if (m_scanner) {
        m_scanner->requestInterruption();
        m_scanner->wait();
    }
}

QStringList Library::audioExtensions()
{
    return QStringList() << "mp3" << "flac" << "m4a" << "m4b" << "mp4" << "aac" << "ogg" << "oga"
                         << "opus" << "wav" << "aif" << "aiff" << "wma" << "ape" << "wv" << "mka";
}

bool Library::isAudioFile(const QString &path)
{
    static const QSet<QString> exts = audioExtensions().toSet();
    const int dot = path.lastIndexOf('.');
    if (dot < 0)
        return false;
    return exts.contains(path.mid(dot + 1).toLower());
}

// Plekken waar SD-kaarten en USB-opslag verschijnen
QStringList Library::mediaBases()
{
    return QStringList()
            << QStringLiteral("/run/media/") + QString::fromLocal8Bit(qgetenv("USER"))
            << QStringLiteral("/media/sdcard");
}

QStringList Library::defaultFolders()
{
    QStringList r;
    const QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (!music.isEmpty() && QDir(music).exists())
        r << music;
    if (!downloads.isEmpty() && QDir(downloads).exists())
        r << downloads;
    for (const QString &base : mediaBases()) {
        QDir d(base);
        if (!d.exists())
            continue;
        const QStringList subs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &s : subs)
            r << d.absoluteFilePath(s);
    }
    return r;
}

// Mappen die nu echt te lezen zijn (een kaart kan eruit zijn)
QStringList Library::roots() const
{
    if (!m_customFolders)
        return defaultFolders();
    QStringList r;
    for (const QString &f : m_musicFolders) {
        if (QDir(f).exists())
            r << f;
    }
    return r;
}

void Library::loadSettings()
{
    QFile f(dataDir() + "/settings.json");
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (o.contains("musicFolders")) {
        m_customFolders = true;
        for (const QJsonValue &v : o.value("musicFolders").toArray())
            m_musicFolders << v.toString();
    } else if (!o.value("musicFolder").toString().isEmpty()) {
        // Instelling van voor versie 1.3.0: één map
        m_customFolders = true;
        m_musicFolders << o.value("musicFolder").toString();
    }
}

void Library::saveSettings() const
{
    QJsonObject o;
    if (m_customFolders)
        o.insert("musicFolders", QJsonArray::fromStringList(m_musicFolders));
    QFile f(dataDir() + "/settings.json");
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(o).toJson());
}

void Library::setFolders(bool custom, const QStringList &folders)
{
    m_customFolders = custom;
    m_musicFolders = folders;
    saveSettings();
    emit rootsChanged();
    rescan();
}

QVariantList Library::musicFolders() const
{
    QVariantList out;
    const QStringList folders = m_customFolders ? m_musicFolders : defaultFolders();
    for (const QString &f : folders) {
        int count = 0;
        for (const Track &t : m_tracks) {
            if (isInside(t.path, f))
                ++count;
        }
        QVariantMap m;
        m.insert("path", f);
        m.insert("title", folderTitle(f));
        m.insert("exists", QDir(f).exists());
        m.insert("count", count);
        out << m;
    }
    return out;
}

QString Library::coveringFolder(const QString &path) const
{
    const QString p = QDir::cleanPath(path);
    const QStringList folders = m_customFolders ? m_musicFolders : defaultFolders();
    for (const QString &f : folders) {
        if (p == f || isInside(p, f))
            return folderTitle(f);
    }
    return QString();
}

bool Library::addMusicFolder(const QString &path)
{
    if (path.isEmpty() || !coveringFolder(path).isEmpty())
        return false;
    const QString p = QDir::cleanPath(path);
    QStringList folders;
    // Mappen die in de nieuwe map zitten, zijn daarmee al gedekt
    for (const QString &f : m_customFolders ? m_musicFolders : defaultFolders()) {
        if (!isInside(f, p))
            folders << f;
    }
    folders << p;
    setFolders(true, folders);
    return true;
}

void Library::removeMusicFolder(const QString &path)
{
    QStringList folders = m_customFolders ? m_musicFolders : defaultFolders();
    if (folders.removeAll(path) > 0)
        setFolders(true, folders);
}

void Library::resetMusicFolders()
{
    if (m_customFolders)
        setFolders(false, QStringList());
}

QString Library::folderTitle(const QString &path) const
{
    if (path == QStandardPaths::writableLocation(QStandardPaths::MusicLocation))
        return uiText("Muziek", "Music");
    if (path == QStandardPaths::writableLocation(QStandardPaths::DownloadLocation))
        return QStringLiteral("Downloads");
    if (path == QDir::homePath())
        return uiText("Telefoon", "Phone");
    const QFileInfo fi(path);
    if (mediaBases().contains(fi.path()))
        return uiText("Geheugenkaart: ", "Memory card: ") + fi.fileName();
    return fi.fileName().isEmpty() ? path : fi.fileName();
}

QVariantList Library::pickerRoots() const
{
    QVariantList out;
    const QString home = QDir::homePath();
    QVariantMap h;
    h.insert("kind", "folder");
    h.insert("path", home);
    h.insert("title", uiText("Telefoon", "Phone"));
    h.insert("subtitle", home);
    out << h;
    for (const QString &base : mediaBases()) {
        QDir d(base);
        if (!d.exists())
            continue;
        const QStringList subs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &s : subs) {
            QVariantMap m;
            m.insert("kind", "folder");
            m.insert("path", d.absoluteFilePath(s));
            m.insert("title", uiText("Geheugenkaart: ", "Memory card: ") + s);
            m.insert("subtitle", d.absoluteFilePath(s));
            out << m;
        }
    }
    return out;
}

QVariantList Library::subfolders(const QString &path) const
{
    QVariantList out;
    QDir d(path);
    const QStringList dirs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable,
                                         QDir::Name | QDir::IgnoreCase);
    for (const QString &s : dirs) {
        QVariantMap m;
        m.insert("kind", "folder");
        m.insert("title", s);
        m.insert("path", d.absoluteFilePath(s));
        m.insert("subtitle", QString());
        out << m;
    }
    return out;
}

QString Library::dataDir() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir;
}

void Library::rescan()
{
    if (m_scanner) {
        m_rescanRequested = true;
        return;
    }
    QHash<QString, Track> cache;
    for (const Track &t : m_tracks)
        cache.insert(t.path, t);
    m_progress = 0;
    m_scanner = new ScanThread(roots(), cache, this);
    connect(m_scanner, SIGNAL(finished()), this, SLOT(onScanFinished()));
    m_scanner->start(QThread::LowPriority);
    emit scanningChanged();
    emit scanProgressChanged();
    QTimer::singleShot(300, this, SLOT(pollProgress()));
}

void Library::pollProgress()
{
    if (!m_scanner)
        return;
    const int p = m_scanner->progress.load();
    if (p != m_progress) {
        m_progress = p;
        emit scanProgressChanged();
    }
    QTimer::singleShot(300, this, SLOT(pollProgress()));
}

void Library::onScanFinished()
{
    ScanThread *s = m_scanner;
    m_scanner = nullptr;
    if (!s)
        return;
    if (!s->isInterruptionRequested()) {
        m_tracks = s->result;
        m_index.clear();
        for (int i = 0; i < m_tracks.size(); ++i)
            m_index.insert(m_tracks.at(i).path, i);
        saveCache();
    }
    s->deleteLater();
    emit scanningChanged();
    emit libraryChanged();
    if (m_rescanRequested) {
        m_rescanRequested = false;
        rescan();
    }
}

// ------------------------------------------------------------ cache/stats

void Library::loadCache()
{
    QFile f(dataDir() + "/library.json");
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonArray arr = QJsonDocument::fromJson(f.readAll()).array();
    m_tracks.clear();
    m_tracks.reserve(arr.size());
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        Track t;
        t.path = o.value("p").toString();
        if (t.path.isEmpty() || !QFile::exists(t.path))
            continue;
        t.title = o.value("t").toString();
        t.artist = o.value("a").toString();
        t.album = o.value("al").toString();
        t.albumArtist = o.value("aa").toString();
        t.genre = o.value("g").toString();
        t.year = o.value("y").toInt();
        t.track = o.value("n").toInt();
        t.disc = o.value("d").toInt();
        t.durationMs = qint64(o.value("ms").toDouble());
        t.mtime = qint64(o.value("mt").toDouble());
        t.size = qint64(o.value("sz").toDouble());
        t.added = qint64(o.value("ad").toDouble());
        t.hasCover = o.value("c").toBool();
        m_index.insert(t.path, m_tracks.size());
        m_tracks.append(t);
    }
}

void Library::saveCache() const
{
    QJsonArray arr;
    for (const Track &t : m_tracks) {
        QJsonObject o;
        o.insert("p", t.path);
        o.insert("t", t.title);
        o.insert("a", t.artist);
        o.insert("al", t.album);
        o.insert("aa", t.albumArtist);
        o.insert("g", t.genre);
        o.insert("y", t.year);
        o.insert("n", t.track);
        o.insert("d", t.disc);
        o.insert("ms", double(t.durationMs));
        o.insert("mt", double(t.mtime));
        o.insert("sz", double(t.size));
        o.insert("ad", double(t.added));
        o.insert("c", t.hasCover);
        arr.append(o);
    }
    QFile f(dataDir() + "/library.json");
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

void Library::loadStats()
{
    QFile f(dataDir() + "/stats.json");
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        m_playCount.insert(it.key(), o.value("n").toInt());
        m_lastPlayed.insert(it.key(), qint64(o.value("l").toDouble()));
    }
}

void Library::saveStats() const
{
    QJsonObject root;
    for (auto it = m_playCount.constBegin(); it != m_playCount.constEnd(); ++it) {
        QJsonObject o;
        o.insert("n", it.value());
        o.insert("l", double(m_lastPlayed.value(it.key())));
        root.insert(it.key(), o);
    }
    QFile f(dataDir() + "/stats.json");
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

void Library::markPlayed(const QString &path)
{
    m_playCount[path] = m_playCount.value(path) + 1;
    m_lastPlayed[path] = QDateTime::currentMSecsSinceEpoch();
    saveStats();
}

// ---------------------------------------------------------------- queries

const Track *Library::find(const QString &path) const
{
    auto it = m_index.constFind(path);
    if (it == m_index.constEnd())
        return nullptr;
    return &m_tracks.at(it.value());
}

QString Library::coverKey(const QString &path) const
{
    const QString key = QString::fromLatin1(path.toUtf8().toHex());
    // Na het ophalen van een hoes een andere naam, anders blijft het oude plaatje staan
    const Track *t = find(path);
    const int rev = t ? CoverFinder::revisionOf(t->albumArtist.isEmpty() ? t->artist : t->albumArtist, t->album) : 0;
    return rev > 0 ? key + '.' + QString::number(rev) : key;
}

QString Library::exportCover(const QString &path) const
{
    if (path.isEmpty())
        return QString();
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/nowplaying";
    if (!QDir().mkpath(dir))
        return QString();
    // Eigen naam per nummer, want het startscherm onthoudt afbeeldingen op naam
    const QString name = QString::fromLatin1(
        QCryptographicHash::hash(coverKey(path).toLatin1(), QCryptographicHash::Md5).toHex()) + ".jpg";
    const QString file = dir + "/" + name;
    const QImage img = CoverProvider::loadCover(path);
    const bool ok = !img.isNull()
        && img.scaled(320, 320, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(file, "JPG", 88);
    // Alleen de huidige hoes bewaren
    const QStringList old = QDir(dir).entryList(QStringList() << "*.jpg", QDir::Files);
    for (const QString &f : old) {
        if (!ok || f != name)
            QFile::remove(dir + "/" + f);
    }
    return ok ? QUrl::fromLocalFile(file).toString() : QString();
}

QString Library::formatTime(qint64 ms) const
{
    if (ms <= 0)
        return QStringLiteral("0:00");
    qint64 s = ms / 1000;
    const qint64 h = s / 3600;
    const qint64 m = (s / 60) % 60;
    s = s % 60;
    if (h > 0)
        return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    return QString("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}

QVariantMap Library::toMap(const Track &t) const
{
    QVariantMap m;
    m.insert("kind", "track");
    m.insert("path", t.path);
    m.insert("title", t.displayTitle());
    m.insert("artist", t.displayArtist());
    m.insert("album", t.displayAlbum());
    m.insert("albumArtist", t.groupArtist());
    m.insert("genre", t.genre.isEmpty() ? unknownGenre() : t.genre);
    m.insert("year", t.year);
    m.insert("track", t.track);
    m.insert("disc", t.disc);
    m.insert("duration", double(t.durationMs));
    m.insert("durationText", t.durationMs > 0 ? formatTime(t.durationMs) : QString());
    m.insert("subtitle", t.displayArtist());
    m.insert("coverKey", coverKey(t.path));
    m.insert("playCount", m_playCount.value(t.path));
    return m;
}

QVariantMap Library::mapForPath(const QString &path) const
{
    if (const Track *t = find(path))
        return toMap(*t);
    // Niet (meer) in de bibliotheek: minimale info, eventueel tags direct lezen
    Track t;
    t.path = path;
    if (QFile::exists(path)) {
        tags::Info info;
        if (tags::read(QFile::encodeName(path).toStdString(), info, nullptr)) {
            t.title = fromStd(info.title);
            t.artist = fromStd(info.artist);
            t.album = fromStd(info.album);
            t.durationMs = info.durationMs;
        }
    }
    QVariantMap m = toMap(t);
    m.insert("missing", !QFile::exists(path));
    return m;
}

QVariantMap Library::trackInfo(const QString &path) const { return mapForPath(path); }

QVariantList Library::tracksForPaths(const QStringList &paths) const
{
    QVariantList out;
    for (const QString &p : paths)
        out << mapForPath(p);
    return out;
}

QVariantList Library::tracksToList(QVector<const Track *> list) const
{
    QVariantList out;
    out.reserve(list.size());
    for (const Track *t : list)
        out << toMap(*t);
    return out;
}

QVariantList Library::artists() const
{
    QHash<QString, QSet<QString> > albumsPer;
    QHash<QString, int> countPer;
    for (const Track &t : m_tracks) {
        const QString a = t.groupArtist();
        albumsPer[a].insert(t.displayAlbum());
        countPer[a] += 1;
    }
    QStringList names = countPer.keys();
    std::sort(names.begin(), names.end(), lessByKey);
    QVariantList out;
    for (const QString &n : names) {
        QVariantMap m;
        m.insert("kind", "artist");
        m.insert("title", n);
        const int albums = albumsPer.value(n).size();
        m.insert("subtitle", albums == 1 ? QStringLiteral("1 album") : QString("%1 albums").arg(albums));
        out << m;
    }
    return out;
}

QVariantList Library::albums(const QString &artist) const
{
    struct Album { QString title; QString artist; int year = 0; int count = 0; QString cover; };
    QHash<QString, Album> map;
    QStringList order;
    for (const Track &t : m_tracks) {
        if (!artist.isEmpty() && t.groupArtist() != artist && t.displayArtist() != artist)
            continue;
        const QString key = t.displayAlbum() + QChar(0x1f) + t.groupArtist();
        if (!map.contains(key)) {
            order << key;
            Album a;
            a.title = t.displayAlbum();
            a.artist = t.groupArtist();
            map.insert(key, a);
        }
        Album &a = map[key];
        a.count += 1;
        if (t.year > 0 && (a.year == 0 || t.year < a.year))
            a.year = t.year;
        if (a.cover.isEmpty() && t.hasCover)
            a.cover = coverKey(t.path);
        if (a.cover.isEmpty() && a.count == 1)
            a.cover = coverKey(t.path); // map-afbeelding (cover.jpg) als terugval
    }
    QList<Album> list;
    for (const QString &k : order)
        list << map.value(k);
    const bool byYear = !artist.isEmpty();
    std::sort(list.begin(), list.end(), [byYear](const Album &a, const Album &b) {
        if (byYear && a.year != b.year)
            return a.year < b.year;
        const int c = QString::localeAwareCompare(sortKey(a.title), sortKey(b.title));
        if (c != 0)
            return c < 0;
        return lessByKey(a.artist, b.artist);
    });
    QVariantList out;
    for (const Album &a : list) {
        QVariantMap m;
        m.insert("kind", "album");
        m.insert("title", a.title);
        m.insert("artist", a.artist);
        m.insert("year", a.year);
        m.insert("count", a.count);
        m.insert("coverKey", a.cover);
        m.insert("subtitle", a.year > 0 ? QString("%1 · %2").arg(a.artist).arg(a.year) : a.artist);
        out << m;
    }
    return out;
}

QVariantList Library::albumsWithoutTagCover() const
{
    struct Album { QString artist; QString album; QString path; bool cover = false; };
    QHash<QString, int> index;
    QVector<Album> list;
    for (const Track &t : m_tracks) {
        const QString artist = t.albumArtist.isEmpty() ? t.artist : t.albumArtist;
        if (artist.trimmed().isEmpty() || t.album.trimmed().isEmpty())
            continue;
        const QString key = t.album + QChar(0x1f) + artist;
        auto it = index.constFind(key);
        if (it == index.constEnd()) {
            it = index.insert(key, list.size());
            Album a;
            a.artist = artist;
            a.album = t.album;
            a.path = t.path;
            list << a;
        }
        if (t.hasCover)
            list[it.value()].cover = true;
    }
    QVariantList out;
    for (const Album &a : list) {
        if (a.cover)
            continue;
        QVariantMap m;
        m.insert("artist", a.artist);
        m.insert("album", a.album);
        m.insert("path", a.path);
        out << m;
    }
    return out;
}

QVariantList Library::genres() const
{
    QHash<QString, int> count;
    for (const Track &t : m_tracks)
        count[t.genre.isEmpty() ? unknownGenre() : t.genre] += 1;
    QStringList names = count.keys();
    std::sort(names.begin(), names.end(), lessByKey);
    QVariantList out;
    for (const QString &n : names) {
        QVariantMap m;
        m.insert("kind", "genre");
        m.insert("title", n);
        const int c = count.value(n);
        m.insert("subtitle", c == 1 ? uiText("1 nummer", "1 song") : uiText("%1 nummers", "%1 songs").arg(c));
        out << m;
    }
    return out;
}

QVariantList Library::tracks(const QString &artist, const QString &album, const QString &genre) const
{
    QVector<const Track *> list;
    for (const Track &t : m_tracks) {
        if (!artist.isEmpty() && t.groupArtist() != artist && t.displayArtist() != artist)
            continue;
        if (!album.isEmpty() && t.displayAlbum() != album)
            continue;
        if (!genre.isEmpty() && (t.genre.isEmpty() ? unknownGenre() : t.genre) != genre)
            continue;
        list << &t;
    }
    if (!album.isEmpty() || !artist.isEmpty()) {
        const bool byAlbum = album.isEmpty();
        std::sort(list.begin(), list.end(), [byAlbum](const Track *a, const Track *b) {
            if (byAlbum && a->displayAlbum() != b->displayAlbum()) {
                if (a->year != b->year && a->year > 0 && b->year > 0)
                    return a->year < b->year;
                return lessByKey(a->displayAlbum(), b->displayAlbum());
            }
            if (a->disc != b->disc)
                return a->disc < b->disc;
            if (a->track != b->track)
                return a->track < b->track;
            return lessByKey(a->displayTitle(), b->displayTitle());
        });
    } else {
        std::sort(list.begin(), list.end(), [](const Track *a, const Track *b) {
            return lessByKey(a->displayTitle(), b->displayTitle());
        });
    }
    return tracksToList(list);
}

QVariantList Library::search(const QString &text) const
{
    const QString q = text.trimmed();
    if (q.isEmpty())
        return QVariantList();
    QVector<const Track *> list;
    for (const Track &t : m_tracks) {
        if (t.displayTitle().contains(q, Qt::CaseInsensitive) || t.artist.contains(q, Qt::CaseInsensitive)
            || t.album.contains(q, Qt::CaseInsensitive) || t.albumArtist.contains(q, Qt::CaseInsensitive)) {
            list << &t;
            if (list.size() >= 300)
                break;
        }
    }
    std::sort(list.begin(), list.end(), [](const Track *a, const Track *b) {
        return lessByKey(a->displayTitle(), b->displayTitle());
    });
    return tracksToList(list);
}

QVariantList Library::recentlyAdded(int limit) const
{
    QVector<const Track *> list;
    for (const Track &t : m_tracks)
        list << &t;
    std::sort(list.begin(), list.end(), [](const Track *a, const Track *b) {
        if (a->added != b->added)
            return a->added > b->added;
        return a->mtime > b->mtime;
    });
    if (list.size() > limit)
        list.resize(limit);
    return tracksToList(list);
}

QVariantList Library::mostPlayed(int limit) const
{
    QVector<const Track *> list;
    for (const Track &t : m_tracks)
        if (m_playCount.value(t.path) > 0)
            list << &t;
    std::sort(list.begin(), list.end(), [this](const Track *a, const Track *b) {
        return m_playCount.value(a->path) > m_playCount.value(b->path);
    });
    if (list.size() > limit)
        list.resize(limit);
    return tracksToList(list);
}

QVariantList Library::recentlyPlayed(int limit) const
{
    QVector<const Track *> list;
    for (const Track &t : m_tracks)
        if (m_lastPlayed.value(t.path) > 0)
            list << &t;
    std::sort(list.begin(), list.end(), [this](const Track *a, const Track *b) {
        return m_lastPlayed.value(a->path) > m_lastPlayed.value(b->path);
    });
    if (list.size() > limit)
        list.resize(limit);
    return tracksToList(list);
}

// ----------------------------------------------------------------- mappen

QVariantList Library::folderRoots() const
{
    QVariantList out;
    for (const QString &r : roots()) {
        QVariantMap m;
        m.insert("kind", "folder");
        m.insert("path", r);
        m.insert("title", folderTitle(r));
        m.insert("subtitle", r);
        out << m;
    }
    return out;
}

QVariantList Library::listFolder(const QString &path) const
{
    QVariantList out;
    QDir d(path);
    const QStringList dirs = d.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QString &s : dirs) {
        QVariantMap m;
        m.insert("kind", "folder");
        m.insert("title", s);
        m.insert("path", d.absoluteFilePath(s));
        m.insert("subtitle", QString());
        out << m;
    }
    const QStringList files = d.entryList(QDir::Files, QDir::Name | QDir::IgnoreCase);
    for (const QString &s : files) {
        const QString p = d.absoluteFilePath(s);
        if (!isAudioFile(p))
            continue;
        QVariantMap m = mapForPath(p);
        m.insert("subtitle", s);
        out << m;
    }
    return out;
}

QStringList Library::audioFilesIn(const QString &folder) const
{
    QStringList out;
    QDirIterator it(folder, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString p = it.next();
        if (isAudioFile(p))
            out << p;
    }
    std::sort(out.begin(), out.end(), [](const QString &a, const QString &b) {
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });
    return out;
}
