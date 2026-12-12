# Master Prompt: Live Wallpaper Widgets (Android Native)

## Role
You are an expert Android developer specializing in native live wallpapers (WallpaperService), custom Canvas rendering, Room database, and Material Design 3. Build a production-ready live wallpaper app with widget system.

---

## Project Context
**App Name:** Live Wallpaper Widgets
**Package:** `com.livewallpaper.widgets`
**Min SDK:** 26 (Android 8.0)
**Target SDK:** 34 (Android 14)
**Language:** Kotlin (100%)
**Architecture:** MVVM + Clean Architecture + Repository Pattern
**Build:** Gradle (Kotlin DSL), Version Catalog

---

## Deliverable
Complete, buildable Android Studio project with:
1. **WallpaperService** - Native live wallpaper engine
2. **Companion App** - Configuration UI (Material 3)
3. **Shared Module** - Data layer (Room, models, repository)
4. **Widget Engine** - Canvas-based widget rendering with CSS-like styling
5. **Media Layer** - Image/GIF/Video wallpaper support

---

## Module Structure
```
live-wallpaper-widgets/
├── settings.gradle.kts
├── build.gradle.kts (root)
├── gradle/libs.versions.toml
├── wallpaper-service/          # WallpaperService module
│   ├── build.gradle.kts
│   └── src/main/...
├── companion-app/              # User-facing config app
│   ├── build.gradle.kts
│   └── src/main/...
├── core-data/                  # Shared data layer (Room, models, repo)
│   ├── build.gradle.kts
│   └── src/main/...
├── widget-engine/              # Widget rendering & styling
│   ├── build.gradle.kts
│   └── src/main/...
└── media-player/               # Image/GIF/Video handling
    ├── build.gradle.kts
    └── src/main/...
```

---

## Core Requirements (Must Implement)

### 1. WallpaperService (`wallpaper-service` module)
```kotlin
// Main entry: WidgetWallpaperService : WallpaperService()
class WidgetWallpaperService : WallpaperService() {
    override fun onCreateEngine(): Engine = WidgetEngine()
}

inner class WidgetEngine : WallpaperService.Engine() {
    // - SurfaceView/TextureView for hardware-accelerated rendering
    // - Main render loop (Choreographer or fixed timestep)
    // - Widget layout manager (position, z-index, bounds)
    // - Touch event dispatch to widgets (hit-testing)
    // - MediaPlayer/ExoPlayer integration for video/GIF
    // - Profile awareness (lock screen vs home screen)
    // - Visibility lifecycle (pause render when not visible)
}
```

**Key behaviors:**
- `onSurfaceCreated`/`onSurfaceChanged`/`onSurfaceDestroyed` - manage render surface
- `onVisibilityChanged(visible: Boolean)` - pause/resume render loop, media
- `onTouchEvent(event: MotionEvent)` - dispatch to widget hit-testing
- `onOffsetsChanged(xOffset, yOffset, xStep, yStep)` - parallax support (optional)
- Load profile config from `CoreDataRepository` on start
- Observe widget data changes via Flow/LiveData → trigger redraw

### 2. Widget Engine (`widget-engine` module)
**Widget Base Class:**
```kotlin
abstract class BaseWidget(
    protected val config: WidgetConfig,
    protected val style: WidgetStyle
) {
    abstract fun draw(canvas: Canvas, bounds: Rect, timestamp: Long)
    abstract fun onTouch(event: MotionEvent, widgetBounds: Rect): Boolean
    abstract fun onDataUpdate(data: Any)
    fun getBounds(): Rect = config.bounds
}
```

**Built-in Widgets (MVP):**
- `TaskWidget` - List with checkbox, swipe actions, add button
- `ReminderWidget` - Countdown timer, due date, alarm integration
- `BatteryWidget` - Percentage, charging state, color coding
- `NetworkWidget` - Up/down speed, total usage, connection type
- `ClockWidget` - Time, date, format config, timezone
- `QuoteWidget` - Text, author, rotate interval, tap for new

