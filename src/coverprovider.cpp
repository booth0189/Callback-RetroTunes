#include "coverprovider.h"
#include "coverfinder.h"
#include "tagreader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>

CoverProvider::CoverProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
    m_cache.setMaxCost(24 * 1024); // ~24 MB (kosten in KB)
}

QImage CoverProvider::loadCover(const QString &path)
{
    tags::Info info;
    tags::Picture pic;
    if (tags::read(QFile::encodeName(path).toStdString(), info, &pic) && !pic.data.empty()) {
        QImage img = QImage::fromData(pic.data.data(), int(pic.data.size()));
        if (!img.isNull())
            return img;
    }
    // Terugval: afbeelding in dezelfde map
    const QDir dir = QFileInfo(path).absoluteDir();
    const QStringList names = QStringList() << "cover.jpg" << "cover.png" << "folder.jpg" << "folder.png"
                                            << "front.jpg" << "front.png" << "album.jpg" << "albumart.jpg";
    const QStringList entries = dir.entryList(QStringList() << "*.jpg" << "*.jpeg" << "*.png", QDir::Files);
    for (const QString &n : names) {
        for (const QString &e : entries) {
            if (e.compare(n, Qt::CaseInsensitive) == 0) {
                QImage img(dir.absoluteFilePath(e));
                if (!img.isNull())
                    return img;
            }
        }
    }
    for (const QString &e : entries) {
        if (e.startsWith("AlbumArt", Qt::CaseInsensitive)) {
            QImage img(dir.absoluteFilePath(e));
            if (!img.isNull())
                return img;
        }
    }
    // Terugval: hoes die de app zelf van internet heeft gehaald
    const std::string &artist = info.albumArtist.empty() ? info.artist : info.albumArtist;
    const QString file = CoverFinder::fileFor(QString::fromStdString(artist), QString::fromStdString(info.album));
    return file.isEmpty() || !QFile::exists(file) ? QImage() : QImage(file);
}

QImage CoverProvider::retroize(const QImage &src, const QColor &tint, int pixels)
{
    static const int bayer[4][4] = { {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5} };
    const int levels = 4;
    QImage small = src.scaled(pixels, pixels, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation)
                       .convertToFormat(QImage::Format_RGB32);
    // Midden uitsnijden tot een vierkant
    if (small.width() != small.height()) {
        const int s = qMin(small.width(), small.height());
        small = small.copy((small.width() - s) / 2, (small.height() - s) / 2, s, s);
    }
    QImage out(small.size(), QImage::Format_RGB32);
    const int tr = tint.red(), tg = tint.green(), tb = tint.blue();
    for (int y = 0; y < small.height(); ++y) {
        const QRgb *in = reinterpret_cast<const QRgb *>(small.constScanLine(y));
        QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < small.width(); ++x) {
            const double lum = (0.299 * qRed(in[x]) + 0.587 * qGreen(in[x]) + 0.114 * qBlue(in[x])) / 255.0;
            const double d = (bayer[y & 3][x & 3] + 0.5) / 16.0 - 0.5;
            int level = int(lum * (levels - 1) + d + 0.5);
            level = qBound(0, level, levels - 1);
            const double f = 0.12 + 0.88 * double(level) / (levels - 1);
            o[x] = qRgb(int(tr * f), int(tg * f), int(tb * f));
        }
    }
    return out;
}

QImage CoverProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const int slash = id.indexOf('/');
    if (slash < 0)
        return QImage();
    const QString mode = id.left(slash);
    // <hex-pad> of <hex-pad>.<versie>, zie Library::coverKey
    const QString item = id.mid(slash + 1);
    const QString path = QString::fromUtf8(QByteArray::fromHex(item.section('.', 0, 0).toLatin1()));
    const int target = qMax(requestedSize.width(), requestedSize.height()) > 0
                           ? qMax(requestedSize.width(), requestedSize.height())
                           : 512;
    const QString key = QString("%1|%2|%3").arg(mode).arg(target).arg(item);

    {
        QMutexLocker lock(&m_mutex);
        if (QImage *cached = m_cache.object(key)) {
            if (size)
                *size = cached->size();
            return *cached;
        }
    }

    QImage img = loadCover(path);
    if (img.isNull())
        return QImage();

    if (mode != QLatin1String("n")) {
        QColor tint(QStringLiteral("#") + mode);
        if (!tint.isValid())
            tint = QColor(255, 176, 0);
        img = retroize(img, tint, 72);
        img = img.scaled(target, target, Qt::KeepAspectRatio, Qt::FastTransformation);
    } else {
        img = img.scaled(target, target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    {
        QMutexLocker lock(&m_mutex);
        m_cache.insert(key, new QImage(img), qMax(1, img.byteCount() / 1024));
    }
    if (size)
        *size = img.size();
    return img;
}
