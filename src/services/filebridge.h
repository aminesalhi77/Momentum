// src/services/filebridge.h — exporting and importing files the way each platform expects.
//
// Desktop: the usual Save / Open dialogs.
// Phone:   exports are written to a private cache folder and handed to the Android share sheet
//          (save to Files / Drive, send by WhatsApp, e-mail …); imports use the system file
//          picker and are copied into the cache so the rest of the app reads a normal file.
#pragma once

#include <QString>

class QWidget;

namespace mom::files {

// Where to write an export. Empty = the user cancelled (desktop only).
QString saveTarget(QWidget *parent, const QString &title, const QString &suggestedName, const QString &filter);
// After the file at `path` was written: on phones opens the share sheet, on desktop does nothing.
void deliver(const QString &path, const QString &mimeType, const QString &title);
// Asks for a file to import. Returns a readable local path, or empty if cancelled.
QString openSource(QWidget *parent, const QString &title, const QString &filter);
// User-facing confirmation for an export ("Saved to …" on desktop, "Ready to share" on phones).
QString exportedMessage(const QString &path);

} // namespace mom::files
