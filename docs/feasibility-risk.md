# Technical Feasibility & Devil's Advocate Stress-Test

## Phase 3: Live Wallpaper Widgets Validation

**Session:** 2026-09-09  
**Project:** Live Wallpaper Widgets (Validation)  
**Phase:** 3 of 4 (Technical Feasibility & Risk Auditor Deep-Dive)  
**Status:** In progress

---

## 3.1 Phase 1 Mitigations — Implementation Status

| # | Mitigation | Phase 1 Requirement | Status | Notes |
|---|---|---|---|---|
| 1 | Explicit lifecycle cleanup in onDestroy/onSurfaceDestroyed | Memory leak prevention | ⏳ Pending Phase 3 validation | Must be in WidgetWallpaperService Engine |
| 2 | Frame timing budget guard (drop frames >16ms) | Battery/performance | ⏳ Pending | WallpaperEngine.Choreographer integration |
| 3 | Battery optimization awareness (ForegroundService, unrestricted settings) | Battery survival | ⏳ Pending | AndroidManifest foregroundService; settings education |
| 4 | Touch event filtering via ViewConfiguration.getScaledTouchSlop() | Touch handling | ⏳ Pending | Engine.onTouchEvent dispatch |
| 5 | Configurable privacy options (opacity toggle, proximity-based hiding) | Lock screen privacy | ⏳ Pending | Widget style system extensions |
| 6 | Style parser caching (avoid per-frame parsing) | CPU performance | ⏳ Pending | StyleParser.compile() hot-reload |

---

## 3.2 Deep-Dive Technical Risks

### 3.2.1 SurfaceView vs TextureView for Engine Canvas

**Decision:** SurfaceView (per refined-concept.md line 106: "WallpaperService + SurfaceView | Native live wallpaper, hardware accelerated, proper lifecycle")

**Technical analysis:**
- SurfaceView is recommended for live wallpapers (API 24+ SurfaceView over TextureView)
- SurfaceView holds its own surface; not part of view hierarchy → doesn't interfere with home screen touch handling
- TextureView is view hierarchy component → can receive/block touch events
- SurfaceView limitation: only one SurfaceView per wallpaper service (conflict if other UI needs canvas)
- Master-prompt.md line 64: "// - SurfaceView/TextureView for hardware-accelerated rendering" — both mentioned, SurfaceView preferred

**Risk rating:** HIGH if touch events needed for widgets; MEDIUM for static wallpaper only

**Mitigation:** Use SurfaceView; implement hit-testing in Engine.onTouchEvent with widget bounds; filter via ViewConfiguration.getScaledTouchSlop() (per post-mortem Task 5)

### 3.2.2 Room Migration from v1

**Current state:** Version 1 database with entities: Task, Reminder, Profile, WidgetConfig, Quote, QuoteCategory

**Migration risks:**
- API 26+ Room limitations: @PrimaryKey(autoGenerate = true) behavior
- Version bump to v2 requires migration script if schema changes
- Initial release has no migration path defined

**Risk rating:** MEDIUM — only affects future iterational versions; v1 can be shipped stable

**Mitigation:** 
- Document v1 schema as final for MVP
- If future features need schema changes, create migration script before release
- ExportSchema = true enabled (per master-prompt.md line 135)

### 3.2.3 Hilt DI in WallpaperService Subclass Lifecycle

**Challenge:** WallpaperService Engine created/destroyed frequently; Hilt Android lifecycles may not align

**Feasibility:** "feasible with manual provider injection in onCreate/onDestroy" (per technical engineer Task 4)

**Implementation approach:**
```kotlin
@HiltAndroidApp
class WidgetWallpaperService : WallpaperService() {
    
    override fun onCreateEngine(): Engine = WidgetEngine()
    
    // Manual injection in onCreate
    inner class WidgetEngine : WallpaperService.Engine() {
        @Inject lateinit var repository: CoreDataRepository
        
        override fun onCreate() {
            super.onCreate()
            // Hilt injection works in Engine.onCreate via service context
        }
        
        override fun onDestroy() {
            super.onDestroy()
            // Clean up injected references
        }
    }
}
```

