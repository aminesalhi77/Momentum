// src/services/exporter.cpp
#include "exporter.h"
#include "avatar.h"
#include "emblem.h"
#include "leagues.h"
#include "logo.h"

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
