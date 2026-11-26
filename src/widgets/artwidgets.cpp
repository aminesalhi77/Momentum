// src/widgets/artwidgets.cpp
#include "artwidgets.h"
#include "trophyfx.h"
#include "achievements.h"
#include "emblem.h"
#include "leagues.h"
#include "logo.h"
#include "theme.h"
#include "trophy.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QRandomGenerator>
#include <QSequentialAnimationGroup>
#include <QtMath>
#include <QLocale>
#include <QTimer>

namespace mom {

QString trophyTitle(const QString &key)
{
    if (key.startsWith(QLatin1String("league:")))
        for (const League &l : Leagues::all())
            if (QStringLiteral("league:") + l.key() == key) return QObject::tr("%1 Trophy").arg(l.name());
    if (const AchievementDef *a = Achievements::find(key.mid(4))) return a->title;
    return key;
}

QString trophyDescription(const QString &key)
{
    if (key.startsWith(QLatin1String("league:")))
        for (const League &l : Leagues::all())
            if (QStringLiteral("league:") + l.key() == key)
                return QObject::tr("Reach %1 (%2 rank XP).").arg(l.name()).arg(QLocale().toString(l.threshold));
    if (const AchievementDef *a = Achievements::find(key.mid(4)))
        return a->description + QObject::tr("  +%1 XP").arg(a->xpBonus);
    return {};
}

// ================================================================ LogoWidget

LogoWidget::LogoWidget(QWidget *parent) : QWidget(parent)
{
    setToolTip(tr("Momentum"));
    setAccessibleName(tr("Momentum logo"));
    setCursor(Qt::PointingHandCursor);
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double) {
        if (!isVisible() || Theme::instance().reduceMotion()) return;
        m_t = t;
        update();
    });
    m_jawAnim.setDuration(260);
    m_jawAnim.setEasingCurve(QEasingCurve::OutBack);
    connect(&m_jawAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_jaw = v.toDouble(); update(); });
    m_flareAnim.setDuration(900);
    m_flareAnim.setKeyValueAt(0, 0.0);
    m_flareAnim.setKeyValueAt(0.25, 1.0);
    m_flareAnim.setKeyValueAt(1, 0.0);
    connect(&m_flareAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_flare = v.toDouble(); update(); });
}

QSize LogoWidget::sizeHint() const
{
    const QSizeF a = art::logoAspect(m_wordmark, m_horizontal);
    return QSize(200, int(200 * a.height() / a.width()));
}

void LogoWidget::roar()
{
    m_flareAnim.stop();
    m_flareAnim.start();
    m_jawAnim.stop();
    m_jawAnim.setStartValue(m_jaw);
    m_jawAnim.setEndValue(1.0);
    m_jawAnim.start();
    QTimer::singleShot(500, this, [this] {
        if (underMouse()) return;
        m_jawAnim.stop();
        m_jawAnim.setStartValue(m_jaw);
        m_jawAnim.setEndValue(0.0);
        m_jawAnim.start();
    });
}

void LogoWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    art::LogoOptions o;
    o.wordmark = m_wordmark;
    o.horizontal = m_horizontal;
    // embers breathe and flicker, flare when the skull roars
    o.eyeGlow = 0.85 + 0.12 * std::sin(m_t * 2.1) + 0.06 * std::sin(m_t * 13.7) + 0.9 * m_flare;
    o.jawOpen = m_jaw * 0.8;
    o.wordmarkColor = tok().text;
    if (Theme::instance().mode() == Theme::Mode::HighContrast) {
        o.monochrome = true;
        o.monoColor = Qt::white;
        o.monoCutout = Qt::black;
    }
    if (m_icon) art::paintLogoIcon(&p, QRectF(rect()), o);
    else art::paintLogo(&p, QRectF(rect()), o);
}

void LogoWidget::enterEvent(QEnterEvent *)
{
    m_jawAnim.stop();
    m_jawAnim.setStartValue(m_jaw);
    m_jawAnim.setEndValue(0.55);
    m_jawAnim.start();
}

void LogoWidget::leaveEvent(QEvent *)
{
    m_jawAnim.stop();
    m_jawAnim.setStartValue(m_jaw);
    m_jawAnim.setEndValue(0.0);
    m_jawAnim.start();
}

void LogoWidget::mousePressEvent(QMouseEvent *) { roar(); }

// ================================================================ EmblemWidget

EmblemWidget::EmblemWidget(QWidget *parent) : QWidget(parent)
{
    setCursor(Qt::PointingHandCursor);
    m_hoverAnim.setDuration(220);
    connect(&m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_hover = v.toDouble(); update(); });
    setAnimated(true);
    setLeague(0);
}

