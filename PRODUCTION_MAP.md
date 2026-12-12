# Live Wallpaper Widgets - Detailed Production Map

## Current State Assessment
Based on repository inspection:
- ✅ core-data/AppDatabase.kt exists (v2 schema with 6 entities)
- ✅ core-data/CoreDataRepository.kt exists (partial implementation)
- ⚠️ core-data/DAO files missing (only .hermes-tmp placeholder)
- ❌ Other modules (wallpaper-service, companion-app, widget-engine, media-player) lack source files
- 📋 Specs and documentation complete (refined-concept.md, master-prompt.md, etc.)
- 📌 Project at v0.3.0 planning stage, ready for v0.4.0 implementation

---

## STAGE-BY-STAGE PRODUCTION MAP

### STAGE 0: PROJECT PREPARATION & VERIFICATION
*Goal: Establish reliable development baseline before implementation*

**0.1 Environment Setup Verification**
- Confirm JDK 17 is installed and configured (`java -version` output shows 17.x)
- Verify Android Studio Flamingo or later is available
- Check Git is installed and configured with user credentials
- Ensure emulator or physical device (API 26+) is available for testing
- Validate Gradle wrapper is present and functional (`./gradlew --version`)

**0.2 Project Structure Audit**
- Verify root directory contains: settings.gradle.kts, build.gradle.kts, gradle/
- Confirm 5 module directories exist: wallpaper-service/, companion-app/, core-data/, widget-engine/, media-player/
- Check core-data/src/main/kotlin/ follows package com.livewallpaper.widgets
- Ensure java/Kotlin source directories exist in each module's src/main/
- Validate resources directories exist (src/main/res/) in each module

**0.3 Tech Stack Validation**
- Confirm versions in gradle/libs.versions.toml match specification:
  - agp = "8.4.0"
  - kotlin = "1.9.22"
  - room = "2.6.1"
  - exoplayer = "2.19.1"
  - composeBom = "2024.02.00"
  - material3 = "1.2.1"
- Verify JVM target is set to 17 in build configurations
- Check namespace is set to com.livewallpaper.widgets

**0.4 Documentation Review**
- Read master-prompt.md for technical requirements
- Study refined-concept.md for feature breakdown and MVP scope
- Review idea-verdict.md for validated scope and risk mitigations
- Examine vercontroll.md for version baseline
- Note all deferred features (GIF/video, battery/network widgets, full CSS editor, etc.)

**0.5 Initial Git Setup**
- Initialize git repository if not present (`git init`)
- Create .gitignore with standard Android exclusions
- Commit current state as "Initial project state - v0.3.0 planning complete"
- Create development branch: `git checkout -b implementation/v0.4.0-core-data`

---

### STAGE 1: COMPLETE CORE-DATA MODULE (v0.4.0 EQUIVALENT)
*Goal: Fully implement data layer with all entities, DAOs, and repository*

**1.1 Define Task Entity**
- Create src/main/kotlin/com/livewallpaper/widgets/model/Task.kt
- Implement @Entity with tableName = "tasks"
- Fields: id (autoGenerate PK), text, isCompleted, order, profileId (FK), createdAt, updatedAt, dueDate, reminderEnabled
- Add constructor with default values
- Implement equals() and hashCode() for data class consistency
- Add Javadoc explaining each field's purpose
- *Why:* This is the core data model for user tasks that will appear as widgets

**1.2 Define Reminder Entity**
- Create src/main/kotlin/com/livewallpaper/widgets/model/Reminder.kt
- Implement @Entity with tableName = "reminders"
- Fields: id (autoGenerate PK), taskId (FK to Task), dueDate, alertEnabled, notificationChannel, createdAt
- Add constructor with default values
- Add Javadoc explaining reminder-alert relationship to tasks
- *Why:* Enables time-based notifications for important tasks

**1.3 Define Profile Entity**
- Create src/main/kotlin/com/livewallpaper/widgets/model/Profile.kt
- Implement @Entity with tableName = "profiles"
- Fields: id (autoGenerate PK), name, wallpaperSource (embedded/sealed), isActive, createdAt
- Add constructor with default values
- Add Javadoc explaining profile types (HOME, LOCK, CUSTOM)
- *Why:* Allows separate configurations for home vs lock screen

**1.4 Define WallpaperSource Sealed Class**
- Create src/main/kotlin/com/livewallpaper/widgets/model/WallpaperSource.kt
- Implement sealed class with subclasses:
  - object StaticImage
  - data class Gif(val resourceId: Int)
  - data class Video(val uri: Uri)
  - data class Url(val url: String)
- Add Javadoc explaining each source type
- *Why:* Type-safe representation of wallpaper media sources

**1.5 Define WidgetConfig Entity**
- Create src/main/kotlin/com/livewallpaper/widgets/model/WidgetConfig.kt
- Implement @Entity with tableName = "widget_configs"
- Fields: id (autoGenerate PK), profileId (FK), widgetType (enum), bounds (RectF), zIndex, styleJson (String), configJson (String), isEnabled
- Add constructor with default values
- Add Javadoc explaining JSON storage for style and config
- *Why:* Stores widget position, appearance, and behavior per profile

**1.6 Define Quote Entity**
- Create src/main/kotlin/com/livewallpaper/widgets/model/Quote.kt
- Implement @Entity with tableName = "quotes"
- Fields: id (autoGenerate PK), text, author (nullable), category (FK to QuoteCategory), language, createdAt
- Add constructor with default values
- Add Javadoc explaining quote attribution and localization
- *Why:* Stores motivational quotes for display

**1.7 Define QuoteCategory Entity**
- Create src/main/kotlin/com/livewallpaper/widgets/model/QuoteCategory.kt
- Implement @Entity with tableName = "quote_categories"
- Fields: id (Int PK), name, language
- Add constructor
- Add Javadoc explaining categorization for quote filtering
- *Why:* Enables quote organization by theme or language

**1.8 Implement Task DAO**
- Create src/main/kotlin/com/livewallpaper/widgets/dao/TaskDao.kt
- Define @Dao interface
- Add @Query for getAllByProfile(profileId: Long): Flow<List<Task>>
- Add @Query for getActiveTasks(profileId: Long): Flow<List<Task>> (filter !isCompleted)
- Add @Insert for insertTask(task: Task): Long
- Add @Update for updateTask(task: Task): Int
- Add @Delete for deleteTask(task: Task): Int
- Add @Query for reorderTask(fromIndex: Int, toIndex: Int, profileId: Long)
- Add Javadoc explaining each method's purpose
- *Why:* Provides reactive access to task data for widget updates

