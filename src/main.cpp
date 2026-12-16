#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <clocale>

#include "AppHelper.h"
#include "LibraryManager.h"
#include "MpvItem.h"
#include "ThemeManager.h"
#include "ThumbnailProvider.h"

int main(int argc, char *argv[]) {
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");

    app.setApplicationName(QStringLiteral("quasar-video"));
    app.setOrganizationName(QStringLiteral("Quasar"));
    app.setDesktopFileName(QStringLiteral("org.quasar.Video"));

    // Bundled icon font (subset of Material Symbols Rounded) -> works on any distro
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/MaterialSymbolsRounded.ttf"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/org.quasar.Video.svg")));

    QFont uiFont;
    uiFont.setFamilies({QStringLiteral("Adwaita Sans"), QStringLiteral("Inter"), QStringLiteral("Cantarell"),
                        QStringLiteral("Noto Sans"), QStringLiteral("DejaVu Sans"), QStringLiteral("sans-serif")});
    uiFont.setPixelSize(13);
    app.setFont(uiFont);

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    qmlRegisterType<MpvItem>("QuasarVideo", 1, 0, "MpvItem");

    ThemeManager theme;
    LibraryManager library;
    AppHelper helper;

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &library, &LibraryManager::saveState);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("thumb"), new ThumbnailProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("Theme"), &theme);
    engine.rootContext()->setContextProperty(QStringLiteral("Library"), &library);
    engine.rootContext()->setContextProperty(QStringLiteral("App"), &helper);

    const QUrl url(QStringLiteral("qrc:/qml/Main.qml"));
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreated,
        &app,
        [url](QObject *obj, const QUrl &objUrl) {
            if (!obj && url == objUrl) {
                QCoreApplication::exit(-1);
            }
        },
        Qt::QueuedConnection
    );

    engine.load(url);
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    const QString argPath = (argc > 1) ? QString::fromLocal8Bit(argv[1]) : QString();
    QTimer::singleShot(0, &library, [&library, argPath]() {
        if (!argPath.isEmpty()) {
            library.openPath(argPath);
        } else {
            library.restoreLastSession();
        }
    });

    return app.exec();
}
