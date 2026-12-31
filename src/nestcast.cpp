#include "nestcast.h"

#include "eventlog.h"

#include <QDateTime>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSslConfiguration>
#include <QUrl>
#include <QtEndian>

namespace {

const char NsConnection[] = "urn:x-cast:com.google.cast.tp.connection";
const char NsHeartbeat[] = "urn:x-cast:com.google.cast.tp.heartbeat";
const char NsReceiver[] = "urn:x-cast:com.google.cast.receiver";
const char NsMedia[] = "urn:x-cast:com.google.cast.media";
const char PlayerApp[] = "CC1AD845";    // standaardspeler van Google Cast
const char Sender[] = "sender-0";
const char Receiver[] = "receiver-0";
const quint32 MaxMessage = 256 * 1024;  // de speaker stuurt hooguit 64 kB

// CastMessage is protobuf met zeven velden; dat past makkelijk zonder bibliotheek
void putVarint(QByteArray &out, quint32 v)
{
    while (v >= 0x80) {
        out += char(v | 0x80);
        v >>= 7;
    }
    out += char(v);
}

void putString(QByteArray &out, int field, const QByteArray &value)
{
    out += char(field << 3 | 2);
    putVarint(out, quint32(value.size()));
    out += value;
}

bool getVarint(const QByteArray &d, int &pos, quint64 &v)
{
    v = 0;
    for (int shift = 0; shift < 64 && pos < d.size(); shift += 7) {
        const quint8 b = quint8(d[pos++]);
        v |= quint64(b & 0x7f) << shift;
        if (!(b & 0x80))
            return true;
    }
    return false;
}

bool decode(const QByteArray &d, QString &from, QString &ns, QByteArray &text)
{
    int pos = 0;
    while (pos < d.size()) {
        quint64 key, v;
        if (!getVarint(d, pos, key) || !getVarint(d, pos, v))
            return false;
        if ((key & 7) == 0)
            continue;
        if ((key & 7) != 2 || v > quint64(d.size() - pos))
            return false;
        const QByteArray value = d.mid(pos, int(v));
        pos += int(v);
        switch (key >> 3) {
        case 2: from = QString::fromUtf8(value); break;
        case 4: ns = QString::fromUtf8(value); break;
        case 6: text = value; break;
        }
    }
    return true;
}

}

NestCast::NestCast(QObject *parent)
    : QObject(parent)
{
    connect(&m_finder, &CastFinder::devicesChanged, this, &NestCast::devicesChanged);
    connect(&m_finder, &CastFinder::devicesChanged, this, &NestCast::followDevice);
    connect(&m_finder, &CastFinder::activeChanged, this, &NestCast::searchingChanged);
    m_beat.setInterval(5000);
    connect(&m_beat, &QTimer::timeout, this, &NestCast::beat);
    m_tick.setInterval(500);
    connect(&m_tick, &QTimer::timeout, this, &NestCast::positionChanged);
    m_giveUp.setSingleShot(true);
    connect(&m_giveUp, &QTimer::timeout, this, [this]() {
        if (m_state == Ready)
            EventLog::note("lost", QStringLiteral("180 s"));
        drop(true);
    });
    m_retry.setSingleShot(true);
    m_retry.setInterval(2000);
    connect(&m_retry, &QTimer::timeout, this, &NestCast::openSocket);
}

NestCast::~NestCast()
{
    leave();
}

QVariantList NestCast::devices() const
{
    QVariantList list;
    for (const CastFinder::Device &d : m_finder.devices()) {
        QVariantMap m;
        m["id"] = d.id;
        m["name"] = d.name;
        m["model"] = d.model;
        list.append(m);
    }
    return list;
}

qreal NestCast::position() const
{
    return m_position + (m_playing && m_since.isValid() ? m_since.elapsed() : 0);
}

void NestCast::setPosition(qreal ms)
{
    m_position = ms;
    m_since.start();
    emit positionChanged();
}