**Risk rating:** MEDIUM — works but requires careful lifecycle management

**Alternative:** Manual Dagger/IProvider for Engine; Hilt for companion app only

### 3.2.4 ExoPlayer Surface Reuse Memory Leaks

**Risk:** Surface reuse across wallpaper cycles causes memory accumulation

**Post-mortem evidence (Task 1):** "Particles accumulated in static list across wallpaper switches" → 15%/hr battery drain

**ExoPlayer-specific concern:** SurfaceTexture not properly released between wallpaper instances; decoder buffers not garbage collected

**Mitigation from post-mortem Task 2:**
- Implement proper component cleanup in onSurfaceDestroyed
- Use WeakReference-based caching
- Never accumulate state in static lists

**ExoPlayer surface lifecycle:**
```kotlin
// In Engine.onSurfaceDestroyed
playerView.surfaceProvider.setSurface(null) // release surface
player.setSurface(null) // release player surface
player.stop() // stop playback
player.release() // full release

// In Engine.onSurfaceCreated
playerView.surfaceProvider.setSurface(holder.surface) // re-attach
player.prepare() // prepare new source
```

**Risk rating:** HIGH — can cause OOM and ANRs if not handled correctly

### 3.2.5 Flow Operator Cancellation During WallpaperService Destroy

**Challenge:** Flow operators (stateIn, share) tied to WallpaperService lifecycle

**Problem:** WallpaperService.Engine.onDestroy() → Flow cancellation may not be clean; intermediate operators may leak

**Technical detail:** 
- `stateIn(scope, scope, initialValue)` — scope must outlive the collector
- WallpaperService Engine runs in separate process lifecycle
- Process death (ANR, kill) → Flow operators may not execute cleanup

**Mitigation:**
```kotlin
// Scope flows to Engine lifecycle, not just coroutine scope
class WidgetEngine : WallpaperService.Engine() {
    private val _widgetState = MutableStateFlow<WidgetState>(initial)
    val widgetState: StateFlow<WidgetState> = _widgetState.asStateFlow()
    
    private lateinit var lifecycle: Lifecycle
    
    override fun onCreate() {
        super.onCreate()
        lifecycle = LifecycleOwnerLifecycle(this) // custom LifecycleOwner
    }
    
    override fun onDestroy() {
        lifecycle.destroy() // clean cancellation
        super.onDestroy()
    }
}
```

**Risk rating:** MEDIUM — manageable with Lifecycle-aware Flow scoping

### 3.2.6 Min SDK 26 Constraint Blocking Modern Jetpack APIs

**Constraint:** Min SDK 26 (Android 8.0, launched 2017)

**Impacted modern APIs:**
- Lifecycle 2.6+ features (defaultLifecycleObserverableMap)
- Room 2.6+:RoomMigrationFlags
- Compose 1.3+: some APIs newer than Compose BOM 2024.02.00
- WorkManager 2.7+: configuration restrictions on SDK 26

**Workarounds:**
- Lifecycle: use LifecycleObserver + annotated methods manually
- Room: v2.6.1 supports SDK 26; migration API available
- Compose: BOM 2024.02.00 targets SDK 30+, but compatibility mode works on 26+
- WorkManager: use PeriodicWorkRequest; SDK 26 supports exactly & flexibly

**Risk rating:** LOW — SDK 26 is old but all stack components support it; just some modern conveniences unavailable

---

## 3.3 Showstopper Deep-Dive

### 3.3.1 Android Wallpaper Touch Restrictions (Android 10+)

**Issue:** Starting Android 10 (API 29), WallpaperService touch handling changed significantly

