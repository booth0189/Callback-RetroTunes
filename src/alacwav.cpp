#include "alacwav.h"

#include <QtEndian>

#include <cstring>

namespace {

quint32 u32(const QByteArray &d, int p)
{
    return p >= 0 && p + 4 <= d.size() ? qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(d.constData() + p)) : 0;
}

// Inhoud van de eerste doos met deze naam, zonder kop
QByteArray box(const QByteArray &d, const char *name)
{
    int pos = 0;
    while (pos + 8 <= d.size()) {
        const quint32 n = u32(d, pos);
        if (n < 8 || n > quint32(d.size() - pos))
            break;
        if (d.mid(pos + 4, 4) == name)
            return d.mid(pos + 8, int(n) - 8);
        pos += int(n);
    }
    return QByteArray();
}

class Bits
{
public:
    explicit Bits(const QByteArray &d) : m_d(d), m_end(qint64(d.size()) * 8) {}

    quint32 get(int n)
    {
        quint32 v = 0;
        while (n > 0) {
            const int offset = int(m_pos & 7);
            const int take = qMin(n, 8 - offset);
            const quint32 byte = m_pos < m_end ? quint8(m_d.at(int(m_pos >> 3))) : 0;
            v = v << take | ((byte >> (8 - offset - take)) & ((1u << take) - 1));
            m_pos += take;
            n -= take;
        }
        return v;
    }
    qint32 getSigned(int n)
    {
        const quint32 v = get(n);
        return n >= 32 ? qint32(v) : qint32(v << (32 - n)) >> (32 - n);
    }
    void skip(qint64 n) { m_pos += n; }
    void back() { --m_pos; }
    void align() { m_pos = (m_pos + 7) & ~qint64(7); }
    bool overrun() const { return m_pos > m_end; }

private:
    QByteArray m_d;
    qint64 m_pos = 0;
    qint64 m_end;
};

qint32 extend(qint32 v, int bits)
{
    return bits >= 32 ? v : qint32(quint32(v) << (32 - bits)) >> (32 - bits);
}

int sign(qint32 v) { return (v > 0) - (v < 0); }

// Aantal bits van het grootste getal dat in v past: floor(log2(v)), v > 0
int log2floor(quint32 v)
{
    int n = 0;
    while (v >>= 1)
        ++n;
    return n;
}

// Eén getal in de aangepaste Golomb-Rice-codering
quint32 golomb(Bits &in, int k, quint32 m, int rawBits)
{
    quint32 prefix = 0;
    while (prefix < 9 && in.get(1))
        ++prefix;
    if (prefix >= 9)
        return in.get(rawBits);
    if (k <= 1)
        return prefix * m;
    const quint32 v = in.get(k);
    if (v >= 2)
        return prefix * m + v - 1;
    in.back();
    return prefix * m;
}

bool residuals(Bits &in, QVector<qint32> &out, int count, int bits, quint32 mb, quint32 pb, int kb)
{
    const quint32 wb = (1u << kb) - 1;
    quint32 zero = 0;
    int c = 0;
    while (c < count) {
        if (in.overrun())
            return false;
        const int k = qMin(log2floor((mb >> 9) + 3), kb);
        const quint32 n = golomb(in, k, (1u << k) - 1, bits);
        const quint32 v = n + zero;
        const qint32 half = qint32((v + 1) >> 1);
        out[c++] = (v & 1) ? -half : half;
        mb = n > 0xffff ? 0xffff : pb * v + mb - ((pb * mb) >> 9);
        zero = 0;
        if ((mb << 2) < 512 && c < count) {         // stilte: een reeks nullen
            zero = 1;
            const int lead = mb ? 31 - log2floor(mb) : 32;
            const int kz = lead - 24 + int((mb + 16) >> 6);
            const quint32 run = golomb(in, kz, ((1u << kz) - 1) & wb, 16);
            if (run > quint32(count - c))
                return false;
            for (quint32 i = 0; i < run; ++i)
                out[c++] = 0;
            if (run >= 65535)
                zero = 0;
            mb = 0;
        }
    }
    return true;
}

