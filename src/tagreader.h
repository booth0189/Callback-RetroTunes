#ifndef TAGREADER_H
#define TAGREADER_H

// Lichtgewicht tag-lezer zonder externe afhankelijkheden (alleen standaard C++11).
// Ondersteunt: MP3 (ID3v1, ID3v2.2/2.3/2.4), FLAC, Ogg Vorbis, Opus, MP4/M4A/AAC-in-MP4.
// Alle strings zijn UTF-8.

#include <string>
#include <vector>
#include <cstdint>

namespace tags {

struct Info {
    std::string title;
    std::string artist;
    std::string album;
    std::string albumArtist;
    std::string genre;
    int year = 0;
    int track = 0;
    int disc = 0;
    long long durationMs = 0;
    bool hasCover = false;
};

struct Picture {
    std::vector<uint8_t> data;
    std::string mime;
};

// Leest tags. Als 'cover' niet null is, wordt ook de ingesloten albumhoes gelezen.
// Geeft false terug als het bestand niet geopend kon worden.
bool read(const std::string &path, Info &info, Picture *cover = nullptr);

// Hulpfuncties (publiek voor tests)
std::string latin1ToUtf8(const uint8_t *p, size_t n);
std::string utf16ToUtf8(const uint8_t *p, size_t n, bool bigEndian);
std::string id3Genre(const std::string &raw);
int leadingInt(const std::string &s);

} // namespace tags

#endif
