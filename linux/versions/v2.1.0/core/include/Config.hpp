#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

namespace lww {

struct TaskEntry {
    QString text;
    bool done = false;
};

struct EffectStack {
    // Frosted Glass (real backdrop blur from wallpaper)
    bool glassEnabled = false;
    int glassBlurRadius = 14;
    int glassTintAlpha = 90;

    // Neon Glow (multi-pass bloom + bright core)
    bool neonEnabled = false;
    QString neonColor = "#38bdf8";
    int neonRadius = 8;
    int neonIntensity = 200;
    bool neonPulse = false;

    // Animated Water (multi-wave + caustics)
    bool waterEnabled = false;
    QString waterColor = "#0ea5e9";
    double waterSpeed = 1.0;
    double waterWaveHeight = 6.0;
    int waterOpacity = 130;

    // Lightning Arcs
    bool lightningEnabled = false;
    QString lightningColor = "#7dd3fc";
    int lightningIntensity = 210;
    double lightningSpeed = 1.0;

    // Drop Shadow
    bool shadowEnabled = false;
    QString shadowColor = "#000000";
    int shadowOffsetX = 3;
    int shadowOffsetY = 3;
    int shadowAlpha = 180;

    // Outline / Stroke
    bool outlineEnabled = false;
    QString outlineColor = "#000000";
    double outlineWidth = 1.5;

    // Gradient Fill
    bool gradientEnabled = false;
    QString gradientColor1 = "#38bdf8";
    QString gradientColor2 = "#a855f7";
    QStringList gradientColors; // Optional 2+ multi-stop colors
    bool gradientFullSpan = true; // Map gradient across full bar/ring & reveal by fill
    int gradientAngle = 45;
    bool neonFollowGradient = false; // Neon glow on bars/rings follows gradient colors

    // Chromatic RGB Split (Text)
    bool chromaticEnabled = false;
    int chromaticOffset = 2;
};

struct WidgetStyleConfig {
    bool enabled = false;
    double x = 3.0;
    double y = 5.0;
    QString posUnit = "percent"; // "percent" or "pixels"
    int width = 280;
    int height = 96;
    QString fontFamily = "Sans";
    QString fontStyle; // Exact font style/face (e.g. "Bold", "Condensed Italic")
    int fontSize = 14;
    QString subFontFamily; // Optional secondary font (e.g., Quote author / Tasks title)
    QString subFontStyle;
    int subFontSize = 0;   // 0 = use fontSize
    double letterSpacing = 0.0;
    double wordSpacing = 0.0;
    bool adaptiveColor = false;
    QString adaptiveMode = "difference";
    QString textColor = "#ebf0f8";
    QString bgColor = "#0e121a";
    int bgAlpha = 165;
    QString borderColor = "#ffffff";
    int borderAlpha = 45;
    int borderThickness = 1;
    int cornerRadius = 14;

    QString displayStyle = "box"; // "box", "bar", "led_bar", "ring"
    int barSegments = 10;
    int barThickness = 8;
    int ringThickness = 6;
    QString accentColor = "#38bdf8";

    EffectStack boxFx;
    EffectStack textFx;
    EffectStack barFx;
};

struct CpuWidgetOptions {
    bool showModel = true;
    bool showTotalUsage = true;
    bool showCoreCount = true;
    bool showPerCore = true;
    bool showFreq = true;
    bool showTemp = true;
    bool showLoadAvg = false;
};

struct RamWidgetOptions {
    bool showUsagePct = true;
    bool showUsedTotal = true;
    bool showAvailable = true;
    bool showCachedBuffers = false;
    bool showSwap = true;
};

struct GpuWidgetOptions {
    bool showName = true;
    bool showCoreUsage = true;
    bool showVramPct = true;
    bool showVramExact = true;
    bool showTemp = true;
    bool showFan = true;
    bool showPower = true;
    bool showClocks = false;
};

struct WidgetSettings {
    int liveContrastFps = 30;

    WidgetStyleConfig timeWidget;
    bool clock24h = true;

    WidgetStyleConfig dateWidget;
    QString dateFormat = "dddd, MMM d";

    WidgetStyleConfig weekdayWidget;
    bool weekdayAdaptiveColor = true;

    WidgetStyleConfig statsWidget;
    WidgetStyleConfig cpuWidget;
    CpuWidgetOptions cpuOpts;
    WidgetStyleConfig ramWidget;
    RamWidgetOptions ramOpts;
    WidgetStyleConfig gpuWidget;
    GpuWidgetOptions gpuOpts;

