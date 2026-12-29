#include "coverfinder.h"
#include "coverprovider.h"
#include "library.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrlQuery>
#include <algorithm>

namespace {

const int SearchGapMs = 1200;
const int RetryGapMs = 5000;
const int TimeoutMs = 25000;
const int MaxTries = 3;
// Een gratis dienst is soms overbelast (503): steeds langer wachten, samen ruim twee minuten
const int BusyGapsMs[] = { 3000, 6000, 12000, 20000, 30000, 30000, 30000 };
const int BusyTries = int(sizeof(BusyGapsMs) / sizeof(BusyGapsMs[0]));
const int MaxHops = 6;
const qint64 MaxBytes = 6 * 1024 * 1024;

QHash<QString, int> s_revisions; // alleen vanaf de hoofdthread

QString albumKey(const QString &artist, const QString &album)
{
    const QString text = artist.trimmed().toLower() + QChar(0x1f) + album.trimmed().toLower();
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Md5).toHex());
}

// Tekst tussen aanhalingstekens in een zoekvraag
QString quoted(QString s)
{
    s.replace('\\', QLatin1String("\\\\")).replace('"', QLatin1String("\\\""));
    return '"' + s + '"';
}

bool allowedHost(const QString &host)
{
    return host == QLatin1String("coverartarchive.org") || host == QLatin1String("archive.org")
        || host.endsWith(QLatin1String(".archive.org"));
}

} // namespace

CoverFinder::CoverFinder(Library *library, QObject *parent)
    : QObject(parent), m_library(library)
{
    m_wait.setSingleShot(true);
}

// ------------------------------------------------------------ bestanden

QString CoverFinder::fileFor(const QString &artist, const QString &album)
{
    if (artist.trimmed().isEmpty() || album.trimmed().isEmpty())
        return QString();
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/covers/") + albumKey(artist, album) + QStringLiteral(".jpg");
}

int CoverFinder::revisionOf(const QString &artist, const QString &album)
{
    return s_revisions.isEmpty() ? 0 : s_revisions.value(albumKey(artist, album));
}

bool CoverFinder::lacksCover(const QString &path)
{
    return CoverProvider::loadCover(path).isNull();
}

bool CoverFinder::canSearch(const QString &path) const
{
    const Track *t = m_library->find(path);
    return t && !fileFor(t->albumArtist.isEmpty() ? t->artist : t->albumArtist, t->album).isEmpty()
        && lacksCover(path);
}

bool CoverFinder::fetched(const QString &artist, const QString &album) const
{
    const QString file = fileFor(artist, album);
    return !file.isEmpty() && QFile::exists(file);
}

void CoverFinder::remove(const QString &artist, const QString &album)
{
    const QString file = fileFor(artist, album);
    if (!file.isEmpty() && QFile::remove(file))
        changed(artist, album);
}

void CoverFinder::changed(const QString &artist, const QString &album)
{
    s_revisions[albumKey(artist, album)] += 1;
    ++m_revision;
    emit coversChanged();
}

// ------------------------------------------------------------ titels