void NestCast::setPlaying(bool playing, bool wanted)
{
    const bool was = this->playing();
    if (playing != m_playing) {
        m_position = position();
        m_since.start();
        m_playing = playing;
        if (playing)
            m_tick.start();
        else
            m_tick.stop();
    }
    m_wantPlay = wanted;
    if (was != this->playing())
        emit playingChanged();
}

void NestCast::setPath(const QString &path)
{
    if (path == m_path)
        return;
    m_path = path;
    emit pathChanged();
}

// ---------------------------------------------------------------- verbinding

void NestCast::connectTo(const QString &id)
{
    for (const CastFinder::Device &d : m_finder.devices()) {
        if (d.id != id)
            continue;
        if (m_state != Off && m_device.id == id)
            return;
        leave();
        if (!m_server.start()) {
            emit connectFailed();
            return;
        }
        m_device = d;
        m_state = Connecting;
        m_retries = 0;
        emit stateChanged();
        m_giveUp.start(12000);
        openSocket();
        return;
    }
    emit connectFailed();
}

void NestCast::openSocket()
{
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->abort();
        m_socket->deleteLater();
    }
    m_buffer.clear();
    m_socket = new QSslSocket(this);
    // Een Cast-speaker heeft een zelfgemaakt certificaat, daar valt niets aan na te kijken
    QSslConfiguration conf = m_socket->sslConfiguration();
    conf.setPeerVerifyMode(QSslSocket::VerifyNone);
    conf.setCaCertificates(QList<QSslCertificate>());
    m_socket->setSslConfiguration(conf);
    connect(m_socket, &QSslSocket::encrypted, this, [this]() {
        m_heard.start();
        m_lastBeat = QDateTime::currentMSecsSinceEpoch();
        m_beat.start();
        QJsonObject hello;
        hello["type"] = QStringLiteral("CONNECT");
        send(Receiver, NsConnection, hello);
        QJsonObject msg;
        if (m_session.isEmpty()) {
            msg["type"] = QStringLiteral("LAUNCH");
            msg["appId"] = QString::fromLatin1(PlayerApp);
        } else {                        // even weg geweest: kijken of onze speler er nog is
            msg["type"] = QStringLiteral("GET_STATUS");
        }
        request(Receiver, NsReceiver, msg);
    });
    connect(m_socket, &QSslSocket::readyRead, this, &NestCast::readMessages);
    connect(m_socket, &QSslSocket::disconnected, this, [this]() { socketGone(); });
    connect(m_socket, static_cast<void (QAbstractSocket::*)(QAbstractSocket::SocketError)>(&QAbstractSocket::error),
            this, [this](QAbstractSocket::SocketError) {
        qWarning("Cast: %s", qPrintable(m_socket->errorString()));
        socketGone();
    });
    m_socket->connectToHostEncrypted(m_device.host, m_device.port);
}

// De speaker kan na een herstart op een ander adres zitten
void NestCast::followDevice()
{
    if (m_state == Off)
        return;
    for (const CastFinder::Device &d : m_finder.devices()) {
        if (d.id == m_device.id) {
            m_device.host = d.host;
            m_device.port = d.port;
        }
    }
}

void NestCast::socketGone(const QString &why)
{
    m_beat.stop();
    if (m_state == Off || m_retry.isActive())
        return;
    m_transport.clear();
    if (m_state == Ready && !m_cut) {
        m_cut = true;
        // Viel het stil, dan weten we het alleen zeker tot het laatste levensteken
        const qint64 silent = !why.isEmpty() && m_heard.isValid() ? m_heard.elapsed() : 0;
        m_cutPosition = qMax<qreal>(0, position() - (m_playing ? silent : 0));
        m_cutAt = QDateTime::currentMSecsSinceEpoch();
        EventLog::note("socket", !why.isEmpty() ? why : m_socket ? m_socket->errorString() : QString());
    }
    if (m_state == Ready && !m_giveUp.isActive())
        m_giveUp.start(180000);
    // Wifi-storing: de speaker speelt door uit zijn buffer, dus opnieuw proberen
    ++m_retries;
    if (m_state == Ready && m_retries % 10 == 5)
        m_finder.start();
    if (m_retries > (m_state == Ready ? 90 : 15))
        QTimer::singleShot(0, this, [this]() { if (m_state != Off) drop(true); });
    else
        m_retry.start();
}