// Voorspelling terugrekenen; de coëfficiënten passen zich onderweg aan
void unpredict(QVector<qint32> &s, int count, qint16 *coef, int order, int bits, int shift)
{
    if (order == 0 || count == 0)
        return;
    if (order == 31) {
        for (int j = 1; j < count; ++j)
            s[j] = extend(s[j] + s[j - 1], bits);
        return;
    }
    for (int j = 1; j <= order && j < count; ++j)
        s[j] = extend(s[j] + s[j - 1], bits);
    const qint32 half = shift > 0 ? 1 << (shift - 1) : 0;
    qint32 *d = s.data();
    for (int j = order + 1; j < count; ++j) {
        const qint32 top = d[j - order - 1];
        quint32 sum = 0;
        for (int k = 0; k < order; ++k)
            sum += quint32(qint32(coef[k])) * quint32(d[j - 1 - k] - top);
        qint32 left = d[j];
        const int sg = sign(left);
        d[j] = extend(left + top + (qint32(sum + quint32(half)) >> shift), bits);
        if (!sg)
            continue;
        for (int k = order - 1; k >= 0; --k) {
            const qint32 dd = top - d[j - 1 - k];
            const int sd = sign(dd) * sg;
            coef[k] = qint16(coef[k] - sd);
            left -= (order - k) * ((sd * dd) >> shift);
            if (sg > 0 ? left <= 0 : left >= 0)
                break;
        }
    }
}

}

AlacWav::AlacWav(const QString &file)
    : m_file(file)
{
}

bool AlacWav::open(OpenMode mode)
{
    if (mode != ReadOnly || !m_file.open(QIODevice::ReadOnly))
        return false;
    qint64 pos = 0;
    while (m_file.seek(pos)) {
        const QByteArray head = m_file.read(16);
        if (head.size() < 8)
            break;
        qint64 n = u32(head, 0);
        if (n == 1 && head.size() == 16)
            n = qint64(quint64(u32(head, 8)) << 32 | u32(head, 12));
        if (n < 8)
            break;
        if (head.mid(4, 4) == "moov") {
            m_file.seek(pos + 8);
            if (n > 64 * 1024 * 1024 || !parse(m_file.read(n - 8)))
                break;
            // Zonder eigen buffer van Qt: we onthouden zelf het laatste pakket
            return QIODevice::open(ReadOnly | Unbuffered);
        }
        pos += n;
    }
    m_file.close();
    return false;
}

