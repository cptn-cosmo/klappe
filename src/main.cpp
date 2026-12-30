// SPDX-License-Identifier: GPL-3.0-or-later

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>

#include <KAboutData>
#include <KCrash>
#include <KDBusService>
#include <KIconTheme>
#include <KLocalizedQmlContext>
#include <KLocalizedString>

#include "app.h"
#include "capabilities.h"
#include "klappe-version.h"
#include "klappeconfig.h"
#include "overlays.h"
#include "recorder.h"

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    KIconTheme::initTheme();
    QApplication app(argc, argv);
    KLocalizedString::setApplicationDomain("klappe");

    // Native look on Plasma, with a sane fallback elsewhere.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(u"org.kde.desktop"_s);
    if (qEnvironmentVariableIsEmpty("QT_STYLE_OVERRIDE"))
        QApplication::setStyle(u"breeze"_s);

    const QIcon icon = QIcon::fromTheme(u"org.kde.klappe"_s, QIcon::fromTheme(u"media-record"_s));
    KAboutData about(u"klappe"_s,
                     i18n("Klappe"),
                     QStringLiteral(KLAPPE_VERSION_STRING),
                     i18n("Record, replay and stream your screen with GPU Screen Recorder"),
                     KAboutLicense::GPL_V3,
                     i18n("© 2026 Klappe contributors"));
    about.setDesktopFileName(u"org.kde.klappe"_s);
    about.setProgramLogo(icon);
    about.setHomepage(u"https://github.com/cptn-cosmo/klappe"_s);
    about.setBugAddress("https://github.com/cptn-cosmo/klappe/issues");
    about.addCredit(i18n("dec05eba"), i18n("Author of GPU Screen Recorder"));
    KAboutData::setApplicationData(about);
    QGuiApplication::setWindowIcon(icon);

    KCrash::initialize();

    QCommandLineParser parser;
    about.setupCommandLine(&parser);
    parser.process(app);
    about.processCommandLine(&parser);

    KDBusService service(KDBusService::Unique);

    // The window hides instead of closing while recording; App::quit() ends the app.
    QApplication::setQuitOnLastWindowClosed(false);
    QCoreApplication::setQuitLockEnabled(false);

    Capabilities capabilities;
    Recorder recorder(&capabilities);
    Overlays overlays(&recorder);
    App controller(&capabilities, &recorder);

    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    const char *uri = "org.kde.klappe.backend";
    qmlRegisterSingletonInstance(uri, 1, 0, "Config", KlappeConfig::self());
    qmlRegisterSingletonInstance(uri, 1, 0, "Capabilities", &capabilities);
    qmlRegisterSingletonInstance(uri, 1, 0, "Recorder", &recorder);
    qmlRegisterSingletonInstance(uri, 1, 0, "Overlays", &overlays);
    qmlRegisterSingletonInstance(uri, 1, 0, "App", &controller);

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [] {
        KlappeConfig::self()->save();
    });

    engine.loadFromModule("org.kde.klappe", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    controller.setWindow(window);

    // A second launch brings the running window forward.
    QObject::connect(&service, &KDBusService::activateRequested, window, [window] {
        window->show();
        window->raise();
        window->requestActivate();
    });

    capabilities.refresh();
    return app.exec();
}
