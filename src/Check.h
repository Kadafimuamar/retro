#pragma once

#include <QString>
#include <QTextStream>

// `retro --check`: read the folder configuration the way the shelf
// would, and say per console what will and will not work — before the
// user has to discover it by launching a game. Returns the exit status:
// 0 when every configured emulator can start, 1 otherwise.
int checkLibrary(const QString& configPath, QTextStream& out);
