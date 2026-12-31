#ifndef NESTCAST_H
#define NESTCAST_H

#include <QElapsedTimer>
#include <QJsonObject>
#include <QSslSocket>
#include <QTimer>
#include <QVariantMap>

#include "castfinder.h"
#include "castserver.h"

// Muziek afspelen op een Google Nest of andere Cast-speaker.
// De app stuurt opdrachten (Google Cast v2 over TLS); de speaker haalt het
// nummer daarna zelf bij CastServer op. In QML bekend als 'cast'.
class NestCast : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    Q_PROPERTY(bool connected READ connected NOTIFY stateChanged)
    Q_PROPERTY(bool connecting READ connecting NOTIFY stateChanged)
    Q_PROPERTY(QString deviceId READ deviceId NOTIFY stateChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY stateChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(QString path READ path NOTIFY pathChanged)
    Q_PROPERTY(qreal position READ position NOTIFY positionChanged)
    Q_PROPERTY(int volume READ volume NOTIFY volumeChanged)

public:
    explicit NestCast(QObject *parent = nullptr);
    ~NestCast();

    QVariantList devices() const;
    bool searching() const { return m_finder.active(); }
    bool connected() const { return m_state == Ready; }
    bool connecting() const { return m_state == Connecting; }
    QString deviceId() const { return m_state == Off ? QString() : m_device.id; }
    QString deviceName() const { return m_state == Off ? QString() : m_device.name; }
    // Ook waar zolang het nummer nog laadt
    bool playing() const { return m_playing || m_wantPlay; }
    QString path() const { return m_path; }
    qreal position() const;
    int volume() const { return qRound(m_volume * 100); }

    Q_INVOKABLE void search() { m_finder.start(); }
    Q_INVOKABLE void stopSearch() { m_finder.stop(); }
    Q_INVOKABLE void connectTo(const QString &id);
    Q_INVOKABLE void leave();           // stopt ook de muziek op de speaker
    Q_INVOKABLE void load(const QString &path, const QVariantMap &info, const QString &coverUrl, qreal startMs);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stopMedia();
    Q_INVOKABLE void seek(qreal ms);
    Q_INVOKABLE void changeVolume(int percent);

signals:
    void devicesChanged();
    void searchingChanged();
    void stateChanged();
    void playingChanged();
    void pathChanged();
    void positionChanged();
    void volumeChanged();
    void ready();                       // verbonden, klaar om te laden
    void connectFailed();
    void lost(qreal positionMs, bool wasPlaying);
    void finished();                    // nummer helemaal afgespeeld
    void started();                     // er komt echt geluid uit
    // format: formaat dat de speaker niet kent, als dat de reden is.
    // reached: de speaker heeft het bestand wel bij ons opgehaald.
    void loadFailed(const QString &format, bool reached);

private:
    enum State { Off, Connecting, Ready };

    void openSocket();
    void socketGone(const QString &why = QString());
    void followDevice();
    void drop(bool report);
    void readMessages();
    void handle(const QString &from, const QString &ns, const QJsonObject &msg);
    void handleReceiver(const QJsonObject &msg);
    void handleMedia(const QJsonObject &msg);
    void send(const QString &to, const char *ns, QJsonObject msg);
    int request(const QString &to, const char *ns, QJsonObject msg);
    void mediaCommand(const char *type, QJsonObject extra = QJsonObject());
    void setPlaying(bool playing, bool wanted = false);
    void setPosition(qreal ms);
    void setPath(const QString &path);
    void sendLoad(qreal startMs);
    void failLoad();
    void noteState(const QString &state);
    void beat();

    CastFinder m_finder;
    CastServer m_server;
    CastFinder::Device m_device;
    State m_state = Off;
    QSslSocket *m_socket = nullptr;
    QByteArray m_buffer;
    QTimer m_beat;                      // hartslag en bewaken van de verbinding
    QTimer m_tick;                      // positie bijwerken
    QTimer m_giveUp;
    QTimer m_retry;
    QElapsedTimer m_heard;
    int m_retries = 0;
    int m_requestId = 0;

    QString m_session;                  // app op de speaker
    QString m_transport;
    int m_mediaSession = -1;
    int m_loadRequest = 0;              // antwoord op LOAD nog niet binnen
    int m_statusRequest = 0;            // vraag na opnieuw verbinden

    QString m_offered;                  // url-pad van het nummer
    QString m_path;
    QVariantMap m_info;
    QString m_cover;
    bool m_playing = false;
    bool m_wantPlay = false;            // speelt zodra het geladen is
    bool m_heardSong = false;           // dit nummer heeft echt gespeeld
    int m_reloads = 0;
    bool m_askedPause = false;
    bool m_cut = false;                 // verbinding viel weg, nog niet terug
    qreal m_cutPosition = 0;
    qint64 m_cutAt = 0;
    qint64 m_lastBeat = 0;
    int m_relaunches = 0;               // zo vaak is de speler voor dit nummer herstart
    bool m_pauseBack = false;           // pauze zodra de verbinding terug is
    bool m_pauseLoaded = false;         // pauze gevraagd tijdens het laden
    qreal m_position = 0;
    QElapsedTimer m_since;              // sinds m_position gemeten is
    double m_volume = 0;
};

#endif