**CSS-like Style System:**
```kotlin
data class WidgetStyle(
    val background: BackgroundStyle,      // Solid, Gradient, Glass, Blur, Image
    val border: BorderStyle?,             // Radius, width, color, gradient
    val shadow: ShadowStyle?,             // Offset, blur, color, spread
    val text: TextStyle,                  // Font, size, weight, color, shadow, stroke
    val padding: EdgeInsets,
    val margin: EdgeInsets,
    val animations: List<AnimationStyle>  // Fade, slide, pulse, keyframes
)

sealed interface BackgroundStyle {
    data class Solid(val color: Int) : BackgroundStyle
    data class Gradient(val colors: List<Int>, val angle: Float, val type: GradientType) : BackgroundStyle
    data class Glass(val blurRadius: Float, val tintColor: Int, val tintAlpha: Float) : BackgroundStyle
    data class Blur(val radius: Float, val overlayColor: Int?) : BackgroundStyle
    data class Image(val source: ImageSource, val fit: Fit) : BackgroundStyle
}
```
- Parser: `StyleParser.parse(jsonString: String): WidgetStyle`
- Compiler: `StyleCompiler.compile(style: WidgetStyle): RenderStyle` (pre-computed Paint/Shader/Path objects)
- Hot-reload: Companion app sends updated style → WallpaperService recompiles on next frame

### 3. Data Layer (`core-data` module)
**Room Database:**
```kotlin
@Database(entities = [
    Task::class, Reminder::class, Profile::class, 
    WidgetConfig::class, Quote::class, QuoteCategory::class
], version = 1, exportSchema = true)
abstract class AppDatabase : RoomDatabase() {
    abstract fun taskDao(): TaskDao
    abstract fun reminderDao(): ReminderDao
    abstract fun profileDao(): ProfileDao
    abstract fun widgetConfigDao(): WidgetConfigDao
    abstract fun quoteDao(): QuoteDao
    abstract fun quoteCategoryDao(): QuoteCategoryDao
}
```

**Entities:**
```kotlin
@Entity(tableName = "tasks")
data class Task(
    @PrimaryKey(autoGenerate = true) val id: Long = 0,
    val text: String,
    val isCompleted: Boolean = false,
    val order: Int = 0,
    val profileId: Long,  // FK to Profile
    val createdAt: Long = System.currentTimeMillis(),
    val updatedAt: Long = System.currentTimeMillis(),
    val dueDate: Long? = null,
    val reminderEnabled: Boolean = false
)

@Entity(tableName = "profiles")
data class Profile(
    @PrimaryKey(autoGenerate = true) val id: Long = 0,
    val name: String,
    val type: ProfileType,  // HOME, LOCK, CUSTOM
    val wallpaperSource: WallpaperSource,
    val isActive: Boolean = false,
    val createdAt: Long = System.currentTimeMillis()
)

@Entity(tableName = "widget_configs")
data class WidgetConfig(
    @PrimaryKey(autoGenerate = true) val id: Long = 0,
    val profileId: Long,
    val widgetType: WidgetType,
    val bounds: RectF,  // x, y, width, height (0-1 normalized or px)
    val zIndex: Int = 0,
    val styleJson: String,  // Serialized WidgetStyle
    val configJson: String, // Widget-specific config (e.g., task filter)
    val isEnabled: Boolean = true
)
```

**Repository:** Single `CoreDataRepository` exposing Flow<List<WidgetConfig>>, Flow<List<Task>>, etc. for reactive UI.

### 4. Companion App (`companion-app` module)
**Screens (Jetpack Compose + Material 3):**
1. **ProfileListScreen** - Cards for Home/Lock/Custom, toggle active, edit
2. **ProfileEditorScreen** - Wallpaper picker (gallery, camera, video), widget gallery
3. **WidgetEditorScreen** - Drag-drop canvas, widget properties panel, live preview
4. **StyleEditorScreen** - Visual style builder + raw JSON editor, real-time preview
5. **TaskManagerScreen** - CRUD for tasks, reorder, due dates, reminders
6. **QuoteManagerScreen** - Offline DB viewer, API config, sync settings
7. **SettingsScreen** - Auto-start, battery optimization, debug overlay, about

**Key Components:**
- `WidgetCanvasPreview` - Compose canvas mirroring WallpaperService render logic
- `StyleEditor` - Visual controls generating WidgetStyle JSON
- `WallpaperPicker` - MediaStore + custom video/GIF picker
- `ProfileSwitcher` - Quick tile / notification action for profile switching

