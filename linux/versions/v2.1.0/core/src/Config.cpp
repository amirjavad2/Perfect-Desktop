#include "Config.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace lww {

namespace {

void parseEffectStack(const QJsonObject& obj, EffectStack& fx) {
    if (obj.contains("glass_enabled")) fx.glassEnabled = obj.value("glass_enabled").toBool(fx.glassEnabled);
    if (obj.contains("glass_blur_radius")) fx.glassBlurRadius = qBound(2, obj.value("glass_blur_radius").toInt(fx.glassBlurRadius), 40);
    if (obj.contains("glass_tint_alpha")) fx.glassTintAlpha = qBound(0, obj.value("glass_tint_alpha").toInt(fx.glassTintAlpha), 240);

    if (obj.contains("neon_enabled")) fx.neonEnabled = obj.value("neon_enabled").toBool(fx.neonEnabled);
    if (obj.contains("neon_color")) fx.neonColor = obj.value("neon_color").toString(fx.neonColor);
    if (obj.contains("neon_radius")) fx.neonRadius = qBound(2, obj.value("neon_radius").toInt(fx.neonRadius), 30);
    if (obj.contains("neon_intensity")) fx.neonIntensity = qBound(20, obj.value("neon_intensity").toInt(fx.neonIntensity), 255);
    if (obj.contains("neon_pulse")) fx.neonPulse = obj.value("neon_pulse").toBool(fx.neonPulse);

    if (obj.contains("water_enabled")) fx.waterEnabled = obj.value("water_enabled").toBool(fx.waterEnabled);
    if (obj.contains("water_color")) fx.waterColor = obj.value("water_color").toString(fx.waterColor);
    if (obj.contains("water_speed")) fx.waterSpeed = qBound(0.1, obj.value("water_speed").toDouble(fx.waterSpeed), 5.0);
    if (obj.contains("water_wave_height")) fx.waterWaveHeight = qBound(1.0, obj.value("water_wave_height").toDouble(fx.waterWaveHeight), 24.0);
    if (obj.contains("water_opacity")) fx.waterOpacity = qBound(10, obj.value("water_opacity").toInt(fx.waterOpacity), 255);

    if (obj.contains("lightning_enabled")) fx.lightningEnabled = obj.value("lightning_enabled").toBool(fx.lightningEnabled);
    if (obj.contains("lightning_color")) fx.lightningColor = obj.value("lightning_color").toString(fx.lightningColor);
    if (obj.contains("lightning_intensity")) fx.lightningIntensity = qBound(20, obj.value("lightning_intensity").toInt(fx.lightningIntensity), 255);
    if (obj.contains("lightning_speed")) fx.lightningSpeed = qBound(0.1, obj.value("lightning_speed").toDouble(fx.lightningSpeed), 5.0);

    if (obj.contains("shadow_enabled")) fx.shadowEnabled = obj.value("shadow_enabled").toBool(fx.shadowEnabled);
    if (obj.contains("shadow_color")) fx.shadowColor = obj.value("shadow_color").toString(fx.shadowColor);
    if (obj.contains("shadow_offset_x")) fx.shadowOffsetX = qBound(-20, obj.value("shadow_offset_x").toInt(fx.shadowOffsetX), 20);
    if (obj.contains("shadow_offset_y")) fx.shadowOffsetY = qBound(-20, obj.value("shadow_offset_y").toInt(fx.shadowOffsetY), 20);
    if (obj.contains("shadow_alpha")) fx.shadowAlpha = qBound(10, obj.value("shadow_alpha").toInt(fx.shadowAlpha), 255);

    if (obj.contains("outline_enabled")) fx.outlineEnabled = obj.value("outline_enabled").toBool(fx.outlineEnabled);
    if (obj.contains("outline_color")) fx.outlineColor = obj.value("outline_color").toString(fx.outlineColor);
    if (obj.contains("outline_width")) fx.outlineWidth = qBound(0.5, obj.value("outline_width").toDouble(fx.outlineWidth), 8.0);

    if (obj.contains("gradient_enabled")) fx.gradientEnabled = obj.value("gradient_enabled").toBool(fx.gradientEnabled);
    if (obj.contains("gradient_color1")) fx.gradientColor1 = obj.value("gradient_color1").toString(fx.gradientColor1);
    if (obj.contains("gradient_color2")) fx.gradientColor2 = obj.value("gradient_color2").toString(fx.gradientColor2);
    if (obj.contains("gradient_colors") && obj["gradient_colors"].isArray()) {
        fx.gradientColors.clear();
        for (const QJsonValue& cv : obj["gradient_colors"].toArray()) {
            const QString cs = cv.toString().trimmed();
            if (!cs.isEmpty()) fx.gradientColors.append(cs);
        }
    }
    if (obj.contains("gradient_full_span")) fx.gradientFullSpan = obj.value("gradient_full_span").toBool(fx.gradientFullSpan);
    if (obj.contains("gradient_angle")) fx.gradientAngle = obj.value("gradient_angle").toInt(fx.gradientAngle);
    if (obj.contains("neon_follow_gradient")) fx.neonFollowGradient = obj.value("neon_follow_gradient").toBool(fx.neonFollowGradient);

    if (obj.contains("chromatic_enabled")) fx.chromaticEnabled = obj.value("chromatic_enabled").toBool(fx.chromaticEnabled);
    if (obj.contains("chromatic_offset")) fx.chromaticOffset = qBound(1, obj.value("chromatic_offset").toInt(fx.chromaticOffset), 10);
}

void parseWidgetStyle(const QJsonObject& obj, WidgetStyleConfig& s) {
    if (obj.contains("enabled")) s.enabled = obj.value("enabled").toBool(s.enabled);
    if (obj.contains("x")) s.x = obj.value("x").toDouble(s.x);
    if (obj.contains("y")) s.y = obj.value("y").toDouble(s.y);
    if (obj.contains("pos_unit")) s.posUnit = obj.value("pos_unit").toString(s.posUnit);
    if (obj.contains("width")) s.width = qMax(60, obj.value("width").toInt(s.width));
    if (obj.contains("height")) s.height = qMax(36, obj.value("height").toInt(s.height));
    if (obj.contains("font_family")) s.fontFamily = obj.value("font_family").toString(s.fontFamily);
    if (obj.contains("font_style")) s.fontStyle = obj.value("font_style").toString(s.fontStyle);
    if (obj.contains("font_size")) s.fontSize = qBound(6, obj.value("font_size").toInt(s.fontSize), 160);
    if (obj.contains("sub_font_family")) s.subFontFamily = obj.value("sub_font_family").toString(s.subFontFamily);
    if (obj.contains("sub_font_style")) s.subFontStyle = obj.value("sub_font_style").toString(s.subFontStyle);
    if (obj.contains("sub_font_size")) s.subFontSize = qBound(0, obj.value("sub_font_size").toInt(s.subFontSize), 160);
    if (obj.contains("letter_spacing")) s.letterSpacing = qBound(-10.0, obj.value("letter_spacing").toDouble(s.letterSpacing), 80.0);
    if (obj.contains("word_spacing")) s.wordSpacing = qBound(-20.0, obj.value("word_spacing").toDouble(s.wordSpacing), 100.0);
    if (obj.contains("adaptive_color")) s.adaptiveColor = obj.value("adaptive_color").toBool(s.adaptiveColor);
    if (obj.contains("adaptive_mode")) s.adaptiveMode = obj.value("adaptive_mode").toString(s.adaptiveMode);
    if (obj.contains("text_color")) s.textColor = obj.value("text_color").toString(s.textColor);
    if (obj.contains("bg_color")) s.bgColor = obj.value("bg_color").toString(s.bgColor);
    if (obj.contains("bg_alpha")) s.bgAlpha = qBound(0, obj.value("bg_alpha").toInt(s.bgAlpha), 255);
    if (obj.contains("border_color")) s.borderColor = obj.value("border_color").toString(s.borderColor);
    if (obj.contains("border_alpha")) s.borderAlpha = qBound(0, obj.value("border_alpha").toInt(s.borderAlpha), 255);
    if (obj.contains("border_thickness")) s.borderThickness = qBound(0, obj.value("border_thickness").toInt(s.borderThickness), 12);
    if (obj.contains("corner_radius")) s.cornerRadius = qBound(0, obj.value("corner_radius").toInt(s.cornerRadius), 48);
    if (obj.contains("display_style")) s.displayStyle = obj.value("display_style").toString(s.displayStyle);
    if (obj.contains("bar_segments")) s.barSegments = qBound(3, obj.value("bar_segments").toInt(s.barSegments), 30);
    if (obj.contains("bar_thickness")) s.barThickness = qBound(3, obj.value("bar_thickness").toInt(s.barThickness), 24);
    if (obj.contains("ring_thickness")) s.ringThickness = qBound(2, obj.value("ring_thickness").toInt(s.ringThickness), 20);
    if (obj.contains("accent_color")) s.accentColor = obj.value("accent_color").toString(s.accentColor);

    if (obj.contains("box_fx") && obj["box_fx"].isObject()) {
        parseEffectStack(obj["box_fx"].toObject(), s.boxFx);
    }
    if (obj.contains("text_fx") && obj["text_fx"].isObject()) {
        parseEffectStack(obj["text_fx"].toObject(), s.textFx);
    }
    if (obj.contains("bar_fx") && obj["bar_fx"].isObject()) {
        parseEffectStack(obj["bar_fx"].toObject(), s.barFx);
    }

    // Legacy v1.3.1 compatibility
    if (!obj.contains("box_fx") && obj.contains("visual_effect")) {
        const QString ve = obj.value("visual_effect").toString();
        const QString et = obj.value("effect_target").toString("all");
        if (et == "all" || et == "box") {
            s.boxFx.glassEnabled = (ve == "glass");
            s.boxFx.neonEnabled = (ve == "neon");
            s.boxFx.waterEnabled = (ve == "water");
            s.boxFx.neonColor = s.accentColor;
        }
        if (et == "all" || et == "bar_ring") {
            s.barFx.neonEnabled = (ve == "neon");
            s.barFx.waterEnabled = (ve == "water");
            s.barFx.lightningEnabled = (ve == "lightning");
            s.barFx.neonColor = s.accentColor;
        }
    }
}

QStringList parsePathList(const QJsonObject& obj, const QString& key) {
    QStringList list;
    if (obj.contains(key) && obj[key].isArray()) {
        for (const QJsonValue& val : obj[key].toArray()) {
            if (val.isString()) {
                const QString p = AppConfig::expandUserPath(val.toString().trimmed());
                if (!p.isEmpty()) {
                    list.append(p);
                }
            }
        }
    }
    return list;
}

WorkspaceScene parseSceneObject(const QJsonObject& obj, const AppConfig& fallback) {
    WorkspaceScene s;
    s.type = obj.value("type").toString(fallback.mode);
    if (s.type == "media_folder") {
        s.type = "media";
    }
    s.adoptWorkspaceMode = obj.value("adopt_workspace_mode").toBool(true);
    s.useGeneralFolders = obj.value("use_general_folders").toBool(true);
    s.useWorkspaceFolders = obj.value("use_workspace_folders").toBool(true);
    s.mediaSelectionMode = obj.value("media_selection_mode").toString("folder");
    s.singleMediaPath = AppConfig::expandUserPath(obj.value("single_media_path").toString());
    s.mediaFiles = parsePathList(obj, "media_files");

    QStringList wsFolders = parsePathList(obj, "folders");
    if (wsFolders.isEmpty()) {
        wsFolders = parsePathList(obj, "media_folders");
    }
    if (wsFolders.isEmpty() && obj.contains("folder") && obj["folder"].isString()) {
        const QString f = AppConfig::expandUserPath(obj["folder"].toString().trimmed());
        if (!f.isEmpty()) {
            wsFolders.append(f);
        }
    }

    s.mediaFolders.clear();
    if (s.useGeneralFolders) {
        for (const QString& gf : fallback.mediaFolders) {
            if (!s.mediaFolders.contains(gf)) {
                s.mediaFolders.append(gf);
            }
        }
    }
    if (s.useWorkspaceFolders) {
        for (const QString& wf : wsFolders) {
            if (!s.mediaFolders.contains(wf)) {
                s.mediaFolders.append(wf);
            }
        }
    }
    if (!s.mediaFolders.isEmpty()) {
        s.mediaFolder = s.mediaFolders.first();
    }

    s.shuffle = obj.value("shuffle").toBool(fallback.shuffle);
    s.shuffleIntervalSeconds = qMax(5, obj.value("shuffle_interval_seconds").toInt(fallback.shuffleIntervalSeconds));
    s.recursive = obj.value("recursive").toBool(fallback.recursive);
    s.muteVideo = obj.value("mute_video").toBool(fallback.muteVideo);
    s.scaleMode = obj.value("scale_mode").toString(fallback.scaleMode);
    s.transitionEnabled = obj.value("transition_enabled").toBool(fallback.transitionEnabled);
    s.transitionDurationMs = qBound(100, obj.value("transition_duration_ms").toInt(fallback.transitionDurationMs), 3000);

    s.parallaxSmallStrength = obj.value("parallax_small_strength").toDouble(fallback.parallaxSmallStrength);
    s.parallaxEqualZoom = obj.value("parallax_equal_zoom").toDouble(fallback.parallaxEqualZoom);
    s.parallaxEqualStrength = obj.value("parallax_equal_strength").toDouble(fallback.parallaxEqualStrength);
    s.parallaxBigStrength = obj.value("parallax_big_strength").toDouble(fallback.parallaxBigStrength);
    s.parallaxSmoothness = qBound(0.01, obj.value("parallax_smoothness").toDouble(fallback.parallaxSmoothness), 1.0);
    s.parallaxEasing = obj.value("parallax_easing").toString(fallback.parallaxEasing);
    s.parallaxAllowBlank = obj.value("parallax_allow_blank").toBool(fallback.parallaxAllowBlank);
    s.parallaxBlankUnit = obj.value("parallax_blank_unit").toString(fallback.parallaxBlankUnit);
    s.parallaxBlankValue = qMax(0.0, obj.value("parallax_blank_value").toDouble(fallback.parallaxBlankValue));
    s.edgeFadeEnabled = obj.value("edge_fade_enabled").toBool(fallback.edgeFadeEnabled);
    s.edgeFadeSizePx = qMax(10, obj.value("edge_fade_size_px").toInt(fallback.edgeFadeSizePx));
    s.edgeMirrorEnabled = obj.value("edge_mirror_enabled").toBool(fallback.edgeMirrorEnabled);
    s.edgeMirrorFadePx = qMax(10, obj.value("edge_mirror_fade_px").toInt(fallback.edgeMirrorFadePx));
    s.edgeMirrorOpacity = qBound(0.0, obj.value("edge_mirror_opacity").toDouble(fallback.edgeMirrorOpacity), 1.0);

    s.color1 = obj.value("color1").toString("#0f141e");
    s.color2 = obj.value("color2").toString("#1e293b");
    s.useGradient = obj.value("use_gradient").toBool(true);
    s.gradientAngle = obj.value("gradient_angle").toInt(135);

    s.terminalCommand = obj.value("command").toString(
        obj.value("terminal_command").toString(fallback.terminalCommand)
    );
    s.autoRestart = obj.value("auto_restart").toBool(fallback.autoRestart);
    s.restartDelayMs = qMax(200, obj["restart_delay_ms"].toInt(fallback.restartDelayMs));
    s.restartTriggerText = obj.value("restart_trigger_text").toString(fallback.restartTriggerText);
    s.terminalAlpha = qBound(0, obj.value("terminal_alpha").toInt(fallback.terminalAlpha), 255);
    s.mouseToArrows = obj.value("mouse_to_arrows").toBool(fallback.mouseToArrows);
    return s;
}

} // namespace

