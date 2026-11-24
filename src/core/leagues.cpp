// src/core/leagues.cpp
#include "leagues.h"

#include <QCoreApplication>
#include <QtMath>

namespace mom {

namespace {

struct FamilySpec {
    LeagueFamily family;
    int tiers;
    const char *key;
    const char *name;     // translated through the "Leagues" context
    // palette anchors for the first and last tier of the family
    QRgb baseA, baseB, glowA, glowB, accent;
};

// Wood → warm browns, Bronze → copper, … Black Crystal → violet-black with magenta glow.
const FamilySpec kFamilies[] = {
    {LeagueFamily::Wood,         7, "wood",          QT_TRANSLATE_NOOP("Leagues", "Wood"),          0x7a4e2d, 0xa8723f, 0x8b5a2b, 0xc98b4e, 0xe9c48f},
    {LeagueFamily::Bronze,       7, "bronze",        QT_TRANSLATE_NOOP("Leagues", "Bronze"),        0x9c5b2e, 0xcd7f32, 0xb8692f, 0xf0a060, 0xffd2a1},
    {LeagueFamily::Silver,       7, "silver",        QT_TRANSLATE_NOOP("Leagues", "Silver"),        0x8d99a6, 0xcfd8e3, 0x9fb3c8, 0xe6f0ff, 0xffffff},
    {LeagueFamily::Gold,         7, "gold",          QT_TRANSLATE_NOOP("Leagues", "Gold"),          0xc8961e, 0xffd24a, 0xf2b01e, 0xffe58a, 0xfff6cf},
    {LeagueFamily::Platinum,     5, "platinum",      QT_TRANSLATE_NOOP("Leagues", "Platinum"),      0x3fa58c, 0x7fe3c8, 0x34d399, 0xb6ffe9, 0xeafff8},
    {LeagueFamily::Diamond,      5, "diamond",       QT_TRANSLATE_NOOP("Leagues", "Diamond"),       0x3b82f6, 0x8fd3ff, 0x60a5fa, 0xc7ecff, 0xf0fbff},
    {LeagueFamily::Master,       1, "master",        QT_TRANSLATE_NOOP("Leagues", "Master"),        0x7c3aed, 0x7c3aed, 0xa78bfa, 0xa78bfa, 0xede9fe},
    {LeagueFamily::Grandmaster,  1, "grandmaster",   QT_TRANSLATE_NOOP("Leagues", "Grandmaster"),   0xb91c1c, 0xb91c1c, 0xf87171, 0xf87171, 0xfee2e2},
    {LeagueFamily::Elite,        1, "elite",         QT_TRANSLATE_NOOP("Leagues", "Elite"),         0x0f766e, 0x0f766e, 0x2dd4bf, 0x2dd4bf, 0xccfbf1},
    {LeagueFamily::Legend,       1, "legend",        QT_TRANSLATE_NOOP("Leagues", "Legend"),        0xc2410c, 0xc2410c, 0xfb923c, 0xfb923c, 0xffedd5},
    {LeagueFamily::Mythic,       1, "mythic",        QT_TRANSLATE_NOOP("Leagues", "Mythic"),        0xbe185d, 0xbe185d, 0xf472b6, 0xf472b6, 0xfce7f3},
    {LeagueFamily::Obsidian,     5, "obsidian",      QT_TRANSLATE_NOOP("Leagues", "Obsidian"),      0x1f1b2e, 0x2a2140, 0x6d28d9, 0xa855f7, 0xd8b4fe},
    {LeagueFamily::BlackCrystal, 7, "black_crystal", QT_TRANSLATE_NOOP("Leagues", "Black Crystal"), 0x111018, 0x1a1028, 0x7e22ce, 0xe879f9, 0xf5d0fe},
};

QColor mix(QRgb a, QRgb b, double t)
{
    const QColor ca(a), cb(b);
    return QColor::fromRgbF(ca.redF() + (cb.redF() - ca.redF()) * t,
                            ca.greenF() + (cb.greenF() - ca.greenF()) * t,
                            ca.blueF() + (cb.blueF() - ca.blueF()) * t);
}

QVector<League> buildLadder()
{
    QVector<League> out;
    out.reserve(Leagues::kCount);
    int index = 0;
    for (const FamilySpec &f : kFamilies) {
        for (int t = 0; t < f.tiers; ++t, ++index) {
            League l;
            l.index = index;
            l.family = f.family;
            l.familySize = f.tiers;
            l.numeral = f.tiers > 1 ? t + 1 : 0;
            l.threshold = Leagues::thresholdFor(index);
            const double p = f.tiers > 1 ? double(t) / double(f.tiers - 1) : 0.0;
            LeaguePalette pal;
            pal.base = mix(f.baseA, f.baseB, p);
            pal.light = pal.base.lighter(135 + int(25 * p));
            pal.dark = pal.base.darker(170 - int(20 * p));
            pal.glow = mix(f.glowA, f.glowB, p);
            pal.accent = QColor(f.accent);
            l.palette = pal;
            out.push_back(l);
        }
    }
    Q_ASSERT(out.size() == Leagues::kCount);
    return out;
}

const FamilySpec &spec(LeagueFamily f) { return kFamilies[int(f)]; }

} // namespace

QString League::familyName() const { return Leagues::familyName(family); }
QString League::roman() const { return numeral > 0 ? Leagues::toRoman(numeral) : QString(); }
QString League::name() const
{
    return numeral > 0 ? familyName() + QLatin1Char(' ') + roman() : familyName();
}
QString League::key() const
{
    return numeral > 0 ? Leagues::familyKey(family) + QLatin1Char('_') + QString::number(numeral)
                       : Leagues::familyKey(family);
}
double League::familyProgress() const
{
    return familySize > 1 ? double(numeral - 1) / double(familySize - 1) : 1.0;
}

const QVector<League> &Leagues::all()
{
    static const QVector<League> ladder = buildLadder();
    return ladder;
}

const League &Leagues::at(int index)
{
    return all().at(qBound(0, index, kCount - 1));
}

qint64 Leagues::thresholdFor(int index)
{
    if (index <= 0) return 0;
    const double raw = kBase * (std::pow(kGrowth, index) - 1.0) / (kGrowth - 1.0);
    return qint64(std::llround(raw / 10.0)) * 10;
}

int Leagues::indexForXp(qint64 rankXp)
{
    int idx = 0;
    for (int i = 1; i < kCount; ++i) {
        if (rankXp >= thresholdFor(i)) idx = i;
        else break;
    }
    return idx;
}

qint64 Leagues::xpToNext(qint64 rankXp)
{
    const int i = indexForXp(rankXp);
    if (i >= kCount - 1) return 0;
    return thresholdFor(i + 1) - rankXp;
}

double Leagues::progressInLeague(qint64 rankXp)
{
    const int i = indexForXp(rankXp);
    if (i >= kCount - 1) return 1.0;
    const qint64 lo = thresholdFor(i), hi = thresholdFor(i + 1);
    return qBound(0.0, double(rankXp - lo) / double(hi - lo), 1.0);
}

QString Leagues::familyName(LeagueFamily f)
{
    return QCoreApplication::translate("Leagues", spec(f).name);
}

QString Leagues::familyKey(LeagueFamily f) { return QString::fromLatin1(spec(f).key); }

int Leagues::familyFirstIndex(LeagueFamily f)
{
    int idx = 0;
    for (const FamilySpec &s : kFamilies) {
        if (s.family == f) return idx;
        idx += s.tiers;
    }
    return 0;
}

QString Leagues::toRoman(int n)
{
    static const struct { int v; const char *s; } table[] = {
        {1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"}, {100, "C"}, {90, "XC"},
        {50, "L"}, {40, "XL"}, {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}};
    QString out;
    for (const auto &e : table)
        while (n >= e.v) { out += QLatin1String(e.s); n -= e.v; }
    return out;
}

} // namespace mom