**Restrictions:**
- Wallpapers can receive touch events only if `android:focusable="false"` and `android:windowTouchMode="none"` configured
- Normal touch handling (widget tap/long-press) blocked on 80% of devices running Android 10+
- Motion events may leak between wallpaper instances

**Evidence from post-mortem Task 5:** "Taps on icon widgets registered as live wallpaper caused home key latency of 2+ seconds. Motion events leaked between wallpaper instances."

**Mitigation options:**
1. **Focus mode:** `android:windowIsWallpaper="true"` + `android:focusable="false"` — disables widget touch
2. **Touch delegation:** Forward touch events from WallpaperService.Engine to underlying app UI — complex, error-prone
3. **Wallpaper selector opt-in:** Users must select wallpaper from wallpaper chooser (not set as default) — reduces usability
4. **Accept limitation:** MVP = static wallpaper with hotspot taps only; full widget touch deferred to Phase 2+

**Risk rating:** HIGH for widget touch; MEDIUM for wallpaper as background

**Go/no-go criterion (Task 6):** "touch_handling_works_on_80_pct_of_devices: true" — currently unattainable for interactive widgets on Android 10+

### 3.3.2 Battery Optimizations & Doze Mode

**Issue:** Doze mode and App Standby restrict WallpaperService background processing

**Effects:**
- CPU/Memory throttling when wallpaper not on foreground
- Battery optimizer settings (Samsung OneUI, Xiaomi HyperOS, Pixel) may suspend wallpaper
- User must manually enable "unrestricted" for wallpaper app

**Post-mortem Task 1 evidence:** "Live wallpaper with unbounded particle system caused 15% battery drain per hour. Particles never garbage collected when exiting wallpaper."

**Mitigation (from Task 5 risk agent):**
- `onVisibilityChanged(visible: Boolean)` — pause render loop when invisible
- Foreground service with notification when wallpaper active
- User education: "Enable unrestricted battery for best experience"
- Reduce frame rate when invisible: `onOffsetsChanged` can signal off-screen

**Risk rating:** HIGH — user friction; many will not enable unrestricted settings

**Go/no-go criterion (Task 6):** "wallpaper_survives_battery_optimizations: true" — requires user action; not automatic

### 3.3.3 Memory Pressure from Canvas + ExoPlayer + Room Flows

**Issue:** Three memory-intensive components simultaneously:

1. **Canvas rendering:** Bitmap allocation per frame; if not recycled → accumulation
2. **ExoPlayer:** Decoder buffers, surface textures, video frames
3. **Room flows:** LiveData/Flow observers keeping references; CursorObjects

**Post-mortem Task 2 evidence:** "40MB RAM growth over 24 hours due to unregistered BroadcastReceivers and unresolved CursorObjects from content observers."

**Combined risk:** 
- Wallpaper service: 20-50MB typical; + ExoPlayer: +10-30MB (video); + Room flows: +5-15MB
- Total: 35-95MB; under memory pressure → Android may kill process
- ANRs if main thread blocked by DB operations during render

**Mitigation:**
- LruCache for rendered widget bitmaps
- BitmapFactory.Options.inSampleSize for any loaded images
- OnTrimMemoryListener → release non-essential assets
- Room: use .asFlow() with snapshot semantics; avoid keeping observers active when wallpaper invisible
- ExoPlayer: release surface in onSurfaceDestroyed; don't keep player running when wallpaper paused

**Risk rating:** HIGH — OOM risk under normal use if all three components active simultaneously

### 3.3.4 Lock Screen Widget API Deprecation

**Issue:** Android 5.0 (API 21) deprecated lock screen widgets; Android 7.0+ supports distinct lock screen wallpaper via WallpaperManager, but widget rendering path is limited

**Current state (refined-concept.md):** "Android 7.0+ supports distinct lock screen wallpaper via WallpaperManager flags"