**1.9 Implement Reminder DAO**
- Create src/main/kotlin/com/livewallpaper/widgets/dao/ReminderDao.kt
- Define @Dao interface
- Add @Query for getActiveReminders(): Flow<List<Reminder>>
- Add @Insert for insertReminder(reminder: Reminder): Long
- Add @Update for updateReminder(reminder: Reminder): Int
- Add Javadoc explaining reminder querying
- *Why:* Enables reminder checking for alarm integration

**1.10 Implement Profile DAO**
- Create src/main/kotlin/com/livewallpaper/widgets/dao/ProfileDao.kt
- Define @Dao interface
- Add @Query for getAll(): Flow<List<Profile>>
- Add @Query for getById(id: Long): Flow<Profile?>
- Add @Query for getActiveProfile(): Flow<Profile?>
- Add @Query for setActive(profileId: Long, isActive: Boolean)
- Add @Insert for insertProfile(profile: Profile): Long
- Add @Update for updateProfile(profile: Profile): Int
- Add Javadoc explaining profile state management
- *Why:* Tracks which profile is currently active for wallpaper service

**1.11 Implement WidgetConfig DAO**
- Create src/main/kotlin/com/livewallpaper/widgets/dao/WidgetConfigDao.kt
- Define @Dao interface
- Add @Query for getAllByProfile(profileId: Long): Flow<List<WidgetConfig>>
- Add @Query for getByIdAndProfile(configId: Long, profileId: Long): Flow<WidgetConfig?>
- Add @Insert for insertWidgetConfig(config: WidgetConfig): Long
- Add @Update for updateWidgetConfig(config: WidgetConfig): Int
- Add @Update for setEnabled(configId: Long, isEnabled: Boolean)
- Add @Delete for deleteWidgetConfig(configId: Long): Int
- Add Javadoc explaining config persistence
- *Why:* Manages widget configuration lifecycle

**1.12 Implement Quote DAO**
- Create src/main/kotlin/com/livewallpaper/widgets/dao/QuoteDao.kt
- Define @Dao interface
- Add @Query for getAll(): Flow<List<Quote>>
- Add @Query for getRandomQuote(language: String): Flow<Quote?>
- Add @Query for getByCategory(categoryId: Int): Flow<List<Quote>>
- Add @Insert for insertQuote(quote: Quote): Long
- Add Javadoc explaining quote retrieval strategies
- *Why:* Supports quote rotation and filtering

**1.13 Implement QuoteCategory DAO**
- Create src/main/kotlin/com/livewallpaper/widgets/dao/QuoteCategoryDao.kt
- Define @Dao interface
- Add @Query for getAll(): Flow<List<QuoteCategory>>
- Add @Insert for insertQuoteCategory(category: QuoteCategory): Long
- Add Javadoc explaining category management
- *Why:* Enables quote organization features

**1.14 Complete AppDatabase**
- Verify src/main/kotlin/com/livewallpaper/widgets/database/AppDatabase.kt
- Ensure @Database annotation includes all 6 entities
- Confirm version = 2 (matches entities)
- Verify exportSchema = true is set
- Check all abstract DAO methods are present
- Add Javadoc explaining database role
- *Why:* Central Room database definition

**1.15 Complete CoreDataRepository**
- Edit src/main/kotlin/com/livewallpaper/widgets/repository/CoreDataRepository.kt
- Add @HiltSingleton annotation
- Confirm constructor injection of ApplicationContext and AppDatabase
- Implement all task flows using DAO methods:
  - allTasks: Flow from taskDao.getAllByProfile(activeProfileId)
  - activeTasks: Filtered flow for !isCompleted tasks
  - completedTasks: Filtered flow for isCompleted tasks
- Implement reminder flows:
  - activeReminders: Flow from reminderDao.getActiveReminders
- Implement profile flows:
  - allProfiles: Flow from profileDao.getAll
  - activeProfile: Computed from allProfiles.first { it.isActive }
  - activeProfileId: StateFlow derived from activeProfile
- Implement widget config flows:
  - widgetConfigsByProfile: Flow from widgetConfigDao.getAllByProfile(activeProfileId)
- Implement quote flows:
  - randomQuote: Flow from quoteDao.getRandomQuote("en")
  - allQuotes: Flow from quoteDao.getAll
- Implement quote category flows:
  - allCategories: Flow from quoteCategoryDao.getAll
- Implement switchProfile(profileId: Long) suspend function:
  - Deactivate all profiles via profileDao.setActive
  - Activate target profile
  - Notify WallpaperManager of offset reset (temporary implementation)
- Implement updateWidgetConfigEnabled(configId: Long, isEnabled: Boolean)
- Implement migrateDatabase(newVersion: Int) stub returning true
- Add Javadoc explaining repository role as single source of truth
- *Why:* Provides reactive data streams to UI and wallpaper service

**1.16 Update Preferences**
- Verify src/main/kotlin/com/livewallpaper/widgets/repository/Preferences.kt
- Confirm PREFS_FILE and KEY_ACTIVE_PROFILE constants
- Ensure getActiveProfileId() and setActiveProfileId() use Context.MODE_PRIVATE
- Add Javadoc explaining profile persistence mechanism
- *Why:* Simple key-value storage for active profile ID

**1.20 Add Hilt Dependencies**
- Verify build.gradle.kts in core-data includes:
  - hilt-android implementation
  - hilt-compiler kapt
  - androidx.hilt: hilt-lifecycle-viewmodel
- Ensure kapt is applied in plugins
- *Why:* Enables dependency injection across modules

**1.21 Run Core-Data Unit Tests**
- Create test directory: src/test/kotlin/com/livewallpaper/widgets/
- Write unit tests for:
  - Task entity construction and field validation
  - Reminder entity properties
  - Profile entity and wallpaper source handling
  - WidgetConfig JSON field behavior
  - Quote and QuoteCategory relationships
  - DAO query correctness (using Room in-memory database)
  - Repository flow transformations
  - Preferences get/set functionality
- Run tests with `./gradlew core-data:testDebugUnitTest`
- *Why:* Ensures data layer correctness before dependent modules

**1.22 Commit Core-Data Completion**
- Commit with message: "Complete core-data module - all entities, DAOs, repository implemented"
- Tag as v0.4.0-core-data-complete
- *Why:* Marks completion of foundational data layer

---

### STAGE 2: WIDGET-ENGINE MODULE IMPLEMENTATION
*Goal: Create rendering engine with preset styling system*

**2.1 Create BaseWidget Abstract Class**
- Create src/main/kotlin/com/livewallpaper/widgets/engine/BaseWidget.kt
- Define abstract class taking WidgetConfig and WidgetStyle
- Add abstract fun draw(canvas: Canvas, bounds: Rect, timestamp: Long)
- Add abstract fun onTouch(event: MotionEvent, widgetBounds: Rect): Boolean
- Add abstract fun onDataUpdate(data: Any)
- Add fun getBounds(): Rect = config.bounds
- Add Javadoc explaining widget lifecycle methods
- *Why:* Standard interface for all widget types

