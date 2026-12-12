#include "Config.hpp"
#include "WallpaperWindow.hpp"
#include "X11Adapter.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTimer>
#include <clocale>
#include <csignal>
#include <memory>
#include <unistd.h>

namespace {
volatile sig_atomic_t g_quitRequested = 0;
void onSignal(int /*sig*/) {
    g_quitRequested = 1;
}
} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    // libmpv requires LC_NUMERIC=C after QApplication initializes system locale.
    std::setlocale(LC_NUMERIC, "C");
    QCoreApplication::setApplicationName("live-wallpaper-widgets");
    QCoreApplication::setApplicationVersion("0.2.0");

    QCommandLineParser parser;
    parser.setApplicationDescription("Live Wallpaper Widgets (Linux)");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption configOpt(
        {"c", "config"},
        "Path to JSON configuration file",
        "path",
        QDir::currentPath() + "/config/default_config.json"
    );
    QCommandLineOption folderOpt(
        {"f", "folder"},
        "Override media folder path",
        "dir"
    );
    QCommandLineOption modeOpt(
        {"m", "mode"},
        "Scene mode: media or terminal",
        "mode"
    );
    QCommandLineOption terminalOpt(
        "terminal",
        "Shorthand for --mode terminal"
    );
    QCommandLineOption cmdOpt(
        "cmd",
        "Command to run in terminal mode (e.g. 'btop', 'cmatrix', 'python3 2048.py')",
        "command"
    );
    QCommandLineOption autoRestartOpt(
        "auto-restart",
        "Automatically restart terminal command on exit or trigger text"
    );
    QCommandLineOption restartOnOpt(
        "restart-on",
        "Trigger text for auto-restart (default: GAME OVER)",
        "text"
    );
    QCommandLineOption mouseArrowsOpt(
        "mouse-arrows",
        "Translate mouse movement/clicks into arrow keys in terminal mode"
    );
    QCommandLineOption alphaOpt(
        "alpha",
        "Terminal background opacity 0-255 (default: 95)",
        "0-255"
    );
    QCommandLineOption wsModeOpt(
        "workspace-mode",
        "Workspace behavior: same | shuffle_on_switch | per_workspace",
        "mode"
    );
    QCommandLineOption globalInputOpt(
        "global-input",
        "Enable global evdev input (toggle active state with Super+Shift+G)"
    );

    parser.addOption(configOpt);
    parser.addOption(folderOpt);
    parser.addOption(modeOpt);
    parser.addOption(terminalOpt);
    parser.addOption(cmdOpt);
    parser.addOption(autoRestartOpt);
    parser.addOption(restartOnOpt);
    parser.addOption(mouseArrowsOpt);
    parser.addOption(alphaOpt);
    parser.addOption(wsModeOpt);
    parser.addOption(globalInputOpt);
    parser.process(app);

    const QString cfgPath = parser.value(configOpt);
    lww::AppConfig config = lww::AppConfig::loadFromFile(cfgPath);
    if (parser.isSet(folderOpt)) {
        const QString folder = lww::AppConfig::expandUserPath(parser.value(folderOpt));
        config.mediaFolder = folder;
        config.defaultWorkspace.mediaFolder = folder;
    }
    if (parser.isSet(modeOpt)) {
        config.mode = parser.value(modeOpt);
        config.cliOverride = true;
    }
    if (parser.isSet(terminalOpt)) {
        config.mode = "terminal";
        config.cliOverride = true;
    }
    if (parser.isSet(cmdOpt)) {
        config.terminalCommand = parser.value(cmdOpt);
        config.cliOverride = true;
    }
    if (parser.isSet(autoRestartOpt)) {
        config.autoRestart = true;
    }
    if (parser.isSet(restartOnOpt)) {
        config.restartTriggerText = parser.value(restartOnOpt);
    }
    if (parser.isSet(mouseArrowsOpt)) {
        config.mouseToArrows = true;
    }
    if (parser.isSet(alphaOpt)) {
        config.terminalAlpha = qBound(0, parser.value(alphaOpt).toInt(), 255);
    }
    if (parser.isSet(wsModeOpt)) {
        config.workspaceMode = parser.value(wsModeOpt);
    }
    if (parser.isSet(globalInputOpt)) {
        config.globalInput = true;
    }

    auto adapter = std::make_unique<lww::X11Adapter>();
    lww::WallpaperWindow window(config, std::move(adapter), cfgPath);
    window.show();

    const QString pidPath = QString("/tmp/live-wallpaper-widgets-%1.pid").arg(getuid());
    {
        QFile pf(pidPath);
        if (pf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            pf.write(QByteArray::number(static_cast<qint64>(getpid())));
        }
    }

    std::signal(SIGTERM, onSignal);
    std::signal(SIGINT, onSignal);
    std::signal(SIGHUP, onSignal);
    QTimer sigTimer;
    QObject::connect(&sigTimer, &QTimer::timeout, &app, [&]() {
        if (g_quitRequested) {
            app.quit();
        }
    });
    sigTimer.start(100);

    const int rc = app.exec();
    QFile::remove(pidPath);
    return rc;
}
