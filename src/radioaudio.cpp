#include "radioaudio.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

#include <policy/audio-resource.h>
#include <policy/resource-set.h>

namespace {
const QString kService = QStringLiteral("org.nemomobile.Route.Manager");
const QString kPath = QStringLiteral("/org/nemomobile/Route/Manager");
const QString kLoopback = QStringLiteral("fmradioloopback");
const QString kDirect = QStringLiteral("fmradio");
const QString kSpeaker = QStringLiteral("speaker");
const int kMaxAttempts = 10;

QDBusMessage message(const QString &method, const QString &feature)
{
    QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, kService, method);
    m << feature;
    return m;
}
}

RadioAudio::RadioAudio(QObject *parent)
    : QObject(parent)
    , m_resources(new ResourcePolicy::ResourceSet(QStringLiteral("player"), this, true, false))
    , m_feature(kLoopback)
{
    auto *audio = new ResourcePolicy::AudioResource(QStringLiteral("player"));
    audio->setProcessID(QCoreApplication::applicationPid());
    audio->setStreamTag(QStringLiteral("media.name"), QStringLiteral("*"));
    m_resources->addResourceObject(audio);

    connect(m_resources, &ResourcePolicy::ResourceSet::resourcesGranted, this, [this] {
        if (m_wanted)
            setGranted(true);
    });
    connect(m_resources, &ResourcePolicy::ResourceSet::resourcesDenied, this, [this] {
        setGranted(false);
        // Na een onderbreking (gesprek, wekker) wachten we gewoon tot het weer mag
        if (m_wanted && !m_hadGrant)
            emit denied();
    });
    // Gesprek of wekker: even stil, de wens om te luisteren blijft bestaan
    connect(m_resources, &ResourcePolicy::ResourceSet::lostResources, this, [this] { setGranted(false); });
    connect(m_resources, &ResourcePolicy::ResourceSet::resourcesReleasedByManager, this, [this] { setGranted(false); });
    connect(m_resources, &ResourcePolicy::ResourceSet::resourcesBecameAvailable, this, [this] {
        if (m_wanted && !m_granted)
            m_resources->acquire();
    });

    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &RadioAudio::tryRoute);

    QDBusConnection::systemBus().connect(kService, kPath, kService, QStringLiteral("AudioFeatureChanged"),
                                         this, SLOT(onFeatureChanged(QString,uint,uint)));

    // Is de app de vorige keer hard gestopt met de radio aan, dan staat de route nog open
    if (QFile::exists(markerPath())) {
        call(QStringLiteral("Disable"), kLoopback);
        call(QStringLiteral("Disable"), kDirect);
        setMarker(false);
    }
}

RadioAudio::~RadioAudio()
{
    if (m_routeWanted) {
        closeRoute();
        // Zeker weten dat de berichten weg zijn voordat de app stopt
        QDBusConnection::systemBus().call(message(QStringLiteral("Disable"), m_feature), QDBus::Block, 1000);
    }
}

void RadioAudio::setGranted(bool on)
{
    if (m_granted == on)
        return;
    m_granted = on;
    if (on)
        m_hadGrant = true;
    emit grantedChanged();
}

void RadioAudio::acquire()
{
    m_wanted = true;
    m_hadGrant = m_granted;
    if (!m_granted)
        m_resources->acquire();
}

void RadioAudio::release()
{
    closeRoute();
    if (!m_wanted)
        return;
    m_wanted = false;
    m_resources->release();
    setGranted(false);
}

void RadioAudio::openRoute()
{
    if (m_routeWanted)
        return;
    m_routeWanted = true;
    m_attempts = 0;
    m_feature = kLoopback;
    setMarker(true);
    tryRoute();
}

void RadioAudio::closeRoute()
{
    m_retry.stop();
    if (!m_routeWanted)
        return;
    m_routeWanted = false;
    if (m_speaker)
        call(QStringLiteral("Disable"), kSpeaker);
    call(QStringLiteral("Disable"), m_feature);
    setMarker(false);
    m_routed = false;
    m_routeFailed = false;
    emit routeChanged();
}

// Direct na het aanzetten weigert het systeem soms nog even; daarom een paar pogingen,
// om en om met de twee manieren die Sailfish kent.
void RadioAudio::tryRoute()
{
    if (!m_routeWanted || m_calling)
        return;
    m_calling = true;
    auto *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(message(QStringLiteral("Enable"), m_feature), 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, &RadioAudio::onRouteReply);
}

void RadioAudio::onRouteReply(QDBusPendingCallWatcher *watcher)
{
    watcher->deleteLater();
    m_calling = false;
    const QDBusPendingReply<> reply = *watcher;
    if (!m_routeWanted) {
        if (!reply.isError())
            call(QStringLiteral("Disable"), m_feature);     // intussen uitgezet
        return;
    }
    if (!reply.isError()) {
        m_routed = true;
        m_routeFailed = false;
        emit routeChanged();
        readSpeaker();
        return;
    }
    m_routed = false;
    if (++m_attempts < kMaxAttempts) {
        m_feature = m_feature == kLoopback ? kDirect : kLoopback;
        m_retry.start(300);
    } else {
        qWarning("FM-radio: geen geluidsroute: %s", qPrintable(reply.error().message()));
        m_feature = kLoopback;
        m_routeFailed = true;
    }
    emit routeChanged();
}

// De melding over de luidspreker komt alleen bij een verandering; vraag de stand dus ook op
void RadioAudio::readSpeaker()
{
    const auto ask = [this](const QString &method, bool *target) {
        auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(
            QDBusMessage::createMethodCall(kService, kPath, kService, method), 3000), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, target](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            const QDBusPendingReply<QStringList> reply = *w;
            if (reply.isError() || *target == reply.value().contains(kSpeaker))
                return;
            *target = !*target;
            emit speakerChanged();
        });
    };
    ask(QStringLiteral("FeaturesAllowed"), &m_speakerAllowed);
    ask(QStringLiteral("FeaturesEnabled"), &m_speaker);
}

void RadioAudio::onFeatureChanged(const QString &name, uint allowed, uint enabled)
{
    if (name == kSpeaker) {
        if (m_speakerAllowed != (allowed != 0) || m_speaker != (enabled != 0)) {
            m_speakerAllowed = allowed != 0;
            m_speaker = enabled != 0;
            emit speakerChanged();
        }
        return;
    }
    if (!m_routeWanted || (name != kLoopback && name != kDirect))
        return;
    if (name == m_feature && m_routed && !enabled) {
        m_routed = false;
        emit routeChanged();
    }
    // Bijvoorbeeld een koptelefoon erin gestoken: opnieuw proberen
    if (allowed && !enabled && !m_routed && !m_retry.isActive()) {
        m_attempts = 0;
        m_retry.start(300);
    }
}

void RadioAudio::setSpeaker(bool on)
{
    call(on ? QStringLiteral("Enable") : QStringLiteral("Disable"), kSpeaker);
}

void RadioAudio::call(const QString &method, const QString &feature)
{
    QDBusConnection::systemBus().asyncCall(message(method, feature), 3000);
}

QString RadioAudio::markerPath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/radio-aan");
}

void RadioAudio::setMarker(bool on)
{
    if (!on) {
        QFile::remove(markerPath());
        return;
    }
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QFile f(markerPath());
    f.open(QIODevice::WriteOnly);
}