bool AlacWav::parse(const QByteArray &moov)
{
    int pos = 0;
    while (pos + 8 <= moov.size()) {
        const quint32 n = u32(moov, pos);
        if (n < 8 || n > quint32(moov.size() - pos))
            break;
        const QByteArray type = moov.mid(pos + 4, 4);
        const QByteArray trak = moov.mid(pos + 8, int(n) - 8);
        pos += int(n);
        if (type != "trak")
            continue;
        const QByteArray stbl = box(box(box(trak, "mdia"), "minf"), "stbl");
        const QByteArray stsd = box(stbl, "stsd");
        if (stsd.mid(12, 4) != "alac")
            continue;

        // Instellingen: doos 'alac' binnen de beschrijving
        // (QuickTime zet er eerst nog een kort 'frma'-doosje met dezelfde naam in)
        int cookie = stsd.indexOf("alac", 16);
        while (cookie >= 0 && (u32(stsd, cookie - 4) < 36 || u32(stsd, cookie - 4) > 4096))
            cookie = stsd.indexOf("alac", cookie + 4);
        if (cookie < 0 || cookie + 8 + 24 > stsd.size())
            return false;
        const uchar *c = reinterpret_cast<const uchar *>(stsd.constData()) + cookie + 8;
        m_frameLength = int(qFromBigEndian<quint32>(c));
        m_bits = c[5];
        m_pb = c[6];
        m_mb = c[7];
        m_kb = c[8];
        m_channels = c[9];
        m_rate = int(qFromBigEndian<quint32>(c + 20));
        if (m_frameLength < 1 || m_frameLength > 65536 || m_bits < 16 || m_bits > 32 || m_kb < 1 || m_kb > 30
            || m_channels < 1 || m_channels > 2 || m_rate < 8000 || m_rate > 384000)
            return false;

        const QByteArray stsz = box(stbl, "stsz");
        const quint32 fixed = u32(stsz, 4);
        const quint32 count = u32(stsz, 8);
        if (count == 0 || count > 10000000 || (!fixed && quint64(stsz.size()) < 12 + quint64(count) * 4))
            return false;
        m_sizes.resize(int(count));
        for (quint32 i = 0; i < count; ++i)
            m_sizes[int(i)] = fixed ? fixed : u32(stsz, 12 + int(i) * 4);

        // Lengte: elk pakket is even lang, alleen het laatste mag korter zijn
        const QByteArray stts = box(stbl, "stts");
        m_frames = 0;
        quint32 seen = 0;
        for (quint32 i = 0; i < u32(stts, 4); ++i) {
            const quint32 packets = u32(stts, 8 + int(i) * 8);
            const quint32 length = u32(stts, 12 + int(i) * 8);
            if (packets == 0 || packets > count - seen)
                return false;
            seen += packets;
            if (length != quint32(m_frameLength) && !(seen == count && packets == 1 && length < quint32(m_frameLength)))
                return false;
            m_frames += qint64(packets) * length;
        }
        if (seen != count || m_frames * m_channels * 2 > 0xffffffffLL - HeaderSize)
            return false;

        // Plek van elk pakket
        const QByteArray stsc = box(stbl, "stsc");
        const QByteArray stco = box(stbl, "stco");
        const QByteArray co64 = box(stbl, "co64");
        const quint32 chunks = u32(stco.isEmpty() ? co64 : stco, 4);
        const quint32 rules = u32(stsc, 4);
        m_offsets.resize(int(count));
        quint32 packet = 0;
        quint32 rule = 0;
        for (quint32 chunk = 0; chunk < chunks && packet < count; ++chunk) {
            while (rule + 1 < rules && u32(stsc, 8 + int(rule + 1) * 12) <= chunk + 1)
                ++rule;
            qint64 at = stco.isEmpty()
                ? qint64(quint64(u32(co64, 8 + int(chunk) * 8)) << 32 | u32(co64, 12 + int(chunk) * 8))
                : qint64(u32(stco, 8 + int(chunk) * 4));
            for (quint32 i = u32(stsc, 12 + int(rule) * 12); i > 0 && packet < count; --i) {
                m_offsets[int(packet)] = at;
                at += m_sizes[int(packet++)];
            }
        }
        return packet == count;
    }
    return false;
}

QByteArray AlacWav::header() const
{
    uchar p[HeaderSize] = {};
    const quint32 data = quint32(m_frames * m_channels * 2);
    memcpy(p, "RIFF", 4);
    qToLittleEndian<quint32>(data + HeaderSize - 8, p + 4);
    memcpy(p + 8, "WAVEfmt ", 8);
    qToLittleEndian<quint32>(16, p + 16);
    qToLittleEndian<quint16>(1, p + 20);
    qToLittleEndian<quint16>(quint16(m_channels), p + 22);
    qToLittleEndian<quint32>(quint32(m_rate), p + 24);
    qToLittleEndian<quint32>(quint32(m_rate * m_channels * 2), p + 28);
    qToLittleEndian<quint16>(quint16(m_channels * 2), p + 32);
    qToLittleEndian<quint16>(16, p + 34);
    memcpy(p + 36, "data", 4);
    qToLittleEndian<quint32>(data, p + 40);
    return QByteArray(reinterpret_cast<const char *>(p), HeaderSize);
}

