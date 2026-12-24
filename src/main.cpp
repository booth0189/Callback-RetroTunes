#include <sailfishapp.h>

#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <QScopedPointer>

#include "coverprovider.h"
#include "library.h"
#include "playlists.h"
#include "playqueue.h"

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // Moet overeenkomen met [X-Sailjail] in het .desktop-bestand
    app->setOrganizationName(QStringLiteral("org.retrotunes"));
    app->setApplicationName(QStringLiteral("harbour-retrotunes"));

    Library library;
    Playlists playlists(&library);
    PlayQueue queue(&library);

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->engine()->addImageProvider(QStringLiteral("cover"), new CoverProvider);
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
    view->rootContext()->setContextProperty(QStringLiteral("library"), &library);
    view->rootContext()->setContextProperty(QStringLiteral("playlists"), &playlists);
    view->rootContext()->setContextProperty(QStringLiteral("queue"), &queue);
    view->setSource(SailfishApp::pathToMainQml());
    view->show();

    return app->exec();
}
