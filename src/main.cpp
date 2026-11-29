// VLCx - a modern interface for the VLC engine.
// See README.md and guardrails/ for the rules this code follows.

#include "dev/UiScript.h"
#include "engine/VlcPlayer.h"

#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTimer>
#include <QUrl>

#include <cstdio>
#include <memory>

namespace {

int g_qmlWarnings = 0;
QtMessageHandler g_previousHandler = nullptr;

// Counts QML warnings so --quit-after can fail the smoke test (tests/CMakeLists.txt).
void messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const bool fromQml = (context.file && QByteArray(context.file).endsWith(".qml"))
        || message.contains(QLatin1String(".qml:"));
    if (fromQml && type >= QtWarningMsg)
        ++g_qmlWarnings;
    if (g_previousHandler)
        g_previousHandler(type, context, message);
}

} // namespace

int main(int argc, char *argv[])
{
    // Smooth edges for the vector icons and the cone volume control.
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setSamples(4);
    QSurfaceFormat::setDefaultFormat(format);

    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("VLCx"));
    QGuiApplication::setOrganizationName(QStringLiteral("VLCx"));
    QGuiApplication::setApplicationVersion(QStringLiteral(VLCX_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("org.vlcx.VLCx"));   // matches the installed .desktop file
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/qt/qml/VLCx/resources/branding/vlcx-256.png")));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("VLCx - a modern interface for the VLC engine"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("media"), QStringLiteral("Files or URLs to play."), QStringLiteral("[media...]"));
    const QCommandLineOption grabOption(QStringLiteral("grab"),
        QStringLiteral("Save a screenshot of the window to <file>, then quit (for UI checks)."), QStringLiteral("file"));
    const QCommandLineOption grabAfterOption(QStringLiteral("grab-after"),
        QStringLiteral("Delay before --grab, in ms (default 2500)."), QStringLiteral("ms"), QStringLiteral("2500"));
    const QCommandLineOption quitAfterOption(QStringLiteral("quit-after"),
        QStringLiteral("Quit after <ms>; exit code 1 if QML reported warnings (smoke test)."), QStringLiteral("ms"));
    const QCommandLineOption pausedOption(QStringLiteral("paused"),
        QStringLiteral("Pause as soon as playback starts (useful with --grab)."));
    const QCommandLineOption panelOption(QStringLiteral("panel"),
        QStringLiteral("Open a panel shortly after start: audio, subtitles or video (for UI checks)."), QStringLiteral("name"));
    const QCommandLineOption addToLibraryOption(QStringLiteral("add-to-library"),
        QStringLiteral("Add <folder> to the library (as videos, or music with --music) and scan it."), QStringLiteral("folder"));
    const QCommandLineOption musicOption(QStringLiteral("music"), QStringLiteral("With --add-to-library: a music folder."));
    const QCommandLineOption uiScriptOption(QStringLiteral("ui-script"),
        QStringLiteral("Drive the UI from a script of input steps and checks, then quit (see tools/ui-check.vxs)."), QStringLiteral("file"));
    const QCommandLineOption uiOutOption(QStringLiteral("ui-out"), QStringLiteral("Where --ui-script saves screenshots."),
        QStringLiteral("dir"), QStringLiteral("preview/screens"));
    const QCommandLineOption uiDemoOption(QStringLiteral("ui-demo"), QStringLiteral("Folder that ${DEMO} means in --ui-script."),
        QStringLiteral("dir"), QDir::currentPath());
    const QCommandLineOption uiFormatOption(QStringLiteral("ui-format"), QStringLiteral("Screenshot format for --ui-script: png or jpg."),
        QStringLiteral("format"), QStringLiteral("png"));
    parser.addOptions({ grabOption, grabAfterOption, quitAfterOption, pausedOption, panelOption, addToLibraryOption, musicOption,
                        uiScriptOption, uiOutOption, uiDemoOption, uiFormatOption });
    parser.process(app);

    g_previousHandler = qInstallMessageHandler(messageHandler);

    // Declared before the engine so it outlives every QML object (VideoSurface detaches from it).
    VlcPlayer player;
    if (!player.ready())
        std::fprintf(stderr, "vlcx: %s\n", qPrintable(player.errorString()));

    QQmlApplicationEngine engine;
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    engine.setInitialProperties({ { QStringLiteral("player"), QVariant::fromValue(&player) } });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/VLCx/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    // Open media only after QML (and its VideoSurface) exists, so video callbacks are in place.
    QList<QUrl> urls;
    for (const QString &arg : parser.positionalArguments())
        urls.append(QUrl::fromUserInput(arg, QDir::currentPath(), QUrl::AssumeLocalFile));
    if (parser.isSet(pausedOption)) {
        auto connection = std::make_shared<QMetaObject::Connection>();
        *connection = QObject::connect(&player, &VlcPlayer::playingChanged, &player, [&player, connection] {
            if (player.playing()) {
                player.pause();
                QObject::disconnect(*connection);
            }
        });
    }
    player.openUrls(urls);

    for (const QString &folder : parser.values(addToLibraryOption)) {
        QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "addLibraryRoot",
                                  Q_ARG(QVariant, QFileInfo(folder).absoluteFilePath()),
                                  Q_ARG(QVariant, parser.isSet(musicOption) ? QStringLiteral("music") : QStringLiteral("video")));
    }

    if (parser.isSet(panelOption)) {
        const QString panel = parser.value(panelOption);
        QTimer::singleShot(1500, &app, [&engine, panel] {
            QMetaObject::invokeMethod(engine.rootObjects().constFirst(), "openPanel", Q_ARG(QVariant, panel));
        });
    }

    if (parser.isSet(uiScriptOption)) {
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
        auto *script = new UiScript(window, parser.value(uiScriptOption), parser.value(uiOutOption), parser.value(uiDemoOption),
                                    parser.value(uiFormatOption), &app);
        QObject::connect(script, &UiScript::finished, &app, [](int failures) {
            if (g_qmlWarnings > 0)
                std::fprintf(stderr, "vlcx: %d QML warning(s)\n", g_qmlWarnings);
            QCoreApplication::exit(failures > 0 || g_qmlWarnings > 0 ? 1 : 0);
        });
        script->start();
    }

    if (parser.isSet(grabOption)) {
        const QString file = parser.value(grabOption);
        QTimer::singleShot(parser.value(grabAfterOption).toInt(), &app, [&engine, file] {
            auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            const bool saved = window && window->grabWindow().save(file);
            std::fprintf(stderr, saved ? "vlcx: saved %s\n" : "vlcx: could not save %s\n", qPrintable(file));
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }

    if (parser.isSet(quitAfterOption)) {
        QTimer::singleShot(parser.value(quitAfterOption).toInt(), &app, [] {
            if (g_qmlWarnings > 0)
                std::fprintf(stderr, "vlcx: %d QML warning(s)\n", g_qmlWarnings);
            QCoreApplication::exit(g_qmlWarnings > 0 ? 1 : 0);
        });
    }

    return QGuiApplication::exec();
}
