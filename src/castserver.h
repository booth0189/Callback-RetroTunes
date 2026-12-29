#ifndef CASTSERVER_H
#define CASTSERVER_H

#include <QHash>
#include <QList>
#include <QSet>
#include <QTcpServer>

class QTcpSocket;

// Klein webserverje waar de Nest het nummer ophaalt. Alleen bestanden die net zijn
// aangeboden zijn te krijgen, onder een willekeurige naam die niet te raden is.
// Luistert alleen zolang er met een speaker verbonden is.
class CastServer : public QObject
{
    Q_OBJECT
public:
    explicit CastServer(QObject *parent = nullptr);

    bool start();
    void stop();
    quint16 port() const { return m_server.serverPort(); }
    // Geeft het pad van de url, zoals "/ab12.../track.m4a"
    QString offer(const QString &file);
    static QString mimeType(const QString &file);
    // Naam van het formaat als een Cast-speaker dat niet kan afspelen, anders leeg
    static QString unsupported(const QString &file);
    // Is dit bestand sinds offer() ook echt opgehaald?
    bool fetched(const QString &path) const { return m_fetched.contains(path); }

private:
    struct Transfer;
    void accept();
    void readRequest(QTcpSocket *s);
    void pump(QTcpSocket *s);

    QTcpServer m_server;
    QHash<QString, QString> m_files;    // url-pad -> bestand
    QList<QString> m_order;
    QSet<QString> m_fetched;
    QHash<QTcpSocket *, Transfer *> m_transfers;
};

#endif
