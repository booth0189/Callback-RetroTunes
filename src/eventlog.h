#ifndef EVENTLOG_H
#define EVENTLOG_H

#include <QObject>
#include <QStringList>
#include <QVariantList>

// Klein logboek: waarom begon of stopte de muziek? Blijft alleen op de telefoon staan
// en bevat geen titels. Regels zijn "tijd<TAB>code<TAB>extra"; LogPage.qml maakt er tekst van.
// In QML bekend als 'eventLog'.
class EventLog : public QObject
{
    Q_OBJECT
public:
    explicit EventLog(QObject *parent = nullptr);
    ~EventLog();

    Q_INVOKABLE void add(const QString &code, const QString &extra = QString());
    Q_INVOKABLE QVariantList entries() const;   // nieuwste eerst
    Q_INVOKABLE void clear();

    static void note(const char *code, const QString &extra = QString());

signals:
    void changed();

private:
    void save() const;
    QString m_file;
    QStringList m_lines;
};

#endif
