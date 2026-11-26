// src/widgets/gauges.cpp
#include "gauges.h"
#include "leagues.h"
#include "theme.h"
#include "trophy.h"

#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QToolTip>
#include <QtMath>

namespace mom {

// ================================================================ XpBar

XpBar::XpBar(QWidget *parent) : QWidget(parent)
{
    setAccessibleName(tr("League progress"));
    setMinimumHeight(28);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double dt) {
        if (!isVisible()) return;
        m_t = t;
        m_particles.step(dt);
        if (!Theme::instance().reduceMotion()) update();
    });
}

void XpBar::setLeague(int index) { m_league = index; update(); }
void XpBar::setValueImmediate(double f) { m_value = qBound(0.0, f, 1.0); update(); }

void XpBar::setValue(double v)
{
    // values above 1 mean "wrapped into the next league": burst at the tip on every wrap
    const int before = int(std::floor(m_value)), after = int(std::floor(v));
    if (after > before && v > 0) {
        const QRectF track = QRectF(rect()).adjusted(2, height() * 0.35, -2, -height() * 0.15);
        m_particles.burst(QPointF(track.right() - 4, track.center().y()), 40,
                          {Leagues::at(m_league).palette.glow, tok().accent, Qt::white}, 280, 160, -90, 2, 300);
        emit leveledUp();
    }
    m_value = v;
    update();
}

void XpBar::animateTo(double fraction, int wraps, int ms)
{
    const double start = std::fmod(m_value, 1.0);
    m_value = start;
    auto *a = new QPropertyAnimation(this, "value", this);
    a->setDuration(Theme::instance().animMs(ms + 500 * wraps));
    a->setStartValue(start);
    a->setEndValue(fraction + wraps);
    a->setEasingCurve(QEasingCurve::OutCubic);
    connect(a, &QPropertyAnimation::finished, this, [this, fraction] { m_value = fraction; update(); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void XpBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const LeaguePalette &pal = Leagues::at(m_league).palette;
    const QRectF track = QRectF(rect()).adjusted(1, height() * 0.38, -1, -height() * 0.12);
    const double r = track.height() / 2;
    p.setPen(Qt::NoPen);
    p.setBrush(t.border);
    p.drawRoundedRect(track, r, r);
    const double f = std::fmod(m_value, 1.0) + (m_value >= 1.0 && std::fmod(m_value, 1.0) == 0.0 ? 1.0 : 0.0);
    if (f > 0.001) {
        QRectF fill = track;
        fill.setWidth(qMax(track.height(), track.width() * qMin(1.0, f)));
        QLinearGradient g(fill.topLeft(), fill.topRight());
        g.setColorAt(0, pal.dark.lighter(130));
        g.setColorAt(0.7, pal.base.lighter(120));
        g.setColorAt(1, pal.glow.lighter(120));
        p.setBrush(g);
        p.drawRoundedRect(fill, r, r);
        // moving shimmer
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(fill, r, r);
        p.setClipPath(clip);
        const double sx = fill.left() + std::fmod(m_t * 160.0, fill.width() + 120) - 60;
        QLinearGradient sh(QPointF(sx - 40, 0), QPointF(sx + 40, 0));
        sh.setColorAt(0, QColor(255, 255, 255, 0));
        sh.setColorAt(0.5, QColor(255, 255, 255, 90));
        sh.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(fill, sh);
        p.restore();
        // glowing tip
        QRadialGradient tip(QPointF(fill.right() - r, fill.center().y()), r * 3);
        QColor gc = pal.glow;
        gc.setAlphaF(0.55 + 0.25 * std::sin(m_t * 4));
        tip.setColorAt(0, gc);
        tip.setColorAt(1, Qt::transparent);
        p.setBrush(tip);
        p.drawEllipse(QPointF(fill.right() - r, fill.center().y()), r * 3, r * 3);
    }
    QFont fnt = font();
    fnt.setPixelSize(Theme::instance().px(11));
    fnt.setBold(true);
    p.setFont(fnt);
    p.setPen(t.textMuted);
    p.drawText(QRectF(0, 0, width(), height() * 0.36), Qt::AlignLeft | Qt::AlignVCenter, m_left);
    p.drawText(QRectF(0, 0, width(), height() * 0.36), Qt::AlignRight | Qt::AlignVCenter, m_right);
    m_particles.paint(&p);
}

// ================================================================ StreakRing

StreakRing::StreakRing(QWidget *parent) : QWidget(parent)
{
    setAccessibleName(tr("Streak"));
    setMinimumSize(130, 130);
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double dt) {
        if (!isVisible()) return;
        m_t = t;
        const double target = m_current % 7 == 0 && m_current > 0 ? 7.0 : double(m_current % 7);
        m_shown += (target - m_shown) * qMin(1.0, dt * 4.0);
        if (!Theme::instance().reduceMotion()) update();
    });
}