void EmblemWidget::setAnimated(bool a)
{
    m_animated = a;
    if (a && !m_tick) {
        AnimClock::instance().subscribe(this);
        m_tick = connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double) {
            if (!m_animated || !isVisible() || Theme::instance().reduceMotion()) return;
            m_t = t;
            update();
        });
    }
}

void EmblemWidget::setLeague(int index)
{
    m_league = qBound(0, index, Leagues::kCount - 1);
    const League &l = Leagues::at(m_league);
    setToolTip(m_locked ? tr("%1 — locked (%2 XP)").arg(l.name()).arg(QLocale().toString(l.threshold))
                        : tr("%1 — from %2 rank XP").arg(l.name()).arg(QLocale().toString(l.threshold)));
    setAccessibleName(tr("%1 emblem").arg(l.name()));
    setAccessibleDescription(toolTip());
    update();
}

void EmblemWidget::playRankUp()
{
    auto *a = new QPropertyAnimation(this, "spin", this);
    a->setDuration(Theme::instance().animMs(1400));
    a->setStartValue(-M_PI * 3.5);
    a->setEndValue(0.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void EmblemWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    art::EmblemOptions o;
    o.phase = std::fmod(m_t / 3.2, 1.0);
    o.locked = m_locked;
    o.showNumeral = m_numeral;
    o.bob = 1.0;
    // hover: gentle 3D tilt oscillation; otherwise any running spin animation
    o.spin = m_spin + m_hover * 0.45 * std::sin(m_t * 3.0);
    const double grow = 1.0 + 0.05 * m_hover;
    const QSizeF s = QSizeF(size()) * grow;
    art::paintEmblem(&p, QRectF(QPointF(width() / 2.0 - s.width() / 2, height() / 2.0 - s.height() / 2), s), m_league, o);
}

void EmblemWidget::enterEvent(QEnterEvent *)
{
    m_hoverAnim.stop();
    m_hoverAnim.setStartValue(m_hover);
    m_hoverAnim.setEndValue(1.0);
    m_hoverAnim.start();
}

void EmblemWidget::leaveEvent(QEvent *)
{
    m_hoverAnim.stop();
    m_hoverAnim.setStartValue(m_hover);
    m_hoverAnim.setEndValue(0.0);
    m_hoverAnim.start();
}

void EmblemWidget::mousePressEvent(QMouseEvent *)
{
    auto *a = new QPropertyAnimation(this, "spin", this);
    a->setDuration(Theme::instance().animMs(900));
    a->setStartValue(m_spin);
    a->setEndValue(m_spin + 2 * M_PI);
    a->setEasingCurve(QEasingCurve::OutBack);
    connect(a, &QPropertyAnimation::finished, this, [this] { m_spin = 0; });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

// ================================================================ AvatarWidget

AvatarWidget::AvatarWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(120, 200);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Your avatar — it grows with your rank. Click to flex."));
    setAccessibleName(tr("Avatar"));
    setAccessibleDescription(toolTip());
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double) {
        if (!isVisible()) return;
        m_t = t;
        if (!Theme::instance().reduceMotion()) update();
    });
}

void AvatarWidget::setLook(const AvatarLook &look, int leagueIndex)
{
    const int oldPose = m_spec.poseOverride >= 0 ? m_spec.poseOverride : m_spec.look.poseId;
    m_spec.look = look;
    m_spec.leagueIndex = leagueIndex;
    if (m_spec.poseOverride < 0 && oldPose != look.poseId && isVisible()) {
        m_from = oldPose;
        blendTo(look.poseId);
    }
    m_shown = look.poseId;
    update();
}

void AvatarWidget::blendTo(int pose, int ms)
{
    Q_UNUSED(pose);
    auto *a = new QPropertyAnimation(this, "poseBlend", this);
    a->setDuration(Theme::instance().animMs(ms));
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::InOutCubic);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void AvatarWidget::setPose(int poseId)
{
    m_from = m_spec.poseOverride >= 0 ? m_spec.poseOverride : m_spec.look.poseId;
    m_spec.look.poseId = poseId;
    m_spec.poseOverride = -1;
    blendTo(poseId);
}

void AvatarWidget::previewPose(int poseId)
{
    m_from = m_spec.poseOverride >= 0 ? m_spec.poseOverride : m_spec.look.poseId;
    m_spec.poseOverride = poseId;
    blendTo(poseId);
}