void NestCast::leave()
{
    if (m_state == Off)
        return;
    if (m_socket && m_socket->isEncrypted() && !m_session.isEmpty()) {
        QJsonObject msg;
        msg["type"] = QStringLiteral("STOP");
        msg["sessionId"] = m_session;
        request(Receiver, NsReceiver, msg);
        m_socket->flush();
        m_socket->waitForBytesWritten(300);
    }
    if (m_state == Ready)
        EventLog::note("leave");
    drop(false);
}

void NestCast::drop(bool report)
{
    const State was = m_state;
    const qreal pos = position();
    const bool played = playing();
    m_state = Off;
    m_beat.stop();
    m_retry.stop();
    m_giveUp.stop();
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->disconnectFromHost();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_server.stop();
    m_session.clear();
    m_transport.clear();
    m_mediaSession = -1;
    m_loadRequest = 0;
    m_statusRequest = 0;
    m_pauseLoaded = false;
    m_cut = false;
    m_pauseBack = false;
    setPlaying(false);
    setPath(QString());
    if (was == Off)
        return;
    emit stateChanged();
    if (report) {
        if (was == Connecting)
            EventLog::note("connectfail");
        if (was == Connecting)
            emit connectFailed();
        else
            emit lost(pos, played);
    }
}

void NestCast::beat()
{
    // De klok liep door maar wij niet: de telefoon heeft geslapen
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastBeat > 12000)
        EventLog::note("slept", QString::number((now - m_lastBeat) / 1000) + QStringLiteral(" s"));
    m_lastBeat = now;
    if (m_heard.isValid() && m_heard.elapsed() > 16000) {
        if (m_socket) {
            m_socket->disconnect(this);
            m_socket->abort();
        }
        socketGone(QStringLiteral("16 s"));
        return;
    }
    QJsonObject ping;
    ping["type"] = QStringLiteral("PING");
    send(Receiver, NsHeartbeat, ping);
}

// ---------------------------------------------------------------- berichten

void NestCast::send(const QString &to, const char *ns, QJsonObject msg)
{
    if (!m_socket || !m_socket->isEncrypted())
        return;
    QByteArray body("\x08\x00", 2);     // protocolversie 0
    putString(body, 2, Sender);
    putString(body, 3, to.toUtf8());
    putString(body, 4, ns);
    body.append("\x28\x00", 2);         // inhoud is tekst
    putString(body, 6, QJsonDocument(msg).toJson(QJsonDocument::Compact));
    uchar size[4];
    qToBigEndian(quint32(body.size()), size);
    m_socket->write(reinterpret_cast<const char *>(size), 4);
    m_socket->write(body);
}

int NestCast::request(const QString &to, const char *ns, QJsonObject msg)
{
    msg["requestId"] = ++m_requestId;
    send(to, ns, msg);
    return m_requestId;
}

void NestCast::readMessages()
{
    m_heard.start();
    m_buffer += m_socket->readAll();
    while (m_socket && m_buffer.size() >= 4) {
        const quint32 size = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(m_buffer.constData()));
        if (size > MaxMessage) {
            m_socket->abort();
            return;
        }
        if (quint32(m_buffer.size()) < size + 4)
            return;
        const QByteArray body = m_buffer.mid(4, int(size));
        m_buffer.remove(0, int(size) + 4);
        QString from, ns;
        QByteArray text;
        if (decode(body, from, ns, text))
            handle(from, ns, QJsonDocument::fromJson(text).object());
    }
}

