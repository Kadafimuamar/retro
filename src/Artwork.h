#pragma once

#include <QFile>
#include <QFileInfo>

namespace Artwork {

inline constexpr qint64 maxInputBytes = 32 * 1024 * 1024;

// External artwork must select a raster decoder. Check both the
// suffix used by Qt Quick and the file signature before handing it a URL.
inline bool isRasterFile(const QFileInfo& info)
{
    if (!info.isFile() || info.size() <= 0 || info.size() > maxInputBytes)
        return false;

    QFile file(info.filePath());
    if (!file.open(QIODevice::ReadOnly))
        return false;

    const QByteArray header = file.read(16);
    const QString suffix = info.suffix().toLower();
    if (suffix == QLatin1String("png"))
        return header.startsWith(QByteArray::fromHex("89504e470d0a1a0a"));
    if (suffix == QLatin1String("jpg") || suffix == QLatin1String("jpeg"))
        return header.startsWith(QByteArray::fromHex("ffd8ff"));
    if (suffix == QLatin1String("webp"))
        return header.startsWith("RIFF") && header.mid(8, 4) == "WEBP";
    if (suffix == QLatin1String("gif"))
        return header.startsWith("GIF87a") || header.startsWith("GIF89a");
    if (suffix == QLatin1String("bmp"))
        return header.startsWith("BM");
    if (suffix == QLatin1String("avif"))
        return header.mid(4, 8) == "ftypavif" || header.mid(4, 8) == "ftypavis";
    return false;
}

} // namespace Artwork
