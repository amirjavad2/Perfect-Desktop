# Live Wallpaper Widgets - Refined Concept Specification

## Executive Summary
A native Android live wallpaper application that transforms the home/lock screen into a productive, glanceable dashboard. Tasks, reminders, system stats, and inspirational quotes remain persistently visible on the wallpaper itself — no need to unlock or swipe down. Separate profiles for lock screen vs home screen. Full visual customization with CSS-like styling engine.

---

## Core Value Proposition
**"Your wallpaper works for you"** — Persistent, glanceable productivity without notification clutter. The wallpaper *is* the interface.

---

## Feature Breakdown

### 1. Wallpaper Engine (WallpaperService)
- **Base layer:** Static image, GIF, or video (MP4/WebM via MediaPlayer/ExoPlayer)
- **Overlay layer:** Widget canvas rendered via `Canvas`/`SurfaceView` on `WallpaperService.Engine`
- **Touch handling:** Widget interactions (tap to complete task, long-press to edit)
- **Lifecycle:** Proper handling of visibility, offset changes, touch events

### 2. Profile System
- **Home Screen Profile:** Default widget layout for unlocked device
- **Lock Screen Profile:** Separate widget layout (Android 7.0+ supports distinct lock screen wallpaper)
- **Profile switching:** Automatic based on `WallpaperManager` flags
- **Per-profile config:** Wallpaper media, widget set, positions, styles

### 3. Widget Types (MVP)
| Widget | Data Source | Refresh |
|--------|-------------|---------|
| Task List | Room DB (local) | Real-time (LiveData/Flow) |
| Reminder/Countdown | Room DB + AlarmManager | Real-time |
| Battery % | `BatteryManager` broadcast | On change |
| Network Speed | `TrafficStats` / `NetworkStatsManager` | 1-2 sec interval |
| Quote | Offline DB + optional API | Daily / on tap |
| Clock/Date | System time | Minute tick |

### 4. Visual Effects Engine (CSS-like)
```
WidgetStyle {
  background: gradient | solid | glass | blur | image
  border: radius | width | color | gradient
  shadow: offset | blur | color | spread
  text: font | size | weight | color | shadow | stroke
  animation: fade | slide | pulse | custom keyframes
  mask: shape | clip-path | svg
}
```
- Parsed at runtime, applied via `Paint`/`Shader`/`Path` on Canvas
- Hot-reload in companion app preview

### 5. Data Layer
- **Room Database:** Tasks, reminders, profiles, widget configs, quotes
- **Entities:** `Task`, `Reminder`, `Profile`, `WidgetConfig`, `Quote`
- **DAOs:** Reactive (Flow/LiveData) for real-time UI updates
- **Repository:** Single source of truth for WallpaperService + Companion App

### 6. Companion Configuration App
- **Main Activity:** Profile manager, widget gallery, wallpaper picker
- **Widget Editor:** Drag-drop positioning, style editor (visual + code), live preview
- **Quote Manager:** Offline DB import, API configuration, sync scheduler
- **Settings:** Auto-start, battery optimization exclusion, debug overlay

### 7. Quote System
- **Offline-first:** Bundled JSON (500+ curated quotes, categorized)
- **Optional APIs:** quotable.io, zenquotes.io, custom endpoint
- **Sync:** WorkManager periodic (daily), manual refresh
- **Display:** Rotating (interval configurable), tap for new, long-press to save

---

## Technical Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                     Companion App (UI)                      │
│  ┌──────────┐ ┌──────────┐ ┌──────────┐ ┌────────────────┐  │
│  │ Profiles │ │ Widgets  │ │ Quotes   │ │ Settings       │  │
│  └────┬─────┘ └────┬─────┘ └────┬─────┘ └───────┬────────┘  │
│       │            │            │               │            │
│       └────────────┴────────────┴───────────────┘            │
│                        │                                      │
│              ┌─────────▼─────────┐                            │
│              │   Room Database   │◄────────────────────┐      │
│              └─────────┬─────────┘                     │      │
└─────────────────────────│─────────────────────────────│──────┘
                          │                             │
              ┌───────────▼───────────┐       ┌─────────▼─────────┐
              │   WallpaperService    │       │  System Services  │
              │  (Live Wallpaper)     │       │ (Battery, Net,    │
              │  ┌─────────────────┐  │       │  AlarmManager)    │
              │  │ Engine          │  │       └──────────────────┘
              │  │ - Canvas Render │  │
              │  │ - Touch Handler │  │
              │  │ - Media Player  │  │
              │  │ - Widget Layout │  │
              │  └─────────────────┘  │
              └───────────────────────┘
```

---

## Key Technical Decisions

| Decision | Rationale |
|----------|-----------|
| `WallpaperService` + `SurfaceView` | Native live wallpaper, hardware accelerated, proper lifecycle |
| Room + Flow | Reactive, offline-first, type-safe, migration support |
| Kotlin + Coroutines | Modern Android, structured concurrency, less boilerplate |
| ExoPlayer for video | Adaptive streaming, wide format support, battery efficient |
| Custom CSS-like parser | Maximum flexibility, familiar syntax, runtime hot-reload |
| Separate lock/home profiles | Android native support, distinct use cases |
| WorkManager for quotes | Battery-friendly, respects Doze, guaranteed execution |

---

## MVP Scope (Phase 1)
1. ✅ WallpaperService with static image + widget canvas
2. ✅ Task widget (add, complete, delete, reorder)
3. ✅ Home + Lock screen profiles
4. ✅ Room database + basic DAOs
5. ✅ Companion app: profile switcher, task manager
6. ✅ Basic styling: solid, gradient, glass, rounded corners
7. ⏳ GIF support (Movie/ExoPlayer)
8. ⏳ Video support (ExoPlayer)
9. ⏳ Battery/Network widgets
10. ⏳ Quote widget (offline DB)
11. ⏳ Full CSS-like style editor

---

## Risks & Mitigations

| Risk | Impact | Mitigation |
|------|--------|------------|
| Battery drain from live wallpaper | High | ExoPlayer hardware decode, reduce frame rate when invisible, `onVisibilityChanged` pause |
| Touch events not reaching widgets | High | Proper `onTouchEvent` in Engine, hit-testing widget bounds |
| Lock screen widget restrictions | Medium | Android 5.0+ lock screen widgets deprecated; use WallpaperService flags |
| Memory pressure from video/GIF | Medium | ExoPlayer surface pooling, downscale large media, LRU cache |
| CSS parser performance | Low | Compile to style objects, cache parsed results, avoid per-frame parsing |

---

## Success Metrics
- Wallpaper service < 50MB RAM, < 2% battery/hour
- Widget render < 16ms/frame (60fps)
- Companion app cold start < 2s
- Zero ANRs in WallpaperService
- 4.5+ Play Store rating