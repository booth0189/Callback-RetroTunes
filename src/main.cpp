#include <sailfishapp.h>

#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <QScopedPointer>
#include <QSocketNotifier>

#include <csignal>
#include <sys/socket.h>
#include <unistd.h>

#include "coverfinder.h"
#include "coverprovider.h"
#include "eventlog.h"
#include "library.h"
#include "nestcast.h"
#include "playlists.h"
#include "playqueue.h"
#include "radioaudio.h"
#include "radioinfo.h"

// Ook bij afsluiten door het systeem (SIGTERM) netjes stoppen: de radio moet uit
static int termSockets[2];
static void onTerm(int)
{
    const char c = 1;
    if (::write(termSockets[0], &c, 1) < 0) { }
}

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // Moet overeenkomen met [X-Sailjail] in het .desktop-bestand
    app->setOrganizationName(QStringLiteral("org.retrotunes"));
    app->setApplicationName(QStringLiteral("harbour-retrotunes"));

    QScopedPointer<QSocketNotifier> termNotifier;
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, termSockets) == 0) {
        termNotifier.reset(new QSocketNotifier(termSockets[1], QSocketNotifier::Read));
        QObject::connect(termNotifier.data(), &QSocketNotifier::activated, app.data(), &QCoreApplication::quit);
        std::signal(SIGTERM, onTerm);
    }

    EventLog eventLog;
    Library library;
    CoverFinder covers(&library);
    Playlists playlists(&library);
    PlayQueue queue(&library);
    RadioAudio radioAudio;
    RadioInfo radioInfo;
    NestCast cast;

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->engine()->addImageProvider(QStringLiteral("cover"), new CoverProvider);
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
    view->rootContext()->setContextProperty(QStringLiteral("eventLog"), &eventLog);
    view->rootContext()->setContextProperty(QStringLiteral("library"), &library);
    view->rootContext()->setContextProperty(QStringLiteral("covers"), &covers);
    view->rootContext()->setContextProperty(QStringLiteral("playlists"), &playlists);
    view->rootContext()->setContextProperty(QStringLiteral("queue"), &queue);
    view->rootContext()->setContextProperty(QStringLiteral("radioAudio"), &radioAudio);
    view->rootContext()->setContextProperty(QStringLiteral("cast"), &cast);
    view->rootContext()->setContextProperty(QStringLiteral("radioInfo"), &radioInfo);
    view->setSource(SailfishApp::pathToMainQml());
    view->show();

    return app->exec();
}