WidgetSettings::WidgetSettings() {
    timeWidget.x = 3.0; timeWidget.y = 4.0; timeWidget.width = 240; timeWidget.height = 84; timeWidget.fontSize = 30;
    dateWidget.x = 3.0; dateWidget.y = 14.0; dateWidget.width = 240; dateWidget.height = 56; dateWidget.fontSize = 14;
    weekdayWidget.x = 50.0; weekdayWidget.y = 50.0; weekdayWidget.width = 560; weekdayWidget.height = 120;
    weekdayWidget.fontSize = 54; weekdayWidget.bgAlpha = 0; weekdayWidget.borderThickness = 0; weekdayWidget.adaptiveColor = true;
    statsWidget.x = 80.0; statsWidget.y = 4.0; statsWidget.width = 270; statsWidget.height = 115; statsWidget.fontSize = 12; statsWidget.fontFamily = "Monospace";
    cpuWidget.x = 74.0; cpuWidget.y = 4.0; cpuWidget.width = 300; cpuWidget.height = 200; cpuWidget.fontSize = 11; cpuWidget.fontFamily = "Monospace"; cpuWidget.displayStyle = "bar";
    ramWidget.x = 74.0; ramWidget.y = 26.0; ramWidget.width = 300; ramWidget.height = 140; ramWidget.fontSize = 11; ramWidget.fontFamily = "Monospace"; ramWidget.displayStyle = "bar";
    gpuWidget.x = 74.0; gpuWidget.y = 42.0; gpuWidget.width = 300; gpuWidget.height = 170; gpuWidget.fontSize = 11; gpuWidget.fontFamily = "Monospace"; gpuWidget.displayStyle = "bar";
    netGuardWidget.x = 80.0; netGuardWidget.y = 20.0; netGuardWidget.width = 280; netGuardWidget.height = 88; netGuardWidget.fontSize = 11; netGuardWidget.fontFamily = "Monospace";
    netSpeedWidget.x = 80.0; netSpeedWidget.y = 34.0; netSpeedWidget.width = 260; netSpeedWidget.height = 80; netSpeedWidget.fontSize = 11; netSpeedWidget.fontFamily = "Monospace";
    quoteWidget.x = 50.0; quoteWidget.y = 85.0; quoteWidget.width = 580; quoteWidget.height = 100; quoteWidget.fontSize = 14;
    tasksWidget.x = 3.0; tasksWidget.y = 24.0; tasksWidget.width = 290; tasksWidget.height = 180; tasksWidget.fontSize = 11;

    hotkeySheetPopup.enabled = true;
    hotkeySheetPopup.x = 50.0; hotkeySheetPopup.y = 50.0; hotkeySheetPopup.width = 480; hotkeySheetPopup.height = 270;
    hotkeySheetPopup.fontFamily = "Monospace"; hotkeySheetPopup.fontSize = 11; hotkeySheetPopup.subFontSize = 13;
    hotkeySheetPopup.bgColor = "#0c1018"; hotkeySheetPopup.bgAlpha = 235;
    hotkeySheetPopup.borderColor = "#38bdf8"; hotkeySheetPopup.borderAlpha = 200; hotkeySheetPopup.borderThickness = 2;

    netPeekPopup.enabled = true;
    netPeekPopup.x = 98.0; netPeekPopup.y = 4.0; netPeekPopup.width = 420; netPeekPopup.height = 200;
    netPeekPopup.fontFamily = "Monospace"; netPeekPopup.fontSize = 11; netPeekPopup.subFontSize = 12;
    netPeekPopup.bgColor = "#0c1018"; netPeekPopup.bgAlpha = 235;
    netPeekPopup.borderColor = "#38bdf8"; netPeekPopup.borderAlpha = 200; netPeekPopup.borderThickness = 2;

    hotkeys = {
        {"toggle_game_input", "Ctrl+Alt+G"},
        {"next_wallpaper", "Ctrl+Alt+N"},
        {"toggle_pause", "Ctrl+Alt+P"},
        {"next_quote", "Ctrl+Alt+Q"},
        {"toggle_hotkey_sheet", "Ctrl+Alt+H"},
        {"toggle_net_peek", "Ctrl+Alt+S"},
        {"task_next", "Ctrl+Alt+J"},
        {"task_toggle", "Ctrl+Alt+K"},
    };
}

