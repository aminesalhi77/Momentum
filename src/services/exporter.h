// src/services/exporter.h — rank card PNG (QPainter → QImage → save), workout CSV/JSON export.
#pragma once

#include "snapshot.h"

#include <QImage>

namespace mom {

class Exporter {
public:
    // 1200×630 share card: avatar, league emblem, XP, streak, trophies, logo.
    static QImage renderRankCard(const RankCardData &card, double phase = 0.25);
    static bool saveRankCard(const RankCardData &card, const QString &path, QString *error);
    // 1080×1920 story card after a workout (Instagram / WhatsApp / TikTok stories):
    // portrait, XP earned, time, sets, kg moved, streak, league, the exercises done.
    static QImage renderStoryCard(const SessionResult &r, const RankCardData &card, const QStringList &exerciseLines);
    static bool exportCsv(const RankSnapshot &s, const QString &path, QString *error);
    static bool exportJson(const RankSnapshot &s, const QString &path, QString *error);
};

} // namespace mom
