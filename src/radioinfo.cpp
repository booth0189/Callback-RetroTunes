#include "radioinfo.h"

#include <QDebug>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {

// Zo levert de driver de gegevens aan: één blok van 688 bytes
struct Flags {
    uint8_t bits[8];
    uint32_t status;
};
struct Clock {
    uint16_t date[5];
    uint8_t offset[2];
};
struct Frequencies {
    int16_t count;
    int16_t list[2][25];
    uint8_t state[3];
};
struct RadioText {
    char lines[4][64];              // [3] = compleet ontvangen
    uint8_t state[2];
    uint8_t length;
    uint8_t state2[2];
    uint16_t segments;
};
struct Rds {
    Clock clock;
    Flags flags;
    uint16_t station;
    uint8_t trafficSwitch;
    uint8_t programType;
    Frequencies own;
    Frequencies other;
    uint8_t page;
    uint16_t item;
    uint8_t country;
    uint16_t language;
    char name[4][8];                // [3] = compleet ontvangen
    uint8_t nameState;
    uint8_t otherName[8];
    RadioText text;
    uint16_t events;
    uint32_t groups[33];
};
static_assert(sizeof(Rds) == 688 && offsetof(Rds, programType) == 27 && offsetof(Rds, name) == 248
              && offsetof(Rds, text) == 290 && offsetof(Rds, events) == 554, "indeling van de RDS-gegevens klopt niet");

const unsigned long kGetStereo = _IOWR(0xf5, 13, uint16_t *);

// Tekens boven 0x7F in de RDS-tekenset (EBU Latin)
const char16_t kHigh[] =
    u"áàéèíìóòúùÑÇŞßįĲ"
    u"âäêëîïôöûüñçşǧıĳ"
    u"ªα©‰Ğěňőπ€£$←↑→↓"
    u"º¹²³±İńűμ¿÷°¼½¾§"
    u"ÁÀÉÈÍÌÓÒÚÙŘČŠŽÐĿ"
    u"ÂÄÊËÎÏÔÖÛÜřčšžđŀ"
    u"ÃÅÆŒŷÝÕØÞŊŔĆŚŹŦð"
    u"ãåæœŵýõøþŋŕćśźŧ ";
static_assert(sizeof(kHigh) / sizeof(kHigh[0]) == 129, "tekentabel moet 128 tekens hebben");

}

RadioInfo::RadioInfo(QObject *parent) : QObject(parent) {}

RadioInfo::~RadioInfo()
{
    close();
}

QString RadioInfo::decode(const char *data, int length)
{
    QString s;
    for (int i = 0; i < length; ++i) {
        const uchar c = uchar(data[i]);
        if (c == 0x0D || c == 0)    // einde van de tekst
            break;
        s += c < 0x20 ? QChar(' ') : c < 0x80 ? QChar(c) : QChar(ushort(kHigh[c - 0x80]));
    }
    return s.simplified();
}

void RadioInfo::poll()
{
    if (m_fd < 0) {
        if (m_failed)
            return;
        m_fd = ::open("/dev/fm", O_RDWR | O_CLOEXEC | O_NONBLOCK);
        if (m_fd < 0) {
            m_failed = true;
            qWarning() << "FM-radio: zenderinformatie niet te lezen:" << strerror(errno);
            return;
        }
    }

    QString name = m_name;
    QString text = m_text;
    int type = m_programType;
    int stereo = m_stereo;

    // Naar het begin springen laat de driver alles geven wat hij nu weet, ook als er niets nieuws is
    Rds rds;
    std::memset(&rds, 0, sizeof(rds));
    ::lseek(m_fd, 0, SEEK_SET);
    if (::read(m_fd, &rds, sizeof(rds)) == ssize_t(sizeof(rds))) {
        name = decode(rds.name[3], sizeof(rds.name[3]));
        text = decode(rds.text.lines[3], qMin<int>(rds.text.length, sizeof(rds.text.lines[3])));
        type = rds.programType < 32 ? rds.programType : 0;
    }

    uint16_t value = 0;
    if (::ioctl(m_fd, kGetStereo, &value) == 0) {
        const int now = value ? 1 : 0;
        if (now == m_stereoSeen)
            stereo = now;
        m_stereoSeen = now;
    }

    if (name == m_name && text == m_text && type == m_programType && stereo == m_stereo)
        return;
    m_name = name;
    m_text = text;
    m_programType = type;
    m_stereo = stereo;
    emit changed();
}

void RadioInfo::reset()
{
    m_stereoSeen = -1;
    if (m_name.isEmpty() && m_text.isEmpty() && m_programType == 0 && m_stereo < 0)
        return;
    m_name.clear();
    m_text.clear();
    m_programType = 0;
    m_stereo = -1;
    emit changed();
}

// Pas sluiten als de radio uit is: sluiten tijdens het luisteren kan de ontvangst verstoren
void RadioInfo::close()
{
    if (m_fd >= 0)
        ::close(m_fd);
    m_fd = -1;
    m_failed = false;
    reset();
}