    WidgetStyleConfig netGuardWidget;
    QString netGuardStyle = "layers"; // "layers", "ping_list", "compact"
    bool netGuardShowLight = true;
    bool netGuardShowPing = true;
    bool netGuardShowAdapters = true;
    QStringList selectedInterfaces;
    WidgetStyleConfig netSpeedWidget;
    QString netPeekPosition = "top_right";
    int netPeekDurationMs = 5000;

    WidgetStyleConfig quoteWidget;
    int quoteIntervalSeconds = 60;
    QString quoteCategory = "all";
    bool quoteClickToSkip = true;
    QStringList customQuotes;

    WidgetStyleConfig tasksWidget;
    QList<TaskEntry> tasks;

    WidgetStyleConfig hotkeySheetPopup;
    WidgetStyleConfig netPeekPopup;
    QMap<QString, QString> hotkeys;

    WidgetSettings();
};

struct WorkspaceScene {
    QString type = "media";
    bool adoptWorkspaceMode = true;
    bool useGeneralFolders = true;
    bool useWorkspaceFolders = true;

    QString mediaSelectionMode = "folder";
    QString mediaFolder;
    QStringList mediaFolders;
    QString singleMediaPath;
    QStringList mediaFiles;

    bool shuffle = true;
    int shuffleIntervalSeconds = 300;
    bool recursive = true;
    bool muteVideo = true;
    QString scaleMode = "fill";
    bool transitionEnabled = true;
    int transitionDurationMs = 500;

    double parallaxSmallStrength = 0.06;
    double parallaxEqualZoom = 0.15;
    double parallaxEqualStrength = 0.08;
    double parallaxBigStrength = 0.35;
    double parallaxSmoothness = 0.06;
    QString parallaxEasing = "ease_out";
    bool parallaxAllowBlank = false;
    QString parallaxBlankUnit = "percent";
    double parallaxBlankValue = 5.0;

    bool edgeFadeEnabled = false;
    int edgeFadeSizePx = 120;
    bool edgeMirrorEnabled = false;
    int edgeMirrorFadePx = 160;
    double edgeMirrorOpacity = 0.85;

    QString color1 = "#0f141e";
    QString color2 = "#1e293b";
    bool useGradient = true;
    int gradientAngle = 135;

    QString terminalCommand;
    bool autoRestart = false;
    int restartDelayMs = 3000;
    QString restartTriggerText = "GAME OVER";
    int terminalAlpha = 95;
    bool mouseToArrows = false;
};

struct AppConfig {
    QString mode = "media";
    QString mediaFolder;
    QStringList mediaFolders;
    bool shuffle = true;
    int shuffleIntervalSeconds = 300;
    bool recursive = true;
    bool pauseWhenCovered = true;
    bool muteVideo = true;
    bool disableGnomeBg = true;
    QString scaleMode = "fill";
    bool transitionEnabled = true;
    int transitionDurationMs = 500;

    double parallaxSmallStrength = 0.06;
    double parallaxEqualZoom = 0.15;
    double parallaxEqualStrength = 0.08;
    double parallaxBigStrength = 0.35;
    double parallaxSmoothness = 0.06;
    QString parallaxEasing = "ease_out";
    bool parallaxAllowBlank = false;
    QString parallaxBlankUnit = "percent";
    double parallaxBlankValue = 5.0;
    bool edgeFadeEnabled = false;
    int edgeFadeSizePx = 120;
    bool edgeMirrorEnabled = false;
    int edgeMirrorFadePx = 160;
    double edgeMirrorOpacity = 0.85;

    QString terminalCommand;
    bool autoRestart = false;
    int restartDelayMs = 3000;
    QString restartTriggerText = "GAME OVER";
    int terminalAlpha = 95;
    bool mouseToArrows = false;

    bool globalInput = false;
    bool globalInputStartActive = false;

    QString workspaceMode = "per_workspace";
    int maxWorkspaces = 10;
    bool hasWorkspaceRules = false;
    bool cliOverride = false;
    QMap<int, WorkspaceScene> workspaces;
    WorkspaceScene defaultWorkspace;
    WidgetSettings widgets;

    WorkspaceScene sceneForWorkspace(int workspaceIndex) const;
    WorkspaceScene toScene() const;

    static AppConfig loadFromFile(const QString& filePath);
    static QString expandUserPath(const QString& path);
};

} // namespace lww
