// src/core/leagues.h — the 55-tier league ladder (Wood I … Black Crystal VII).
#pragma once

#include <QColor>
#include <QString>
#include <QVector>

namespace mom {

enum class LeagueFamily : int {
    Wood = 0, Bronze, Silver, Gold, Platinum, Diamond,
    Master, Grandmaster, Elite, Legend, Mythic,
    Obsidian, BlackCrystal,
    Count
};

struct LeaguePalette {
    QColor base;     // main fill
    QColor light;    // highlight / gradient top
    QColor dark;     // shadow / gradient bottom
    QColor glow;     // outer glow, aura
    QColor accent;   // rim, numeral
};

struct League {
    int index = 0;                 // 0 … 54
    LeagueFamily family = LeagueFamily::Wood;
    int numeral = 0;               // 1…7, 0 for single-tier leagues (Master … Mythic)
    int familySize = 1;            // number of tiers in this family
    qint64 threshold = 0;          // cumulative rank XP needed to enter
    LeaguePalette palette;

    QString name() const;          // translated, e.g. "Bronze IV" / "Bronz IV"
    QString familyName() const;
    QString roman() const;         // "IV" or empty
    QString key() const;           // stable id, e.g. "bronze_4"
    double familyProgress() const; // 0 for first tier of family … 1 for last
};

class Leagues {
public:
    static constexpr int kCount = 55;
    // Threshold curve: T(i) = round(kBase * (kGrowth^i - 1) / (kGrowth - 1)), rounded to 10 XP.
    static constexpr double kBase = 500.0;
    static constexpr double kGrowth = 1.12;

    static const QVector<League> &all();
    static const League &at(int index);
    static int indexForXp(qint64 rankXp);
    static qint64 thresholdFor(int index);
    static qint64 xpToNext(qint64 rankXp);
    static double progressInLeague(qint64 rankXp);   // 0..1 toward next league
    static QString familyName(LeagueFamily f);
    static QString familyKey(LeagueFamily f);
    static QString toRoman(int n);
    static int familyFirstIndex(LeagueFamily f);
};

} // namespace mom
