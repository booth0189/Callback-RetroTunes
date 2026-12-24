#ifndef PLAYQUEUE_H
#define PLAYQUEUE_H

#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>

class Library;

// De afspeelwachtrij: welke nummers, in welke volgorde, shuffle en herhalen.
// Het daadwerkelijke afspelen gebeurt in QML (QtMultimedia MediaPlayer).
class PlayQueue : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY currentChanged)
    Q_PROPERTY(QUrl currentUrl READ currentUrl NOTIFY currentChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentChanged)
    Q_PROPERTY(int count READ count NOTIFY queueChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(int repeatMode READ repeatMode WRITE setRepeatMode NOTIFY repeatModeChanged)
    Q_PROPERTY(qint64 savedPosition READ savedPosition CONSTANT)

public:
    enum RepeatMode { RepeatOff = 0, RepeatAll = 1, RepeatOne = 2 };
    Q_ENUMS(RepeatMode)

    explicit PlayQueue(Library *library, QObject *parent = nullptr);

    QString currentPath() const;
    QUrl currentUrl() const;
    int currentIndex() const { return m_items.isEmpty() ? -1 : m_pos; }
    int count() const { return m_items.size(); }
    bool shuffle() const { return m_shuffle; }
    int repeatMode() const { return m_repeat; }
    qint64 savedPosition() const { return m_savedPosition; }

    void setShuffle(bool on);
    void setRepeatMode(int mode);

    // Vervangt de wachtrij. startIndex -1 = willekeurig (bij shuffle) of 0.
    Q_INVOKABLE void play(const QStringList &paths, int startIndex = 0, bool shuffle = false);
    Q_INVOKABLE void playNext(const QStringList &paths);
    Q_INVOKABLE void append(const QStringList &paths);
    Q_INVOKABLE bool next(bool automatic = false);
    Q_INVOKABLE bool previous();
    Q_INVOKABLE void jumpTo(int index);
    Q_INVOKABLE void removeAt(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void cycleRepeat();
    Q_INVOKABLE QVariantList items() const;
    Q_INVOKABLE QStringList paths() const { return m_items; }
    Q_INVOKABLE void savePosition(qint64 ms);

signals:
    void currentChanged();
    void queueChanged();
    void shuffleChanged();
    void repeatModeChanged();

private:
    void shuffleItems(int keepIndex);
    void save();
    void load();

    Library *m_library;
    QStringList m_items;     // afspeelvolgorde
    QStringList m_original;  // volgorde zonder shuffle
    int m_pos = 0;
    bool m_shuffle = false;
    int m_repeat = RepeatOff;
    qint64 m_savedPosition = 0;
};

#endif
