// src/app/demo.h — demo data (for screenshots / trying the app) and asset export.
#pragma once

#include "database.h"

#include <QString>

namespace mom {

// Creates profile "alex" (password "momentum123") with ~10 weeks of history, measurements
// and two friend cards. Returns the profile id, or -1 if it already exists.
int seedDemoProfile(Database &db);

// Writes logo PNG/ICO/SVG, every emblem and trophy, and a sample rank card to `dir`.
bool exportAssets(const QString &dir, QString *error);

} // namespace mom