// "Album (Deluxe Edition) [Disc 2]" -> "Album"; "(Live)" blijft staan
QString CoverFinder::cleanTitle(const QString &title)
{
    static const QRegularExpression extra(
        QStringLiteral("\\s*[\\(\\[][^\\)\\]]*\\b(deluxe|remaster(ed)?|edition|expanded|anniversary|bonus|explicit|version|reissue|(cd|dis[ck])\\s*\\d+)\\b[^\\)\\]]*[\\)\\]]"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression disc(QStringLiteral("[\\s,:-]+(cd|dis[ck])\\s*\\d+\\s*$"),
                                         QRegularExpression::CaseInsensitiveOption);
    QString s = title;
    s.remove(extra);
    s.remove(disc);
    s = s.simplified();
    return s.isEmpty() ? title.simplified() : s;
}

// Alleen letters en cijfers, zonder accenten, voor het vergelijken
QString CoverFinder::plain(const QString &text)
{
    QString s = text.toLower();
    s.replace('&', QLatin1String(" and "));
    if (s.startsWith(QLatin1String("the ")))
        s = s.mid(4);
    QString out;
    for (const QChar c : s.normalized(QString::NormalizationForm_KD))
        if (c.isLetterOrNumber())
            out += c;
    return out;
}

// ------------------------------------------------------------ zoeken

void CoverFinder::searchMissing()
{
    QVector<Job> jobs;
    const QVariantList albums = m_library->albumsWithoutTagCover();
    for (const QVariant &v : albums) {
        const QVariantMap m = v.toMap();
        const Job j = { m.value("artist").toString(), m.value("album").toString(), m.value("path").toString() };
        // Ook geen cover.jpg in de map, en niet al opgehaald
        if (lacksCover(j.path))
            jobs << j;
    }
    begin(jobs);
}

void CoverFinder::searchAlbum(const QString &path)
{
    if (const Track *t = m_library->find(path))
        begin(QVector<Job>() << Job{ t->albumArtist.isEmpty() ? t->artist : t->albumArtist, t->album, path });
}

void CoverFinder::begin(const QVector<Job> &jobs)
{
    if (m_busy)
        return;
    m_jobs = jobs;
    m_total = jobs.size();
    m_done = m_found = m_searched = 0;
    m_busy = true;
    emit progressChanged();
    // Niet meteen klaar melden terwijl de aanroeper nog bezig is
    m_wait.disconnect();
    connect(&m_wait, &QTimer::timeout, this, &CoverFinder::next);
    m_wait.start(0);
}

void CoverFinder::stop()
{
    if (m_busy)
        end(QStringLiteral("stopped"));
}

void CoverFinder::end(const QString &error)
{
    m_wait.stop();
    m_jobs.clear();
    if (QNetworkReply *r = m_reply) {
        m_reply = nullptr;
        r->disconnect(this);
        r->abort();
        r->deleteLater();
    }
    m_busy = false;
    m_waiting = false;
    emit progressChanged();
    emit finished(m_found, m_searched, error);
}

void CoverFinder::next()
{
    if (m_jobs.isEmpty()) {
        end(QString());
        return;
    }
    m_job = m_jobs.takeFirst();
    m_ids.clear();
    m_tries = 0;
    search();
}

void CoverFinder::albumDone()
{
    ++m_done;
    ++m_searched;
    emit progressChanged();
    m_wait.disconnect();
    connect(&m_wait, &QTimer::timeout, this, &CoverFinder::next);
    m_wait.start(m_jobs.isEmpty() ? 0 : SearchGapMs);
}

void CoverFinder::retry(QNetworkReply *reply, bool image)
{
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool busy = status >= 500 || status == 429;
    if (m_tries >= (busy ? BusyTries : MaxTries)) {
        end(busy ? QStringLiteral("busy") : QStringLiteral("network"));
        return;
    }
    const int gap = busy ? BusyGapsMs[m_tries] : RetryGapMs;
    ++m_tries;
    m_waiting = busy;
    emit progressChanged();
    m_wait.disconnect();
    if (image)
        connect(&m_wait, &QTimer::timeout, this, &CoverFinder::fetchImage);
    else
        connect(&m_wait, &QTimer::timeout, this, &CoverFinder::search);
    m_wait.start(gap);
}

QNetworkReply *CoverFinder::request(const QUrl &url)
{
    QNetworkRequest req(url);
    // MusicBrainz vraagt om de naam van de app en een contactadres; niets over de gebruiker
    req.setRawHeader("User-Agent", "RetroTunes/" APP_VERSION " ( https://github.com/booth0189/Callback-RetroTunes )");
    QNetworkReply *reply = m_net.get(req);
    m_reply = reply;
    QTimer *timeout = new QTimer(reply);
    timeout->setSingleShot(true);
    connect(timeout, &QTimer::timeout, reply, &QNetworkReply::abort);
    timeout->start(TimeoutMs);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got, qint64) {
        if (got > MaxBytes)
            reply->abort();
    });
    return reply;
}

