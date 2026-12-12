# Idea Validation - Live Wallpaper Widgets

## Project: Live Wallpaper Widgets (Android Native)
**Created:** 2026-09-09
**Platform:** Android 8.0+ (API 26+)
**Language:** Kotlin/Java (Android Native)
**Architecture:** WallpaperService + Companion App

---

## v0.1.0 - Initial Specification (2026-09-09)
- Project initialized
- Socratic clarification complete
- Core requirements captured

### Clarified Requirements:
1. **Platform:** Android native live wallpaper (WallpaperService)
2. **Tech Stack:** Kotlin + Android SDK (API 26+)
3. **MVP Priority:** Tasks/reminders always visible on wallpaper
4. **Architecture:** Standalone app (WallpaperService + config Activity)
5. **Profiles:** Separate lock screen + home screen profiles
6. **Media:** GIF/video wallpaper support
7. **Widgets:** Tasks, system stats (battery, network), quotes
8. **Effects:** Full custom CSS-like styling on widgets
9. **Data:** Room database (offline-first)
10. **Quotes:** Offline curated + optional API sources

---

## v0.2.0 - Phase 1 Validation (2026-09-09)
- Phase 1 (Ecosystem Scouting + Post-Mortems + Audience + Monetization + Feasibility + Risk) complete
- Go/No-Go verdict: GO with scoped MVP
- Risk mitigations documented and assigned
- Phase 2 (Cultural-Economic Fit) complete
- Phase 3 (Technical Feasibility & Risk Deep-Dive) complete
- MVP scope revised: 6 foundation items vs original 11

### Clarified Requirements (Updated):
1. **Platform:** Android native live wallpaper (WallpaperService) — confirmed
2. **Tech Stack:** Kotlin + Android SDK (API 26+) — confirmed, MEDIUM risk
3. **MVP Priority:** Tasks/reminders always visible on wallpaper — confirmed, scoped to home screen
4. **Architecture:** Standalone app (WallpaperService + config Activity) — confirmed
5. **Profiles:** Separate lock screen + home screen profiles — confirmed, lock screen = static image only
6. **Media:** GIF/video wallpaper support — deferred to Phase 2+
7. **Widgets:** Tasks, system stats (battery, network), quotes — deferred to Phase 2+; Phase 1: task widget home screen only
8. **Effects:** Full custom CSS-like styling on widgets — deferred to Phase 2+; Phase 1: preset styles (solid, gradient, glass)
9. **Data:** Room database (offline-first) — confirmed
10. **Quotes:** Offline curated + optional API sources — confirmed, API sync via WorkManager

---

## Upcoming Versions:
- v0.3.0: Phase 4 — Final Synthesis & Go/No-Go Decision Matrix; implementation planning
- v0.4.0: MVP implementation start (Phase 1 foundation modules)
- v1.0.0: Release-ready MVP

---

## Phase Gate History

| Phase | Gateway | Decision | Duration |
|---|---|---|---|
| 1 | Ecosystem Scouting & Historical Post-Mortems | PROCEED — 6 specialist agents produced comprehensive analyses | 52m 9s |
| 2 | Global Cultural Context & Economic/Monetization Fit | PROCEED — hybrid monetization recommended; cultural barriers documented; localization plan defined | After Phase 1 |
| 3 | Technical Feasibility & Devil's Advocate Stress-Test | PROCEED with scoped MVP — 2-week timeline reduction from deferring lock-screen widgets, GIF/video, battery/network widgets, full style editor | After Phase 2 |
| 4 | Final Synthesis & Go/No-Go Decision Matrix | **VERDICT: GO with scoped MVP** — 6 foundation items, deferred extensions, risk mitigations documented | Current |

---

## Phase 2 Deliverables (Cultural-Economic Fit)
- `docs/cultural-economic-fit.md` — regional preference analysis, 5 audience personas, 4 monetization models evaluated, hybrid strategy recommended, battery-monetization tradeoff framework, localization plan (12 languages for quotes, 7 for UI)
- `monetization-strategy.json` — detailed model pros/cons, pricing tiers, feasibility per tech stack component

---

## Phase 3 Deliverables (Technical Feasibility & Risk Deep-Dive)
- `docs/feasibility-risk.md` — 6 deep-dive technical risks (SurfaceView vs TextureView, Room migration, Hilt DI, ExoPlayer memory leaks, Flow cancellation, SDK 26 constraints); 4 showstopper deep-dives (touch restrictions, battery optimizations, memory pressure, lock screen API deprecation, OEM policies); revised go/no-go criteria; scoped MVP (6 items vs 11)
- `docs/idea-verdict.md` — updated verdict reflecting Phase 2 and Phase 3 findings

