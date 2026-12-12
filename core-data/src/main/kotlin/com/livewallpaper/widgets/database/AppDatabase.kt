# App Database - Live Wallpaper Widgets

## AppDatabase.kt

```kotlin
@Database(entities = [
    Task::class, Reminder::class, Profile::class, 
    WidgetConfig::class, Quote::class, QuoteCategory::class
], version = 2, exportSchema = true)
abstract class AppDatabase : RoomDatabase() {

    abstract fun taskDao(): TaskDao
    abstract fun reminderDao(): ReminderDao
    abstract fun profileDao(): ProfileDao
    abstract fun widgetConfigDao(): WidgetConfigDao
    abstract fun quoteDao(): QuoteDao
    abstract fun quoteCategoryDao(): QuoteCategoryDao
}
```

---

## Entities

### Task Entity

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
```

### Reminder Entity

```kotlin
@Entity(tableName = "reminders")
data class Reminder(
    @PrimaryKey(autoGenerate = true) val id: Long = 0,
    val taskId: Long,  // FK to Task
    val dueDate: Long,
    val alertEnabled: Boolean = true,
    val notificationChannel: String = "reminder_default",
    val createdAt: Long = System.currentTimeMillis()
)
```

### Profile Entity

```kotlin
@Entity(tableName = "profiles")
data class Profile(
    @PrimaryKey(autoGenerate = true) val id: Long = 0,
    val name: String,  // HOME, LOCK, CUSTOM
    val wallpaperSource: WallpaperSource,
    val isActive: Boolean = false,
    val createdAt: Long = System.currentTimeMillis()
)
```

### WallpaperSource sealed class

```kotlin
sealed class WallpaperSource {
    object StaticImage : WallpaperSource()
    data class Gif(val resourceId: Int) : WallpaperSource()
    data class Video(val uri: Uri) : WallpaperSource()
    data class Url(val url: String) : WallpaperSource()
}
```

### WidgetConfig Entity

```kotlin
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

### Quote Entity

```kotlin
@Entity(tableName = "quotes")
data class Quote(
    @PrimaryKey(autoGenerate = true) val id: Long = 0,
    val text: String,
    val author: String? = null,
    val category: QuoteCategory? = null,
    val language: String = "en",
    val createdAt: Long = System.currentTimeMillis()
)
```

### QuoteCategory Entity

```kotlin
@Entity(tableName = "quote_categories")
data class QuoteCategory(
    val id: Int,
    val name: String,
    val language: String = "en"
)
```