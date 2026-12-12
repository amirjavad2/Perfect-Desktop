# Prompt Audit Trail - Live Wallpaper Widgets Validation

## Session Start: 2026-09-09
**Active Profile:** idea-forge
**Project:** Live Wallpaper Widgets (Android Native)

### Initialization
- [x] Read master-prompt.md (380 lines) — comprehensive Android live wallpaper specification
- [x] Read refined-concept.md (7787 chars) — executive summary, feature breakdown, technical architecture, MVP scope, risks, success metrics
- [x] Read vercontroll.md (1140 chars) — version control log
- [x] Created validation project at /home/j/Documents/live-wallpaper-validation/
- [x] Created vercontroll.md for validation project

### Idea Analysis — Core Propositions

**1. Value Proposition:** "Your wallpaper works for you" — Persistent, glanceable productivity without notification clutter. The wallpaper *is* the interface.

**2. Technical Feasibility:**
- WallpaperService + SurfaceView/Engine pattern — well-established, hardware-accelerated
- Room + Flow — mature, offline-first pattern
- Kotlin + Coroutines — industry standard
- ExoPlayer for video/GIF — proven, battery-efficient with hardware decode
- CSS-like style parser — novel but parsable with sealed classes + data classes
- Separate lock/home profiles — Android 7.0+ supports distinct lock screen wallpaper via WallpaperManager

**3. MVP Scope (Phase 1) — 11 items:**
- ✅ WallpaperService with static image + widget canvas
- ✅ Task widget (add, complete, delete, reorder)
- ✅ Home + Lock screen profiles
- ✅ Room database + basic DAOs
- ✅ Companion app: profile switcher, task manager
- ✅ Basic styling: solid, gradient, glass, rounded corners
- ⏳ GIF support (Movie/ExoPlayer)
- ⏳ Video support (ExoPlayer)
- ⏳ Battery/Network widgets
- ⏳ Quote widget (offline DB)
- ⏳ Full CSS-like style editor

**4. Risk Mitigation Identified:**
- Battery drain: ExoPlayer hardware decode, reduce frame rate when invisible, onVisibilityChanged pause
- Touch events not reaching widgets: Proper onTouchEvent in Engine, hit-testing widget bounds
- Lock screen widget restrictions: Android 5.0+ lock screen widgets deprecated; use WallpaperService flags
- Memory pressure from video/GIF: ExoPlayer surface pooling, downscale large media, LRU cache
- CSS parser performance: Compile to style objects, cache parsed results, avoid per-frame parsing

**5. Success Metrics:**
- Wallpaper service < 50MB RAM, < 2% battery/hour
- Widget render < 16ms/frame (60fps)
- Companion app cold start < 2s
- Zero ANRs in WallpaperService
- 4.5+ Play Store rating

### Specialist Agent Coordination (6 Agents)

**1. Competitor & Ecosystem Scout** — Research existing live wallpaper apps with widgets (KLWP, Zooper, Wallpaper Engine). What works? What's missing? Prior art analysis.

**2. Historical Success & Failure Analyst** — Post-mortems of failed live wallpaper projects. Battery drain issues, touch event handling problems, memory leaks, Android OS restrictions on lock screen wallpapers.

**3. Target Audience & Global Cultural Expert** — Who wants persistent productivity on their home/lock screen? Cultural barriers to always-visible content (some markets prefer minimal home screens, others want maximum info). Quote localization, format preferences.

**4. Economy & Monetization Architect** — How to monetize? One-time paywall? Subscription? Ad-supported (careful with live wallpaper = low CPM)? Widget marketplace? Premium style packs?

**5. Technical & Execution Feasibility Engineer** — Can this actually be built within the tech stack? AGP 8.4.0, Kotlin 1.9.22, Room 2.6.1, ExoPlayer 2.19.1, Compose BOM 2024.02.00, Material 3 1.2.1. Min SDK 26, Target 34. Realistic timeline? Team size needed?

**6. Devil's Advocate & Risk Auditor** — What kills this project? What are the showstoppers? Android's restrictions on wallpaper touching, battery optimizations killing background processes, memory pressure from Canvas rendering, OS-level limitations on lock screen widgets.

---

**Phase Gate:** Waiting for user confirmation to proceed with Phase 1: Ecosystem Scouting & Historical Post-Mortems.

---

## Session Update: 2026-12-11 — Linux Pivot & Interactive Background Plan
**Target Platform:** Linux (All DEs via install scripts; primary dev target: **GNOME on Xorg**)
**Stack:** C++ / Python (portable core + thin OS/DE adapters)

### New Requirements & Decisions
- Pivot active development to a **Linux** version inside `linux/` (with its own `linux/prompt.md` and `linux/vercontroll.md`).
- **Interactive Terminal Background:** Embed a PTY terminal on the wallpaper to run `cmatrix`, `btop++`, and a custom Python CLI `2048` game (controllable via mouse/keyboard with a global input toggle, plus auto-restart after Game Over).
- **Folder Media & Shuffle:** Pick any folder of images/videos, play them as wallpaper, and shuffle them alongside interactive terminal/widget scenes.
- **Per-Workspace Backgrounds:** Assign different backgrounds per workspace (e.g., WS 1 = `btop++`, WS 2 = `2048`, WS 3+ = random folder media).
- **Cross-DE Support & Portability:** Use installation scripts to handle X11/Wayland/DE differences (starting with GNOME on Xorg), while keeping the core portable for future OSes.
- **Next:** Planning only — no code written yet. Root `vercontroll.md` will be updated after each Linux development phase completes.