---

## Risk Mitigation Summary (All Phases)

| Risk | Mitigation | Owner | Phase |
|---|---|---|---|
| Battery drain | onVisibilityChanged pause, ForegroundService, frame rate cap, user education on unrestricted settings | Technical Engineer | 1+3 |
| Touch events not reaching widgets | ViewConfiguration.getScaledTouchSlop() filtering; SurfaceView hit-testing; hotspot taps only for MVP | Technical Engineer | 1+3 |
| Memory leaks | LruCache, BitmapFactory.inSampleSize, OnTrimMemoryListener, proper ExoPlayer release in onSurfaceDestroyed, unregister receivers | Historical Analyst | 1+3 |
| Lock screen widget restrictions | Separate static images for lock vs home; NO interactive widgets on lock screen; clearly document limitation | Product Strategist | 1+2+3 |
| CSS parser performance | StyleParser.compile() pre-computes Paint/Shader/Path objects; cache parsed results; hot-reload from companion app on next frame | Technical Engineer | 1+3 |
| OEM battery/memory policies | Device lab testing (Pixel, Samsung, Xiaomi, OnePlus); in-app battery optimization guide; accept fragmentation | Risk Auditor | 1+3 |
| Subscription fatigue | Hybrid model: one-time Pro ($4.99) not subscription-first; add subscription only in Phase 3 after validation | Monetization Architect | 2+3 |
| Privacy lock screen content | Configurable opacity toggle; time-of-day content filtering; manual toggle; proximity-based hiding where possible | Audience Expert | 2+3 |
| Low CPM ad revenue | Ads optional for paying users; baseline free tier with ads; not relied upon for sustainability | Monetization Architect | 2+3 |

---

## Success Metrics (Revised)

**Phase 1 (MVP):**
- Wallpaper service < 50MB RAM, < 5% battery/hour (with mitigations, on Pixel with unrestricted)
- Widget render < 16ms/frame on home screen (static task widget)
- Companion app cold start < 2s
- Zero ANRs in WallpaperService
- 4.0+ initial Play Store rating (Phase 1)

**Phase 2+ (Full):**
- Wallpaper service < 50MB RAM, < 2% battery/hour (target after optimizations)
- Widget render < 16ms/frame (60fps) with all widget types
- Companion app cold start < 2s
- Zero ANRs in WallpaperService
- 4.5+ Play Store rating
- 10% Pro conversion rate from free downloads
- 12-language quote localization

---

## Go/No-Go Final Verdict

**VERDICT: GO with scoped MVP for Phase 1**

**Validated scope (6 foundation items):**
1. ✅ WallpaperService with static image + widget canvas
2. ✅ Task widget (add, complete, delete, reorder) — home screen only
3. ✅ Home screen profile with widget set
4. ✅ Room database + basic DAOs (Task, Reminder, Profile, WidgetConfig, Quote)
5. ✅ Companion app: profile switcher, task manager (basic CRUD)
6. ✅ Basic styling: solid, gradient, glass (presets; full CSS parser deferred)

**Deferred to Phase 2+:**
- ⏳ Lock screen interactive widgets → static images only for MVP
- ⏳ GIF/video wallpaper support
- ⏳ Battery/Network widgets
- ⏳ Full CSS-like style editor (visual builder + raw JSON)
- ⏳ Quote API sync (offline DB confirmed; API optional Phase 2+)
- ⏳ Widget marketplace & shareable configurations
- ⏳ Premium subscription tier

**Risk mitigations required before Phase 1 start:**
1. Explicit lifecycle cleanup in onDestroy/onSurfaceDestroyed
2. Frame timing budget guard (drop frames >16ms)
3. Style parser caching (compile→pre-computed objects)
4. Touch event filtering for hotspot taps
5. Configurable privacy options (opacity toggle)
6. Battery optimization awareness (user education)

**Revised timeline:** 6 person-weeks for Phase 1 foundation (was 8 weeks — 2 weeks saved by deferring extensions)

**Next step:** Proceed to v0.3.0 (Phase 4: Final Synthesis & Implementation Planning), then begin module initialization for Phase 1 foundation.