QString AppConfig::expandUserPath(const QString& path) {
    if (path.startsWith("~/")) {
        return QDir::homePath() + path.mid(1);
    }
    if (path == "~") {
        return QDir::homePath();
    }
    return path;
}

WorkspaceScene AppConfig::toScene() const {
    WorkspaceScene s;
    s.type = mode;
    s.mediaFolder = mediaFolder;
    s.mediaFolders = mediaFolders;
    if (s.mediaFolders.isEmpty() && !s.mediaFolder.isEmpty()) {
        s.mediaFolders.append(s.mediaFolder);
    }
    s.shuffle = shuffle;
    s.shuffleIntervalSeconds = shuffleIntervalSeconds;
    s.recursive = recursive;
    s.muteVideo = muteVideo;
    s.scaleMode = scaleMode;
    s.transitionEnabled = transitionEnabled;
    s.transitionDurationMs = transitionDurationMs;
    s.parallaxSmallStrength = parallaxSmallStrength;
    s.parallaxEqualZoom = parallaxEqualZoom;
    s.parallaxEqualStrength = parallaxEqualStrength;
    s.parallaxBigStrength = parallaxBigStrength;
    s.parallaxSmoothness = parallaxSmoothness;
    s.parallaxEasing = parallaxEasing;
    s.parallaxAllowBlank = parallaxAllowBlank;
    s.parallaxBlankUnit = parallaxBlankUnit;
    s.parallaxBlankValue = parallaxBlankValue;
    s.edgeFadeEnabled = edgeFadeEnabled;
    s.edgeFadeSizePx = edgeFadeSizePx;
    s.edgeMirrorEnabled = edgeMirrorEnabled;
    s.edgeMirrorFadePx = edgeMirrorFadePx;
    s.edgeMirrorOpacity = edgeMirrorOpacity;
    s.terminalCommand = terminalCommand;
    s.autoRestart = autoRestart;
    s.restartDelayMs = restartDelayMs;
    s.restartTriggerText = restartTriggerText;
    s.terminalAlpha = terminalAlpha;
    s.mouseToArrows = mouseToArrows;
    return s;
}

