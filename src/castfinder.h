#ifndef CASTFINDER_H
#define CASTFINDER_H

#include <QHash>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>
#include <QVariantList>

// Zoekt Google Cast-speakers op de wifi (mDNS, _googlecast._tcp).
// De vraag gaat van een gewone poort uit, dan antwoorden ze rechtstreeks aan ons.
class CastFinder : public QObject
{
    Q_OBJECT
public:
    struct Device {
        QString id, name, model, host;
        quint16 port = 0;
    };

    explicit CastFinder(QObject *parent = nullptr);

    void start();
    void stop();
    bool active() const { return m_timer.isActive(); }
    const QList<Device> &devices() const { return m_devices; }

    static QList<Device> parse(const QByteArray &packet, const QString &sender);

signals:
    void devicesChanged();
    void activeChanged();

private:
    void ask();
    void read();

    QList<QUdpSocket *> m_sockets;
    QTimer m_timer;
    int m_rounds = 0;
    QList<Device> m_devices;
};

#endif