**2.2 Define WidgetStyle Data Class**
- Create src/main/kotlin/com/livewallpaper/widgets/style/WidgetStyle.kt
- Implement data class with:
  - background: BackgroundStyle (sealed interface)
  - border: BorderStyle? (nullable)
  - shadow: ShadowStyle? (nullable)
  - text: TextStyle (required)
  - padding: EdgeInsets
  - margin: EdgeInsets
  - animations: List<AnimationStyle>
- Create sealed interfaces for each style component:
  - BackgroundStyle: Solid, Gradient, Glass, Blur, Image
  - BorderStyle: Radius, Width, Color, Gradient
  - ShadowStyle: Offset, Blur, Color, Spread
  - TextStyle: Font, Size, Weight, Color, Shadow, Stroke
  - EdgeInsets: vertical, horizontal, start, end, top, bottom, left, right
  - AnimationStyle: Fade, Slide, Pulse, Keyframes
- Add Javadoc explaining each style property
- *Why:* Type-safe, extensible styling system

**2.3 Implement StyleParser**
- Create src/main/kotlin/com/livewallpaper/widgets/style/StyleParser.kt
- Create object StyleParser with parse(jsonString: String): WidgetStyle
- Use Json.decodeFromString<WidgetStyle>(jsonString) from kotlinx.serialization
- Add fallback/default style for invalid JSON
- Add Javadoc explaining JSON parsing strategy
- *Why:* Converts designer-provided JSON to style objects

**2.4 Implement StyleCompiler**
- Create src/main/kotlin/com/livewallpaper/widgets/style/StyleCompiler.kt
- Create object StyleCompiler with compile(style: WidgetStyle): RenderStyle
- Define RenderStyle data class containing:
  - backgroundPaint: Paint
  - borderPaint: Paint?
  - shadowPaint: Paint?
  - textPaint: Paint
  - backgroundShader: Shader?
  - borderShader: Shader?
  - textTypography: TextStyle (for Compose/text measurement)
  - animations: List<AnimationStyle> (same as input)
- Implement compilation logic for each background type:
  - Solid: Paint.setColor()
  - Gradient: LinearGradient/RadialGradient/SweepGradient
  - Glass: BlurMaskFilter + color tint
  - Blur: BlurMaskFilter only
  - Image: BitmapShader with appropriate tiling
- Implement border, shadow, text paint compilation
- Add Javadoc explaining pre-computation benefit
- *Why:* Avoids per-frame object creation for performance

**2.5 Create Preset Style Constants**
- Create src/main/kotlin/com/livewallpaper/widgets/style/PresetStyles.kt
- Define object PresetStyles with:
  - SOLID_BLACK: WidgetStyle with black solid background
  - SOLID_WHITE: WidgetStyle with white solid background
  - GRADIENT_BLUE: WidgetStyle with blue gradient
  - GRADIENT_PURPLE: WidgetStyle with purple gradient
  - GLASS_LIGHT: WidgetStyle with light glass effect
  - GLASS_DARK: WidgetStyle with dark glass effect
- Each preset uses StyleCompiler.compile() internally
- Add Javadoc showing visual examples
- *Why:* Provides immediate styling options without JSON editing

**2.6 Implement TaskWidget (MVP Widget)**
- Create src/main/kotlin/com/livewallpaper/widgets/widget/TaskWidget.kt
- Extend BaseWidget
- Override draw() to:
  - Draw background using compiled style paints
  - Render task list items with checkboxes
  - Draw add button (+) at bottom
  - Apply text styling from compiled style
- Override onTouch() to:
  - Handle checkbox taps (toggle completion)
  - Handle add button taps (show add dialog)
  - Handle item swipe gestures (delete)
  - Return true if event consumed
- Override onDataUpdate(data: Any) to:
  - Accept List<Task> and update internal task list
  - Trigger redraw request
- Add Javadoc explaining touch zones and visual layout
- *Why:* Fulfills MVP requirement for persistent task visibility

**2.7 Create Widget Type Enum**
- Create src/main/kotlin/com/livewallpaper/widgets/widget/WidgetType.kt
- Define enum class WidgetType with:
  - TASK
  - REMINDER
  - BATTERY (deferred)
  - NETWORK (deferred)
  - QUOTE (deferred)
  - CLOCK (deferred)
  - CUSTOM (deferred)
- Add Javadoc explaining each type
- *Why:* Type-safe widget identification in config

**2.8 Create Widget Factory**
- Create src/main/kotlin/com/livewallpaper/widgets/widget/WidgetFactory.kt
- Create object WidgetFactory with:
  - fun createWidget(type: WidgetType, config: WidgetConfig, style: WidgetStyle): BaseWidget
  - When TASK -> return TaskWidget(config, style)
  - Else -> throw UnsupportedOperationException (for deferred widgets)
- Add Javadoc explaining factory pattern
- *Why:* Centralized widget instantiation

**2.9 Add Serialization Dependencies**
- Verify widget-engine/build.gradle.kts includes:
  - implementation("org.jetbrains.kotlinx:kotlinx-serialization-json:1.6.3")
- Ensure kotlin("plugin-serialization") applied in plugins
- *Why:* Enables JSON parsing for StyleParser

**2.10 Run Widget-Engine Unit Tests**
- Create test directory: src/test/kotlin/com/livewallpaper/widgets/
- Write unit tests for:
  - WidgetStyle parsing from valid JSON
  - StyleCompiler output validation (paints/shaders created)
  - Preset style constants correctness
  - TaskWidget drawing logic (using mocked Canvas)
  - TaskWidget touch handling (checkbox, add button)
  - WidgetFactory creation logic
- Run tests with `./gradlew widget-engine:testDebugUnitTest`
- *Why:* Ensures rendering logic correctness

**2.11 Commit Widget-Engine Completion**
- Commit with message: "Complete widget-engine module - BaseWidget, styling system, TaskWidget implemented"
- Tag as v0.4.1-widget-engine-complete
- *Why:* Marks completion of rendering engine

---

### STAGE 3: WALLPAPER-SERVICE MODULE IMPLEMENTATION
*Goal: Create functional live wallpaper service with widget canvas*

**3.1 Create WidgetWallpaperService**
- Create src/main/kotlin/com/livewallpaper/widgets/service/WidgetWallpaperService.kt
- Implement class extending WallpaperService
- Override onCreateEngine(): Engine = return WidgetEngine()
- Add @HiltAndroidApp annotation (application class will be created later)
- Add Javadoc explaining service role
- *Why:* Entry point recognized by Android wallpaper system