void AvatarWidget::playCelebrate()
{
    auto *group = new QSequentialAnimationGroup(this);
    auto *up = new QPropertyAnimation(this, "celebrate");
    up->setDuration(Theme::instance().animMs(450));
    up->setStartValue(0.0);
    up->setEndValue(1.0);
    up->setEasingCurve(QEasingCurve::OutBack);
    auto *down = new QPropertyAnimation(this, "celebrate");
    down->setDuration(Theme::instance().animMs(900));
    down->setStartValue(1.0);
    down->setEndValue(0.0);
    down->setEasingCurve(QEasingCurve::InOutSine);
    group->addAnimation(up);
    group->addPause(Theme::instance().animMs(1300));
    group->addAnimation(down);
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

void AvatarWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    art::AvatarSpec s = m_spec;
    s.phase = std::fmod(m_t / 4.0, 1.0);
    s.time = m_t;
    s.aura = m_aura;
    s.celebrate = m_celebrate;
    s.poseFrom = m_blend < 1.0 ? m_from : -1;
    s.poseBlend = m_blend;
    art::paintAvatar(&p, QRectF(rect()), s);
}

void AvatarWidget::mousePressEvent(QMouseEvent *)
{
    if (!m_interactive) return;
    // quick emote: hit the best unlocked flex for a moment, then return
    const int base = m_spec.poseOverride >= 0 ? m_spec.poseOverride : m_spec.look.poseId;
    const int flex = qMax(3, qMin(4, art::maxPoseForLeague(m_spec.leagueIndex)));
    const int target = (art::maxPoseForLeague(m_spec.leagueIndex) >= 3) ? flex : 2;
    m_from = base;
    m_spec.poseOverride = target;
    blendTo(target, 420);
    QTimer::singleShot(Theme::instance().animMs(1600) + 1, this, [this, base] {
        m_from = m_spec.poseOverride;
        m_spec.poseOverride = base == m_spec.look.poseId ? -1 : base;
        blendTo(base, 600);
    });
}

// ================================================================ TrophyWidget

TrophyWidget::TrophyWidget(const QString &key, QWidget *parent) : QWidget(parent), m_key(key)
{
    m_title = trophyTitle(key);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setMinimumSize(130, 170);
    setAccessibleName(m_title);
    m_hoverAnim.setDuration(240);
    m_hoverAnim.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_hover = v.toDouble(); update(); });
    setUnlocked(false);
}

void TrophyWidget::setUnlocked(bool on, const QDateTime &when)
{
    m_unlocked = on;
    if (on) ensureTicking(true);
    m_cache = QPixmap();
    setToolTip(QStringLiteral("<b>%1</b><br>%2%3")
                   .arg(m_title.toHtmlEscaped(), trophyDescription(m_key).toHtmlEscaped(),
                        on && when.isValid() ? tr("<br><i>Unlocked %1</i>").arg(QLocale().toString(when.date(), QLocale::ShortFormat))
                                             : on ? QString() : tr("<br><i>Locked</i>")));
    update();
}

void TrophyWidget::ensureTicking(bool on)
{
    if (on == m_ticking) return;
    m_ticking = on;
    if (on) {
        AnimClock::instance().subscribe(this);
        m_tick = connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double dt) {
            m_t = t;
            m_phase = std::fmod(m_phase + dt / 2.6, 1.0);
            if (m_shimmer >= 0) {
                m_shimmer += dt / 1.1;
                if (m_shimmer >= 0.4) m_shimmer = -1;
            }
            m_particles.step(dt);
            // unlocked trophies keep their light alive while they are on screen
            if (!visibleRegion().isEmpty()) update();
            const bool idle = (!m_unlocked || Theme::instance().reduceMotion()) && m_hover < 0.01 && m_shimmer < 0
                              && !m_particles.active() && m_appear >= 1.0 && !m_new;
            if (idle) QTimer::singleShot(0, this, [this] { ensureTicking(false); });
        });
    } else {
        disconnect(m_tick);
        AnimClock::instance().unsubscribe(this);
        m_phase = 0.6;
        update();
    }
}

void TrophyWidget::shimmer()
{
    if (!m_unlocked || Theme::instance().reduceMotion()) return;
    m_shimmer = 0.0;
    ensureTicking(true);
}