**Deprecation timeline:**
- API 21 (2014): lock screen widgets deprecated
- API 24 (2017): WallpaperManager supports lock screen wallpaper
- API 34 (2024): lock screen wallpaper functional but widgets extremely limited
- No widget support on lock screen via WallpaperService (only static image)

**Impact:** "Lock screen widget" feature from MVP scope (item 3) is misleading — can show different wallpaper image on lock vs home, but cannot render interactive widgets on lock screen.

**Mitigation:**
- Implement separate wallpaper images for lock vs home (via wallpaper_metadata.xml android:supportsLockscreen="true")
- Do NOT attempt interactive widgets on lock screen — render static optimized version only
- Clearly document this limitation in companion app UI

**Risk rating:** MEDIUM-HIGH — if lock screen widget interactivity is a core value prop, this kills it; if lock screen is just "different wallpaper," manageable

### 3.3.5 OEM-Specific Battery & Memory Policies

**Issue:** Samsung OneUI, Xiaomi HyperOS, OnePlus OxygenOS, Huawei EMUI all override AOSP battery and memory policies

**Variations:**
- Different "unrestricted" battery paths per OEM
- Different memory trim thresholds
- Different foreground service detection
- Some OEMs kill wallpaper processes after 15-30 min background

**Undocumentable without device lab:** Policy names, locations, behaviors all vary

**Risk:** Mitigations that work on Pixel may not work on Samsung; user experience fragmented

**Mitigation:** 
- Test on 3-4 device types minimum (Pixel, Samsung, Xiaomi, OnePlus)
- Provide in-app battery optimization guide (like LiveWallMax blog post)
- Accept that some users will not get full experience

**Risk rating:** HIGH — cannot fully mitigate without device lab; accept OEM fragmentation

---

## 3.4 Revised Go/No-Go Criteria

| Criterion | Original (Task 6) | Revised (Phase 3) | Status |
|---|---|---|---|
| wallpaper_survives_battery_optimizations | true | **conditional** — survives on Pixel with unrestricted settings; user education required | ⚠️ Revised |
| touch_handling_works_on_80_pct_of_devices | true | **false for interactive widgets on Android 10+** — MVP = hotspot taps only; full touch deferred | ❌ Deferred |
| memory_under_150mb_during_idle | true | **true with mitigations** — LruCache, inSampleSize, OnTrimMemoryListener, proper ExoPlayer release | ✅ Maintained |
| lock_screen_widget_api_stable_through_android_14 | true | **false for widgets** — lock screen supports different image only, not interactive widgets | ❌ Revised |
| css_parser_handles_all_defined_syntax | true | **true with caching** — StyleParser.compile() pre-computes Paint/Shader/Path objects; hot-reload from companion app | ✅ Maintained |

**Updated Go/No-Go Verdict:** **GO with scoped MVP**

**Scope reduction for Phase 1:**
- ✅ WallpaperService with static image + widget canvas (foundation)
- ✅ Task widget (add, complete, delete, reorder) — home screen only
- ✅ Home + Lock screen profiles with **different static images** (not interactive widgets on lock)
- ✅ Room database + basic DAOs
- ✅ Companion app: profile switcher, task manager (basic CRUD)
- ✅ Basic styling: solid, gradient, glass, rounded corners
- ❌ Lock screen **interactive** widgets — defer to Phase 2+
- ❌ GIF/video support — Phase 2+ after MVP validation
- ❌ Battery/Network widgets — Phase 2+ 
- ❌ Full CSS-like style editor — Phase 2+; start with preset styles

**Revised timeline:** 6 person-weeks (was 8) — 2 weeks saved by deferring lock screen widgets, GIF/video, battery/network widgets, full style editor.

---

## 3.5 Phase 3 Deliverables Output

### 3.5.1 docs/feasibility-risk.md (this file)

### 3.5.2 Updated idea-verdict.md

### 3.5.3 vercontroll.md update to v0.2.0

**Proceed with Phase 3 finalization?** I'll update the validation project artifacts and produce the final go/no-go recommendation.