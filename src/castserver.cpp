#include "castserver.h"
#include "alacwav.h"

#include <QFile>
#include <QFileInfo>
#include <QScopedPointer>
#include <QTcpSocket>
#include <QTimer>
#include <QtEndian>

namespace {
// Apple Lossless gaat er als WAV uit, de rest zoals het is
bool isAlac(const QString &file)
{
    return QFileInfo(file).suffix().toLower().startsWith(QLatin1String("m")) && AlacWav(file).open(QIODevice::ReadOnly);
}

const int MaxFiles = 6;             // nummer + hoes van de laatste drie
const int MaxRequest = 16 * 1024;
const int MaxConnections = 12;
const qint64 Chunk = 64 * 1024;
const qint64 MaxQueued = 256 * 1024;
}

struct CastServer::Transfer
{
    QByteArray request;
    QScopedPointer<QIODevice> file;
    qint64 left = 0;
    bool answered = false;
};

CastServer::CastServer(QObject *parent)
    : QObject(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, &CastServer::accept);
}

bool CastServer::start()
{
    // Poort boven 1024: die laat de firewall van Sailfish door
    return m_server.isListening() || m_server.listen(QHostAddress::AnyIPv4);
}

void CastServer::stop()
{
    m_server.close();
    const QList<QTcpSocket *> open = m_transfers.keys();
    for (QTcpSocket *s : open)
        s->abort();
    m_files.clear();
    m_fetched.clear();
    m_order.clear();
}

