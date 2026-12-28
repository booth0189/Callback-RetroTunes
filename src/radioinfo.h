#ifndef RADIOINFO_H
#define RADIOINFO_H

#include <QObject>
#include <QString>

// Leest rechtstreeks bij de MediaTek-radiochip (/dev/fm) wat de zender meestuurt (RDS) en of
// de ontvangst stereo is. De radioplugin van Sailfish stemt af, maar geeft de tekst van de
// zender zelden door en meldt nooit stereo. Zonder /dev/fm blijft alles hier gewoon leeg.
class RadioInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name NOTIFY changed)
    Q_PROPERTY(QString text READ text NOTIFY changed)
    Q_PROPERTY(int programType READ programType NOTIFY changed)     // 0 = onbekend, 1-31 volgens RDS
    Q_PROPERTY(bool stereoKnown READ stereoKnown NOTIFY changed)
    Q_PROPERTY(bool stereo READ stereo NOTIFY changed)

public:
    explicit RadioInfo(QObject *parent = nullptr);
    ~RadioInfo();

    QString name() const { return m_name; }
    QString text() const { return m_text; }
    int programType() const { return m_programType; }
    bool stereoKnown() const { return m_stereo >= 0; }
    bool stereo() const { return m_stereo == 1; }

    Q_INVOKABLE void poll();        // alleen als de radio al aan staat
    Q_INVOKABLE void reset();       // andere zender: oude gegevens vergeten
    Q_INVOKABLE void close();

    static QString decode(const char *data, int length);

signals:
    void changed();

private:
    int m_fd = -1;
    bool m_failed = false;
    QString m_name;
    QString m_text;
    int m_programType = 0;
    int m_stereo = -1;              // -1 onbekend, 0 mono, 1 stereo
    int m_stereoSeen = -1;          // vorige meting: pas na twee gelijke overnemen
};

#endif