### 5. Media Player (`media-player` module)
```kotlin
interface WallpaperMediaPlayer {
    fun prepare(source: MediaSource)
    fun play()
    fun pause()
    fun seekTo(position: Long)
    fun setSurface(surface: Surface)
    fun setLooping(looping: Boolean)
    fun setVolume(volume: Float)
    fun release()
    val onFrameAvailable: (Bitmap) -> Unit  // For Canvas draw
}

class ExoPlayerMediaPlayer @Inject constructor() : WallpaperMediaPlayer { ... }
class GifMediaPlayer @Inject constructor() : WallpaperMediaPlayer { ... }
class ImageMediaPlayer @Inject constructor() : WallpaperMediaPlayer { ... }
```
- ExoPlayer for video (hardware decode, adaptive)
- `Movie`/`ImageDecoder` for GIF (frame-by-frame)
- Coil/Glide for static images (caching, downsampling)
- SurfaceTexture → Canvas bitmap draw each frame

### 6. System Integration
- **Battery:** `BroadcastReceiver` for `ACTION_BATTERY_CHANGED` → Flow
- **Network:** `TrafficStats` + `ConnectivityManager` → Flow (1s interval)
- **Quotes:** `WorkManager` periodic (daily) for API sync; offline DB fallback
- **Reminders:** `AlarmManager` + `BroadcastReceiver` for due notifications
- **Boot:** `RECEIVE_BOOT_COMPLETED` → reschedule alarms, restart wallpaper if set

---

## Dependencies (Version Catalog)
```toml
[versions]
agp = "8.4.0"
kotlin = "1.9.22"
coreKtx = "1.13.1"
lifecycle = "2.7.0"
room = "2.6.1"
composeBom = "2024.02.00"
material3 = "1.2.1"
exoplayer = "2.19.1"
coil = "2.5.0"
hilt = "2.48"
coroutines = "1.7.3"
flow = "1.7.3"

[libraries]
androidx-core-ktx = { group = "androidx.core", name = "core-ktx", version.ref = "coreKtx" }
androidx-lifecycle-runtime-ktx = { group = "androidx.lifecycle", name = "lifecycle-runtime-ktx", version.ref = "lifecycle" }
androidx-lifecycle-viewmodel-compose = { group = "androidx.lifecycle", name = "lifecycle-viewmodel-compose", version.ref = "lifecycle" }
room-runtime = { group = "androidx.room", name = "room-runtime", version.ref = "room" }
room-ktx = { group = "androidx.room", name = "room-ktx", version.ref = "room" }
room-compiler = { group = "androidx.room", name = "room-compiler", version.ref = "room" }
compose-bom = { group = "androidx.compose", name = "compose-bom", version.ref = "composeBom" }
material3 = { group = "androidx.compose.material3", name = "material3", version.ref = "material3" }
ui-tooling = { group = "androidx.compose.ui", name = "ui-tooling" }
exoplayer-core = { group = "com.google.android.exoplayer", name = "exoplayer-core", version.ref = "exoplayer" }
exoplayer-ui = { group = "com.google.android.exoplayer", name = "exoplayer-ui", version.ref = "exoplayer" }
coil-compose = { group = "io.coil-kt", name = "coil-compose", version.ref = "coil" }
hilt-android = { group = "com.google.dagger", name = "hilt-android", version.ref = "hilt" }
hilt-compiler = { group = "com.google.dagger", name = "hilt-compiler", version.ref = "hilt" }
kotlinx-coroutines-android = { group = "org.jetbrains.kotlinx", name = "kotlinx-coroutines-android", version.ref = "coroutines" }
```

---

## Build Configuration
- **minSdk 26, targetSdk 34, compileSdk 34**
- **Namespace:** `com.livewallpaper.widgets`
- **JVM Target:** 17
- **KAPT / KSP** for Room, Hilt
- **Compose Compiler** aligned with Kotlin version
- **ProGuard/R8** rules for release (keep WallpaperService, Engine, Model classes)

---

