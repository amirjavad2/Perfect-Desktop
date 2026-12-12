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

struct WidgetStyleConfig {
    bool enabled = false;
    double x = 3.0;
    double y = 5.0;
    QString posUnit = "percent"; // "percent" or "pixels"
    int width = 280;
    int height = 96;
    QString fontFamily = "Sans";
    int fontSize = 14;
    double letterSpacing = 0.0;
    double wordSpacing = 0.0;
    bool adaptiveColor = false;
    QString adaptiveMode = "difference"; // "difference", "exclusion", "overlay", "soft_light", "hard_light", "screen", "multiply", "color_dodge", "color_burn", "per_pixel", "per_widget"
    QString textColor = "#ebf0f8";
    QString bgColor = "#0e121a";
    int bgAlpha = 165;
    QString borderColor = "#ffffff";
    int borderAlpha = 45;
    int borderThickness = 1;
    int cornerRadius = 14;
    QString visualEffect = "none";  // "none", "glass", "neon", "water", "lightning"
    QString effectTarget = "all";   // "all", "box", "text", "bar_ring"
    QString textEffect = "none";    // "none", "shadow", "outline", "neon_glow", "gradient"
    QString displayStyle = "box";   // "box", "bar", "led_bar", "ring"
    int barSegments = 10;
    int barThickness = 8;
    int ringThickness = 6;
    QString accentColor = "#38bdf8";
};

struct WidgetSettings {
    int liveContrastFps = 30; // 0 = off/slow(500ms), 30, 60, 90, 120, 144 (only when desktop focused)

    WidgetStyleConfig timeWidget;
    bool clock24h = true;

    WidgetStyleConfig dateWidget;
    QString dateFormat = "dddd, MMM d";

    WidgetStyleConfig weekdayWidget;
    bool weekdayAdaptiveColor = true;

    WidgetStyleConfig statsWidget;

    WidgetStyleConfig netGuardWidget;
    QString netGuardStyle = "ping_list"; // "compact" or "ping_list"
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

    WidgetSettings();
};

struct WorkspaceScene {
    QString type = "media"; // "media", "terminal", "terminal_only", "color"
    bool adoptWorkspaceMode = true;
    bool useGeneralFolders = true;
    bool useWorkspaceFolders = true;

    QString mediaSelectionMode = "folder"; // "folder", "single", "multi"
    QString mediaFolder;
    QStringList mediaFolders;
    QString singleMediaPath;
    QStringList mediaFiles;

    bool shuffle = true;
    int shuffleIntervalSeconds = 300;
    bool recursive = true;
    bool muteVideo = true;
    QString scaleMode = "fill"; // "fill", "fit", "stretch", "center", "smart_center", "parallax", "collage"

    // Parallax movement & blank-edge controls
    double parallaxSmallStrength = 0.06;
    double parallaxEqualZoom = 0.15;
    double parallaxEqualStrength = 0.08;
    double parallaxBigStrength = 0.35;
    double parallaxSmoothness = 0.06;
    QString parallaxEasing = "ease_out"; // "ease_out", "ease_in", "linear"
    bool parallaxAllowBlank = false;
    QString parallaxBlankUnit = "percent"; // "percent" or "pixels"
    double parallaxBlankValue = 5.0;

    // Edge fill effects (starting from where picture ends)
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
    QString scaleMode = "fill";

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

    QString workspaceMode = "per_workspace"; // "same", "shuffle_on_switch", "per_workspace"
    int maxWorkspaces = 10;                  // workspaces 0..9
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
