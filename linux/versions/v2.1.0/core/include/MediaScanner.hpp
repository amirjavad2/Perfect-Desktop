#pragma once

#include <QString>
#include <QStringList>

namespace lww {

enum class MediaType {
    Unknown,
    Image,
    Video
};

struct MediaItem {
    QString path;
    MediaType type = MediaType::Unknown;
};

/**
 * @brief Scans a folder for supported images and videos and manages shuffled playlists.
 */
class MediaScanner {
public:
    static MediaType classifyExtension(const QString& filePath);
    static QList<MediaItem> scanFolder(const QString& folderPath, bool recursive = true);
    static void shuffleItems(QList<MediaItem>& items);
};

} // namespace lww
