#include "castfinder.h"

#include <QNetworkInterface>

#include <algorithm>

namespace {

const int Rounds = 8;           // 8 x 1 s zoeken
const int TypeA = 1, TypePtr = 12, TypeTxt = 16, TypeSrv = 33;

int u16(const QByteArray &d, int p)
{
    return p >= 0 && p + 2 <= d.size() ? (quint8(d[p]) << 8 | quint8(d[p + 1])) : -1;
}

// Naam met verwijzingen (RFC 1035 4.1.4). Zet pos achter de naam; false bij onzin.
bool readName(const QByteArray &d, int &pos, QByteArray &name)
{
    int p = pos;
    int after = -1;
    name.clear();
    for (int guard = 0; guard < 64; ++guard) {
        if (p < 0 || p >= d.size())
            return false;
        const int len = quint8(d[p]);
        if (len == 0) {
            pos = after >= 0 ? after : p + 1;
            return true;
        }
        if ((len & 0xc0) == 0xc0) {
            const int target = u16(d, p);
            if (target < 0)
                return false;
            if (after < 0)
                after = p + 2;
            p = target & 0x3fff;
            continue;
        }
        if (len > 63 || p + 1 + len > d.size())
            return false;
        name += d.mid(p + 1, len) + '.';
        p += 1 + len;
    }
    return false;
}

}

CastFinder::CastFinder(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &CastFinder::ask);
}

void CastFinder::start()
{
    const bool was = active();
    m_rounds = 0;
    qDeleteAll(m_sockets);
    m_sockets.clear();
    // Op elke verbinding vragen: naast wifi kan ook mobiel internet aanstaan
    for (const QNetworkInterface &nic : QNetworkInterface::allInterfaces()) {
        const QNetworkInterface::InterfaceFlags f = nic.flags();
        if (!(f & QNetworkInterface::IsUp) || !(f & QNetworkInterface::CanMulticast)
            || (f & QNetworkInterface::IsLoopBack) || (f & QNetworkInterface::IsPointToPoint))
            continue;
        for (const QNetworkAddressEntry &e : nic.addressEntries()) {
            if (e.ip().protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            QUdpSocket *s = new QUdpSocket(this);
            if (!s->bind(e.ip(), 0)) {
                delete s;
                continue;
            }
            s->setMulticastInterface(nic);
            connect(s, &QUdpSocket::readyRead, this, &CastFinder::read);
            m_sockets.append(s);
            break;
        }
    }
    m_timer.start();
    if (!was)
        emit activeChanged();
    ask();
}

void CastFinder::stop()
{
    if (!active())
        return;
    m_timer.stop();
    // Kan vanuit read() komen, dus niet meteen verwijderen
    for (QUdpSocket *s : m_sockets)
        s->deleteLater();
    m_sockets.clear();
    emit activeChanged();
}

void CastFinder::ask()
{
    if (m_rounds++ >= Rounds) {
        stop();
        return;
    }
    // Eén vraag: PTR _googlecast._tcp.local, antwoord graag rechtstreeks (hoogste bit)
    static const char query[] = "\0\0\0\0\0\1\0\0\0\0\0\0\x0b_googlecast\x04_tcp\x05local\0\0\x0c\x80\x01";
    for (QUdpSocket *s : m_sockets)
        s->writeDatagram(query, sizeof query - 1, QHostAddress(QStringLiteral("224.0.0.251")), 5353);
}

void CastFinder::read()
{
    QUdpSocket *s = qobject_cast<QUdpSocket *>(sender());
    if (!s)
        return;
    bool changed = false;
    while (s->hasPendingDatagrams()) {
        QByteArray packet(int(qMax<qint64>(0, s->pendingDatagramSize())), 0);
        QHostAddress from;
        if (s->readDatagram(packet.data(), packet.size(), &from) < 0)
            break;
        for (const Device &d : parse(packet, from.toString())) {
            int i = 0;
            while (i < m_devices.size() && m_devices[i].id != d.id)
                ++i;
            if (i == m_devices.size()) {
                m_devices.append(d);
            } else {
                Device &old = m_devices[i];
                if (old.host == d.host && old.port == d.port && old.name == d.name)
                    continue;
                old = d;
            }
            changed = true;
        }
    }
    if (changed) {
        std::sort(m_devices.begin(), m_devices.end(), [](const Device &a, const Device &b) {
            return QString::localeAwareCompare(a.name, b.name) < 0;
        });
        emit devicesChanged();
    }
}

QList<CastFinder::Device> CastFinder::parse(const QByteArray &d, const QString &sender)
{
    QList<Device> out;
    if (d.size() < 12 || !(quint8(d[2]) & 0x80))
        return out;
    int pos = 12;
    QByteArray name;
    for (int i = u16(d, 4); i > 0; --i) {
        if (!readName(d, pos, name))
            return out;
        pos += 4;
    }

    struct Service { QByteArray target; int port = 0; QHash<QByteArray, QByteArray> txt; };
    QHash<QByteArray, Service> services;
    QHash<QByteArray, QString> addresses;
    for (int i = u16(d, 6) + u16(d, 8) + u16(d, 10); i > 0; --i) {
        if (!readName(d, pos, name))
            break;
        const int type = u16(d, pos);
        const int len = u16(d, pos + 8);
        pos += 10;
        if (len < 0 || pos + len > d.size())
            break;
        if (type == TypeA && len == 4) {
            addresses.insert(name.toLower(), QString("%1.%2.%3.%4").arg(quint8(d[pos])).arg(quint8(d[pos + 1]))
                             .arg(quint8(d[pos + 2])).arg(quint8(d[pos + 3])));
        } else if (name.toLower().endsWith("._googlecast._tcp.local.")) {
            Service &s = services[name];
            if (type == TypeSrv && len > 6) {
                int p = pos + 6;
                s.port = u16(d, pos + 4);
                readName(d, p, s.target);
            } else if (type == TypeTxt) {
                for (int p = pos; p < pos + len;) {
                    const int n = qMin(int(quint8(d[p])), pos + len - p - 1);
                    const QByteArray pair = d.mid(p + 1, n);
                    const int eq = pair.indexOf('=');
                    if (eq > 0)
                        s.txt.insert(pair.left(eq), pair.mid(eq + 1));
                    p += n + 1;
                }
            }
        }
        pos += len;
    }

    for (auto it = services.constBegin(); it != services.constEnd(); ++it) {
        const Service &s = it.value();
        // ca = wat het apparaat kan; bit 2 is geluid weergeven
        if (s.port <= 0 || (s.txt.contains("ca") && !(s.txt.value("ca").toInt() & 4)))
            continue;
        Device dev;
        dev.id = QString::fromUtf8(s.txt.value("id", it.key()));
        dev.name = QString::fromUtf8(s.txt.value("fn"));
        if (dev.name.isEmpty())
            dev.name = QString::fromUtf8(it.key().left(it.key().indexOf('.')));
        dev.model = QString::fromUtf8(s.txt.value("md"));
        dev.host = addresses.value(s.target.toLower(), sender);
        dev.port = quint16(s.port);
        out.append(dev);
    }
    return out;
}