QString CastServer::offer(const QString &file)
{
    QFile random(QStringLiteral("/dev/urandom"));
    if (file.isEmpty() || !QFileInfo(file).isFile()
        || !random.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
        return QString();
    const QByteArray raw = random.read(16);
    if (raw.size() != 16)
        return QString();
    const QByteArray token = raw.toHex();
    const QString path = QStringLiteral("/%1/track.%2").arg(QString::fromLatin1(token), isAlac(file) ? QStringLiteral("wav") : QFileInfo(file).suffix().toLower());
    m_files.insert(path, file);
    m_order.append(path);
    while (m_order.size() > MaxFiles) {
        const QString old = m_order.takeFirst();
        m_files.remove(old);
        m_fetched.remove(old);
    }
    return path;
}

QString CastServer::mimeType(const QString &file)
{
    const QString ext = QFileInfo(file).suffix().toLower();
    if (ext == "mp3")
        return QStringLiteral("audio/mpeg");
    if (ext == "m4a" || ext == "m4b" || ext == "mp4")
        return QStringLiteral("audio/mp4");
    if (ext == "aac")
        return QStringLiteral("audio/aac");
    if (ext == "flac")
        return QStringLiteral("audio/flac");
    if (ext == "ogg" || ext == "oga" || ext == "opus")
        return QStringLiteral("audio/ogg");
    if (ext == "wav")
        return QStringLiteral("audio/wav");
    if (ext == "jpg" || ext == "jpeg")
        return QStringLiteral("image/jpeg");
    return QStringLiteral("application/octet-stream");
}

QString CastServer::unsupported(const QString &file)
{
    const QString ext = QFileInfo(file).suffix().toLower();
    if (ext == "wma" || ext == "ape" || ext == "wv" || ext == "aif" || ext == "aiff" || ext == "mka")
        return ext.toUpper();
    if (ext != "m4a" && ext != "m4b" && ext != "mp4")
        return QString();

    // In een m4a kan van alles zitten: het formaat staat in moov/.../stsd
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    qint64 pos = 0;
    while (f.seek(pos)) {
        const QByteArray head = f.read(16);
        if (head.size() < 8)
            break;
        const uchar *p = reinterpret_cast<const uchar *>(head.constData());
        qint64 size = qFromBigEndian<quint32>(p);
        if (size == 1 && head.size() == 16)
            size = qint64(qFromBigEndian<quint64>(p + 8));
        if (size < 8)
            break;
        if (head.mid(4, 4) == "moov") {
            f.seek(pos);
            const QByteArray moov = f.read(qMin<qint64>(size, 16 * 1024 * 1024));
            for (int at = moov.indexOf("stsd"); at >= 0; at = moov.indexOf("stsd", at + 4)) {
                const QByteArray codec = moov.mid(at + 16, 4);
                if (codec == "alac" && !isAlac(file))
                    return QStringLiteral("Apple Lossless");
                if (codec == "drms")
                    return QStringLiteral("DRM");
                if (codec == "ac-3" || codec == "ec-3")
                    return QStringLiteral("Dolby");
                if (codec == "mp4a" || codec == "alac")
                    break;
            }
            break;
        }
        pos += size;
    }
    return QString();
}

void CastServer::accept()
{
    while (QTcpSocket *s = m_server.nextPendingConnection()) {
        if (m_transfers.size() >= MaxConnections) {
            s->abort();
            s->deleteLater();
            continue;
        }
        m_transfers.insert(s, new Transfer);
        connect(s, &QTcpSocket::readyRead, this, [this, s]() { readRequest(s); });
        connect(s, &QTcpSocket::bytesWritten, this, [this, s]() { pump(s); });
        connect(s, &QTcpSocket::disconnected, this, [this, s]() {
            delete m_transfers.take(s);
            s->deleteLater();
        });
        // Wie verbindt maar niets vraagt, gaat er weer uit
        QTimer::singleShot(10000, s, [this, s]() {
            Transfer *t = m_transfers.value(s);
            if (t && !t->answered)
                s->abort();
        });
    }
}

void CastServer::readRequest(QTcpSocket *s)
{
    Transfer *t = m_transfers.value(s);
    if (!t)
        return;
    const QByteArray data = s->readAll();
    if (t->answered)
        return;
    t->request += data;
    const int end = t->request.indexOf("\r\n\r\n");
    if (end < 0) {
        if (t->request.size() > MaxRequest)
            s->abort();
        return;
    }
    t->answered = true;

    const QList<QByteArray> lines = t->request.left(end).split('\n');
    const QList<QByteArray> first = lines.first().trimmed().split(' ');
    const QByteArray method = first.value(0);
    const QString path = QString::fromLatin1(first.value(1));
    QByteArray range;
    for (const QByteArray &line : lines) {
        if (line.toLower().startsWith("range:"))
            range = line.mid(6).trimmed().toLower();
    }

    QByteArray status = "200 OK";
    QByteArray headers = "Access-Control-Allow-Origin: *\r\nConnection: close\r\n";
    const QString name = m_files.value(path);
    if (!name.isEmpty()) {
        if (path.endsWith(QLatin1String(".wav")) && !name.endsWith(QLatin1String(".wav"), Qt::CaseInsensitive))
            t->file.reset(new AlacWav(name));
        else
            t->file.reset(new QFile(name));
    }
    if (method == "OPTIONS") {
        status = "204 No Content";
        headers += "Access-Control-Allow-Headers: Range\r\nAccess-Control-Allow-Methods: GET, HEAD\r\n";
    } else if (method != "GET" && method != "HEAD") {
        status = "405 Method Not Allowed";
        headers += "Content-Length: 0\r\n";
    } else if (!t->file || !t->file->open(QIODevice::ReadOnly)) {
        status = "404 Not Found";
        headers += "Content-Length: 0\r\n";
    } else {
        const qint64 size = t->file->size();
        qint64 from = 0;
        qint64 to = size - 1;
        bool bad = false;
        if (range.startsWith("bytes=") && !range.contains(',')) {
            const QByteArray spec = range.mid(6);
            const int dash = spec.indexOf('-');
            const QByteArray a = spec.left(dash).trimmed();
            const QByteArray b = spec.mid(dash + 1).trimmed();
            bool okA = true, okB = true;
            if (dash < 0) {
                bad = true;
            } else if (a.isEmpty()) {
                from = qMax<qint64>(0, size - b.toLongLong(&okB));
            } else {
                from = a.toLongLong(&okA);
                if (!b.isEmpty())
                    to = qMin(to, b.toLongLong(&okB));
            }
            bad = bad || !okA || !okB || from < 0 || from > to;
            if (!bad) {
                status = "206 Partial Content";
                headers += "Content-Range: bytes " + QByteArray::number(from) + '-' + QByteArray::number(to)
                        + '/' + QByteArray::number(size) + "\r\n";
            }
        }
        if (bad) {
            status = "416 Range Not Satisfiable";
            headers += "Content-Range: bytes */" + QByteArray::number(size) + "\r\nContent-Length: 0\r\n";
        } else {
            headers += "Accept-Ranges: bytes\r\nContent-Type: " + mimeType(path).toLatin1()
                    + "\r\nContent-Length: " + QByteArray::number(to - from + 1) + "\r\n";
            if (method == "GET") {
                m_fetched.insert(path);
                t->file->seek(from);
                t->left = to - from + 1;
            }
        }
    }
    s->write("HTTP/1.1 " + status + "\r\n" + headers + "\r\n");
    pump(s);
}

void CastServer::pump(QTcpSocket *s)
{
    Transfer *t = m_transfers.value(s);
    if (!t || !t->answered)
        return;
    while (t->left > 0 && s->bytesToWrite() < MaxQueued) {
        const QByteArray data = t->file->read(qMin(Chunk, t->left));
        if (data.isEmpty()) {       // geheugenkaart eruit of bestand korter geworden
            s->abort();
            return;
        }
        t->left -= data.size();
        s->write(data);
    }
    if (t->left == 0 && s->bytesToWrite() == 0)
        s->disconnectFromHost();
}
