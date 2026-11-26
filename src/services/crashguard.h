// src/services/crashguard.h — crash reports from real phones, no server needed.
//
// While the app runs, the last log lines and "breadcrumbs" (which screen, which action) are kept
// in a fixed buffer. If the app crashes (SIGSEGV, SIGABRT, std::terminate …) that buffer is
// written to <data>/crash.txt with async-signal-safe calls only. On the next launch the app
// offers to send the report (share sheet on phones, saved file on desktop).
#pragma once

#include <QString>

namespace mom::crash {

// Call once, early in main(), with the app's data folder.
void install(const QString &dataDir);
// Short note about what the user is doing ("page: Live", "set logged"). Cheap; keep it short.
void breadcrumb(const QString &what);
// Report left by the previous run, or empty. take() also archives it so it is offered once.
QString pendingReport();
QString takeReport();
// Writes a report file for sharing and returns its path.
QString writeShareable(const QString &report);

} // namespace mom::crash
