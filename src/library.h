#ifndef LIBRARY_H
#define LIBRARY_H

#include <QObject>
#include <QHash>
#include <QStringList>
#include <QThread>
#include <QVariantList>
#include <QVector>
#include <QAtomicInt>
#include <QMutex>

// Kiest de Nederlandse of Engelse tekst, afhankelijk van de taal van de app
QString uiText(const char *nl, const char *en);

struct Track {
    QString path;
    QString title;
    QString artist;
    QString album;
    QString albumArtist;
    QString genre;
    int year = 0;
    int track = 0;
    int disc = 0;
    qint64 durationMs = 0;
    qint64 mtime = 0;
    qint64 size = 0;
    qint64 added = 0;   // eerste keer gezien (ms sinds epoch)
    bool hasCover = false;

    QString displayTitle() const;
    QString displayArtist() const;
    QString displayAlbum() const;
    QString groupArtist() const; // albumartiest, anders artiest
};

class ScanThread : public QThread
{
    Q_OBJECT
public:
    ScanThread(const QStringList &roots, const QHash<QString, Track> &cache, QObject *parent = nullptr);
    QVector<Track> result;
    QAtomicInt progress;
protected:
    void run() override;
private:
    QStringList m_roots;
    QHash<QString, Track> m_cache;
};

class Library : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int scanProgress READ scanProgress NOTIFY scanProgressChanged)
    Q_PROPERTY(int trackCount READ trackCount NOTIFY libraryChanged)
    Q_PROPERTY(QStringList roots READ roots NOTIFY rootsChanged)
    Q_PROPERTY(bool english READ english WRITE setEnglish NOTIFY englishChanged)
    Q_PROPERTY(bool customFolders READ customFolders NOTIFY rootsChanged)

public:
    explicit Library(QObject *parent = nullptr);
    ~Library();

    static QStringList audioExtensions();
    static bool isAudioFile(const QString &path);

    bool scanning() const { return m_scanner != nullptr; }
    int scanProgress() const { return m_progress; }
    int trackCount() const { return m_tracks.size(); }
    QStringList roots() const;
    bool customFolders() const { return m_customFolders; }

    bool english() const;
    void setEnglish(bool english);

    // Muziekmappen. Zolang er niets is aangepast: Muziek, Downloads en geheugenkaart.
    // Verwijderen haalt een map alleen uit de app, nooit van de telefoon.
    Q_INVOKABLE QVariantList musicFolders() const;
    Q_INVOKABLE QString coveringFolder(const QString &path) const; // map in de lijst waar path al in zit
    Q_INVOKABLE bool addMusicFolder(const QString &path);
    Q_INVOKABLE void removeMusicFolder(const QString &path);
    Q_INVOKABLE void resetMusicFolders();
    Q_INVOKABLE QVariantList pickerRoots() const;
    Q_INVOKABLE QVariantList subfolders(const QString &path) const;

    // Interne toegang voor andere C++-klassen
    const Track *find(const QString &path) const;
    QVariantMap toMap(const Track &t) const;
    QVariantMap mapForPath(const QString &path) const;


    // Bladeren
    Q_INVOKABLE QVariantList artists() const;
    Q_INVOKABLE QVariantList albums(const QString &artist = QString()) const;
    QVariantList albumsWithoutTagCover() const; // artist, album, path
    Q_INVOKABLE QVariantList genres() const;
    Q_INVOKABLE QVariantList tracks(const QString &artist = QString(), const QString &album = QString(),
                                    const QString &genre = QString()) const;
    Q_INVOKABLE QVariantList search(const QString &text) const;
    Q_INVOKABLE QVariantMap trackInfo(const QString &path) const;
    Q_INVOKABLE QVariantList tracksForPaths(const QStringList &paths) const;

    // Mappen
    Q_INVOKABLE QVariantList folderRoots() const;
    Q_INVOKABLE QVariantList listFolder(const QString &path) const;
    Q_INVOKABLE QStringList audioFilesIn(const QString &folder) const; // recursief, gesorteerd

    // Slimme lijsten
    Q_INVOKABLE QVariantList recentlyAdded(int limit = 100) const;
    Q_INVOKABLE QVariantList mostPlayed(int limit = 25) const;
    Q_INVOKABLE QVariantList recentlyPlayed(int limit = 25) const;
    Q_INVOKABLE void markPlayed(const QString &path);

    Q_INVOKABLE QString coverKey(const QString &path) const;
    // Zet de hoes als los bestand klaar voor vergrendel- en buitenscherm; geeft een file-url
    Q_INVOKABLE QString exportCover(const QString &path) const;
    Q_INVOKABLE QString formatTime(qint64 ms) const;

public slots:
    void rescan();

signals:
    void scanningChanged();
    void scanProgressChanged();
    void libraryChanged();
    void rootsChanged();
    void englishChanged();

private slots:
    void onScanFinished();
    void pollProgress();

private:
    void loadCache();
    void saveCache() const;
    void loadStats();
    void saveStats() const;
    void loadSettings();
    void saveSettings() const;
    QString dataDir() const;
    static QStringList defaultFolders();
    static QStringList mediaBases();
    QString folderTitle(const QString &path) const;
    void setFolders(bool custom, const QStringList &folders);
    QVariantList tracksToList(QVector<const Track *> list) const;

    QVector<Track> m_tracks;
    QHash<QString, int> m_index;
    QHash<QString, int> m_playCount;
    QHash<QString, qint64> m_lastPlayed;
    bool m_customFolders = false;
    QStringList m_musicFolders;
    ScanThread *m_scanner = nullptr;
    int m_progress = 0;
    bool m_rescanRequested = false;
};

#endif
