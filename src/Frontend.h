#pragma once

#include "Catalogue.h"
#include "Collection.h"
#include "Game.h"
#include "GameFilterModel.h"

#include <qqml.h>

inline void registerRetroTypes()
{
    qmlRegisterUncreatableType<Game>("Retro", 1, 0, "Game",
        QStringLiteral("Games come from the library"));
    qmlRegisterUncreatableType<Collection>("Retro", 1, 0, "Collection",
        QStringLiteral("Collections come from the library"));
    qmlRegisterType<GameFilterModel>("Retro", 1, 0, "GameFilter");
    qmlRegisterUncreatableType<CatalogueEntry>("Retro", 1, 0, "CatalogueEntry",
        QStringLiteral("Catalogue entries come from the catalogue"));
    qmlRegisterUncreatableType<Franchise>("Retro", 1, 0, "Franchise",
        QStringLiteral("Franchises come from the catalogue"));
    qmlRegisterType<CatalogueFilterModel>("Retro", 1, 0, "CatalogueFilter");
}
