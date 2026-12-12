#pragma once

#include <QString>
#include <QStringList>

// Readable titles from ROM file names.
//
// Dump sets name files after the release, not the game:
// "Legend of Zelda, The (USA) (Rev 1) [!]". The shelf shows the game
// ("The Legend of Zelda") and keeps what told the releases apart
// ("USA · Rev 1") as the version, so two dumps of one game are still
// distinguishable without the brackets in every heading.
namespace Titles {

struct Clean {
    QString title;      // for display
    QString sortTitle;  // leading article dropped, for ordering
    QStringList tags;   // region, revision, disc… in file order
};

Clean fromFileName(const QString& baseName);

// The name a libretro thumbnail pack gives this file's artwork: the
// characters &*/:`<>?\|" become underscores.
QString thumbnailName(const QString& baseName);

} // namespace Titles