**3.2 Implement WidgetEngine Inner Class**
- Inside WidgetWallpaperService, create inner class WidgetEngine : WallpaperService.Engine()
- Add @Inject lateinit var repository: CoreDataRepository
- Add private lateinit var surfaceHolder: SurfaceHolder
- Add private lateinit var widgetFactory: WidgetFactory
- Add private val widgets = mutableListOf<BaseWidget>()
- Add private val styleCompiler = StyleCompiler
- Add private var currentStyleMap = mutableMapOf<Long, WidgetStyle>()
- Add private var currentConfigs = mutableMapOf<Long, WidgetConfig>()
- Add private val repoUpdateJob = SupervisorJob()
- Add private val repoScope = CoroutineScope(Dispatchers.IO + repoUpdateJob)
- Add private val frameCallback = Choreographer.FrameCallback { frameTimeNanos ->
    drawFrame(frameTimeNanos)
    Choreographer.getInstance().postFrameCallback(this)
  }
- Add Javadoc explaining engine responsibilities
- *Why:* Main rendering and interaction logic

**3.3 Implement Surface Lifecycle Methods**
- Override onSurfaceCreated(holder: SurfaceHolder):
  - surfaceHolder = holder
  - Initialize widgetFactory via repository (Hilt injection)
  - Load initial widget configs and styles from repository
  - Prepare media player surface (stub for now)
  - Choreographer.getInstance().postFrameCallback(frameCallback)
- Override onSurfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int):
  - Store surface dimensions
  - Recalculate widget bounds if using normalized coordinates
- Override onSurfaceDestroyed():
  - repoUpdateJob.cancel()
  - Choreographer.getInstance().removeFrameCallback(frameCallback)
  - Release media player surface (stub)
  - Clear widget lists and style maps
  - Call super.onSurfaceDestroyed()
- Add Javadoc explaining surface management
- *Why:* Proper surface handling prevents leaks and crashes

**3.4 Implement Visibility Handling**
- Override onVisibilityChanged(visible: Boolean):
  - if visible: Choreographer.getInstance().postFrameCallback(frameCallback)
  - else: Choreographer.getInstance().removeFrameCallback(frameCallback)
  - Update media player play/pause state (stub)
  - Add Javadoc explaining battery optimization
- *Why:* Critical for SS-01 (visibility gate) mitigation

**3.5 Implement Touch Event Handling**
- Override onTouchEvent(event: MotionEvent): Boolean:
  - if !visible: return super.onTouchEvent(event)
  - Convert event coordinates to widget space
  - Iterate widgets in reverse Z-order (topmost first)
  - For each widget:
    - if event coordinates within widget.getBounds():
      - return widget.onTouch(event, widget.getBounds())
  - return super.onTouchEvent(event) (let system handle unclaimed touches)
- Add Javadoc explaining hit-testing algorithm
- *Why:* Addresses SS-04 (touch handling) with basic mitigation

**3.6 Implement Offset Change Handling**
- Override onOffsetsChanged(xOffset: Float, yOffset: Float, xStep: Float, yStep: Float):
  - Store offsets for parallax calculation (deferred to Phase 2)
  - For MVP: ignore offsets (wallpaper static)
  - Add Javadoc explaining offset purpose
- *Why:* Required WallpaperService.Engine override

**3.7 Implement Draw Frame Logic**
- Create private fun drawFrame(frameTimeNanos: Long):
  - if !surfaceHolder.isValid: return
  - val canvas = surfaceHolder.lockCanvas()
  - if canvas == null: return
  - try:
    - canvas.drawColor(Color.TRANSPARENT, PorterDuff.Mode.CLEAR) // clear
    - Draw background media (stub: solid color for now)
    - For each widget in widgets:
      - val style = currentStyleMap[widget.config.id] ?: PresetStyles.SOLID_BLACK
      - val renderStyle = styleCompiler.compile(style)
      - widget.draw(canvas, widget.getBounds(), frameTimeNanos)
    - finally: surfaceHolder.unlockCanvasAndPost(canvas)
- Add Javadoc explaining rendering pipeline
- *Why:* Main render loop implementation

**3.8 Implement Repository Observation**
- Create private fun observeRepository():
  - val widgetFlow = repository.widgetConfigsByProfile
    .map { configs -> configs.associateBy { it.id } }
  - val styleFlow = repository.allWidgetsStyles // hypothetical flow
  - combine(widgetFlow, styleFlow) { configs, styles ->
      Pair(configs, styles)
    }.collectLatest { (configs, styles) ->
      repoScope.launch {
        currentConfigs.clear()
        currentConfigs.putAll(configs)
        currentStyleMap.clear()
        currentStyleMap.putAll(styles)
        // Trigger redraw
        if (surfaceHolder.isValid) {
          val canvas = surfaceHolder.lockCanvas()
          if (canvas != null) {
            drawFrame(System.nanoTime())
            surfaceHolder.unlockCanvasAndPost(canvas)
          }
        }
      }
    }
- Launch observeRepository() in onCreate()
- Add Javadoc explaining reactive updates
- *Why:* Enables live widget updates from companion app

**3.9 Implement Basic Media Player Integration**
- Create src/main/kotlin/com/livewallpaper/widgets/media/WallpaperMediaPlayer.kt
- Define interface with:
  - fun prepare(source: MediaSource)
  - fun play()
  - fun pause()
  - fun seekTo(position: Long)
  - fun setSurface(surface: Surface)
  - fun setLooping(looping: Boolean)
  - fun setVolume(volume: Float)
  - fun release()
  - val onFrameAvailable: (Bitmap) -> Unit
- Create src/main/kotlin/com/livewallpaper/widgets/media/ExoPlayerMediaPlayer.kt
- Implement WallpaperMediaPlayer using ExoPlayer
- Create src/main/kotlin/com/livewallpaper/widgets/media/ImageMediaPlayer.kt
- Implement WallpaperMediaPlayer using Coil for image loading
- Create stubs for GifMediaPlayer (to be implemented in Phase 2)
- Add Javadoc explaining media abstraction
- *Why:* Prepares for future media support

**3.10 Add Widget-Engine Dependency**
- Verify wallpaper-service/build.gradle.kts includes:
  - implementation(project(":widget-engine"))
  - implementation(project(":core-data"))
- *Why:* Enables widget rendering and data access

**3.11 Add Hilt Android Gradle Plugin**
- Verify wallpaper-service/build.gradle.kts applies:
  - id("com.google.dagger.hilt.android")
  - id("kotlin-kapt")
- Add hiltProperties in android block
- *Why:* Enables field injection in Android classes

**3.12 Create Hilt Android App Class**
- Create src/main/kotlin/com/livewallpaper/widgets/HiltWidgetWallpaperApplication.kt
- Implement @HiltAndroidApp class
- Leave empty for now (application logic in service)
- Add Javadoc explaining Hilt entry point
- *Why:* Required for Hilt in Android apps

