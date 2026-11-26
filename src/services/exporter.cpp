// src/services/exporter.cpp
#include "exporter.h"
#include "avatar.h"
#include "emblem.h"
#include "leagues.h"
#include "logo.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QPainterPath>
#include <QTextStream>

namespace mom {

QImage Exporter::renderRankCard(const RankCardData &c, double phase)
{
    const QSize size(1200, 630);
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const League &l = Leagues::at(c.leagueIndex);

    // background: deep slate with the league colour bleeding in from the left
    QPainterPath card;
    card.addRoundedRect(QRectF(0, 0, size.width(), size.height()), 36, 36);
    p.setClipPath(card);
    QLinearGradient bg(0, 0, size.width(), size.height());
    bg.setColorAt(0, l.palette.dark.darker(260));
    bg.setColorAt(0.5, QColor(0x0B1120));
    bg.setColorAt(1, QColor(0x030712));
    p.fillRect(img.rect(), bg);
    QRadialGradient glow(QPointF(250, 360), 420);
    QColor g = l.palette.glow;
    g.setAlphaF(0.35);
    glow.setColorAt(0, g);
    glow.setColorAt(1, Qt::transparent);
    p.fillRect(img.rect(), glow);
    p.setPen(QPen(QColor(255, 255, 255, 10), 1));
    for (int x = -size.height(); x < size.width(); x += 22) p.drawLine(x, size.height(), x + size.height(), 0);

    art::AvatarSpec as;
    as.look = c.look;
    as.leagueIndex = c.leagueIndex;
    as.phase = phase;
    as.time = 1.0;
    art::paintAvatar(&p, QRectF(40, 40, 420, 570), as);

    art::EmblemOptions eo;
    eo.phase = phase;
    art::paintEmblem(&p, QRectF(870, 60, 270, 270), c.leagueIndex, eo);

    auto font = [](int px, QFont::Weight w) {
        QFont f;
        f.setFamilies({"Segoe UI", "Inter", "Cantarell", "DejaVu Sans"});
        f.setPixelSize(px);
        f.setWeight(w);
        return f;
    };
    p.setPen(QColor(0x94A3B8));
    p.setFont(font(26, QFont::DemiBold));
    p.drawText(QRectF(480, 80, 400, 40), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("MOMENTUM RANK CARD"));
    p.setPen(QColor(0xF8FAFC));
    p.setFont(font(64, QFont::Black));
    p.drawText(QRectF(480, 120, 420, 90), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetrics(p.font()).elidedText(c.displayName, Qt::ElideRight, 400));
    p.setPen(l.palette.light);
    p.setFont(font(44, QFont::Bold));
    p.drawText(QRectF(480, 210, 420, 60), Qt::AlignLeft | Qt::AlignVCenter, l.name());

    const QLocale loc;
    struct Stat { QString label, value; };
    const QVector<Stat> stats{{QStringLiteral("RANK XP"), loc.toString(c.rankXp)},
                              {QStringLiteral("STREAK"), QStringLiteral("%1 d").arg(c.streak)},
                              {QStringLiteral("BEST"), QStringLiteral("%1 d").arg(c.bestStreak)},
                              {QStringLiteral("TROPHIES"), QString::number(c.trophies)}};
    for (int i = 0; i < stats.size(); ++i) {
        const QRectF box(480 + (i % 2) * 330, 320 + (i / 2) * 120, 310, 100);
        p.setPen(QPen(QColor(255, 255, 255, 30), 1.5));
        p.setBrush(QColor(255, 255, 255, 12));
        p.drawRoundedRect(box, 20, 20);
        p.setPen(QColor(0x94A3B8));
        p.setFont(font(20, QFont::DemiBold));
        p.drawText(box.adjusted(24, 14, -10, -50), Qt::AlignLeft | Qt::AlignTop, stats[i].label);
        p.setPen(QColor(0xF8FAFC));
        p.setFont(font(40, QFont::Bold));
        p.drawText(box.adjusted(24, 36, -10, -8), Qt::AlignLeft | Qt::AlignVCenter, stats[i].value);
    }
    art::LogoOptions lo;
    lo.eyeGlow = 0.6;
    lo.wordmark = true;
    lo.horizontal = true;
    lo.wordmarkColor = QColor(0xF8FAFC);
    art::paintLogo(&p, QRectF(930, 556, 240, 52), lo);
    p.setClipping(false);
    p.setPen(QPen(l.palette.glow, 3));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(1.5, 1.5, size.width() - 3, size.height() - 3), 35, 35);
    return img;
}