void TrophyWidget::playUnlock()
{
    m_unlocked = true;
    m_new = true;
    m_cache = QPixmap();
    auto *a = new QPropertyAnimation(this, "appear", this);
    a->setDuration(Theme::instance().animMs(1200));
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);   // a fade with a light burst, no drop or bounce
    a->start(QAbstractAnimation::DeleteWhenStopped);
    const QRectF art = QRectF(rect()).adjusted(8, 4, -8, -36);
    m_particles.burst(art.center(), 46, {tok().accent, QColor(0xFDE68A), Qt::white, QColor(0xF472B6)}, 300, 360, -90, 2, 260);
    ensureTicking(true);
    setUnlocked(true, QDateTime::currentDateTime());
}

void TrophyWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const QRectF tile = QRectF(rect()).adjusted(2, 2, -2, -2);
    QColor bg = t.surface;
    bg.setAlphaF(0.55 + 0.35 * m_hover);
    p.setPen(QPen(m_hover > 0.01 || hasFocus() ? t.accent : t.border, hasFocus() ? 2 : 1));
    p.setBrush(bg);
    p.drawRoundedRect(tile, 18, 18);

    const QRectF art = tile.adjusted(8, 6, -8, -36);
    const double side = qMin(art.width(), art.height());
    const QRectF sq(art.center().x() - side / 2, art.center().y() - side / 2, side, side);
    // The trophy itself never moves: light, glow and particles around it do (trophyfx.h).
    const art::TrophyFxStyle fx = art::trophyFxStyle(m_key);
    const bool motion = !Theme::instance().reduceMotion();
    const double fxT = motion ? m_t : 1.0;
    const double intensity = qMax(m_hover, m_new ? 0.6 : 0.0);
    if (m_unlocked) {
        p.save();
        p.setClipRect(tile.adjusted(1, 1, -1, -1));
        art::paintTrophyFxBack(&p, sq, fx, fxT, intensity);
        p.restore();
    }
    const QSize want = art.size().toSize() * devicePixelRatioF();
    if (m_cache.isNull() || m_cacheSize != want) {
        m_cacheSize = want;
        art::TrophyOptions o;
        o.locked = !m_unlocked;
        o.still = true;
        o.phase = 0.6;
        m_cache = art::trophyPixmap(m_key, int(side), o, devicePixelRatioF());
    }
    p.setOpacity(qBound(0.0, m_appear, 1.0));
    p.drawPixmap(sq.topLeft(), m_cache);
    p.setOpacity(1.0);
    if (m_unlocked && motion) {
        p.save();
        p.setClipRect(tile.adjusted(1, 1, -1, -1));
        art::paintTrophyFxFront(&p, sq, fx, fxT, intensity);
        if (m_appear < 1.0) art::paintTrophyUnlockBurst(&p, sq.center(), side * 0.5, fx, m_appear * 1.4);
        p.restore();
    } else if (!m_unlocked) {
        art::paintTrophyProgressRing(&p, sq.adjusted(side * 0.08, side * 0.08, -side * 0.08, -side * 0.08), m_progress, tok().accent);
    }
    m_particles.paint(&p);

    p.setPen(m_unlocked ? t.text : t.textFaint);
    QFont f = font();
    f.setPixelSize(Theme::instance().px(12));
    f.setBold(true);
    p.setFont(f);
    p.drawText(tile.adjusted(8, tile.height() - 34, -8, -6), Qt::AlignCenter | Qt::TextWordWrap,
               QFontMetrics(f).elidedText(m_title, Qt::ElideRight, int(tile.width() - 16)));
    if (m_new) {
        const double pulse = 0.75 + 0.25 * std::sin(m_t * 5);
        QRectF badge(tile.right() - 46, tile.top() + 8, 38, 18);
        QColor c = t.accent;
        c.setAlphaF(pulse);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(badge, 9, 9);
        p.setPen(t.accentText);
        f.setPixelSize(10);
        p.setFont(f);
        p.drawText(badge, Qt::AlignCenter, tr("NEW"));
    }
}

void TrophyWidget::enterEvent(QEnterEvent *)
{
    m_new = false;
    ensureTicking(true);
    m_hoverAnim.stop();
    m_hoverAnim.setStartValue(m_hover);
    m_hoverAnim.setEndValue(1.0);
    m_hoverAnim.start();
}

void TrophyWidget::leaveEvent(QEvent *)
{
    m_hoverAnim.stop();
    m_hoverAnim.setStartValue(m_hover);
    m_hoverAnim.setEndValue(0.0);
    m_hoverAnim.start();
}

void TrophyWidget::mousePressEvent(QMouseEvent *) { emit clicked(m_key); }

void TrophyWidget::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Space) emit clicked(m_key);
    else QWidget::keyPressEvent(e);
}

} // namespace mom