WorkspaceScene AppConfig::sceneForWorkspace(int workspaceIndex) const {
    if (cliOverride || !hasWorkspaceRules) {
        return toScene();
    }
    if (workspaces.contains(workspaceIndex)) {
        return workspaces.value(workspaceIndex);
    }
    return defaultWorkspace;
}

AppConfig AppConfig::loadFromFile(const QString& filePath) {
    AppConfig cfg;
    cfg.mediaFolder = expandUserPath("~/Pictures");
    cfg.mediaFolders = {cfg.mediaFolder};

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        cfg.defaultWorkspace = cfg.toScene();
        return cfg;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        cfg.defaultWorkspace = cfg.toScene();
        return cfg;
    }

    const QJsonObject obj = doc.object();
    const QStringList folders = parsePathList(obj, "media_folders");
    if (!folders.isEmpty()) {
        cfg.mediaFolders = folders;
        cfg.mediaFolder = folders.first();
    } else if (obj.contains("media_folder") && obj["media_folder"].isString()) {
        cfg.mediaFolder = expandUserPath(obj["media_folder"].toString());
        cfg.mediaFolders = {cfg.mediaFolder};
    }

    if (obj.contains("shuffle") && obj["shuffle"].isBool()) {
        cfg.shuffle = obj["shuffle"].toBool();
    }
    if (obj.contains("shuffle_interval_seconds") && obj["shuffle_interval_seconds"].isDouble()) {
        cfg.shuffleIntervalSeconds = qMax(5, obj["shuffle_interval_seconds"].toInt());
    }
    if (obj.contains("recursive") && obj["recursive"].isBool()) {
        cfg.recursive = obj["recursive"].toBool();
    }
    if (obj.contains("pause_when_covered") && obj["pause_when_covered"].isBool()) {
        cfg.pauseWhenCovered = obj["pause_when_covered"].toBool();
    }
    if (obj.contains("mute_video") && obj["mute_video"].isBool()) {
        cfg.muteVideo = obj["mute_video"].toBool();
    }
    if (obj.contains("disable_gnome_bg") && obj["disable_gnome_bg"].isBool()) {
        cfg.disableGnomeBg = obj["disable_gnome_bg"].toBool();
    }
    if (obj.contains("scale_mode") && obj["scale_mode"].isString()) {
        cfg.scaleMode = obj["scale_mode"].toString();
    }
    if (obj.contains("transition_enabled") && obj["transition_enabled"].isBool()) {
        cfg.transitionEnabled = obj["transition_enabled"].toBool();
    }
    if (obj.contains("transition_duration_ms") && obj["transition_duration_ms"].isDouble()) {
        cfg.transitionDurationMs = qBound(100, obj["transition_duration_ms"].toInt(500), 3000);
    }
    if (obj.contains("parallax_small_strength")) cfg.parallaxSmallStrength = obj["parallax_small_strength"].toDouble(0.06);
    if (obj.contains("parallax_equal_zoom")) cfg.parallaxEqualZoom = obj["parallax_equal_zoom"].toDouble(0.15);
    if (obj.contains("parallax_equal_strength")) cfg.parallaxEqualStrength = obj["parallax_equal_strength"].toDouble(0.08);
    if (obj.contains("parallax_big_strength")) cfg.parallaxBigStrength = obj["parallax_big_strength"].toDouble(0.35);
    if (obj.contains("parallax_smoothness")) cfg.parallaxSmoothness = qBound(0.01, obj["parallax_smoothness"].toDouble(0.06), 1.0);
    if (obj.contains("parallax_easing")) cfg.parallaxEasing = obj["parallax_easing"].toString("ease_out");
    if (obj.contains("parallax_allow_blank")) cfg.parallaxAllowBlank = obj["parallax_allow_blank"].toBool(false);
    if (obj.contains("parallax_blank_unit")) cfg.parallaxBlankUnit = obj["parallax_blank_unit"].toString("percent");
    if (obj.contains("parallax_blank_value")) cfg.parallaxBlankValue = qMax(0.0, obj["parallax_blank_value"].toDouble(5.0));
    if (obj.contains("edge_fade_enabled")) cfg.edgeFadeEnabled = obj["edge_fade_enabled"].toBool(false);
    if (obj.contains("edge_fade_size_px")) cfg.edgeFadeSizePx = qMax(10, obj["edge_fade_size_px"].toInt(120));
    if (obj.contains("edge_mirror_enabled")) cfg.edgeMirrorEnabled = obj["edge_mirror_enabled"].toBool(false);
    if (obj.contains("edge_mirror_fade_px")) cfg.edgeMirrorFadePx = qMax(10, obj["edge_mirror_fade_px"].toInt(160));
    if (obj.contains("edge_mirror_opacity")) cfg.edgeMirrorOpacity = qBound(0.0, obj["edge_mirror_opacity"].toDouble(0.85), 1.0);
    if (obj.contains("mode") && obj["mode"].isString()) {
        cfg.mode = obj["mode"].toString();
    }
    if (obj.contains("terminal_command") && obj["terminal_command"].isString()) {
        cfg.terminalCommand = obj["terminal_command"].toString();
    }
    if (obj.contains("auto_restart") && obj["auto_restart"].isBool()) {
        cfg.autoRestart = obj["auto_restart"].toBool();
    }
    if (obj.contains("restart_delay_ms") && obj["restart_delay_ms"].isDouble()) {
        cfg.restartDelayMs = qMax(200, obj["restart_delay_ms"].toInt());
    }
    if (obj.contains("restart_trigger_text") && obj["restart_trigger_text"].isString()) {
        cfg.restartTriggerText = obj["restart_trigger_text"].toString();
    }
    if (obj.contains("terminal_alpha") && obj["terminal_alpha"].isDouble()) {
        cfg.terminalAlpha = qBound(0, obj["terminal_alpha"].toInt(), 255);
    }
    if (obj.contains("mouse_to_arrows") && obj["mouse_to_arrows"].isBool()) {
        cfg.mouseToArrows = obj["mouse_to_arrows"].toBool();
    }
    if (obj.contains("global_input") && obj["global_input"].isBool()) {
        cfg.globalInput = obj["global_input"].toBool();
    }
    if (obj.contains("global_input_start_active") && obj["global_input_start_active"].isBool()) {
        cfg.globalInputStartActive = obj["global_input_start_active"].toBool();
    }
    if (obj.contains("workspace_mode") && obj["workspace_mode"].isString()) {
        cfg.workspaceMode = obj["workspace_mode"].toString();
    }
    if (obj.contains("max_workspaces") && obj["max_workspaces"].isDouble()) {
        cfg.maxWorkspaces = qBound(1, obj["max_workspaces"].toInt(), 32);
    }

    cfg.defaultWorkspace = cfg.toScene();

    if (obj.contains("workspaces") && obj["workspaces"].isObject()) {
        const QJsonObject wsObj = obj["workspaces"].toObject();
        for (auto it = wsObj.begin(); it != wsObj.end(); ++it) {
            if (!it.value().isObject()) {
                continue;
            }
            const WorkspaceScene scene = parseSceneObject(it.value().toObject(), cfg);
            if (it.key() == "default") {
                cfg.defaultWorkspace = scene;
                cfg.hasWorkspaceRules = true;
            } else {
                bool ok = false;
                const int wsIdx = it.key().toInt(&ok);
                if (ok && wsIdx >= 0 && wsIdx < cfg.maxWorkspaces) {
                    cfg.workspaces.insert(wsIdx, scene);
                    cfg.hasWorkspaceRules = true;
                }
            }
        }
    }

    if (obj.contains("widgets") && obj["widgets"].isObject()) {
        const QJsonObject wObj = obj["widgets"].toObject();
        if (wObj.contains("live_contrast_fps")) {
            cfg.widgets.liveContrastFps = qBound(0, wObj.value("live_contrast_fps").toInt(30), 144);
        } else if (wObj.value("live_contrast_high_fps").toBool(false)) {
            cfg.widgets.liveContrastFps = 30;
        }
        cfg.widgets.netGuardStyle = wObj.value("net_guard_style").toString("layers");
        cfg.widgets.netGuardShowLight = wObj.value("net_guard_show_light").toBool(true);
        cfg.widgets.netGuardShowPing = wObj.value("net_guard_show_ping").toBool(true);
        cfg.widgets.netGuardShowAdapters = wObj.value("net_guard_show_adapters").toBool(true);
        if (wObj.contains("selected_interfaces") && wObj["selected_interfaces"].isArray()) {
            for (const QJsonValue& iv : wObj["selected_interfaces"].toArray()) {
                const QString iface = iv.toString().trimmed();
                if (!iface.isEmpty()) cfg.widgets.selectedInterfaces.append(iface);
            }
        }
        cfg.widgets.netPeekPosition = wObj.value("net_peek_position").toString("top_right");
        cfg.widgets.netPeekDurationMs = qBound(1000, wObj.value("net_peek_duration_ms").toInt(5000), 60000);
        const int legacyOpacity = qBound(0, wObj.value("opacity").toInt(165), 255);
        cfg.widgets.timeWidget.bgAlpha = legacyOpacity;
        cfg.widgets.dateWidget.bgAlpha = legacyOpacity;
        cfg.widgets.statsWidget.bgAlpha = legacyOpacity;
        cfg.widgets.quoteWidget.bgAlpha = legacyOpacity;
        cfg.widgets.tasksWidget.bgAlpha = legacyOpacity;

        if (wObj.contains("time") && wObj["time"].isObject()) {
            const QJsonObject tObj = wObj["time"].toObject();
            parseWidgetStyle(tObj, cfg.widgets.timeWidget);
            cfg.widgets.clock24h = tObj.value("clock_24h").toBool(cfg.widgets.clock24h);
        } else if (wObj.contains("clock_enabled")) {
            cfg.widgets.timeWidget.enabled = wObj.value("clock_enabled").toBool(false);
            cfg.widgets.clock24h = wObj.value("clock_24h").toBool(true);
        }

        if (wObj.contains("date") && wObj["date"].isObject()) {
            const QJsonObject dObj = wObj["date"].toObject();
            parseWidgetStyle(dObj, cfg.widgets.dateWidget);
            cfg.widgets.dateFormat = dObj.value("date_format").toString(cfg.widgets.dateFormat);
        } else if (wObj.contains("clock_enabled")) {
            cfg.widgets.dateWidget.enabled = wObj.value("clock_enabled").toBool(false);
        }

        if (wObj.contains("weekday") && wObj["weekday"].isObject()) {
            const QJsonObject wdObj = wObj["weekday"].toObject();
            parseWidgetStyle(wdObj, cfg.widgets.weekdayWidget);
            cfg.widgets.weekdayAdaptiveColor = wdObj.value("adaptive_color").toBool(cfg.widgets.weekdayWidget.adaptiveColor);
            cfg.widgets.weekdayWidget.adaptiveColor = cfg.widgets.weekdayAdaptiveColor;
        }

        if (wObj.contains("stats") && wObj["stats"].isObject()) {
            parseWidgetStyle(wObj["stats"].toObject(), cfg.widgets.statsWidget);
        } else if (wObj.contains("stats_enabled")) {
            cfg.widgets.statsWidget.enabled = wObj.value("stats_enabled").toBool(false);
        }

        if (wObj.contains("cpu") && wObj["cpu"].isObject()) {
            parseWidgetStyle(wObj["cpu"].toObject(), cfg.widgets.cpuWidget);
        }
        if (wObj.contains("cpu_options") && wObj["cpu_options"].isObject()) {
            const QJsonObject co = wObj["cpu_options"].toObject();
            cfg.widgets.cpuOpts.showModel = co.value("show_model").toBool(true);
            cfg.widgets.cpuOpts.showTotalUsage = co.value("show_total_usage").toBool(true);
            cfg.widgets.cpuOpts.showCoreCount = co.value("show_core_count").toBool(true);
            cfg.widgets.cpuOpts.showPerCore = co.value("show_per_core").toBool(true);
            cfg.widgets.cpuOpts.showFreq = co.value("show_freq").toBool(true);
            cfg.widgets.cpuOpts.showTemp = co.value("show_temp").toBool(true);
            cfg.widgets.cpuOpts.showLoadAvg = co.value("show_load_avg").toBool(false);
        }

        if (wObj.contains("ram") && wObj["ram"].isObject()) {
            parseWidgetStyle(wObj["ram"].toObject(), cfg.widgets.ramWidget);
        }
        if (wObj.contains("ram_options") && wObj["ram_options"].isObject()) {
            const QJsonObject ro = wObj["ram_options"].toObject();
            cfg.widgets.ramOpts.showUsagePct = ro.value("show_usage_pct").toBool(true);
            cfg.widgets.ramOpts.showUsedTotal = ro.value("show_used_total").toBool(true);
            cfg.widgets.ramOpts.showAvailable = ro.value("show_available").toBool(true);
            cfg.widgets.ramOpts.showCachedBuffers = ro.value("show_cached_buffers").toBool(false);
            cfg.widgets.ramOpts.showSwap = ro.value("show_swap").toBool(true);
        }

        if (wObj.contains("gpu") && wObj["gpu"].isObject()) {
            parseWidgetStyle(wObj["gpu"].toObject(), cfg.widgets.gpuWidget);
        }
        if (wObj.contains("gpu_options") && wObj["gpu_options"].isObject()) {
            const QJsonObject go = wObj["gpu_options"].toObject();
            cfg.widgets.gpuOpts.showName = go.value("show_name").toBool(true);
            cfg.widgets.gpuOpts.showCoreUsage = go.value("show_core_usage").toBool(true);
            cfg.widgets.gpuOpts.showVramPct = go.value("show_vram_pct").toBool(true);
            cfg.widgets.gpuOpts.showVramExact = go.value("show_vram_exact").toBool(true);
            cfg.widgets.gpuOpts.showTemp = go.value("show_temp").toBool(true);
            cfg.widgets.gpuOpts.showFan = go.value("show_fan").toBool(true);
            cfg.widgets.gpuOpts.showPower = go.value("show_power").toBool(true);
            cfg.widgets.gpuOpts.showClocks = go.value("show_clocks").toBool(false);
        }

        if (wObj.contains("net_guard") && wObj["net_guard"].isObject()) {
            parseWidgetStyle(wObj["net_guard"].toObject(), cfg.widgets.netGuardWidget);
        }
        if (wObj.contains("net_speed") && wObj["net_speed"].isObject()) {
            parseWidgetStyle(wObj["net_speed"].toObject(), cfg.widgets.netSpeedWidget);
        }

        if (wObj.contains("quote") && wObj["quote"].isObject()) {
            const QJsonObject qObj = wObj["quote"].toObject();
            parseWidgetStyle(qObj, cfg.widgets.quoteWidget);
            cfg.widgets.quoteIntervalSeconds = qMax(5, qObj.value("interval_seconds").toInt(60));
            cfg.widgets.quoteCategory = qObj.value("category").toString("all");
            cfg.widgets.quoteClickToSkip = qObj.value("click_to_skip").toBool(true);
            cfg.widgets.customQuotes = parsePathList(qObj, "custom_quotes");
        } else if (wObj.contains("quote_enabled")) {
            cfg.widgets.quoteWidget.enabled = wObj.value("quote_enabled").toBool(false);
            cfg.widgets.quoteIntervalSeconds = qMax(5, wObj.value("quote_interval_seconds").toInt(60));
            cfg.widgets.quoteCategory = wObj.value("quote_category").toString("all");
            cfg.widgets.customQuotes = parsePathList(wObj, "custom_quotes");
        }

        if (wObj.contains("tasks_widget") && wObj["tasks_widget"].isObject()) {
            parseWidgetStyle(wObj["tasks_widget"].toObject(), cfg.widgets.tasksWidget);
        } else if (wObj.contains("tasks_enabled")) {
            cfg.widgets.tasksWidget.enabled = wObj.value("tasks_enabled").toBool(false);
        }
        if (wObj.contains("hotkey_sheet_popup") && wObj["hotkey_sheet_popup"].isObject()) {
            parseWidgetStyle(wObj["hotkey_sheet_popup"].toObject(), cfg.widgets.hotkeySheetPopup);
        }
        if (wObj.contains("net_peek_popup") && wObj["net_peek_popup"].isObject()) {
            parseWidgetStyle(wObj["net_peek_popup"].toObject(), cfg.widgets.netPeekPopup);
        }
        if (obj.contains("hotkeys") && obj["hotkeys"].isObject()) {
            const QJsonObject hkObj = obj["hotkeys"].toObject();
            for (auto it = hkObj.begin(); it != hkObj.end(); ++it) {
                const QString val = it.value().toString().trimmed();
                if (!val.isEmpty()) cfg.widgets.hotkeys.insert(it.key(), val);
            }
        }

        if (wObj.contains("tasks") && wObj["tasks"].isArray()) {
            for (const QJsonValue& tv : wObj["tasks"].toArray()) {
                if (tv.isObject()) {
                    const QJsonObject to = tv.toObject();
                    const QString txt = to.value("text").toString().trimmed();
                    if (!txt.isEmpty()) {
                        cfg.widgets.tasks.append({txt, to.value("done").toBool(false)});
                    }
                } else if (tv.isString() && !tv.toString().trimmed().isEmpty()) {
                    cfg.widgets.tasks.append({tv.toString().trimmed(), false});
                }
            }
        }
    }

    return cfg;
}

} // namespace lww