QImage Exporter::renderStoryCard(const SessionResult &r, const RankCardData &c, const QStringList &lines)
{
    const QSize size(1080, 1920);
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const League &l = Leagues::at(r.newLeague);
    QLinearGradient bg(0, 0, 0, size.height());
    bg.setColorAt(0, l.palette.dark.darker(220));
    bg.setColorAt(0.45, QColor(0x0B0B10));
    bg.setColorAt(1, QColor(0x14060A));
    p.fillRect(img.rect(), bg);
    QRadialGradient glow(QPointF(540, 520), 700);
    QColor g = l.palette.glow;
    g.setAlphaF(0.40);
    glow.setColorAt(0, g);
    glow.setColorAt(1, Qt::transparent);
    p.fillRect(img.rect(), glow);
    // brand stripe
    p.fillRect(QRectF(0, 0, size.width(), 14), QColor(0xE3283A));

    auto font = [](int px, QFont::Weight w) {
        QFont f;
        f.setFamilies({"Inter Display", "Inter", "Segoe UI", "DejaVu Sans"});
        f.setPixelSize(px);
        f.setWeight(w);
        return f;
    };
    art::AvatarSpec as;
    as.look = c.look;
    as.leagueIndex = r.newLeague;
    as.time = 1.0;
    as.mood = r.streak >= 7 ? 1 : 2;   // fired up on a streak, otherwise sweaty and proud
    art::paintAvatar(&p, QRectF(290, 120, 500, 500), as);

    p.setPen(QColor(0xF8FAFC));
    p.setFont(font(64, QFont::Black));
    p.drawText(QRectF(60, 650, 960, 80), Qt::AlignCenter, QFontMetrics(p.font()).elidedText(c.displayName, Qt::ElideRight, 940));
    p.setPen(QColor(0xE3283A));
    p.setFont(font(40, QFont::Bold));
    p.drawText(QRectF(60, 730, 960, 56), Qt::AlignCenter, QStringLiteral("WORKOUT COMPLETE"));
    p.setPen(QColor(0xFDE68A));
    p.setFont(font(190, QFont::Black));
    const QLocale loc;
    p.drawText(QRectF(0, 790, 1080, 230), Qt::AlignCenter, QStringLiteral("+%1 XP").arg(loc.toString(r.sessionXp + r.bonusXp)));

    // three stat tiles
    const qint64 secs = r.session.startedAt.secsTo(r.session.endedAt);
    const QStringList vals{secs < 60 ? QStringLiteral("<1") : QString::number(secs / 60), QString::number(r.session.sets.size()),
                           loc.toString(qRound64(r.session.totalVolumeKg))};
    const QStringList labs{QCoreApplication::translate("Exporter", "MINUTES"), QCoreApplication::translate("Exporter", "SETS"),
                           QCoreApplication::translate("Exporter", "KG MOVED")};
    for (int i = 0; i < 3; ++i) {
        const QRectF tile(60 + i * 330, 1060, 300, 200);
        QPainterPath tp;
        tp.addRoundedRect(tile, 32, 32);
        p.fillPath(tp, QColor(255, 255, 255, 18));
        p.setPen(QColor(0xF8FAFC));
        p.setFont(font(84, QFont::Black));
        p.drawText(tile.adjusted(0, 20, 0, -70), Qt::AlignCenter, vals[i]);
        p.setPen(QColor(0x94A3B8));
        p.setFont(font(30, QFont::Bold));
        p.drawText(tile.adjusted(0, 130, 0, -20), Qt::AlignCenter, labs[i]);
    }
    // exercises
    p.setFont(font(36, QFont::DemiBold));
    p.setPen(QColor(0xE2E8F0));
    for (int i = 0; i < qMin(5, int(lines.size())); ++i)
        p.drawText(QRectF(100, 1310 + i * 58, 880, 54), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(p.font()).elidedText(QStringLiteral("•  ") + lines[i], Qt::ElideRight, 880));
    // streak + league
    art::EmblemOptions eo;
    eo.phase = 0.25;
    art::paintEmblem(&p, QRectF(80, 1600, 190, 190), r.newLeague, eo);
    p.setPen(QColor(0xF8FAFC));
    p.setFont(font(52, QFont::Black));
    p.drawText(QRectF(300, 1615, 700, 70), Qt::AlignLeft | Qt::AlignVCenter, l.name());
    p.setPen(QColor(0xFB923C));
    p.setFont(font(40, QFont::Bold));
    p.drawText(QRectF(300, 1690, 700, 60), Qt::AlignLeft | Qt::AlignVCenter,
               QCoreApplication::translate("Exporter", "%1-day streak").arg(r.streak));
    art::LogoOptions lo;
    art::paintLogo(&p, QRectF(700, 1810, 320, 80), lo);
    p.end();
    return img;
}

bool Exporter::saveRankCard(const RankCardData &card, const QString &path, QString *error)
{
    if (!renderRankCard(card).save(path, "PNG")) {
        if (error) *error = QStringLiteral("could not write %1").arg(path);
        return false;
    }
    return true;
}

bool Exporter::exportCsv(const RankSnapshot &s, const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        if (error) *error = f.errorString();
        return false;
    }
    QTextStream out(&f);
    out << "date,start,mode,exercise,set,reps_or_seconds,weight_kg,form,score,session_xp\n";
    for (const WorkoutSession &w : s.sessions)
        for (const SetEntry &e : w.sets) {
            QString name = s.exById.value(e.exerciseId).name;
            name.replace('"', "\"\"");
            out << w.startedAt.date().toString(Qt::ISODate) << ',' << w.startedAt.time().toString("HH:mm") << ','
                << modeKey(w.mode) << ",\"" << name << "\"," << e.setIndex + 1 << ',' << e.reps << ','
                << e.weightKg << ',' << e.formScore << ',' << QString::number(e.score, 'f', 1) << ',' << w.xp << '\n';
        }
    return true;
}

bool Exporter::exportJson(const RankSnapshot &s, const QString &path, QString *error)
{
    QJsonArray arr;
    for (const WorkoutSession &w : s.sessions) {
        QJsonArray sets;
        for (const SetEntry &e : w.sets)
            sets.append(QJsonObject{{"exercise", s.exById.value(e.exerciseId).slug}, {"reps", e.reps},
                                    {"weightKg", e.weightKg}, {"form", e.formScore}, {"score", e.score}});
        arr.append(QJsonObject{{"uuid", w.uuid}, {"mode", modeKey(w.mode)}, {"startedAt", w.startedAt.toString(Qt::ISODate)},
                               {"endedAt", w.endedAt.toString(Qt::ISODate)}, {"xp", double(w.xp)},
                               {"volumeKg", w.totalVolumeKg}, {"sets", sets}});
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(QJsonObject{{"momentumWorkouts", 1}, {"sessions", arr}}).toJson());
    return true;
}

} // namespace mom
