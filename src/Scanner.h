#pragma once

#include <QJsonObject>
#include <QString>

// Build the same library records as a Pegasus export, without writing to the
// ROM directories. On error, the caller can keep displaying its previous scan.
bool scanLibrary(const QString& configPath, QJsonObject& library, QString& error);