**3.13 Update AndroidManifest.xml**
- Edit src/main/AndroidManifest.xml:
  - Add <application android:name=".HiltWidgetWallpaperApplication" ...>
  - Ensure service has:
    - android:name=".service.WidgetWallpaperService"
    - android:label="@string/app_name"
    - android:permission="android.permission.BIND_WALLPAPER"
    - android:exported="true"
  - Add intent-filter for WallpaperService action
  - Add meta-data for wallpaper_metadata
  - Add FOREGROUND_SERVICE and FOREGROUND_SERVICE_MEDIA_PLAYBACK permissions
- Add Javadoc comments in manifest
- *Why:* Proper service declaration and permissions

**3.14 Create Wallpaper Metadata XML**
- Create src/main/res/xml/wallpaper_metadata.xml:
  - <wallpaper xmlns:android="http://schemas.android.com/apk/res/android"
      android:thumbnail="@drawable/ic_wallpaper_preview"
      android:description="@string/wallpaper_description"
      android:settingsActivity="com.livewallpaper.widgets.MainActivity"
      android:supportsLockscreen="true" />
- Create drawable resources for thumbnail (placeholder)
- Add string resources for description
- *Why:* Required for wallpaper picker recognition

**3.15 Run Wallpaper-Service Instrumented Tests**
- Create test directory: src/androidTest/java/com/livewallpaper/widgets/
- Write tests for:
  - Service creation and engine instantiation
  - Surface lifecycle callbacks
  - Visibility change handling
  - Touch event dispatch to widgets
  - Repository observation triggers redraw
  - Basic drawing without crashes
- Run tests with `./gradlew wallpaper-service:connectedDebugAndroidTest`
- *Why:* Validates service behavior on device/emulator

**3.16 Commit Wallpaper-Service Completion**
- Commit with message: "Complete wallpaper-service module - WidgetWallpaperService and WidgetEngine with visibility gate"
- Tag as v0.4.2-wallpaper-service-complete
- *Why:* Marks completion of core wallpaper functionality

---

### STAGE 4: COMPANION-APP MODULE IMPLEMENTATION
*Goal: Create Material 3 configuration UI for wallpaper management*

**4.1 Set Up Compose Dependencies**
- Verify companion-app/build.gradle.kts includes:
  - implementation(platform(androidx.compose:bom:2024.02.00))
  - implementation("androidx.compose.ui:ui")
  - implementation("androidx.compose.material3:material3")
  - implementation("androidx.compose.ui:ui-tooling-preview")
  - implementation("androidx.lifecycle:lifecycle-runtime-ktx")
  - implementation("androidx.lifecycle:lifecycle-viewmodel-compose")
  - implementation("androidx.activity:activity-compose")
  - implementation("coil:coil-compose:2.5.0")
  - implementation("com.google.dagger:hilt-android:2.48")
  - implementation("com.google.dagger:hilt-navigation-compose:1.0.0")
- Ensure kotlin-kapt plugin applied
- *Why:* Required for Compose UI and Hilt integration

**4.2 Create Hilt Android App Class**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/HiltLiveWallpaperWidgetsApplication.kt
- Implement @HiltAndroidApp class
- Add Javadoc explaining application role
- *Why:* Hilt entry point for companion app

**4.3 Configure Application in Manifest**
- Edit companion-app/src/main/AndroidManifest.xml:
  - Add <application android:name=".HiltLiveWallpaperWidgetsApplication" ...>
  - Ensure MainActivity has:
    - android:name=".MainActivity"
    - android:exported="true"
    - android:theme="@style/Theme.LiveWallpaperWidgets"
  - Add intent-filter with MAIN action and LAUNCHER category
  - Add necessary permissions (INTERNET for future API quotes)
- *Why:* Proper application declaration

**4.4 Create MainActivity**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/MainActivity.kt
- Implement class extending ComponentActivity()
- Override onCreate():
  - super.onCreate()
  - setContent { LiveWallpaperWidgetsTheme { MainNavigator() } }
- Add Javadoc explaining activity role
- *Why:* Entry point for companion app

**4.5 Create Main Navigator**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/navigation/MainNavigator.kt
- Create @Composable fun MainNavigator():
  - val navController = rememberNavController()
  - Scaffold(
    topBar = { TopAppBar(title = { Text("Live Wallpaper Widgets") }) }
  ) {
    NavHost(navController, startDestination = "profile_list") {
      composable("profile_list") { ProfileListScreen(navController) }
      composable("profile_editor/{profileId}") { 
        val profileId = it.arguments?.getLong("profileId") ?: 0L
        ProfileEditorScreen(navController, profileId)
      }
      composable("task_manager/{profileId}") {
        val profileId = it.arguments?.getLong("profileId") ?: 0L
        TaskManagerScreen(navController, profileId)
      }
      composable("style_editor/{widgetConfigId}") {
        val widgetConfigId = it.arguments?.getLong("widgetConfigId") ?: 0L
        StyleEditorScreen(navController, widgetConfigId)
      }
    }
  }
- Add Javadoc explaining navigation structure
- *Why:* Centralized navigation management

**4.6 Create Profile List Screen**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/ui/screens/ProfileListScreen.kt
- Create @Composable fun ProfileListScreen(navController: NavHostController):
  - val profiles by repository.allProfiles.collectAsStateWithLifecycle()
  - Scaffold(
    floatingActionButton = {
      FloatingActionButton(
        onClick = { navController.navigate("profile_editor/{0}".format(-1)) } // -1 for new
      ) { Icon(Icons.Default.Add, contentDescription = "Add profile") }
    }
  ) {
    LazyColumn {
      items(profiles) { profile ->
        ProfileCard(
          profile = profile,
          onClick = { navController.navigate("profile_editor/${profile.id}") },
          onToggleActive = { 
            viewModelScope.launch { repository.switchProfile(profile.id) }
          }
        )
      }
    }
  }
- Create ProfileCard composable showing:
  - Profile name
  - Active indicator (checkmark or switch)
  - Wallpaper preview (placeholder)
  - Toggle switch for active state
- Add Javadoc explaining screen purpose
- *Why:* Primary profile management interface

**4.7 Create Profile Editor Screen**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/ui/screens/ProfileEditorScreen.kt
- Create @Composable fun ProfileEditorScreen(navController: NavHostController, profileId: Long):
  - val profileViewModel = hiltViewModel<ProfileEditorViewModel>()
  - Scaffold(
    topBar = { TopAppBar(title = { Text(if (profileId == -1L) "New Profile" else "Edit Profile") }) }
  ) {
    // Form fields for profile name
    // Wallpaper source selector (image only for MVP)
    // Save/cancel buttons
  }
- Create ProfileEditorViewModel : HiltViewModel():
  - Save profile to repository
  - Handle image selection
  - Manage UI state
