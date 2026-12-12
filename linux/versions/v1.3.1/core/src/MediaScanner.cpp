#include "MediaScanner.hpp"

#include <QDirIterator>
#include <QFileInfo>
#include <QRandomGenerator>
#include <algorithm>

namespace lww {

MediaType MediaScanner::classifyExtension(const QString& filePath) {
    const QString ext = QFileInfo(filePath).suffix().toLower();
    static const QStringList kImageExts = {
        "png", "jpg", "jpeg", "webp", "bmp", "gif"
    };
    static const QStringList kVideoExts = {
        "mp4", "mkv", "webm", "mov", "avi", "m4v"
    };

    if (kImageExts.contains(ext)) {
        return MediaType::Image;
    }
    if (kVideoExts.contains(ext)) {
        return MediaType::Video;
    }
    return MediaType::Unknown;
}

QList<MediaItem> MediaScanner::scanFolder(const QString& folderPath, bool recursive) {
    QList<MediaItem> items;
    const QDir::Filters filters = QDir::Files | QDir::Readable;
    const QDirIterator::IteratorFlags flags = recursive
        ? QDirIterator::Subdirectories
        : QDirIterator::NoIteratorFlags;

    QDirIterator it(folderPath, filters, flags);
    while (it.hasNext()) {
        const QString path = it.next();
        const MediaType type = classifyExtension(path);
        if (type != MediaType::Unknown) {
            items.append({path, type});
        }
    }
    return items;
}

void MediaScanner::shuffleItems(QList<MediaItem>& items) {
    auto* rng = QRandomGenerator::global();
    for (qsizetype i = items.size() - 1; i > 0; --i) {
        const qsizetype j = rng->bounded(i + 1);
        std::swap(items[i], items[j]);
    }
}

} // namespace lww