void NestCast::handle(const QString &from, const QString &ns, const QJsonObject &msg)
{
    const QString type = msg["type"].toString();
    if (ns == NsHeartbeat) {
        if (type == "PING") {
            QJsonObject pong;
            pong["type"] = QStringLiteral("PONG");
            send(from, NsHeartbeat, pong);
        }
    } else if (ns == NsConnection) {
        if (type == "CLOSE" && !m_transport.isEmpty() && from == m_transport) {
            EventLog::note("lost", QStringLiteral("CLOSE"));
            drop(true);
        }
    } else if (ns == NsReceiver) {
        if (type == "RECEIVER_STATUS")
            handleReceiver(msg["status"].toObject());
        else if (type == "LAUNCH_ERROR") {
            if (m_state == Ready)
                EventLog::note("lost", QStringLiteral("LAUNCH"));
            drop(true);
        }
    } else if (ns == NsMedia && from == m_transport) {
        handleMedia(msg);
    }
}

void NestCast::handleReceiver(const QJsonObject &status)
{
    const QJsonObject volume = status["volume"].toObject();
    if (volume.contains("level") && !qFuzzyCompare(1 + m_volume, 1 + volume["level"].toDouble())) {
        m_volume = volume["level"].toDouble();
        emit volumeChanged();
    }

    QJsonObject app;
    const QJsonArray apps = status["applications"].toArray();
    for (const QJsonValue &v : apps) {
        if (v.toObject()["appId"].toString() == PlayerApp)
            app = v.toObject();
    }
    const QString session = app["sessionId"].toString();
    // Verbinding viel weg en onze speler is daarna verdwenen (speaker herstart of vastgelopen):
    // opnieuw starten. Niet als iemand anders de speaker nu gebruikt of er bewust gestopt is.
    const bool unused = apps.isEmpty() || (apps.size() == 1 && apps.first().toObject()["isIdleScreen"].toBool());
    if (!m_session.isEmpty() && session.isEmpty() && unused && m_cut && playing() && m_relaunches < 3) {
        ++m_relaunches;
        EventLog::note("relaunch", QString::number(m_relaunches));
        m_session.clear();
        m_mediaSession = -1;
        m_statusRequest = 0;
        setPlaying(false, true);
        setPosition(m_cutPosition);
        m_loadRequest = -1;             // gaat mee zodra de speler er weer is
        QJsonObject msg;
        msg["type"] = QStringLiteral("LAUNCH");
        msg["appId"] = QString::fromLatin1(PlayerApp);
        request(Receiver, NsReceiver, msg);
        return;
    }
    if (!m_session.isEmpty() && session != m_session) {
        const QString other = apps.isEmpty() ? QString() : apps.first().toObject()["displayName"].toString();
        EventLog::note("lost", other.isEmpty() ? QStringLiteral("STOP") : other);
        drop(true);                     // gestopt, of iemand anders gebruikt de speaker
        return;
    }
    if (session.isEmpty() || !m_transport.isEmpty())
        return;

    m_session = session;
    m_transport = app["transportId"].toString();
    QJsonObject hello;
    hello["type"] = QStringLiteral("CONNECT");
    send(m_transport, NsConnection, hello);
    m_retries = 0;
    m_giveUp.stop();
    if (m_cut)
        EventLog::note("back", QString::number((QDateTime::currentMSecsSinceEpoch() - m_cutAt) / 1000) + QStringLiteral(" s"));
    m_cut = false;
    if (m_state == Connecting) {
        EventLog::note("connected");
        m_state = Ready;
        emit stateChanged();
        emit ready();
    } else if (m_loadRequest) {         // nummer was nog onderweg toen de wifi wegviel
        sendLoad(m_position);
    } else {
        QJsonObject ask;
        ask["type"] = QStringLiteral("GET_STATUS");
        m_statusRequest = request(m_transport, NsMedia, ask);
    }
}