## Manifest Essentials
```xml
<!-- WallpaperService module -->
<service
    android:name=".WidgetWallpaperService"
    android:label="@string/app_name"
    android:permission="android.permission.BIND_WALLPAPER"
    android:exported="true">
    <intent-filter>
        <action android:name="android.service.wallpaper.WallpaperService" />
    </intent-filter>
    <meta-data
        android:name="android.service.wallpaper"
        android:resource="@xml/wallpaper_metadata" />
</service>

<!-- Companion app -->
<activity
    android:name=".MainActivity"
    android:exported="true"
    android:theme="@style/Theme.LiveWallpaperWidgets">
    <intent-filter>
        <action android:name="android.intent.action.MAIN" />
        <category android:name="android.intent.category.LAUNCHER" />
    </intent-filter>
</activity>

<!-- Permissions -->
<uses-permission android:name="android.permission.FOREGROUND_SERVICE" />
<uses-permission android:name="android.permission.FOREGROUND_SERVICE_MEDIA_PLAYBACK" />
<uses-permission android:name="android.permission.RECEIVE_BOOT_COMPLETED" />
<uses-permission android:name="android.permission.SCHEDULE_EXACT_ALARM" />
<uses-permission android:name="android.permission.USE_EXACT_ALARM" />
<uses-permission android:name="android.permission.INTERNET" />
<uses-permission android:name="android.permission.ACCESS_NETWORK_STATE" />
<uses-permission android:name="android.permission.READ_MEDIA_IMAGES" />
<uses-permission android:name="android.permission.READ_MEDIA_VIDEO" />
```

---

## XML Resources
`res/xml/wallpaper_metadata.xml`:
```xml
<wallpaper xmlns:android="http://schemas.android.com/apk/res/android"
    android:thumbnail="@drawable/ic_wallpaper_preview"
    android:description="@string/wallpaper_description"
    android:settingsActivity="com.livewallpaper.widgets.MainActivity"
    android:supportsLockscreen="true" />
```

---

## Testing Requirements
- **Unit Tests:** Repository, StyleParser, Widget logic (JUnit + MockK + Turbine)
- **UI Tests:** Compose preview, WidgetCanvasPreview (Compose Test)
- **Instrumented:** WallpaperService lifecycle, media playback, database migrations
- **Performance:** Render loop frame time (dumpsys gfxinfo), battery (Battery Historian)

---

## Delivery Checklist
- [ ] All modules build independently and together
- [ ] WallpaperService installs and appears in Wallpaper picker
- [ ] Home screen profile renders widgets correctly
- [ ] Lock screen profile renders separate widget set
- [ ] Task widget: add, complete, delete, reorder persist
- [ ] Media: image, GIF, video play as wallpaper background
- [ ] Style system: JSON → rendered visual matches preview
- [ ] Companion app: full CRUD for all entities
- [ ] Quotes: offline DB works, API sync works (configurable)
- [ ] Battery/Network widgets show live data
- [ ] No memory leaks (LeakCanary clean)
- [ ] Release build < 15MB APK (per module)

---

## Coding Standards
- **Kotlin idiomatic:** sealed classes, data classes, extension functions, coroutines
- **Architecture:** Clean layer separation (domain, data, presentation)
- **DI:** Hilt for all modules
- **Reactive:** Flow everywhere, `stateIn`/`distinctUntilChanged` for UI
- **Threading:** `Dispatchers.IO` for DB/media, `Dispatchers.Default` for parsing, `Main` for UI
- **Error handling:** `Result<T>` or sealed `Result<out T>` for fallible ops
- **Documentation:** KDoc for all public APIs, README per module

---

## Starter Code Pointers
Create these files first to unblock parallel work:
1. `core-data/src/main/kotlin/.../database/AppDatabase.kt`
2. `core-data/src/main/kotlin/.../model/*.kt` (all entities)
3. `widget-engine/src/main/kotlin/.../style/WidgetStyle.kt` + `StyleParser.kt`
4. `widget-engine/src/main/kotlin/.../widget/BaseWidget.kt`
5. `wallpaper-service/src/main/kotlin/.../WidgetWallpaperService.kt`
6. `companion-app/src/main/kotlin/.../MainActivity.kt` + Compose setup

---

## Handoff Notes
This prompt is consumed by the **Software Dev Team** (or equivalent AI coding agent). The `specs/refined-concept.md` contains full architectural context. The `vercontroll.md` tracks versions. All implementation must live inside `/home/j/Documents/live-wallpaper-widgets/`.

**Begin with:** Module setup (settings.gradle.kts, libs.versions.toml, root build.gradle.kts) → Core Data entities + Database → Widget Engine style system → WallpaperService skeleton → Companion App shell → Feature integration.