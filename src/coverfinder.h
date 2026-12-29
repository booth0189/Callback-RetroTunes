#ifndef COVERFINDER_H
#define COVERFINDER_H

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVector>

class Library;
class QNetworkReply;

// Zoekt albumhoezen die missen op internet: het album bij MusicBrainz, het
// plaatje bij de Cover Art Archive. Gebeurt alleen als de gebruiker erom vraagt.
// Er gaan alleen artiest en albumtitel naar buiten. De hoezen staan in de eigen
// map van de app; muziekbestanden en muziekmappen blijven onveranderd.
class CoverFinder : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY progressChanged)
    Q_PROPERTY(int done READ done NOTIFY progressChanged)
    Q_PROPERTY(int total READ total NOTIFY progressChanged)
    Q_PROPERTY(int found READ found NOTIFY progressChanged)
    Q_PROPERTY(bool waiting READ waiting NOTIFY progressChanged)
    Q_PROPERTY(int revision READ revision NOTIFY coversChanged)

public:
    explicit CoverFinder(Library *library, QObject *parent = nullptr);

    bool busy() const { return m_busy; }
    bool waiting() const { return m_waiting; }
    int done() const { return m_done; }
    int total() const { return m_total; }
    int found() const { return m_found; }
    int revision() const { return m_revision; }

    Q_INVOKABLE void searchMissing();
    Q_INVOKABLE void searchAlbum(const QString &path); // album van dit nummer
    Q_INVOKABLE void stop();
    // Mist dit nummer een hoes, en zijn artiest en album bekend?
    Q_INVOKABLE bool canSearch(const QString &path) const;
    Q_INVOKABLE bool fetched(const QString &artist, const QString &album) const;
    Q_INVOKABLE void remove(const QString &artist, const QString &album);

    // Bestand van een opgehaalde hoes (hoeft niet te bestaan); leeg zonder artiest of album
    static QString fileFor(const QString &artist, const QString &album);
    // Verandert zodra de hoes van dit album deze keer is opgehaald of verwijderd
    static int revisionOf(const QString &artist, const QString &album);

    // Hulpfuncties voor het vergelijken van titels
    static QString cleanTitle(const QString &title);
    static QString plain(const QString &text);

signals:
    void progressChanged();
    void coversChanged();
    // error: "", "network", "busy" (dienst overbelast) of "stopped"
    void finished(int found, int searched, const QString &error);

private slots:
    void next();

private:
    static bool lacksCover(const QString &path);
    struct Job { QString artist; QString album; QString path; };
    void begin(const QVector<Job> &jobs);
    void search();
    void gotSearch(QNetworkReply *reply);
    void fetchImage();
    void get(const QUrl &url, int hops);
    void gotImage(QNetworkReply *reply, int hops);
    void retry(QNetworkReply *reply, bool image);
    void albumDone();
    void end(const QString &error);
    QNetworkReply *request(const QUrl &url);
    void changed(const QString &artist, const QString &album);

    Library *m_library;
    QNetworkAccessManager m_net;
    QNetworkReply *m_reply = nullptr;
    QTimer m_wait;      // MusicBrainz: hooguit een vraag per seconde
    QVector<Job> m_jobs;
    Job m_job;
    QStringList m_ids;  // gevonden albums, beste eerst
    int m_tries = 0;
    bool m_waiting = false; // de dienst is druk, zo weer proberen
    bool m_busy = false;
    int m_done = 0;
    int m_total = 0;
    int m_found = 0;
    int m_searched = 0;
    int m_revision = 0;
};

#endif