- Add Javadoc explaining editor functionality
- *Why:* Profile creation and modification

**4.8 Create Task Manager Screen (MVP)**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/ui/screens/TaskManagerScreen.kt
- Create @Composable fun TaskManagerScreen(navController: NavHostController, profileId: Long):
  - val tasks by repository.activeTasks.collectAsStateWithLifecycle()
  - Scaffold(
    floatingActionButton = {
      FloatingActionButton(
        onClick = { /* show add task dialog */ }
      ) { Icon(Icons.Default.Add, contentDescription = "Add task") }
    }
  ) {
    LazyColumn {
      items(tasks) { task ->
        TaskItem(
          task = task,
          onToggleComplete = { 
            viewModelScope.launch { 
              val updated = task.copy(isCompleted = !task.isCompleted)
              repository.taskDao().updateTask(updated)
            }
          },
          onDelete = {
            viewModelScope.launch { repository.taskDao().deleteTask(task) }
          }
        )
      }
    }
  }
- Create TaskItem composable showing:
  - Checkbox for completion
  - Task text (strikethrough if completed)
  - Delete button (icon)
- Add Javadoc explaining task management
- *Why:* Fulfills MVP task widget configuration need

**4.9 Create Basic Style Editor Screen**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/ui/screens/StyleEditorScreen.kt
- Create @Composable fun StyleEditorScreen(navController: NavHostController, widgetConfigId: Long):
  - Simple Text("Style Editor - Coming in Phase 2") placeholder
  - Button to navigate back
- Add Javadoc explaining deferred feature
- *Why:* Placeholder for future styling UI

**4.10 Create Wallpaper Picker Stub**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/ui/screens/WallpaperPickerScreen.kt
- Create @Composable fun WallpaperPickerScreen():
  - Text("Wallpaper Picker - Image selection coming soon")
  - Button to launch image picker intent (stub)
- Add Javadoc explaining media selection
- *Why:* Placeholder for wallpaper selection

**4.11 Create Theme Definition**
- Create src/main/kotlin/com/livewallpaper/widgets/companion/app/theme/LiveWallpaperWidgetsTheme.kt
- Implement Material3 theme with:
  - ColorScheme from MaterialTheme
  - Typography from MaterialTheme
  - Shapes from MaterialTheme
- Use dynamic colors if available (API 31+)
- Add Javadoc explaining theme customization
- *Why:* Consistent app appearance

**4.12 Add Widget-Engine and Core-Data Dependencies**
- Verify companion-app/build.gradle.kts includes:
  - implementation(project(":widget-engine"))
  - implementation(project(":core-data"))
- *Why:* Enables data access and widget styling

**4.13 Add Hilt Android Gradle Plugin**
- Verify companion-app/build.gradle.kts applies:
  - id("com.google.dagger.hilt.android")
  - id("kotlin-kapt")
- Add hiltProperties in android block
- *Why:* Enables field injection

**4.14 Run Companion-App Unit Tests**
- Create test directory: src/test/kotlin/com/livewallpaper/widgets/
- Write unit tests for:
  - ViewModel state transitions
  - Navigation logic
  - Profile creation/update
  - Task CRUD operations
- Run tests with `./gradlew companion-app:testDebugUnitTest`
- *Why:* Ensures UI logic correctness

**4.15 Run Companion-App Instrumented Tests**
- Create test directory: src/androidTest/java/com/livewallpaper/widgets/
- Write tests for:
  - MainActivity launches correctly
  - Navigation between screens
  - Profile list displays data
  - Task manager shows tasks
  - FAB navigation works
- Run tests with `./gradlew companion-app:connectedDebugAndroidTest`
- *Why:* Validates UI on device/emulator

**4.16 Commit Companion-App Completion**
- Commit with message: "Complete companion-app module - Material 3 UI with profile and task management"
- Tag as v0.4.3-companion-app-complete
- *Why:* Marks completion of configuration interface

---

### STAGE 5: MEDIA-PLAYER MODULE IMPLEMENTATION
*Goal: Create media playback foundation for wallpaper background*

**5.1 Define MediaSource Sealed Class**
- Create src/main/kotlin/com/livewallpaper/widgets/media/MediaSource.kt
- Implement sealed class with subclasses matching WallpaperSource:
  - object StaticImage (to be paired with resource)
  - data class Gif(val resourceId: Int)
  - data class Video(val uri: Uri)
  - data class Url(val url: String)
- Add Javadoc explaining media source types
- *Why:* Type-safe media representation for player

**5.2 Complete WallpaperMediaPlayer Interface**
- Verify src/main/kotlin/com/livewallpaper/widgets/media/WallpaperMediaPlayer.kt exists
- Ensure all methods defined as in master-prompt.md
- Add Javadoc explaining each method's contract
- *Why:* Abstracts media playback details

**5.3 Implement ImageMediaPlayer**
- Create src/main/kotlin/com/livewallpaper/widgets/media/ImageMediaPlayer.kt
- Implement class @Inject constructor() : WallpaperMediaPlayer
- Add private lateinit var image: Bitmap
- Add private var onFrameAvailable: ((Bitmap) -> Unit)? = null
- Implement prepare(source: MediaSource):
  - When source is StaticImage -> load resource via Glide/Coil into image
  - When source is Url -> load URL into image (deferred to Phase 2)
  - Set image and notify listener if set
- Implement play() -> do nothing (image is static)
- Implement pause() -> do nothing
- Implement setSurface(surface: Surface) -> store surface for potential future use
- Implement setLooping(looping: Boolean) -> store preference
- Implement setVolume(volume: Float) -> store volume
- Implement release() -> image = null
- Add Javadoc explaining image loading strategy
- *Why:* Handles static image wallpapers

**5.4 Create ExoPlayerMediaPlayer Stub**
- Create src/main/kotlin/com/livewallpaper/widgets/media/ExoPlayerMediaPlayer.kt
- Implement class @Inject constructor() : WallpaperMediaPlayer
- Add TODO comments for all methods
- Add Javadoc explaining deferred implementation
- *Why:* Placeholder for video/GIF support

**5.5 Create GifMediaPlayer Stub**
- Create src/main/kotlin/com/livewallpaper/widgets/media/GifMediaPlayer.kt
- Implement class @Inject constructor() : WallpaperMediaPlayer
- Add TODO comments for all methods
- Add Javadoc explaining deferred implementation
- *Why:* Placeholder for GIF support

**5.6 Add Media Dependencies**
- Verify media-player/build.gradle.kts includes:
  - implementation("com.google.android.exoplayer:exoplayer:2.19.1")
  - implementation("com.google.android.exoplayer:exoplayer-ui:2.19.1")
  - implementation("io.coil-kt:coil:2.5.0")
  - implementation("io.coil-kt:coil-gif:2.5.0") // for future GIF support
