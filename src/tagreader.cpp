#include "tagreader.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <cctype>
#include <functional>

namespace tags {

// ---------------------------------------------------------------- helpers

namespace {

const size_t MAX_TAG_BYTES = 32 * 1024 * 1024; // nooit meer dan 32 MB metadata inlezen

class File {
public:
    explicit File(const std::string &path) : m_f(std::fopen(path.c_str(), "rb")), m_size(0) {
        if (m_f) {
            std::fseek(m_f, 0, SEEK_END);
            m_size = (long long)ftello(m_f);
            std::fseek(m_f, 0, SEEK_SET);
        }
    }
    ~File() { if (m_f) std::fclose(m_f); }
    bool ok() const { return m_f != nullptr; }
    long long size() const { return m_size; }
    bool readAt(long long off, size_t n, std::vector<uint8_t> &out) {
        out.clear();
        if (!m_f || off < 0 || off >= m_size) return false;
        if ((long long)n > m_size - off) n = (size_t)(m_size - off);
        out.resize(n);
        if (fseeko(m_f, (off_t)off, SEEK_SET) != 0) { out.clear(); return false; }
        size_t got = std::fread(out.data(), 1, n, m_f);
        out.resize(got);
        return got > 0;
    }
private:
    File(const File &);
    File &operator=(const File &);
    FILE *m_f;
    long long m_size;
};

inline uint32_t be32(const uint8_t *p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
inline uint32_t be24(const uint8_t *p) { return (uint32_t(p[0]) << 16) | (uint32_t(p[1]) << 8) | p[2]; }
inline uint16_t be16(const uint8_t *p) { return uint16_t((p[0] << 8) | p[1]); }
inline uint64_t be64(const uint8_t *p) { return (uint64_t(be32(p)) << 32) | be32(p + 4); }
inline uint32_t le32(const uint8_t *p) { return (uint32_t(p[3]) << 24) | (uint32_t(p[2]) << 16) | (uint32_t(p[1]) << 8) | p[0]; }
inline uint16_t le16(const uint8_t *p) { return uint16_t(p[0] | (p[1] << 8)); }
inline uint64_t le64(const uint8_t *p) { return (uint64_t(le32(p + 4)) << 32) | le32(p); }
inline uint32_t syncsafe(const uint8_t *p) {
    return (uint32_t(p[0] & 0x7f) << 21) | (uint32_t(p[1] & 0x7f) << 14) | (uint32_t(p[2] & 0x7f) << 7) | (p[3] & 0x7f);
}

void appendUtf8(std::string &s, uint32_t cp) {
    if (cp < 0x80) s += char(cp);
    else if (cp < 0x800) { s += char(0xC0 | (cp >> 6)); s += char(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { s += char(0xE0 | (cp >> 12)); s += char(0x80 | ((cp >> 6) & 0x3F)); s += char(0x80 | (cp & 0x3F)); }
    else { s += char(0xF0 | (cp >> 18)); s += char(0x80 | ((cp >> 12) & 0x3F)); s += char(0x80 | ((cp >> 6) & 0x3F)); s += char(0x80 | (cp & 0x3F)); }
}

std::string trim(const std::string &s) {
    size_t b = 0, e = s.size();
    while (b < e && (std::isspace((unsigned char)s[b]) || s[b] == '\0')) ++b;
    while (e > b && (std::isspace((unsigned char)s[e - 1]) || s[e - 1] == '\0')) --e;
    return s.substr(b, e - b);
}

std::string upper(std::string s) {
    for (size_t i = 0; i < s.size(); ++i) s[i] = (char)std::toupper((unsigned char)s[i]);
    return s;
}

void setIfEmpty(std::string &field, const std::string &value) {
    if (field.empty()) field = trim(value);
}

int parseYear(const std::string &s) {
    // "2003", "2003-05-12", "(c) 1999" ...
    for (size_t i = 0; i + 4 <= s.size(); ++i) {
        if (std::isdigit((unsigned char)s[i]) && std::isdigit((unsigned char)s[i + 1]) &&
            std::isdigit((unsigned char)s[i + 2]) && std::isdigit((unsigned char)s[i + 3])) {
            int y = std::atoi(s.substr(i, 4).c_str());
            if (y > 1000 && y < 3000) return y;
        }
    }
    return 0;
}

const char *GENRES[] = {
    "Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop", "Jazz", "Metal",
    "New Age", "Oldies", "Other", "Pop", "R&B", "Rap", "Reggae", "Rock", "Techno", "Industrial",
    "Alternative", "Ska", "Death Metal", "Pranks", "Soundtrack", "Euro-Techno", "Ambient", "Trip-Hop", "Vocal", "Jazz+Funk",
    "Fusion", "Trance", "Classical", "Instrumental", "Acid", "House", "Game", "Sound Clip", "Gospel", "Noise",
    "AlternRock", "Bass", "Soul", "Punk", "Space", "Meditative", "Instrumental Pop", "Instrumental Rock", "Ethnic", "Gothic",
    "Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream", "Southern Rock", "Comedy", "Cult", "Gangsta",
    "Top 40", "Christian Rap", "Pop/Funk", "Jungle", "Native American", "Cabaret", "New Wave", "Psychedelic", "Rave", "Showtunes",
    "Trailer", "Lo-Fi", "Tribal", "Acid Punk", "Acid Jazz", "Polka", "Retro", "Musical", "Rock & Roll", "Hard Rock"
};
const int GENRE_COUNT = sizeof(GENRES) / sizeof(GENRES[0]);

std::string genreByIndex(int i) {
    if (i >= 0 && i < GENRE_COUNT) return GENRES[i];
    return std::string();
}

bool allDigits(const std::string &s) {
    if (s.empty()) return false;
    for (size_t i = 0; i < s.size(); ++i) if (!std::isdigit((unsigned char)s[i])) return false;
    return true;
}

// ------------------------------------------------------------ base64

std::vector<uint8_t> base64Decode(const std::string &in) {
    static int T[256];
    static bool init = false;
    if (!init) {
        for (int i = 0; i < 256; ++i) T[i] = -1;
        const char *a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i) T[(unsigned char)a[i]] = i;
        init = true;
    }
    std::vector<uint8_t> out;
    out.reserve(in.size() * 3 / 4);
    int val = 0, bits = -8;
    for (size_t i = 0; i < in.size(); ++i) {
        int c = T[(unsigned char)in[i]];
        if (c < 0) continue;
        val = ((val << 6) + c) & 0xFFFFFF;
        bits += 6;
        if (bits >= 0) { out.push_back(uint8_t((val >> bits) & 0xFF)); bits -= 8; }
    }
    return out;
}

// ------------------------------------------------------------ ID3v2

std::string decodeId3Text(uint8_t enc, const uint8_t *p, size_t n) {
    // Neem alleen de eerste waarde (v2.4 kan meerdere null-gescheiden waarden bevatten)
    if (enc == 1 || enc == 2) {
        size_t end = 0;
        size_t start = 0;
        while (end + 1 < n && !(p[end] == 0 && p[end + 1] == 0 && end >= start)) end += 2;
        if (end > n) end = n;
        bool bigEndian = (enc == 2);
        if (enc == 1 && end >= 2) {
            if (p[0] == 0xFF && p[1] == 0xFE) { bigEndian = false; start = 2; }
            else if (p[0] == 0xFE && p[1] == 0xFF) { bigEndian = true; start = 2; }
        }
        if (end < start) end = start;
        return utf16ToUtf8(p + start, end - start, bigEndian);
    }
    size_t end = 0;
    while (end < n && p[end] != 0) ++end;
    if (enc == 3) {
        size_t s = (end >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) ? 3 : 0;
        return std::string((const char *)p + s, end - s);
    }
    return latin1ToUtf8(p, end);
}

// Lengte van een null-terminated string in de gegeven codering, inclusief terminator.
size_t terminatedLength(uint8_t enc, const uint8_t *p, size_t n) {
    if (enc == 1 || enc == 2) {
        for (size_t i = 0; i + 1 < n; i += 2)
            if (p[i] == 0 && p[i + 1] == 0) return i + 2;
        return n;
    }
    for (size_t i = 0; i < n; ++i)
        if (p[i] == 0) return i + 1;
    return n;
}

void deunsync(std::vector<uint8_t> &d) {
    std::vector<uint8_t> out;
    out.reserve(d.size());
    for (size_t i = 0; i < d.size(); ++i) {
        out.push_back(d[i]);
        if (d[i] == 0xFF && i + 1 < d.size() && d[i + 1] == 0x00) ++i;
    }
    d.swap(out);
}

std::string mapV22(const std::string &id) {
    static const char *M[][2] = {
        {"TT2", "TIT2"}, {"TP1", "TPE1"}, {"TP2", "TPE2"}, {"TAL", "TALB"}, {"TCO", "TCON"},
        {"TYE", "TYER"}, {"TRK", "TRCK"}, {"TPA", "TPOS"}, {"PIC", "APIC"}
    };
    for (size_t i = 0; i < sizeof(M) / sizeof(M[0]); ++i)
        if (id == M[i][0]) return M[i][1];
    return std::string();
}

bool isFrameIdChar(uint8_t c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }

void parseId3v2Body(std::vector<uint8_t> &buf, int ver, uint8_t flags, Info &info, Picture *cover) {
    if ((flags & 0x80) && ver < 4) deunsync(buf);
    size_t pos = 0;
    if (flags & 0x40) {
        if (ver == 3 && buf.size() >= 4) pos = 4 + be32(buf.data());
        else if (ver == 4 && buf.size() >= 4) pos = syncsafe(buf.data());
        else if (ver == 2) return; // v2.2: compressie, niet ondersteund
    }
    bool gotFrontCover = false;
    const size_t hdr = (ver == 2) ? 6 : 10;
    while (pos + hdr <= buf.size()) {
        const uint8_t *h = buf.data() + pos;
        if (h[0] == 0) break; // padding
        std::string id;
        size_t size;
        uint8_t fflags = 0;
        if (ver == 2) {
            id.assign((const char *)h, 3);
            size = be24(h + 3);
            id = mapV22(id);
        } else {
            id.assign((const char *)h, 4);
            if (ver == 4) {
                size = syncsafe(h + 4);
                // Oude iTunes-bug: v2.4 met gewone (niet-syncsafe) groottes
                if ((h[4] | h[5] | h[6] | h[7]) & 0x80) size = be32(h + 4);
            } else {
                size = be32(h + 4);
            }
            fflags = h[9];
        }
        if (ver != 2 && !(isFrameIdChar(h[0]) && isFrameIdChar(h[1]) && isFrameIdChar(h[2]) && isFrameIdChar(h[3]))) break;
        pos += hdr;
        if (size == 0 || pos + size > buf.size()) break;
        std::vector<uint8_t> fd(buf.begin() + pos, buf.begin() + pos + size);
        pos += size;

        if (ver == 3) {
            if (fflags & 0xC0) continue;           // gecomprimeerd/versleuteld
            if (fflags & 0x20 && !fd.empty()) fd.erase(fd.begin()); // groeps-ID
        } else if (ver == 4) {
            if (fflags & 0x0C) continue;           // gecomprimeerd/versleuteld
            if (fflags & 0x40 && !fd.empty()) fd.erase(fd.begin());
            if (fflags & 0x01) { if (fd.size() < 4) continue; fd.erase(fd.begin(), fd.begin() + 4); }
            if (fflags & 0x02) deunsync(fd);
        }
        if (id.empty() || fd.empty()) continue;

        if (id[0] == 'T' && id != "TXXX") {
            std::string v = trim(decodeId3Text(fd[0], fd.data() + 1, fd.size() - 1));
            if (v.empty()) continue;
            if (id == "TIT2") setIfEmpty(info.title, v);
            else if (id == "TPE1") setIfEmpty(info.artist, v);
            else if (id == "TPE2") setIfEmpty(info.albumArtist, v);
            else if (id == "TALB") setIfEmpty(info.album, v);
            else if (id == "TCON") setIfEmpty(info.genre, id3Genre(v));
            else if ((id == "TYER" || id == "TDRC" || id == "TDOR") && info.year == 0) info.year = parseYear(v);
            else if (id == "TRCK" && info.track == 0) info.track = leadingInt(v);
            else if (id == "TPOS" && info.disc == 0) info.disc = leadingInt(v);
        } else if (id == "APIC") {
            info.hasCover = true;
            if (!cover || gotFrontCover) continue;
            uint8_t enc = fd[0];
            size_t p = 1;
            std::string mime;
            if (ver == 2) {
                if (fd.size() < 5) continue;
                std::string fmt((const char *)fd.data() + 1, 3);
                mime = (upper(fmt) == "PNG") ? "image/png" : "image/jpeg";
                p = 4;
            } else {
                size_t l = terminatedLength(0, fd.data() + p, fd.size() - p);
                mime.assign((const char *)fd.data() + p, l > 0 ? l - 1 : 0);
                p += l;
            }
            if (p >= fd.size()) continue;
            uint8_t picType = fd[p++];
            p += terminatedLength(enc, fd.data() + p, fd.size() - p);
            if (p >= fd.size()) continue;
            if (cover->data.empty() || picType == 3) {
                cover->data.assign(fd.begin() + p, fd.end());
                cover->mime = mime;
                if (picType == 3) gotFrontCover = true;
            }
        }
    }
}

// Leest ID3v2 aan het begin van het bestand. Geeft de offset na de tag terug (0 als er geen tag is).
long long readId3v2(File &f, Info &info, Picture *cover) {
    std::vector<uint8_t> h;
    if (!f.readAt(0, 10, h) || h.size() < 10) return 0;
    if (!(h[0] == 'I' && h[1] == 'D' && h[2] == '3')) return 0;
    int ver = h[3];
    uint8_t flags = h[5];
    uint32_t size = syncsafe(h.data() + 6);
    long long end = 10 + (long long)size + ((flags & 0x10) ? 10 : 0);
    if (ver < 2 || ver > 4) return end;
    std::vector<uint8_t> body;
    if (size > 0 && size <= MAX_TAG_BYTES && f.readAt(10, size, body))
        parseId3v2Body(body, ver, flags, info, cover);
    return end;
}

void readId3v1(File &f, Info &info) {
    if (f.size() < 128) return;
    std::vector<uint8_t> t;
    if (!f.readAt(f.size() - 128, 128, t) || t.size() < 128) return;
    if (!(t[0] == 'T' && t[1] == 'A' && t[2] == 'G')) return;
    setIfEmpty(info.title, latin1ToUtf8(t.data() + 3, 30));
    setIfEmpty(info.artist, latin1ToUtf8(t.data() + 33, 30));
    setIfEmpty(info.album, latin1ToUtf8(t.data() + 63, 30));
    if (info.year == 0) info.year = parseYear(std::string((const char *)t.data() + 93, 4));
    if (info.track == 0 && t[125] == 0 && t[126] != 0) info.track = t[126];
    if (info.genre.empty()) info.genre = genreByIndex(t[127]);
}

// ------------------------------------------------------------ MP3 duur

const int BR_V1[3][16] = {
    {0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0}, // L1
    {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0},    // L2
    {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0}      // L3
};
const int BR_V2[3][16] = {
    {0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0},
    {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0},
    {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0}
};
const int SR[3][3] = { {44100, 48000, 32000}, {22050, 24000, 16000}, {11025, 12000, 8000} };

struct MpegHeader {
    int version;    // 0 = MPEG1, 1 = MPEG2, 2 = MPEG2.5
    int layer;      // 1..3
    int bitrate;    // kbps
    int sampleRate;
    bool mono;
    int frameLength;
    int samplesPerFrame;
};

bool parseMpegHeader(const uint8_t *p, MpegHeader &m) {
    if (p[0] != 0xFF || (p[1] & 0xE0) != 0xE0) return false;
    int vbits = (p[1] >> 3) & 3;
    int lbits = (p[1] >> 1) & 3;
    int bri = (p[2] >> 4) & 0xF;
    int sri = (p[2] >> 2) & 3;
    if (vbits == 1 || lbits == 0 || bri == 0 || bri == 15 || sri == 3) return false;
    m.version = (vbits == 3) ? 0 : (vbits == 2 ? 1 : 2);
    m.layer = 4 - lbits;
    m.bitrate = (m.version == 0 ? BR_V1 : BR_V2)[m.layer - 1][bri];
    m.sampleRate = SR[m.version][sri];
    int pad = (p[2] >> 1) & 1;
    m.mono = ((p[3] >> 6) & 3) == 3;
    if (m.layer == 1) {
        m.samplesPerFrame = 384;
        m.frameLength = (12 * m.bitrate * 1000 / m.sampleRate + pad) * 4;
    } else if (m.layer == 2) {
        m.samplesPerFrame = 1152;
        m.frameLength = 144 * m.bitrate * 1000 / m.sampleRate + pad;
    } else {
        m.samplesPerFrame = (m.version == 0) ? 1152 : 576;
        m.frameLength = (m.version == 0 ? 144 : 72) * m.bitrate * 1000 / m.sampleRate + pad;
    }
    return m.frameLength > 4;
}

long long mp3Duration(File &f, long long audioStart) {
    std::vector<uint8_t> buf;
    if (!f.readAt(audioStart, 65536, buf)) return 0;
    for (size_t i = 0; i + 4 <= buf.size(); ++i) {
        MpegHeader m;
        if (!parseMpegHeader(buf.data() + i, m)) continue;
        // Controleer het volgende frame om valse sync-woorden uit te sluiten
        size_t next = i + (size_t)m.frameLength;
        if (next + 4 <= buf.size()) {
            MpegHeader m2;
            if (!parseMpegHeader(buf.data() + next, m2)) continue;
        }
        long long frameStart = audioStart + (long long)i;
        std::vector<uint8_t> fr;
        f.readAt(frameStart, 512, fr);
        if (fr.size() >= 64) {
            size_t xo = 4 + ((m.version == 0) ? (m.mono ? 17 : 32) : (m.mono ? 9 : 17));
            if (xo + 12 <= fr.size() &&
                (std::memcmp(fr.data() + xo, "Xing", 4) == 0 || std::memcmp(fr.data() + xo, "Info", 4) == 0)) {
                uint32_t flags = be32(fr.data() + xo + 4);
                if (flags & 1) {
                    uint32_t frames = be32(fr.data() + xo + 8);
                    if (frames > 0) return (long long)frames * m.samplesPerFrame * 1000LL / m.sampleRate;
                }
            }
            size_t vo = 4 + 32;
            if (vo + 18 <= fr.size() && std::memcmp(fr.data() + vo, "VBRI", 4) == 0) {
                uint32_t frames = be32(fr.data() + vo + 14);
                if (frames > 0) return (long long)frames * m.samplesPerFrame * 1000LL / m.sampleRate;
            }
        }
        // CBR-schatting
        long long audioBytes = f.size() - frameStart;
        std::vector<uint8_t> t;
        if (f.size() >= 128 && f.readAt(f.size() - 128, 3, t) && t.size() == 3 && t[0] == 'T' && t[1] == 'A' && t[2] == 'G')
            audioBytes -= 128;
        if (m.bitrate > 0 && audioBytes > 0) return audioBytes * 8LL / m.bitrate; // ms want kbps
        return 0;
    }
    return 0;
}

// ------------------------------------------------------------ Vorbis comments / FLAC

bool parseFlacPicture(const uint8_t *p, size_t n, Picture &pic, uint32_t &type) {
    if (n < 32) return false;
    size_t o = 0;
    type = be32(p); o += 4;
    uint32_t ml = be32(p + o); o += 4;
    if (o + ml > n) return false;
    pic.mime.assign((const char *)p + o, ml); o += ml;
    if (o + 4 > n) return false;
    uint32_t dl = be32(p + o); o += 4;
    if (o + dl + 20 > n) return false;
    o += dl + 16;
    uint32_t len = be32(p + o); o += 4;
    if (o + len > n) return false;
    pic.data.assign(p + o, p + o + len);
    return true;
}

void parseVorbisComments(const uint8_t *p, size_t n, Info &info, Picture *cover) {
    if (n < 8) return;
    size_t o = 0;
    uint32_t vl = le32(p); o += 4;
    if (o + vl + 4 > n) return;
    o += vl;
    uint32_t count = le32(p + o); o += 4;
    bool gotFront = false;
    for (uint32_t i = 0; i < count && o + 4 <= n; ++i) {
        uint32_t l = le32(p + o); o += 4;
        if (o + l > n) break;
        std::string kv((const char *)p + o, l);
        o += l;
        size_t eq = kv.find('=');
        if (eq == std::string::npos) continue;
        std::string key = upper(kv.substr(0, eq));
        std::string val = kv.substr(eq + 1);
        if (key == "TITLE") setIfEmpty(info.title, val);
        else if (key == "ARTIST") setIfEmpty(info.artist, val);
        else if (key == "ALBUM") setIfEmpty(info.album, val);
        else if (key == "ALBUMARTIST" || key == "ALBUM ARTIST" || key == "ALBUM_ARTIST") setIfEmpty(info.albumArtist, val);
        else if (key == "GENRE") setIfEmpty(info.genre, val);
        else if ((key == "DATE" || key == "YEAR" || key == "ORIGINALDATE") && info.year == 0) info.year = parseYear(val);
        else if (key == "TRACKNUMBER" && info.track == 0) info.track = leadingInt(val);
        else if (key == "DISCNUMBER" && info.disc == 0) info.disc = leadingInt(val);
        else if (key == "METADATA_BLOCK_PICTURE") {
            info.hasCover = true;
            if (cover && !gotFront) {
                std::vector<uint8_t> raw = base64Decode(val);
                Picture pic;
                uint32_t type = 0;
                if (parseFlacPicture(raw.data(), raw.size(), pic, type) && (cover->data.empty() || type == 3)) {
                    *cover = pic;
                    if (type == 3) gotFront = true;
                }
            }
        }
    }
}

bool readFlac(File &f, long long start, Info &info, Picture *cover) {
    std::vector<uint8_t> h;
    if (!f.readAt(start, 4, h) || h.size() < 4 || std::memcmp(h.data(), "fLaC", 4) != 0) return false;
    long long pos = start + 4;
    bool gotFront = false;
    for (int guard = 0; guard < 128; ++guard) {
        if (!f.readAt(pos, 4, h) || h.size() < 4) break;
        bool last = (h[0] & 0x80) != 0;
        int type = h[0] & 0x7F;
        uint32_t len = be24(h.data() + 1);
        pos += 4;
        if (type == 0 || type == 4 || (type == 6 && (cover || !info.hasCover))) {
            std::vector<uint8_t> b;
            if (len <= MAX_TAG_BYTES && f.readAt(pos, len, b) && b.size() == len) {
                if (type == 0 && len >= 18) {
                    uint32_t sr = (uint32_t(b[10]) << 12) | (uint32_t(b[11]) << 4) | (b[12] >> 4);
                    uint64_t total = (uint64_t(b[13] & 0x0F) << 32) | be32(b.data() + 14);
                    if (sr > 0) info.durationMs = (long long)(total * 1000ULL / sr);
                } else if (type == 4) {
                    parseVorbisComments(b.data(), b.size(), info, cover);
                } else if (type == 6) {
                    info.hasCover = true;
                    if (cover && !gotFront) {
                        Picture pic;
                        uint32_t ptype = 0;
                        if (parseFlacPicture(b.data(), b.size(), pic, ptype) && (cover->data.empty() || ptype == 3)) {
                            *cover = pic;
                            if (ptype == 3) gotFront = true;
                        }
                    }
                }
            }
        } else if (type == 6) {
            info.hasCover = true;
        }
        pos += len;
        if (last) break;
    }
    return true;
}

// ------------------------------------------------------------ Ogg (Vorbis / Opus)

bool readOgg(File &f, Info &info, Picture *cover) {
    std::vector<uint8_t> h;
    if (!f.readAt(0, 4, h) || h.size() < 4 || std::memcmp(h.data(), "OggS", 4) != 0) return false;
    long long pos = 0;
    uint32_t serial = 0;
    bool haveSerial = false;
    std::vector<std::vector<uint8_t> > packets;
    std::vector<uint8_t> cur;
    size_t total = 0;
    while (packets.size() < 2 && total < MAX_TAG_BYTES) {
        std::vector<uint8_t> ph;
        if (!f.readAt(pos, 27, ph) || ph.size() < 27 || std::memcmp(ph.data(), "OggS", 4) != 0) break;
        uint32_t s = le32(ph.data() + 14);
        int nseg = ph[26];
        std::vector<uint8_t> segs;
        if (!f.readAt(pos + 27, nseg, segs) || (int)segs.size() < nseg) break;
        long long dataPos = pos + 27 + nseg;
        size_t dataLen = 0;
        for (int i = 0; i < nseg; ++i) dataLen += segs[i];
        if (!haveSerial) { serial = s; haveSerial = true; }
        if (s == serial) {
            std::vector<uint8_t> data;
            f.readAt(dataPos, dataLen, data);
            size_t o = 0;
            for (int i = 0; i < nseg && o <= data.size(); ++i) {
                size_t l = std::min<size_t>(segs[i], data.size() - o);
                cur.insert(cur.end(), data.begin() + o, data.begin() + o + l);
                o += l;
                if (segs[i] < 255) {
                    packets.push_back(cur);
                    total += cur.size();
                    cur.clear();
                    if (packets.size() >= 2) break;
                }
            }
        }
        pos = dataPos + (long long)dataLen;
    }
    if (packets.empty()) return true;

    bool opus = false;
    uint32_t rate = 0;
    uint16_t preskip = 0;
    const std::vector<uint8_t> &p0 = packets[0];
    if (p0.size() >= 16 && std::memcmp(p0.data(), "\x01vorbis", 7) == 0) {
        rate = le32(p0.data() + 12);
    } else if (p0.size() >= 19 && std::memcmp(p0.data(), "OpusHead", 8) == 0) {
        opus = true;
        rate = 48000;
        preskip = le16(p0.data() + 10);
    }
    if (packets.size() >= 2) {
        const std::vector<uint8_t> &p1 = packets[1];
        if (!opus && p1.size() > 7 && std::memcmp(p1.data(), "\x03vorbis", 7) == 0)
            parseVorbisComments(p1.data() + 7, p1.size() - 7, info, cover);
        else if (opus && p1.size() > 8 && std::memcmp(p1.data(), "OpusTags", 8) == 0)
            parseVorbisComments(p1.data() + 8, p1.size() - 8, info, cover);
    }
    // Duur: granulepositie van de laatste pagina
    if (rate > 0) {
        long long tailLen = std::min<long long>(f.size(), 65536);
        std::vector<uint8_t> tail;
        if (f.readAt(f.size() - tailLen, (size_t)tailLen, tail)) {
            for (long long i = (long long)tail.size() - 27; i >= 0; --i) {
                if (std::memcmp(tail.data() + i, "OggS", 4) == 0 && le32(tail.data() + i + 14) == serial) {
                    uint64_t g = le64(tail.data() + i + 6);
                    if (g != 0xFFFFFFFFFFFFFFFFULL) {
                        if (g > preskip) g -= preskip;
                        info.durationMs = (long long)(g * 1000ULL / rate);
                    }
                    break;
                }
            }
        }
    }
    return true;
}

// ------------------------------------------------------------ MP4 / M4A

typedef std::function<void(const std::string &, const uint8_t *, size_t)> AtomFn;

void forEachAtom(const uint8_t *p, size_t n, const AtomFn &fn) {
    size_t o = 0;
    while (o + 8 <= n) {
        uint64_t size = be32(p + o);
        std::string type((const char *)p + o + 4, 4);
        size_t hdr = 8;
        if (size == 1) {
            if (o + 16 > n) break;
            size = be64(p + o + 8);
            hdr = 16;
        } else if (size == 0) {
            size = n - o;
        }
        if (size < hdr || o + size > n) break;
        fn(type, p + o + hdr, (size_t)size - hdr);
        o += (size_t)size;
    }
}

void parseIlst(const uint8_t *p, size_t n, Info &info, Picture *cover) {
    forEachAtom(p, n, [&](const std::string &item, const uint8_t *ip, size_t in) {
        forEachAtom(ip, in, [&](const std::string &t, const uint8_t *dp, size_t dn) {
            if (t != "data" || dn < 8) return;
            uint32_t kind = be32(dp) & 0x00FFFFFF;
            const uint8_t *v = dp + 8;
            size_t vn = dn - 8;
            std::string s((const char *)v, vn);
            if (item == "\xa9nam") setIfEmpty(info.title, s);
            else if (item == "\xa9""ART") setIfEmpty(info.artist, s);
            else if (item == "aART") setIfEmpty(info.albumArtist, s);
            else if (item == "\xa9""alb") setIfEmpty(info.album, s);
            else if (item == "\xa9gen") setIfEmpty(info.genre, s);
            else if (item == "gnre" && vn >= 2 && info.genre.empty()) info.genre = genreByIndex(int(be16(v)) - 1);
            else if (item == "\xa9""day" && info.year == 0) info.year = parseYear(s);
            else if (item == "trkn" && vn >= 4 && info.track == 0) info.track = be16(v + 2);
            else if (item == "disk" && vn >= 4 && info.disc == 0) info.disc = be16(v + 2);
            else if (item == "covr") {
                info.hasCover = true;
                if (cover && cover->data.empty()) {
                    cover->data.assign(v, v + vn);
                    cover->mime = (kind == 14) ? "image/png" : "image/jpeg";
                }
            }
        });
    });
}

bool readMp4(File &f, Info &info, Picture *cover) {
    std::vector<uint8_t> h;
    if (!f.readAt(0, 12, h) || h.size() < 12 || std::memcmp(h.data() + 4, "ftyp", 4) != 0) return false;
    long long pos = 0;
    for (int guard = 0; guard < 1024 && pos + 8 <= f.size(); ++guard) {
        if (!f.readAt(pos, 16, h) || h.size() < 8) break;
        uint64_t size = be32(h.data());
        size_t hdr = 8;
        if (size == 1 && h.size() >= 16) { size = be64(h.data() + 8); hdr = 16; }
        else if (size == 0) size = (uint64_t)(f.size() - pos);
        if (size < hdr) break;
        if (std::memcmp(h.data() + 4, "moov", 4) == 0) {
            if (size - hdr > MAX_TAG_BYTES) return true;
            std::vector<uint8_t> moov;
            if (!f.readAt(pos + (long long)hdr, (size_t)(size - hdr), moov)) return true;
            forEachAtom(moov.data(), moov.size(), [&](const std::string &t, const uint8_t *p, size_t n) {
                if (t == "mvhd" && n >= 20) {
                    uint8_t ver = p[0];
                    uint64_t timescale, dur;
                    if (ver == 1 && n >= 32) { timescale = be32(p + 20); dur = be64(p + 24); }
                    else { timescale = be32(p + 12); dur = be32(p + 16); }
                    if (timescale > 0) info.durationMs = (long long)(dur * 1000ULL / timescale);
                } else if (t == "udta") {
                    forEachAtom(p, n, [&](const std::string &t2, const uint8_t *p2, size_t n2) {
                        if (t2 != "meta" || n2 < 12) return;
                        // 'meta' is meestal een "full box" (4 bytes versie/flags), maar niet altijd
                        size_t skip = (std::memcmp(p2 + 4, "hdlr", 4) == 0) ? 0 : 4;
                        forEachAtom(p2 + skip, n2 - skip, [&](const std::string &t3, const uint8_t *p3, size_t n3) {
                            if (t3 == "ilst") parseIlst(p3, n3, info, cover);
                        });
                    });
                }
            });
            return true;
        }
        pos += (long long)size;
    }
    return true;
}

std::string extensionOf(const std::string &path) {
    size_t dot = path.find_last_of('.');
    size_t slash = path.find_last_of('/');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return std::string();
    std::string e = path.substr(dot + 1);
    for (size_t i = 0; i < e.size(); ++i) e[i] = (char)std::tolower((unsigned char)e[i]);
    return e;
}

} // namespace

// ------------------------------------------------------------ publiek

std::string latin1ToUtf8(const uint8_t *p, size_t n) {
    std::string s;
    s.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        if (p[i] == 0) break;
        appendUtf8(s, p[i]);
    }
    return trim(s);
}

std::string utf16ToUtf8(const uint8_t *p, size_t n, bool bigEndian) {
    std::string s;
    for (size_t i = 0; i + 1 < n; i += 2) {
        uint32_t c = bigEndian ? be16(p + i) : le16(p + i);
        if (c == 0) break;
        if (c >= 0xD800 && c <= 0xDBFF && i + 3 < n) {
            uint32_t c2 = bigEndian ? be16(p + i + 2) : le16(p + i + 2);
            if (c2 >= 0xDC00 && c2 <= 0xDFFF) {
                c = 0x10000 + ((c - 0xD800) << 10) + (c2 - 0xDC00);
                i += 2;
            }
        }
        appendUtf8(s, c);
    }
    return s;
}

std::string id3Genre(const std::string &raw) {
    std::string s = trim(raw);
    if (allDigits(s)) return genreByIndex(std::atoi(s.c_str()));
    if (!s.empty() && s[0] == '(') {
        size_t close = s.find(')');
        if (close != std::string::npos) {
            std::string inner = s.substr(1, close - 1);
            std::string rest = trim(s.substr(close + 1));
            if (!rest.empty()) return rest;
            if (allDigits(inner)) return genreByIndex(std::atoi(inner.c_str()));
            if (inner == "RX") return "Remix";
            if (inner == "CR") return "Cover";
        }
    }
    return s;
}

int leadingInt(const std::string &s) {
    size_t i = 0;
    while (i < s.size() && std::isspace((unsigned char)s[i])) ++i;
    int v = 0;
    bool any = false;
    while (i < s.size() && std::isdigit((unsigned char)s[i]) && v < 100000) { v = v * 10 + (s[i] - '0'); ++i; any = true; }
    return any ? v : 0;
}

bool read(const std::string &path, Info &info, Picture *cover) {
    File f(path);
    if (!f.ok()) return false;
    const std::string ext = extensionOf(path);

    if (ext == "m4a" || ext == "m4b" || ext == "mp4" || ext == "aac" || ext == "alac") {
        if (readMp4(f, info, cover)) return true;
    }
    if (ext == "ogg" || ext == "oga" || ext == "opus") {
        if (readOgg(f, info, cover)) return true;
    }

    long long after = readId3v2(f, info, cover);
    if (readFlac(f, after, info, cover)) return true;
    if (readMp4(f, info, cover)) return true;
    if (readOgg(f, info, cover)) return true;

    // MP3 (of iets anders met ID3)
    readId3v1(f, info);
    if (ext == "mp3" || ext == "mp2" || ext == "mpga" || after > 0)
        info.durationMs = mp3Duration(f, after);
    return true;
}

} // namespace tags