void StreakRing::setStreak(int current, int best, int tokens, bool today)
{
    setAccessibleDescription(tr("%1-day streak, best %2 days, %3 freeze token(s)").arg(current).arg(best).arg(tokens));
    m_current = current;
    m_best = best;
    m_tokens = tokens;
    m_today = today;
    setToolTip(tr("Streak: %1 days (best %2)\nFreeze tokens: %3 — a token covers a missed day automatically.\n"
                  "You earn one every 7-day milestone (max 3).").arg(current).arg(best).arg(tokens));
    if (Theme::instance().reduceMotion()) m_shown = current % 7;
    update();
}

void StreakRing::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const double side = qMin(width(), height() - 26);
    const QRectF ring(width() / 2.0 - side / 2 + 8, 8, side - 16, side - 16);
    const double w = side * 0.075;
    p.setPen(QPen(t.border, w, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(ring, 0, 360 * 16);
    const QColor hot = m_today ? QColor(0xF97316) : t.accent;
    QConicalGradient g(ring.center(), 90);
    g.setColorAt(0, QColor(0xFDE047));
    g.setColorAt(0.5, hot);
    g.setColorAt(1, QColor(0xDC2626));
    p.setPen(QPen(QBrush(g), w, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(ring, 90 * 16, -int(360 * 16 * (m_shown / 7.0)));
    // seven milestone ticks
    for (int i = 0; i < 7; ++i) {
        const double a = qDegreesToRadians(-90 + i * 360.0 / 7);
        const QPointF c = ring.center() + QPointF(std::cos(a), std::sin(a)) * (ring.width() / 2 + w * 0.9);
        p.setPen(Qt::NoPen);
        p.setBrush(i < int(m_shown + 0.01) ? hot : t.borderStrong);
        p.drawEllipse(c, 2.2, 2.2);
    }
    // flickering flame
    const double flick = 1.0 + 0.06 * std::sin(m_t * 9) + 0.04 * std::sin(m_t * 23);
    const QPointF fc = ring.center() + QPointF(0, -side * 0.12);
    p.save();
    p.translate(fc);
    p.scale(flick, 2.0 - flick);
    art::paintAchievementGlyph(&p, QPointF(0, 0), side * 0.34, AchievementIcon::Flame, m_current > 0 ? hot : t.textFaint);
    p.restore();
    QFont f = font();
    f.setPixelSize(int(side * 0.20));
    f.setWeight(QFont::Black);
    p.setFont(f);
    p.setPen(t.text);
    p.drawText(QRectF(ring.left(), ring.center().y(), ring.width(), side * 0.22), Qt::AlignCenter, QString::number(m_current));
    f.setPixelSize(Theme::instance().px(11));
    f.setWeight(QFont::Bold);
    p.setFont(f);
    p.setPen(t.textMuted);
    p.drawText(QRectF(ring.left(), ring.center().y() + side * 0.18, ring.width(), 16), Qt::AlignCenter, tr("DAY STREAK"));
    // freeze tokens as snowflake chips
    const double y = height() - 14;
    for (int i = 0; i < 3; ++i) {
        const QPointF c(width() / 2.0 + (i - 1) * 22, y);
        p.setPen(QPen(i < m_tokens ? QColor(0x7DD3FC) : t.borderStrong, 1.6, Qt::SolidLine, Qt::RoundCap));
        for (int k = 0; k < 3; ++k) {
            const double a = qDegreesToRadians(30.0 + k * 60);
            p.drawLine(c - QPointF(std::cos(a), std::sin(a)) * 6, c + QPointF(std::cos(a), std::sin(a)) * 6);
        }
    }
}

// ================================================================ HeatmapWidget

HeatmapWidget::HeatmapWidget(QWidget *parent) : QWidget(parent)
{
    setAccessibleName(tr("Training heatmap"));
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void HeatmapWidget::setData(const QMap<QDate, qint64> &d)
{
    m_data = d;
    m_max = 1;
    for (qint64 v : d) m_max = qMax(m_max, v);
    m_reveal = 0;
    auto *a = new QVariantAnimation(this);
    a->setDuration(Theme::instance().animMs(900));
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_reveal = v.toDouble(); update(); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
    if (Theme::instance().reduceMotion()) m_reveal = 1.0;
}

QRectF HeatmapWidget::cellRect(int week, int dow) const
{
    const double left = 30, top = 20;
    const double cw = (width() - left - 4) / 53.0;
    const double ch = (height() - top - 6) / 7.0;
    const double s = qMin(cw, ch);
    return QRectF(left + week * cw, top + dow * ch, s - 2.5, s - 2.5);
}

QDate HeatmapWidget::dateAt(const QPointF &pt) const
{
    const QDate today = QDate::currentDate();
    const QDate start = today.addDays(-(today.dayOfWeek() - 1) - 52 * 7);
    for (int w = 0; w < 53; ++w)
        for (int d = 0; d < 7; ++d)
            if (cellRect(w, d).adjusted(-1, -1, 1, 1).contains(pt)) {
                const QDate day = start.addDays(w * 7 + d);
                return day <= today ? day : QDate();
            }
    return {};
}

void HeatmapWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const QDate today = QDate::currentDate();
    const QDate start = today.addDays(-(today.dayOfWeek() - 1) - 52 * 7);
    QFont f = font();
    f.setPixelSize(Theme::instance().px(10));
    p.setFont(f);
    p.setPen(t.textFaint);
    const QStringList days{tr("Mon"), QString(), tr("Wed"), QString(), tr("Fri"), QString(), QString()};
    for (int d = 0; d < 7; ++d)
        p.drawText(QRectF(0, cellRect(0, d).top() - 2, 28, cellRect(0, d).height() + 4), Qt::AlignLeft | Qt::AlignVCenter, days[d]);
    int lastMonth = -1;
    for (int w = 0; w < 53; ++w) {
        const QDate wk = start.addDays(w * 7);
        if (wk.month() != lastMonth) {
            lastMonth = wk.month();
            p.setPen(t.textFaint);
            p.drawText(QPointF(cellRect(w, 0).left(), 13), QLocale().monthName(wk.month(), QLocale::ShortFormat));
        }
        for (int d = 0; d < 7; ++d) {
            const QDate day = wk.addDays(d);
            if (day > today) continue;
            const double reveal = qBound(0.0, m_reveal * 1.6 - (52 - w) / 53.0 * 0.6, 1.0);
            const qint64 v = m_data.value(day, 0);
            QColor c = t.surface2;
            if (v > 0) {
                const double k = 0.25 + 0.75 * std::sqrt(double(v) / m_max);
                c = t.accent;
                c.setAlphaF(k);
            }
            c.setAlphaF(c.alphaF() * reveal);
            QRectF r = cellRect(w, d);
            p.setPen(day == m_hover ? QPen(t.text, 1.5) : Qt::NoPen);
            p.setBrush(c);
            p.drawRoundedRect(r, 2.5, 2.5);
            if (day == today) {
                p.setPen(QPen(t.accent, 1.2));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(r.adjusted(-1.5, -1.5, 1.5, 1.5), 3, 3);
            }
        }
    }
}

void HeatmapWidget::mouseMoveEvent(QMouseEvent *e)
{
    const QDate d = dateAt(e->position());
    if (d != m_hover) {
        m_hover = d;
        update();
        if (d.isValid())
            QToolTip::showText(e->globalPosition().toPoint(),
                               tr("%1 — %2 XP").arg(QLocale().toString(d, QLocale::LongFormat)).arg(m_data.value(d, 0)), this);
        else
            QToolTip::hideText();
    }
}

void HeatmapWidget::leaveEvent(QEvent *)
{
    m_hover = QDate();
    update();
}

// ================================================================ RestTimerRing

RestTimerRing::RestTimerRing(QWidget *parent) : QWidget(parent)
{
    setAccessibleName(tr("Rest timer"));
    setMinimumSize(150, 150);
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double) {
        m_now = t;
        if (!m_running) return;
        const int left = remaining();
        if (left != m_lastSecond) {
            m_lastSecond = left;
            emit countdownTick(left);
        }
        if (t >= m_endAt) {
            m_running = false;
            emit finished();
        }
        update();
    });
}

void RestTimerRing::start(int seconds)
{
    m_total = qMax(1, seconds);
    m_now = AnimClock::instance().now();
    m_endAt = m_now + m_total;
    m_running = true;
    m_lastSecond = -1;
    update();
}

void RestTimerRing::addSeconds(int s)
{
    if (!m_running) return;
    m_endAt += s;
    m_total += s;
    update();
}

void RestTimerRing::stop()
{
    m_running = false;
    update();
}

int RestTimerRing::remaining() const { return m_running ? qMax(0, int(std::ceil(m_endAt - m_now))) : 0; }

void RestTimerRing::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const double side = qMin(width(), height());
    const QRectF ring(width() / 2.0 - side / 2 + 10, height() / 2.0 - side / 2 + 10, side - 20, side - 20);
    const double w = side * 0.06;
    const double frac = m_running ? qBound(0.0, (m_endAt - m_now) / m_total, 1.0) : 0.0;
    const int left = remaining();
    const bool urgent = m_running && left <= 3;
    const double pulse = urgent ? 1.0 + 0.04 * std::sin(m_now * 18) : 1.0;
    p.translate(ring.center());
    p.scale(pulse, pulse);
    p.translate(-ring.center());
    p.setPen(QPen(t.border, w));
    p.drawEllipse(ring);
    QConicalGradient g(ring.center(), 90);
    g.setColorAt(0, urgent ? t.danger : t.info);
    g.setColorAt(1, urgent ? QColor(0xF97316) : t.accent);
    p.setPen(QPen(QBrush(g), w, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(ring, 90 * 16, int(360 * 16 * frac));
    // orbiting dot at the arc head
    const double a = qDegreesToRadians(90.0 + 360.0 * frac);
    const QPointF head = ring.center() + QPointF(std::cos(a), -std::sin(a)) * (ring.width() / 2);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::white);
    if (m_running) p.drawEllipse(head, w * 0.55, w * 0.55);
    QFont f = font();
    f.setPixelSize(int(side * 0.24));
    f.setWeight(QFont::Black);
    p.setFont(f);
    p.setPen(urgent ? t.danger : t.text);
    p.drawText(ring, Qt::AlignCenter, m_running ? QStringLiteral("%1:%2").arg(left / 60).arg(left % 60, 2, 10, QChar('0'))
                                                : tr("GO"));
    f.setPixelSize(Theme::instance().px(11));
    f.setWeight(QFont::Bold);
    p.setFont(f);
    p.setPen(t.textMuted);
    p.drawText(ring.adjusted(0, side * 0.32, 0, 0), Qt::AlignCenter, m_running ? tr("REST") : tr("NEXT SET"));
}

// ================================================================ LineChart

LineChart::LineChart(QWidget *parent) : QWidget(parent) { setMinimumHeight(180); }

void LineChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const QRectF area = QRectF(rect()).adjusted(44, 14, -12, -28);
    double minX = 1e18, maxX = -1e18;
    for (const Series &s : m_series)
        for (const QPointF &q : s.points) { minX = qMin(minX, q.x()); maxX = qMax(maxX, q.x()); }
    if (minX > maxX) {
        p.setPen(t.textFaint);
        p.drawText(rect(), Qt::AlignCenter, tr("Log a measurement to see your trend."));
        return;
    }
    if (maxX - minX < 1) { minX -= 3; maxX += 3; }
    p.setPen(QPen(t.border, 1));
    for (int i = 0; i <= 4; ++i) {
        const double y = area.top() + area.height() * i / 4;
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
    }
    QFont f = font();
    f.setPixelSize(Theme::instance().px(10));
    p.setFont(f);
    p.setPen(t.textFaint);
    p.drawText(QRectF(area.left(), area.bottom() + 6, 120, 16), Qt::AlignLeft,
               QLocale().toString(QDate::fromJulianDay(qint64(minX)), QLocale::ShortFormat));
    p.drawText(QRectF(area.right() - 120, area.bottom() + 6, 120, 16), Qt::AlignRight,
               QLocale().toString(QDate::fromJulianDay(qint64(maxX)), QLocale::ShortFormat));
    int legendX = int(area.left());
    for (const Series &s : m_series) {
        if (s.points.isEmpty()) continue;
        double lo = 1e18, hi = -1e18;
        for (const QPointF &q : s.points) { lo = qMin(lo, q.y()); hi = qMax(hi, q.y()); }
        if (hi - lo < 1e-6) { lo -= 1; hi += 1; }
        const double pad = (hi - lo) * 0.15;
        lo -= pad; hi += pad;
        QPainterPath path, fill;
        for (int i = 0; i < s.points.size(); ++i) {
            const QPointF q = s.points[i];
            const QPointF sp(area.left() + (q.x() - minX) / (maxX - minX) * area.width(),
                             area.bottom() - (q.y() - lo) / (hi - lo) * area.height());
            if (i == 0) { path.moveTo(sp); fill.moveTo(sp.x(), area.bottom()); fill.lineTo(sp); }
            else { path.lineTo(sp); fill.lineTo(sp); }
            if (i == s.points.size() - 1) fill.lineTo(sp.x(), area.bottom());
        }
        QLinearGradient g(area.topLeft(), area.bottomLeft());
        QColor c = s.color;
        c.setAlphaF(0.22);
        g.setColorAt(0, c);
        g.setColorAt(1, Qt::transparent);
        p.fillPath(fill, g);
        p.setPen(QPen(s.color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        p.setBrush(s.color);
        p.setPen(Qt::NoPen);
        p.drawEllipse(path.currentPosition(), 3.5, 3.5);
        p.setPen(s.color);
        const QString label = QStringLiteral("● %1  %2").arg(s.name).arg(s.points.last().y(), 0, 'f', 1);
        p.drawText(QPointF(legendX, 10), label);
        legendX += QFontMetrics(f).horizontalAdvance(label) + 18;
    }
}

// ================================================================ StreakCalendar

StreakCalendar::StreakCalendar(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(280, 300);
    setAccessibleName(tr("Streak calendar"));
    showMonth(QDate::currentDate());
}

void StreakCalendar::setDays(const QSet<QDate> &trained, const QSet<QDate> &frozen)
{
    m_trained = trained;
    m_frozen = frozen;
    update();
}

void StreakCalendar::showMonth(const QDate &d)
{
    m_month = QDate(d.year(), d.month(), 1);
    int trained = 0, frozen = 0;
    for (QDate x = m_month; x.month() == m_month.month(); x = x.addDays(1)) {
        trained += m_trained.contains(x);
        frozen += m_frozen.contains(x);
    }
    setAccessibleDescription(tr("%1: %2 training days, %3 covered by a freeze").arg(QLocale().toString(m_month, QStringLiteral("MMMM yyyy"))).arg(trained).arg(frozen));
    update();
}

void StreakCalendar::mousePressEvent(QMouseEvent *e)
{
    if (e->position().y() > 44) return;
    if (e->position().x() < 48) showMonth(m_month.addMonths(-1));
    else if (e->position().x() > width() - 48 && m_month.addMonths(1) <= QDate::currentDate()) showMonth(m_month.addMonths(1));
}

void StreakCalendar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    QFont f = font();
    f.setPixelSize(Theme::instance().px(15));
    f.setBold(true);
    p.setFont(f);
    p.setPen(t.text);
    p.drawText(QRectF(0, 0, width(), 40), Qt::AlignCenter, QLocale().toString(m_month, QStringLiteral("MMMM yyyy")));
    p.setPen(t.textMuted);
    p.drawText(QRectF(8, 0, 40, 40), Qt::AlignCenter, QStringLiteral("‹"));
    if (m_month.addMonths(1) <= QDate::currentDate()) p.drawText(QRectF(width() - 48, 0, 40, 40), Qt::AlignCenter, QStringLiteral("›"));
    const double cw = width() / 7.0, top = 72, ch = qMin(cw, (height() - top - 30) / 6.0);
    f.setPixelSize(Theme::instance().px(11));
    p.setFont(f);
    const QLocale loc;
    for (int i = 0; i < 7; ++i)
        p.drawText(QRectF(i * cw, 44, cw, 22), Qt::AlignCenter, loc.dayName(i + 1, QLocale::NarrowFormat));
    const int offset = m_month.dayOfWeek() - 1;
    const QDate today = QDate::currentDate();
    f.setBold(false);
    f.setPixelSize(Theme::instance().px(13));
    p.setFont(f);
    for (QDate d = m_month; d.month() == m_month.month(); d = d.addDays(1)) {
        const int idx = offset + d.day() - 1;
        const QRectF cell(idx % 7 * cw, top + idx / 7 * ch, cw, ch);
        const QPointF c = cell.center();
        const double r = qMin(cw, ch) * 0.40;
        const bool trained = m_trained.contains(d), frozen = m_frozen.contains(d);
        p.setPen(Qt::NoPen);
        if (trained) {
            p.setBrush(t.accent);
            p.drawEllipse(c, r, r);
            // tiny flame
            QPainterPath fl;
            fl.moveTo(c.x(), c.y() - r * 0.95);
            fl.quadTo(c.x() + r * 0.45, c.y() - r * 0.5, c.x() + r * 0.15, c.y() - r * 0.25);
            fl.quadTo(c.x(), c.y() - r * 0.4, c.x() - r * 0.15, c.y() - r * 0.25);
            fl.quadTo(c.x() - r * 0.45, c.y() - r * 0.5, c.x(), c.y() - r * 0.95);
            p.setBrush(QColor(0xFDE68A));
            p.drawPath(fl);
        } else if (frozen) {
            p.setBrush(QColor(0x38BDF8));
            p.drawEllipse(c, r, r);
            p.setPen(QPen(Qt::white, 1.6));
            for (int k = 0; k < 3; ++k) {   // snowflake
                const double a = k * M_PI / 3;
                p.drawLine(c + QPointF(std::cos(a), std::sin(a)) * r * 0.55, c - QPointF(std::cos(a), std::sin(a)) * r * 0.55);
            }
        }
        if (d == today) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(t.text, 2));
            p.drawEllipse(c, r + 3, r + 3);
        }
        p.setPen(trained || frozen ? QColor(Qt::white) : (d > today ? t.textFaint : t.textMuted));
        p.drawText(cell.translated(0, trained || frozen ? r * 0.35 : 0), Qt::AlignCenter, QString::number(d.day()));
    }
    // legend
    f.setPixelSize(Theme::instance().px(11));
    p.setFont(f);
    p.setPen(t.textMuted);
    p.drawText(QRectF(0, height() - 24, width(), 22), Qt::AlignCenter, tr("● trained   ● freeze token used   ○ today"));
}

} // namespace mom