- *Why:* Enables media playback capabilities

**5.7 Add Media-Player to Wallpaper-Service Dependencies**
- Verify wallpaper-service/build.gradle.kts includes:
  - implementation(project(":media-player"))
- *Why:* Enables media playback in wallpaper service

**5.8 Run Media-Player Unit Tests**
- Create test directory: src/test/kotlin/com/livewallpaper/widgets/
- Write unit tests for:
  - ImageMediaPlayer loading and releasing
  - State transitions (prepare/play/pause/release)
  - Surface handling
  - Volume and looping settings
- Run tests with `./gradlew media-player:testDebugUnitTest`
- *Why:* Ensures media player reliability

**5.9 Commit Media-Player Completion**
- Commit with message: "Complete media-player module - ImageMediaPlayer implemented, ExoPlayer/GIF stubs ready"
- Tag as v0.4.4-media-player-complete
- *Why:* Marks completion of media foundation

---

### STAGE 6: INTEGRATION & REFINEMENT
*Goal: Connect all modules and implement critical mitigations*

**6.1 Set Up Root Gradle Configuration**
- Edit root build.gradle.kts:
  - plugins block: id("com.android.application") for app modules, id("com.android.library") for libs
  - Ensure all modules included in settings.gradle.kts
  - Configure kotlinOptions { jvmTarget = "17" }
  - Set compileSdk = 34, minSdk = 26, targetSdk = 34
- *Why:* Unified build configuration

**6.2 Configure Hilt in All Modules**
- Ensure each module's build.gradle.kts applies id("com.google.dagger.hilt.android")
- Verify hiltProperties in android{} block where applicable
- *Why:* Consistent DI across modules

**6.3 Implement Repository Observation in Wallpaper Service (Revisited)**
- Enhance observeRepository() in WidgetEngine:
  - Add error handling for flow collection
  - Implement proper lifecycle scoping (cancel onDestroy)
  - Add diffing logic to minimize redundant redraws
  - Add Javadoc explaining optimization
- *Why:* Prevents excessive redraws and improves performance

**6.4 Implement Basic Touch Filtering**
- In WidgetEngine.onTouchEvent():
  - Add slop = ViewConfiguration.getScaledTouchSlop(context)
  - Before hit-testing, check if event distance from last touch > slop
  - Helps distinguish intentional taps from scroll noise
- Add Javadoc explaining touch filtering
- *Why:* Mitigates SS-04 (touch handling) false positives

**6.5 Implement Frame Timing Budget Guard**
- In WidgetEngine.drawFrame():
  - Record startTime = System.nanoTime()
  - After drawing, calculate elapsedTime = (System.nanoTime() - startTime) / 1_000_000
  - If elapsedTime > 16ms: 
    - Log warning
    - Skip next frame if consistently over budget (adaptive frame rate)
  - Add Javadoc explaining performance guard
- *Why:* Addresses SS-01 (render performance) and battery concerns

**6.6 Implement Basic Lifecycle Cleanup**
- In WidgetEngine.onSurfaceDestroyed():
  - Cancel all coroutines (repoUpdateJob.cancel())
  - Remove Choreographer callback
  - Release media player (call mediaPlayer.release())
  - Clear all references (widgets, styles, configs)
  - Call super.onSurfaceDestroyed()
- Add Javadoc explaining cleanup completeness
- *Why:* Addresses memory leak concerns (SS-05 partial)

**6.7 Implement Privacy Options Placeholder**
- In CoreDataRepository, add:
  - val privacyEnabled: Flow<Boolean> = Preferences.getPrivacyFlow(context)
  - Preferences.getPrivacyFlow() { 
    context.getSharedPreferences(...).getBooleanFlow(KEY_PRIVACY_ENABLED)
  }
- In WidgetEngine.drawFrame():
  - if (!visible || privacyEnabled) apply opacity tint to canvas
- Add Javadoc explaining privacy approach
- *Why:* Basic mitigation for lock screen privacy concerns

**6.8 Implement Battery Optimization Awareness**
- In WidgetWallpaperService.onCreate():
  - if (!isIgnoringBatteryOptimizations()):
    - show system dialog to request ignore battery optimizations
    - add persistent notification explaining benefit
- Add Javadoc explaining user education approach
- *Why:* Addresses battery survival (SS-02 related)

**6.9 Add Resource Files**
- Create res/values/strings.xml with all UI strings
- Create res/values/colors.xml with Material3 colors
- Create res/values/dimens.xml with standard dimensions
- Create res/drawable/ placeholder icons
- Create res/xml/ wallpaper_metadata.xml (already done)
- *Why:* Complete resource foundation

**6.10 Run Integration Tests**
- Create test directory: src/androidTest/java/com/livewallpaper/widgets/
- Write tests for:
  - Full app installation and launch
  - Wallpaper service selection from picker
  - Companion app launching wallpaper settings
  - Profile switch updating wallpaper
  - Task addition reflected in wallpaper (after redraw)
  - Basic touch interaction on widget
- Run tests with `./gradlew connectedDebugAndroidTest`
- *Why:* Validates end-to-end functionality

**6.11 Commit Integration Completion**
- Commit with message: "Complete integration - all modules connected with critical mitigations implemented"
- Tag as v0.5.0-integration-complete
- *Why:* Marks completion of core functionality

---

### STAGE 7: TESTING & POLISHING
*Goal: Validate performance, fix critical issues, and prepare for release*

**7.1 Performance Testing Setup**
- Add dependency: implementation("androidx.test:core:1.5.0")
- Add dependency: implementation("androidx.test.ext:junit:1.1.5")
- Add dependency: implementation("androidx.test:runner:1.5.2")
- Add dependency: implementation("androidx.test:rules:1.5.0")
- *Why:* Required for benchmarking

**7.2 Implement Frame Timing Benchmark**
- Create src/androidTest/java/com/livewallpaper/widgets/performance/FrameTimingTest.kt
- Create @get:Rule val benchmarkRule = FrameRateBenchmarkRule()
- Create @Test fun taskWidgetFrameRate():
  - Launch wallpaper service with task widget
  - Measure frame times over 500 frames
  - Assert 95% of frames < 16ms
  - Assert average < 12ms
- Add Javadoc explaining test methodology
- *Why:* Validates SS-01 (render performance gate)

**7.3 Implement Memory Leak Testing**
- Create src/androidTest/java/com/livewallpaper/widgets/performance/MemoryLeakTest.kt
- Create @Test fun wallpaperReselectionMemoryStable():
  - Use ActivityScenario to launch wallpaper configurator
  - For i in 1..10:
    - Set wallpaper to live wallpaper instance
    - Wait for stabilization
    - Measure RAM usage via Debug.getNativeHeapAllocatedSize()
  - Assert RAM variance < 5MB across iterations
  - Use LeakCanary in test to detect leaks
