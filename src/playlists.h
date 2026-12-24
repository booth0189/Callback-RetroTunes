#ifndef PLAYLISTS_H
#define PLAYLISTS_H

#include <QObject>
#include <QStringList>
#include <QVariantList>

class Library;

// Playlists worden opgeslagen als .m3u8-bestanden in ~/Music/Playlists,
// zodat ook andere spelers (en je computer) ze kunnen lezen.
class Playlists : public QObject
{
    Q_OBJECT
public:
    explicit Playlists(Library *library, QObject *parent = nullptr);

    Q_INVOKABLE QVariantList list() const;
    Q_INVOKABLE QStringList names() const;
    Q_INVOKABLE QStringList paths(const QString &name) const;
    Q_INVOKABLE QVariantList tracks(const QString &name) const;
    Q_INVOKABLE bool exists(const QString &name) const;

    Q_INVOKABLE bool create(const QString &name);
    Q_INVOKABLE bool rename(const QString &oldName, const QString &newName);
    Q_INVOKABLE bool remove(const QString &name);
    Q_INVOKABLE int addTracks(const QString &name, const QStringList &paths);
    Q_INVOKABLE bool removeAt(const QString &name, int index);
    Q_INVOKABLE bool move(const QString &name, int from, int to);

    QString directory() const;
    static QStringList parseM3u(const QString &file);

signals:
    void changed();

private:
    QString fileFor(const QString &name) const;
    QString newFileFor(const QString &name) const;
    bool write(const QString &name, const QStringList &paths);
    static QString sanitize(const QString &name);

    Library *m_library;
};

#endif