void CoverFinder::search()
{
    QUrl url(QStringLiteral("https://musicbrainz.org/ws/2/release-group/"));
    QUrlQuery q;
    const QString text = QStringLiteral("releasegroup:") + quoted(cleanTitle(m_job.album))
                       + QStringLiteral(" AND artist:") + quoted(m_job.artist.simplified());
    // Zelf coderen: QUrlQuery laat een + staan, en dat leest de server als spatie
    q.addQueryItem(QStringLiteral("query"), QString::fromLatin1(QUrl::toPercentEncoding(text)));
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("10"));
    q.addQueryItem(QStringLiteral("fmt"), QStringLiteral("json"));
    url.setQuery(q);
    QNetworkReply *reply = request(url);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { gotSearch(reply); });
}

void CoverFinder::gotSearch(QNetworkReply *reply)
{
    m_reply = nullptr;
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
        retry(reply, false);
        return;
    }
    if (m_waiting) {
        m_waiting = false;
        emit progressChanged();
    }
    const QString title = plain(cleanTitle(m_job.album));
    const QString artist = plain(m_job.artist);
    QStringList albums, others;
    const QJsonArray groups = QJsonDocument::fromJson(reply->readAll()).object()
                                  .value(QStringLiteral("release-groups")).toArray();
    for (const QJsonValue &v : groups) {
        const QJsonObject g = v.toObject();
        // Liever geen hoes dan een verkeerde: titel en artiest moeten kloppen
        if (plain(cleanTitle(g.value(QStringLiteral("title")).toString())) != title)
            continue;
        QString joined;
        bool sameArtist = false;
        for (const QJsonValue &c : g.value(QStringLiteral("artist-credit")).toArray()) {
            const QJsonObject credit = c.toObject();
            const QString name = credit.value(QStringLiteral("name")).toString();
            const QString real = credit.value(QStringLiteral("artist")).toObject().value(QStringLiteral("name")).toString();
            sameArtist = sameArtist || plain(name) == artist || plain(real) == artist;
            joined += name + credit.value(QStringLiteral("joinphrase")).toString();
        }
        if (!sameArtist && plain(joined) != artist)
            continue;
        const QString id = g.value(QStringLiteral("id")).toString();
        if (id.isEmpty())
            continue;
        if (g.value(QStringLiteral("primary-type")).toString() == QLatin1String("Album"))
            albums << id;
        else
            others << id;
    }
    m_ids = (albums + others).mid(0, 3);
    m_tries = 0;
    fetchImage();
}

void CoverFinder::fetchImage()
{
    if (m_ids.isEmpty()) {
        albumDone();
        return;
    }
    get(QUrl(QStringLiteral("https://coverartarchive.org/release-group/%1/front-500").arg(m_ids.first())), 0);
}

void CoverFinder::get(const QUrl &url, int hops)
{
    QNetworkReply *reply = request(url);
    connect(reply, &QNetworkReply::finished, this, [this, reply, hops]() { gotImage(reply, hops); });
}

void CoverFinder::gotImage(QNetworkReply *reply, int hops)
{
    m_reply = nullptr;
    reply->deleteLater();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QUrl to = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
    if (!to.isEmpty()) {
        QUrl url = reply->url().resolved(to);
        url.setScheme(QStringLiteral("https"));
        if (hops < MaxHops && allowedHost(url.host())) {
            get(url, hops + 1);
            return;
        }
    } else if (status == 404 || status == 400) {
        // Dit album heeft daar geen plaatje: het volgende proberen
    } else if (reply->error() != QNetworkReply::NoError) {
        retry(reply, true);
        return;
    } else {
        const QImage img = QImage::fromData(reply->readAll());
        const QString file = fileFor(m_job.artist, m_job.album);
        if (!img.isNull() && !file.isEmpty()) {
            QDir().mkpath(QFileInfo(file).absolutePath());
            // Eerst onder een andere naam, zodat er nooit een half plaatje staat
            const QString part = file + QStringLiteral(".part");
            QFile::remove(part);
            if (img.convertToFormat(QImage::Format_RGB32).save(part, "JPG", 90)
                && (!QFile::exists(file) || QFile::remove(file)) && QFile::rename(part, file)) {
                ++m_found;
                changed(m_job.artist, m_job.album);
                albumDone();
                return;
            }
        }
    }
    m_ids.removeFirst();
    m_tries = 0;
    fetchImage();
}
