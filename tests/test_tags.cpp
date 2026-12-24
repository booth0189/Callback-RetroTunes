#include "../src/tagreader.h"
#include <cstdio>
#include <cstdlib>
#include <string>
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("  FAIL: %s\n", #c); ++fails; } } while (0)
static tags::Info rd(const std::string &p, tags::Picture *pic) {
    tags::Info i; bool ok = tags::read(p, i, pic);
    std::printf("%s: ok=%d title='%s' artist='%s' album='%s' aa='%s' genre='%s' year=%d track=%d disc=%d dur=%lldms cover=%d pic=%zu\n",
        p.c_str(), ok, i.title.c_str(), i.artist.c_str(), i.album.c_str(), i.albumArtist.c_str(), i.genre.c_str(),
        i.year, i.track, i.disc, i.durationMs, i.hasCover, pic ? pic->data.size() : 0);
    return i;
}
int main(int, char **argv) {
    std::string d = argv[1];
    tags::Picture p1; tags::Info a = rd(d + "/a.mp3", &p1);
    CHECK(a.title == "H\xc3\xa9llo W\xc3\xb6rld"); CHECK(a.artist == "Artist A"); CHECK(a.album == "Album \xc3\xa9");
    CHECK(a.genre == "Rock"); CHECK(a.track == 3); CHECK(a.year == 1999); CHECK(a.albumArtist == "Various");
    CHECK(a.durationMs == 26122); CHECK(p1.data.size() == 18 && p1.mime == "image/jpeg");
    tags::Info b = rd(d + "/b.mp3", nullptr);
    CHECK(b.title == "Song v24"); CHECK(b.artist == "Art"); CHECK(b.year == 2004); CHECK(b.album == "Alb1");
    CHECK(b.genre == "Pop"); CHECK(b.track == 7); CHECK(b.durationMs > 12900 && b.durationMs < 13100);
    tags::Picture p3; tags::Info c = rd(d + "/c.flac", &p3);
    CHECK(c.title == "Flac Song"); CHECK(c.artist == "Flac Artist"); CHECK(c.albumArtist == "FAA"); CHECK(c.track == 7);
    CHECK(c.disc == 2); CHECK(c.year == 2010); CHECK(c.durationMs == 90000); CHECK(p3.data.size() == 18);
    tags::Picture p4; tags::Info m = rd(d + "/d.m4a", &p4);
    CHECK(m.title == "M4A Titel"); CHECK(m.album == "M4A Album"); CHECK(m.track == 5); CHECK(m.year == 2015);
    CHECK(m.genre == "Pop"); CHECK(m.durationMs == 185500); CHECK(p4.data.size() == 18);
    tags::Picture p5; tags::Info o = rd(d + "/e.opus", &p5);
    CHECK(o.title == "Opus Song"); CHECK(o.durationMs == 60000); CHECK(p5.data.size() == 18);
    tags::Info v = rd(d + "/f.ogg", nullptr);
    CHECK(v.title == "Vorbis Song"); CHECK(v.durationMs == 30000);
    tags::Info x; CHECK(!tags::read(d + "/missing.mp3", x, nullptr));
    CHECK(tags::id3Genre("(13)") == "Pop"); CHECK(tags::id3Genre("(17)Hard") == "Hard"); CHECK(tags::leadingInt(" 4/9") == 4);
    std::printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}