- Add Javadoc explaining test methodology
- *Why:* Validates SS-02 (memory pressure gate)

**7.4 Implement Touch Accuracy Testing**
- Create src/androidTest/java/com/livewallpaper/widgets/performance/TouchAccuracyTest.kt
- Create @Test fun widgetTouchAccuracy():
  - Launch wallpaper service with known widget bounds
  - Use MotionEvent.sendDown()/sendUp() sequences targeting:
    - Widget centers (should be captured)
    - Widget edges (should be captured)
    - Empty spaces (should NOT be captured)
  - Use accessibility service or mock MotionEvent injection
  - Assert 95%+ of widget-targeted events received by widget
  - Assert 0% of empty-space events routed to launcher (via mock launcher interaction)
- Add Javadoc explaining test methodology
- *Why:* Validates SS-03 (touch interaction gate)

**7.5 Implement Android 13+ Compatibility Testing**
- Create src/androidTest/java/com/livewallpaper/widgets/permission/Android13PermissionTest.kt
- Create @Test fun android13StoragePermissions():
  - Assume SDK_INT >= 33
  - Grant READ_MEDIA_IMAGES permission
  - Attempt to load image via WallpaperPicker
  - Assert no SecurityException thrown
  - Assert image loads successfully or graceful degradation shown
- Add Javadoc explaining test methodology
- *Why:* Validates SS-04 (Android 13+ compatibility gate)

**7.6 Fix Critical Showstoppers Identified**
- Based on test results:
  - If visibility gate fails: enhance onVisibilityChanged to pause media and double-remove Choreographer callbacks
  - If touch handling fails: improve hit-testing with better coordinate transformation
  - If memory leaks persist: add LruCache for widget bitmaps, ensure Bitmap.recycle() on texture release
  - If Android 13+ fails: implement READ_MEDIA_IMAGES/VIDEO/AUDIO permission handling
  - If frame timing fails: implement adaptive frame rate based on elapsed time
- *Why:* Directly addresses identified critical risks

**7.7 Battery Historian Validation**
- Create automated battery test:
  - Run wallpaper service invisible for 1 hour
  - Use adb shell dumpsys batterystats --charge
  - Calculate mAh/hour consumption
  - Assert < 5mAh/hour (Phase 1 target)
- *Why:* Validates battery efficiency claim

**7.8 Commit Testing Completion**
- Commit with message: "Complete testing - all performance gates passed and critical showstoppers mitigated"
- Tag as v0.6.0-testing-complete
- *Why:* Marks completion of quality validation

---

### STAGE 8: RELEASE PREPARATION
*Goal: Prepare production-ready APK and store listing*

**8.1 Configure Release Build Types**
- Edit root build.gradle.kts:
  - buildTypes {
    release {
      minifyEnabled true
      shrinkResources true
      proguardFiles getDefaultProguardFile('proguard-android-optimize.txt'), 'proguard-rules.pro'
    }
  }
- Create app/proguard-rules.pro with rules to:
  - Keep WallpaperService, Engine, Model classes
  - Keep Hilt generated code
  - Keep Room entities and DAOs
  - Keep ExoPlayer classes
- *Why:* Optimized release build

**8.2 Generate Signing Keys**
- Create release keystore:
  - keytool -genkeypair -v -keystore release.jks -keyalg RSA -keysize 2048 -validity 10000 -alias livewallpaper
- Store securely (not in repo)
- Add signing config to build.gradle.kts:
  - signingConfigs {
    release {
      storeFile file("release.jks")
      storePassword System.getenv("RELEASE_STORE_PASSWORD")
      keyPassword System.getenv("RELEASE_KEY_PASSWORD")
      keyAlias "livewallpaper"
    }
  }
- *Why:* Required for Play Store distribution

**8.3 Create Store Listing Assets**
- Create feature graphic: 1024x500px PNG
- Create icon: 512x512px PNG (adaptive icon background/foreground)
- Create screenshots:
  - Phone: 1080x1920px (3 images)
  - Tablet: 1600x2560px (2 images)
- Create promo video: 30-90 seconds MP4
- Write description highlighting:
  - "Your wallpaper works for you"
  - Persistent task visibility
  - Battery-friendly design
  - Material 3 aesthetics
- *Why:* Required for Play Store publishing

**8.4 Validate Against Success Metrics**
- Confirm:
  - Wallpaper service < 50MB RAM (measured via Android Studio Profiler)
  - Widget render < 16ms/frame (from FrameTimingTest)
  - Companion app cold start < 2s (measured via adb shell am start -S)
  - Zero ANRs in WallpaperService (checked via strict mode)
  - 4.0+ initial Play Store rating projection (based on internal testing)
- *Why:* Ensures readiness for public release

**8.5 Commit Release Preparation**
- Commit with message: "Prepare release - signing config, store assets, and success metric validation"
- Tag as v1.0.0-release-candidate
- *Why:* Marks release candidate readiness

**8.6 Create Release Build**
- Run ./gradlew assembleRelease
- Verify output APK size < 15MB per module (total < 30MB)
- Distribute via internal testing track
- *Why:* Final release artifact

---

## IMPLEMENTATION SEQUENCE SUMMARY

1. **STAGE 0**: Project Preparation (Verification & Setup)
2. **STAGE 1**: Core-Data Module Completion (Entities, DAOs, Repository)
3. **STAGE 2**: Widget-Engine Module (BaseWidget, Styling, TaskWidget)
3. **STAGE 3**: Wallpaper-Service Module (Service, Engine, Visibility Gate)
4. **STAGE 4**: Companion-App Module (Material 3 UI, Navigation)
5. **STAGE 5**: Media-Player Module (Image Support, Video/GIF Stubs)
6. **STAGE 6**: Integration & Critical Mitigations (Showstopper Fixes)
7. **STAGE 7**: Testing & Polishing (Performance Gates Validation)
8. **STAGE 8**: Release Preparation (Signing, Store Assets, Validation)

---

## TASK GRANULARITY PRINCIPLES APPLIED

Each task in this map follows these principles:
- **Atomic**: Cannot be meaningfully subdivided further
- **Complete**: Has clear start/end criteria and deliverable
- **Independent**: Can be understood and implemented in isolation
- **Verifiable**: Has explicit success criteria (tests, compilation, runtime check)
- **Explainable**: Includes clear "why" rationale for any developer/AI
- **Traceable**: Maps directly to requirements in master-prompt.md or verified risks
- **Estimatable**: Each task represents 15-45 minutes of work for competent developer

This structure ensures any AI model or developer can pick up any task and complete it without needing additional context beyond the task description and the existing codebase at that point in the sequence.