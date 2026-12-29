#ifndef ALACWAV_H
#define ALACWAV_H

#include <QFile>
#include <QIODevice>
#include <QVector>

// Leest een Apple Lossless-nummer (.m4a) alsof het een WAV-bestand is (16 bits).
// Een Cast-speaker kent Apple Lossless niet, WAV wel. Er wordt pas uitgepakt wat
// er gevraagd wordt, dus het begint meteen en kost geen opslag.
class AlacWav : public QIODevice
{
public:
    explicit AlacWav(const QString &file);

    bool open(OpenMode mode) override;      // false als het geen (stereo of mono) ALAC is
    bool isSequential() const override { return false; }
    qint64 size() const override { return HeaderSize + m_frames * m_channels * 2; }

protected:
    qint64 readData(char *data, qint64 max) override;
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    static const int HeaderSize = 44;

    bool parse(const QByteArray &moov);
    QByteArray header() const;
    bool decode(int packet);

    QFile m_file;
    QVector<quint32> m_sizes;               // per pakket
    QVector<qint64> m_offsets;
    qint64 m_frames = 0;
    int m_frameLength = 0;
    int m_bits = 0;
    int m_channels = 0;
    int m_rate = 0;
    int m_pb = 0, m_mb = 0, m_kb = 0;       // instellingen van de encoder

    int m_current = -1;                     // uitgepakt pakket
    QByteArray m_pcm;
    QVector<qint32> m_mix[2];
};

#endif