void NestCast::handleMedia(const QJsonObject &msg)
{
    const QString type = msg["type"].toString();
    const int answer = msg["requestId"].toInt();
    if (type == "LOAD_FAILED" || type == "INVALID_REQUEST" || type == "LOAD_CANCELLED") {
        if (answer && answer == m_loadRequest) {
            m_loadRequest = 0;
            setPlaying(false);
            failLoad();
        }
        return;
    }
    if (type != "MEDIA_STATUS")
        return;

    const QJsonArray list = msg["status"].toArray();
    if (list.isEmpty()) {
        // Terug na een storing en er speelt niets meer: het nummer is intussen afgelopen
        if (answer && answer == m_statusRequest) {
            m_statusRequest = 0;
            m_mediaSession = -1;
            const bool was = playing();
            setPlaying(false, was);
            if (was) {
                setPosition(0);
                emit finished();
            }
        }
        return;
    }
    const QJsonObject st = list.first().toObject();
    const int id = st["mediaSessionId"].toInt(-1);
    if (m_pauseBack && answer && answer == m_statusRequest && id == m_mediaSession) {
        m_pauseBack = false;            // pauze gevraagd terwijl de verbinding weg was
        m_statusRequest = 0;
        if (st["playerState"].toString() != "PAUSED") {
            m_askedPause = true;
            mediaCommand("PAUSE");
            return;
        }
    }
    if (answer && answer == m_loadRequest) {
        m_loadRequest = 0;
        m_mediaSession = id;
        if (m_pauseLoaded)
            mediaCommand("PAUSE");
        m_pauseLoaded = false;
    }
    // Meldingen over het vorige nummer overslaan
    if (m_loadRequest || id != m_mediaSession)
        return;

    const QString state = st["playerState"].toString();
    if (state == "IDLE") {
        const QString reason = st["idleReason"].toString();
        if (reason.isEmpty())
            return;                     // net begonnen met laden
        m_mediaSession = -1;
        if (reason == "FINISHED") {
            setPlaying(false, true);    // het volgende nummer komt er meteen achteraan
            setPosition(0);
            emit finished();
        } else if (reason == "ERROR" && m_heardSong && playing() && m_reloads < 3) {
            // Halverwege een storing: verder waar het was, niet door naar het volgende nummer
            ++m_reloads;
            const qreal at = position();
            EventLog::note("resume", QString::number(m_reloads));
            setPlaying(false, true);
            setPosition(at);
            sendLoad(at);
        } else {
            if (playing())
                EventLog::note("idle", reason);
            setPlaying(false);
            if (reason == "ERROR")
                failLoad();
        }
        return;
    }
    if (st.contains("currentTime"))
        setPosition(st["currentTime"].toDouble() * 1000);
    noteState(state);
    if (state == "PLAYING" || state == "PAUSED") {
        const bool begins = state == "PLAYING" && !m_playing;
        setPlaying(state == "PLAYING");
        if (begins) {
            m_heardSong = true;
            emit started();
        }
    } else if (state == "BUFFERING") {
        // Positie staat stil tijdens het laden; blijft tellen als "bezig met spelen"
        setPlaying(false, !m_pauseLoaded);
    }
}

// ---------------------------------------------------------------- bediening

void NestCast::load(const QString &path, const QVariantMap &info, const QString &coverUrl, qreal startMs)
{
    if (m_state != Ready)
        return;
    m_info = info;
    m_cover = QUrl(coverUrl).toLocalFile();
    m_heardSong = false;
    m_reloads = 0;
    m_relaunches = 0;
    m_pauseBack = false;
    setPlaying(false);
    setPath(path);
    setPosition(startMs);
    sendLoad(startMs);
}

