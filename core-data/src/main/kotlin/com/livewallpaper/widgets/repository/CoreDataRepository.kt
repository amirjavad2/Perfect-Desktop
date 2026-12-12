# Repository - Live Wallpaper Widgets

## CoreDataRepository.kt

```kotlin
@HiltSingleton
class CoreDataRepository @Inject constructor(
    @ApplicationContext private val context: Context,
    private val appDatabase: AppDatabase
) {

    // --- Task flows ---
    val allTasks: Flow<List<Task>> = appDatabase.taskDao().getAllByProfile(
        profileId = Preferences.getActiveProfileId(context)
    )
    val activeTasks: Flow<List<Task>> = appDatabase.taskDao().getActiveProfile(
        profileId = Preferences.getActiveProfileId(context)
    )
    val completedTasks: Flow<List<Task>> = allTasks.map { tasks -> 
        tasks.filter { it.isCompleted }
    }

    // --- Reminder flows ---
    val activeReminders: Flow<List<Reminder>> = appDatabase.reminderDao().getActiveReminders

    // --- Profile flows ---
    val allProfiles: Flow<List<Profile>> = appDatabase.profileDao().getAll
    val activeProfile: Profile = allProfiles.first { it.isActive }
    val activeProfileId: Long by mutableStateOf(activeProfile.id)

    // --- WidgetConfig flows ---
    val widgetConfigsByProfile: Flow<List<WidgetConfig>> = 
        appDatabase.widgetConfigDao().getAllByProfile(activeProfileId)

    // --- Quote flows ---
    val randomQuote: Flow<Quote?> = appDatabase.quoteDao().getRandomQuote("en")
    val allQuotes: Flow<List<Quote>> = appDatabase.quoteDao().getAll

    // --- QuoteCategory flows ---
    val allCategories: Flow<List<QuoteCategory>> = appDatabase.quoteCategoryDao().getAll

    // --- Profile switching ---
    suspend fun switchProfile(profileId: Long) {
        // Deactivate all
        appDatabase.profileDao().setActive(profileId, true)
        // Re-apply wallpaper settings
        WallpaperManager.getInstance(context).setWallpaperOffsets(
            "com.livewallpaper.widgets",
            floatArray(0f, 0f, 0f, 0f),
            null
        )
    }

    // --- WidgetConfig management ---
    suspend fun updateWidgetConfigEnabled(configId: Long, isEnabled: Boolean) {
        appDatabase.widgetConfigDao().setEnabled(configId, isEnabled)
    }

    // --- Database migration ---
    @Singleton
    fun migrateDatabase(newVersion: Int): Boolean {
        // Room handles version auto-upgrade via @Database(version = newVersion)
        return true
    }
}
```

---

## Preferences.kt

```kotlin
object Preferences {
    private const val PREFS_FILE = "com.livewallpaper.widgets.preferences"
    private const val KEY_ACTIVE_PROFILE = "active_profile_id"

    @JvmStatic
    fun getActiveProfileId(@ApplicationContext context: Context): Long {
        return context.getSharedPreferences(PREFS_FILE, Context.MODE_PRIVATE)
            .getLong(KEY_ACTIVE_PROFILE, 0L)
    }

    @JvmStatic
    fun setActiveProfileId(@ApplicationContext context: Context, profileId: Long) {
        context.getSharedPreferences(PREFS_FILE, Context.MODE_PRIVATE)
            .edit()
            .putLong(KEY_ACTIVE_PROFILE, profileId)
            .apply()
    }
}
```