#ifndef COVERPROVIDER_H
#define COVERPROVIDER_H

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>

// Levert albumhoezen aan QML via "image://cover/<modus>/<hex-pad>".
// <modus> is "n" (normaal) of een kleur zoals "ffb000": dan wordt de hoes
// omgezet naar een geditherde, gepixelde afbeelding in die kleur (retro-LCD).
class CoverProvider : public QQuickImageProvider
{
public:
    CoverProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

    static QImage loadCover(const QString &path);
    static QImage retroize(const QImage &src, const QColor &tint, int pixels);

private:
    QMutex m_mutex;
    QCache<QString, QImage> m_cache;
};

#endif
