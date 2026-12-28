#ifndef RADIOAUDIO_H
#define RADIOAUDIO_H

#include <QObject>
#include <QString>
#include <QTimer>

class QDBusPendingCallWatcher;
namespace ResourcePolicy { class ResourceSet; }

// Geluid van de FM-radio. De radiochip levert zijn geluid buiten de app om; Sailfish
// zet het door naar luidspreker of koptelefoon als de "fmradio"-route aan staat
// (org.nemomobile.Route.Manager). Daarnaast vraagt deze klasse het recht om geluid te
// maken aan, zodat muziek, wekker en telefoongesprekken netjes voorgaan.
class RadioAudio : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool granted READ granted NOTIFY grantedChanged)
    Q_PROPERTY(bool routed READ routed NOTIFY routeChanged)
    Q_PROPERTY(bool routeFailed READ routeFailed NOTIFY routeChanged)
    Q_PROPERTY(bool speakerAllowed READ speakerAllowed NOTIFY speakerChanged)
    Q_PROPERTY(bool speaker READ speaker NOTIFY speakerChanged)
public:
    explicit RadioAudio(QObject *parent = nullptr);
    ~RadioAudio();

    bool granted() const { return m_granted; }
    bool routed() const { return m_routed; }
    bool routeFailed() const { return m_routeFailed; }
    bool speakerAllowed() const { return m_speakerAllowed; }
    bool speaker() const { return m_speaker; }

    Q_INVOKABLE void acquire();
    Q_INVOKABLE void release();
    Q_INVOKABLE void openRoute();
    Q_INVOKABLE void closeRoute();
    Q_INVOKABLE void setSpeaker(bool on);

signals:
    void grantedChanged();
    void denied();
    void routeChanged();
    void speakerChanged();

private slots:
    void onFeatureChanged(const QString &name, uint allowed, uint enabled);
    void tryRoute();
    void onRouteReply(QDBusPendingCallWatcher *watcher);

private:
    void setGranted(bool on);
    void readSpeaker();
    void call(const QString &method, const QString &feature);
    QString markerPath() const;
    void setMarker(bool on);

    ResourcePolicy::ResourceSet *m_resources;
    QTimer m_retry;
    QString m_feature;          // de route die we (proberen te) gebruiken
    int m_attempts = 0;
    bool m_wanted = false;      // geluid gewenst
    bool m_granted = false;
    bool m_hadGrant = false;    // sinds acquire() al eens gekregen
    bool m_routeWanted = false;
    bool m_calling = false;
    bool m_routed = false;
    bool m_routeFailed = false;
    bool m_speakerAllowed = false;
    bool m_speaker = false;
};

#endif