qint64 AlacWav::readData(char *data, qint64 max)
{
    qint64 done = 0;
    qint64 at = pos();
    if (at < HeaderSize && max > 0) {
        const QByteArray h = header();
        done = qMin<qint64>(max, HeaderSize - at);
        memcpy(data, h.constData() + at, size_t(done));
        at += done;
    }
    const qint64 packetBytes = qint64(m_frameLength) * m_channels * 2;
    while (done < max && at < size()) {
        const qint64 offset = at - HeaderSize;
        const int packet = int(offset / packetBytes);
        if (packet != m_current && !decode(packet))
            return done > 0 ? done : -1;
        const qint64 inside = offset % packetBytes;
        const qint64 n = qMin(max - done, m_pcm.size() - inside);
        if (n <= 0)
            break;
        memcpy(data + done, m_pcm.constData() + inside, size_t(n));
        done += n;
        at += n;
    }
    return done;
}

bool AlacWav::decode(int packet)
{
    m_current = -1;
    if (packet < 0 || packet >= m_sizes.size() || m_sizes[packet] > 4 * 1024 * 1024
        || !m_file.seek(m_offsets[packet]))
        return false;
    const QByteArray raw = m_file.read(m_sizes[packet]);
    if (raw.size() != int(m_sizes[packet]))
        return false;

    const int frames = int(qMin<qint64>(m_frameLength, m_frames - qint64(packet) * m_frameLength));
    // Wat niet lukt, blijft stil
    m_pcm = QByteArray(frames * m_channels * 2, 0);
    m_current = packet;

    Bits in(raw);
    const int tag = int(in.get(3));         // 0 = mono, 1 = stereo
    if (tag != m_channels - 1)
        return true;
    in.skip(4 + 12);
    const bool partial = in.get(1);
    int low = int(in.get(2)) * 8;           // zoveel lage bits staan er los bij
    const bool plain = in.get(1);
    const int count = partial ? int(in.get(32)) : m_frameLength;
    if (count < 1 || count > m_frameLength || low >= m_bits)
        return true;
    for (int ch = 0; ch < m_channels; ++ch)
        m_mix[ch].resize(count);

    int mixBits = 0, mixRes = 0;
    Bits lowBits = in;
    if (plain) {
        low = 0;
        for (int i = 0; i < count; ++i)
            for (int ch = 0; ch < m_channels; ++ch)
                m_mix[ch][i] = in.getSigned(m_bits);
    } else {
        const int bits = m_bits - low + (m_channels - 1);
        mixBits = int(in.get(8));
        mixRes = in.getSigned(8);
        int mode[2], shift[2], factor[2], order[2];
        qint16 coef[2][32];
        for (int ch = 0; ch < m_channels; ++ch) {
            mode[ch] = int(in.get(4));
            shift[ch] = int(in.get(4));
            factor[ch] = int(in.get(3));
            order[ch] = int(in.get(5));
            for (int i = 0; i < order[ch]; ++i)
                coef[ch][i] = qint16(in.getSigned(16));
        }
        lowBits = in;
        in.skip(qint64(low) * count * m_channels);
        for (int ch = 0; ch < m_channels; ++ch) {
            if (!residuals(in, m_mix[ch], count, bits, quint32(m_mb), quint32(m_pb * factor[ch] / 4), m_kb))
                return true;
            if (mode[ch])
                unpredict(m_mix[ch], count, nullptr, 31, bits, 0);
            unpredict(m_mix[ch], count, coef[ch], order[ch], bits, shift[ch]);
        }
    }
    if (in.overrun() || mixBits > 31)
        return true;

    uchar *out = reinterpret_cast<uchar *>(m_pcm.data());
    for (int i = 0; i < qMin(count, frames); ++i) {
        qint32 v[2] = { m_mix[0][i], m_channels > 1 ? m_mix[1][i] : 0 };
        if (m_channels > 1 && mixRes) {
            const qint32 left = v[0] + v[1] - ((mixRes * v[1]) >> mixBits);
            v[1] = left - v[1];
            v[0] = left;
        }
        for (int ch = 0; ch < m_channels; ++ch) {
            if (low)
                v[ch] = qint32(quint32(v[ch]) << low | lowBits.get(low));
            qToLittleEndian<qint16>(qint16(v[ch] >> (m_bits - 16)), out);
            out += 2;
        }
    }
    return true;
}