void NestCast::sendLoad(qreal startMs)
{
    m_mediaSession = -1;
    m_pauseLoaded = false;
    setPlaying(false, true);
    if (m_transport.isEmpty()) {        // verbinding is even weg; gaat mee zodra hij terug is
        m_loadRequest = -1;
        return;
    }
    const QString base = QStringLiteral("http://%1:%2").arg(m_socket->localAddress().toString()).arg(m_server.port());
    const QString track = CastServer::unsupported(m_path).isEmpty() ? m_server.offer(m_path) : QString();
    m_offered = track;
    if (track.isEmpty()) {
        m_loadRequest = 0;
        setPlaying(false);
        QTimer::singleShot(0, this, &NestCast::failLoad);
        return;
    }
    QJsonObject meta;
    meta["metadataType"] = 3;
    meta["title"] = m_info.value("title").toString();
    meta["artist"] = m_info.value("artist").toString();
    meta["albumName"] = m_info.value("album").toString();
    const QString cover = m_server.offer(m_cover);
    if (!cover.isEmpty()) {
        QJsonObject image;
        image["url"] = base + cover;
        meta["images"] = QJsonArray() << image;
    }
    QJsonObject media;
    media["contentId"] = base + track;
    media["contentType"] = CastServer::mimeType(track);
    media["streamType"] = QStringLiteral("BUFFERED");
    media["metadata"] = meta;
    QJsonObject msg;
    msg["type"] = QStringLiteral("LOAD");
    msg["media"] = media;
    msg["autoplay"] = true;
    msg["currentTime"] = startMs / 1000.0;
    msg["sessionId"] = m_session;
    m_loadRequest = request(m_transport, NsMedia, msg);
}

void NestCast::failLoad()
{
    const QString format = CastServer::unsupported(m_path);
    const bool reached = m_server.fetched(m_offered);
    qWarning("Cast: load failed, format %s, fetched %d", qPrintable(format), int(reached));
    EventLog::note("loadfail", format.isEmpty() ? (reached ? QString() : QStringLiteral("HTTP")) : format);
    emit loadFailed(format, reached);
}

// Alleen voor het logboek: wat de speaker uit zichzelf doet
void NestCast::noteState(const QString &state)
{
    if (state == "PAUSED") {
        if (m_playing && !m_askedPause)
            EventLog::note("speakerpause");
        m_askedPause = false;
    } else if (state == "BUFFERING" && m_playing) {
        EventLog::note("buffering");
    }
}

void NestCast::mediaCommand(const char *type, QJsonObject extra)
{
    if (m_mediaSession < 0 || m_transport.isEmpty())
        return;
    extra["type"] = QString::fromLatin1(type);
    extra["mediaSessionId"] = m_mediaSession;
    request(m_transport, NsMedia, extra);
}

void NestCast::play()
{
    if (m_state != Ready || m_path.isEmpty())
        return;
    if (m_loadRequest) {
        m_pauseLoaded = false;
        setPlaying(false, true);
        return;
    }
    if (m_transport.isEmpty() && m_mediaSession >= 0) {
        m_pauseBack = false;
        setPlaying(false, true);
        return;
    }
    if (m_mediaSession < 0)             // op de speaker gestopt: opnieuw aanbieden
        sendLoad(m_position);
    else {
        m_askedPause = false;
        mediaCommand("PLAY");
    }
}

void NestCast::pause()
{
    if (m_loadRequest) {
        m_pauseLoaded = true;
        setPlaying(false);
    } else if (m_mediaSession < 0) {
        setPlaying(false);
    } else if (m_transport.isEmpty()) { // verbinding is even weg
        m_pauseBack = true;
        setPlaying(false);
    } else {
        m_askedPause = true;
        mediaCommand("PAUSE");
    }
}

void NestCast::stopMedia()
{
    mediaCommand("STOP");
    m_mediaSession = -1;
    m_loadRequest = 0;
    setPlaying(false);
    setPosition(0);
    setPath(QString());
}

void NestCast::seek(qreal ms)
{
    if (m_mediaSession < 0) {
        setPosition(ms);
        return;
    }
    QJsonObject extra;
    extra["currentTime"] = ms / 1000.0;
    mediaCommand("SEEK", extra);
    setPosition(ms);
}

void NestCast::changeVolume(int percent)
{
    if (m_state != Ready)
        return;
    m_volume = qBound(0.0, m_volume + percent / 100.0, 1.0);
    emit volumeChanged();
    QJsonObject volume;
    volume["level"] = m_volume;
    QJsonObject msg;
    msg["type"] = QStringLiteral("SET_VOLUME");
    msg["volume"] = volume;
    request(Receiver, NsReceiver, msg);
}
