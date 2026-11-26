// src/widgets/overlays.cpp
#include "overlays.h"
#include "trophyfx.h"
#include "artwidgets.h"
#include "avatar.h"
#include "emblem.h"
#include "leagues.h"
#include "theme.h"
#include "trophy.h"

#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QTimer>
#include <QRandomGenerator>
#include <QLocale>
#include <QtMath>

namespace mom {

namespace {
QFont heavy(int px, QFont::Weight w = QFont::Black)
{
    QFont f;
    f.setFamilies({"Segoe UI", "Inter", "Cantarell", "DejaVu Sans"});
    f.setPixelSize(px);
    f.setWeight(w);
    return f;
}
double clamp01(double v) { return qBound(0.0, v, 1.0); }
double easeOutBack(double x) { const double c1 = 1.70158, c3 = c1 + 1; return 1 + c3 * std::pow(x - 1, 3) + c1 * std::pow(x - 1, 2); }
double easeOutCubic(double x) { return 1 - std::pow(1 - x, 3); }
} // namespace

// ================================================================ RankUpOverlay

RankUpOverlay::RankUpOverlay(QWidget *parent) : QWidget(parent)
{
    hide();
    setFocusPolicy(Qt::StrongFocus);
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double dt) {
        if (!isVisible()) return;
        m_clock = t;
        m_particles.step(dt);
        update();
    });
}

void RankUpOverlay::play(int fromLeague, int toLeague, const AvatarLook &look)
{
    m_from = fromLeague;
    m_to = toLeague;
    m_look = look;
    m_burst = false;
    m_particles.clear();
    setGeometry(parentWidget()->rect());
    show();
    raise();
    setFocus();
    AnimClock::instance().requestFast(true);
    if (m_seq) m_seq->stop();
    m_seq = new QSequentialAnimationGroup(this);
    auto *fadeIn = new QPropertyAnimation(this, "fade");
    fadeIn->setDuration(Theme::instance().animMs(350));
    fadeIn->setStartValue(0.0);
    fadeIn->setEndValue(1.0);
    auto *main = new QPropertyAnimation(this, "t");
    main->setDuration(Theme::instance().animMs(3200));
    main->setStartValue(0.0);
    main->setEndValue(1.0);
    m_seq->addAnimation(fadeIn);
    m_seq->addAnimation(main);
    m_seq->start(QAbstractAnimation::DeleteWhenStopped);
    if (Theme::instance().reduceMotion()) { m_fade = 1; m_t = 1; }
    QTimer::singleShot(9000, this, [this] { if (isVisible() && m_t >= 1.0) close(); });
}

void RankUpOverlay::setT(double v)
{
    m_t = v;
    if (!m_burst && v > 0.42) {
        m_burst = true;
        const LeaguePalette &pal = Leagues::at(m_to).palette;
        const QPointF c(width() / 2.0, height() * 0.40);
        m_particles.burst(c, 140, {pal.glow, pal.accent, pal.light, Qt::white}, 620, 360, -90, 2, 420);
        m_particles.burst(c, 40, {pal.accent, Qt::white}, 300, 360, -90, 3, 120);
    }
    update();
}

void RankUpOverlay::close()
{
    auto *a = new QPropertyAnimation(this, "fade", this);
    a->setDuration(Theme::instance().animMs(300));
    a->setStartValue(m_fade);
    a->setEndValue(0.0);
    connect(a, &QPropertyAnimation::finished, this, [this] {
        hide();
        AnimClock::instance().requestFast(false);
        emit closed();
    });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void RankUpOverlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const League &L = Leagues::at(m_to);
    const LeaguePalette &pal = L.palette;
    p.setOpacity(m_fade);
    // scrim tinted by the new league
    QRadialGradient scrim(QPointF(width() / 2.0, height() * 0.42), qMax(width(), height()) * 0.8);
    QColor inner = pal.dark.darker(300);
    inner.setAlpha(235);
    scrim.setColorAt(0, inner);
    scrim.setColorAt(1, QColor(2, 4, 10, 245));
    p.fillRect(rect(), scrim);

    const QPointF c(width() / 2.0, height() * 0.40);
    const double S = qMin(width(), height());
    // rotating light rays
    const double rays = clamp01((m_t - 0.25) / 0.3);
    if (rays > 0) {
        p.save();
        p.translate(c);
        p.rotate(m_clock * 12);
        for (int i = 0; i < 18; ++i) {
            p.rotate(20);
            QPainterPath r;
            r.moveTo(0, 0);
            r.lineTo(-S * 0.035, -S * 0.75);
            r.lineTo(S * 0.035, -S * 0.75);
            r.closeSubpath();
            QLinearGradient g(QPointF(0, 0), QPointF(0, -S * 0.75));
            QColor a = pal.glow;
            a.setAlphaF(0.22 * rays);
            g.setColorAt(0, a);
            g.setColorAt(1, Qt::transparent);
            p.fillPath(r, g);
        }
        p.restore();
    }
    // emblem rises from below while flipping in
    const double rise = easeOutBack(clamp01((m_t - 0.08) / 0.40));
    const double size = S * 0.34 * (0.6 + 0.4 * rise);
    const QPointF ec(c.x(), c.y() + (1.0 - rise) * S * 0.45);
    art::EmblemOptions eo;
    eo.phase = std::fmod(m_clock / 3.0, 1.0);
    eo.spin = (1.0 - easeOutCubic(clamp01((m_t - 0.08) / 0.45))) * M_PI * 3.0;
    eo.bob = 1.0;
    p.setOpacity(m_fade * clamp01(m_t / 0.12));
    art::paintEmblem(&p, QRectF(ec.x() - size / 2, ec.y() - size / 2, size, size), m_to, eo);
    p.setOpacity(m_fade);
    m_particles.paint(&p);

    // text slam
    const double txt = clamp01((m_t - 0.48) / 0.16);
    if (txt > 0) {
        const double sc = 1.0 + 0.6 * (1.0 - easeOutBack(txt));
        p.save();
        p.translate(c.x(), c.y() + size * 0.62);
        p.scale(sc, sc);
        p.setOpacity(m_fade * txt);
        p.setFont(heavy(int(S * 0.035), QFont::Bold));
        p.setPen(QColor(0xE2E8F0));
        p.drawText(QRectF(-S, -S * 0.02, 2 * S, S * 0.05), Qt::AlignCenter, tr("RANK UP"));
        p.setFont(heavy(int(S * 0.085)));
        QLinearGradient tg(QPointF(0, S * 0.03), QPointF(0, S * 0.13));
        tg.setColorAt(0, pal.light.lighter(130));
        tg.setColorAt(1, pal.glow);
        p.setPen(QPen(QBrush(tg), 1));
        p.drawText(QRectF(-S, S * 0.03, 2 * S, S * 0.11), Qt::AlignCenter, L.name());
        p.setFont(heavy(int(S * 0.022), QFont::DemiBold));
        p.setPen(QColor(0x94A3B8));
        p.drawText(QRectF(-S, S * 0.15, 2 * S, S * 0.04), Qt::AlignCenter,
                   tr("from %1 · new threshold %2 XP").arg(Leagues::at(m_from).name()).arg(QLocale().toString(L.threshold)));
        p.restore();
    }
    // avatar celebrating at the side
    const double av = clamp01((m_t - 0.55) / 0.25);
    if (av > 0) {
        art::AvatarSpec as;
        as.look = art::evolveLook(m_look, m_to);
        as.leagueIndex = m_to;
        as.phase = std::fmod(m_clock / 4.0, 1.0);
        as.time = m_clock;
        as.celebrate = std::sin(av * M_PI * 0.5) * (0.8 + 0.2 * std::sin(m_clock * 3));
        const double h = S * 0.55;
        p.setOpacity(m_fade * av);
        art::paintAvatar(&p, QRectF(width() * 0.14 - h * 0.3, height() - h - S * 0.04 + (1 - av) * 60, h * 0.6, h), as);
        p.setOpacity(m_fade);
    }
    if (m_t >= 1.0) {
        p.setFont(heavy(Theme::instance().px(13), QFont::DemiBold));
        p.setPen(QColor(255, 255, 255, int(120 + 80 * std::sin(m_clock * 3))));
        p.drawText(rect().adjusted(0, 0, 0, -24), Qt::AlignHCenter | Qt::AlignBottom, 
#ifdef Q_OS_ANDROID
                   tr("Tap to continue")
#else
                   tr("Click or press any key to continue")
#endif
);
    }
}

void RankUpOverlay::mousePressEvent(QMouseEvent *) { if (m_t > 0.5) close(); }
void RankUpOverlay::keyPressEvent(QKeyEvent *) { if (m_t > 0.5) close(); }

// ================================================================ TrophyUnlockOverlay

TrophyUnlockOverlay::TrophyUnlockOverlay(QWidget *parent) : QWidget(parent)
{
    hide();
    setFocusPolicy(Qt::StrongFocus);
    m_button = new RippleButton(tr("Awesome!"), this);
    m_button->setProperty("kind", "primary");
    m_button->setMinimumWidth(180);
    connect(m_button, &QPushButton::clicked, this, &TrophyUnlockOverlay::next);
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double dt) {
        if (!isVisible()) return;
        m_clock = t;
        m_particles.step(dt);
        update();
    });
}

void TrophyUnlockOverlay::resizeEvent(QResizeEvent *)
{
    m_button->adjustSize();
    m_button->move(width() / 2 - m_button->width() / 2, int(height() * 0.5 + qMin(width(), height()) * 0.30));
}

void TrophyUnlockOverlay::showTrophies(const QStringList &keys)
{
    m_queue = keys;
    setGeometry(parentWidget()->rect());
    QWidget::show();
    raise();
    setFocus();
    AnimClock::instance().requestFast(true);
    next();
}

void TrophyUnlockOverlay::next()
{
    if (m_queue.isEmpty()) {
        hide();
        AnimClock::instance().requestFast(false);
        emit closed();
        return;
    }
    m_current = m_queue.takeFirst();
    m_button->setText(m_queue.isEmpty() ? tr("Awesome!") : tr("Next (%1 more)").arg(m_queue.size()));
    resizeEvent(nullptr);
    m_particles.confetti(QRectF(0, 0, width(), height() * 0.3), 160,
                         {tok().accent, QColor(0xF472B6), QColor(0x60A5FA), QColor(0x34D399), QColor(0xFDE68A), Qt::white});
    auto *a = new QPropertyAnimation(this, "appear", this);
    a->setDuration(Theme::instance().animMs(1300));
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    a->setEasingCurve(QEasingCurve::OutCubic);
    a->start(QAbstractAnimation::DeleteWhenStopped);
    if (Theme::instance().reduceMotion()) m_appear = 1.0;
}

void TrophyUnlockOverlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(2, 4, 10, int(225 * qMin(1.0, m_appear * 2))));
    const double S = qMin(width(), height());
    const QPointF c(width() / 2.0, height() * 0.40);
    QRadialGradient g(c, S * 0.36);
    QColor gc = tok().accent;
    gc.setAlphaF(0.25 + 0.08 * std::sin(m_clock * 2));
    g.setColorAt(0, gc);
    g.setColorAt(1, Qt::transparent);
    p.fillRect(rect(), g);
    // the trophy stays still: light floods in, a shockwave runs out, the trophy fades into view
    art::TrophyOptions o;
    o.phase = std::fmod(m_clock / 2.4, 1.0);
    o.still = true;
    const double ts = S * 0.42;
    const QRectF box(c.x() - ts / 2, c.y() - ts / 2, ts, ts);
    const art::TrophyFxStyle fx = art::trophyFxStyle(m_current);
    art::paintTrophyFxBack(&p, box, fx, m_clock, 1.0);
    art::paintTrophyUnlockBurst(&p, c, ts * 0.5, fx, m_appear * 1.4);
    p.setOpacity(qBound(0.0, m_appear * 1.6, 1.0));
    art::paintTrophyByKey(&p, box, m_current, o);
    p.setOpacity(1.0);
    art::paintTrophyFxFront(&p, box, fx, m_clock, 1.0);
    m_particles.paint(&p);
    p.setOpacity(qBound(0.0, (m_appear - 0.4) / 0.6, 1.0));
    p.setFont(heavy(int(S * 0.026), QFont::Bold));
    p.setPen(tok().accent);
    p.drawText(QRectF(0, c.y() + ts * 0.50, width(), S * 0.04), Qt::AlignCenter, tr("TROPHY UNLOCKED"));
    p.setFont(heavy(int(S * 0.055)));
    p.setPen(Qt::white);
    p.drawText(QRectF(0, c.y() + ts * 0.50 + S * 0.04, width(), S * 0.08), Qt::AlignCenter, trophyTitle(m_current));
    p.setFont(heavy(int(S * 0.022), QFont::Normal));
    p.setPen(QColor(0xCBD5E1));
    p.drawText(QRectF(0, c.y() + ts * 0.50 + S * 0.12, width(), S * 0.05), Qt::AlignCenter, trophyDescription(m_current));
}

void TrophyUnlockOverlay::mousePressEvent(QMouseEvent *) {}
void TrophyUnlockOverlay::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Return || e->key() == Qt::Key_Space) next();
}

// ================================================================ ScreensaverOverlay

ScreensaverOverlay::ScreensaverOverlay(QWidget *parent) : QWidget(parent)
{
    hide();
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::BlankCursor);
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double dt) {
        if (!isVisible()) return;
        m_t = t;
        m_spawn += dt;
        if (m_spawn > 0.25) {
            m_spawn = 0;
            m_particles.burst(QPointF(width() * QRandomGenerator::global()->generateDouble(), height() + 5), 1,
                              {tok().accent, QColor(0x93C5FD)}, 60, 30, -90, 0, -8);
        }
        m_particles.step(dt);
        update();
    });
}

void ScreensaverOverlay::showCard(const QImage &card)
{
    m_card = QPixmap::fromImage(card);
    m_particles.clear();
    m_shownAt = AnimClock::instance().now();
    setGeometry(parentWidget()->rect());
    show();
    raise();
    setFocus();
    grabKeyboard();
}

void ScreensaverOverlay::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(rect(), QColor(1, 3, 8));
    m_particles.paint(&p);
    if (m_card.isNull()) return;
    const double fade = qMin(1.0, (m_t - m_shownAt) / 1.2);
    const double w = qMin(width() * 0.7, m_card.width() * 1.0);
    const double h = w * m_card.height() / m_card.width();
    // slow Lissajous drift so nothing burns in
    const QPointF c(width() / 2.0 + std::sin(m_t * 0.11) * width() * 0.08, height() / 2.0 + std::sin(m_t * 0.07 + 1) * height() * 0.06);
    p.setOpacity(fade);
    p.drawPixmap(QRectF(c.x() - w / 2, c.y() - h / 2, w, h), m_card, m_card.rect());
    p.setOpacity(fade * 0.5);
    p.setPen(QColor(0x94A3B8));
    p.drawText(rect().adjusted(0, 0, 0, -20), Qt::AlignHCenter | Qt::AlignBottom, QTime::currentTime().toString("HH:mm"));
}

void ScreensaverOverlay::mousePressEvent(QMouseEvent *) { releaseKeyboard(); hide(); emit dismissed(); }
void ScreensaverOverlay::keyPressEvent(QKeyEvent *) { releaseKeyboard(); hide(); emit dismissed(); }
void ScreensaverOverlay::mouseMoveEvent(QMouseEvent *)
{
    if (AnimClock::instance().now() - m_shownAt > 1.0) { releaseKeyboard(); hide(); emit dismissed(); }
}

// ================================================================ Toast

Toast::Toast(QWidget *parent) : QWidget(parent)
{
    hide();
    setAttribute(Qt::WA_TransparentForMouseEvents);
}

void Toast::showMessage(const QString &text, int ms)
{
    m_text = text;
    QFontMetrics fm(font());
    const int w = qMin(parentWidget()->width() - 40, fm.horizontalAdvance(text) + 48);
    resize(w, 46);
    move(parentWidget()->width() / 2 - w / 2, parentWidget()->height() - 70);
    show();
    raise();
    auto *a = new QVariantAnimation(this);
    a->setDuration(ms);
    a->setKeyValueAt(0, 0.0);
    a->setKeyValueAt(0.08, 1.0);
    a->setKeyValueAt(0.9, 1.0);
    a->setKeyValueAt(1, 0.0);
    connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_k = v.toDouble();
        move(x(), parentWidget()->height() - 70 + int((1 - m_k) * 20));
        update();
    });
    connect(a, &QVariantAnimation::finished, this, &QWidget::hide);
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void Toast::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setOpacity(m_k);
    p.setPen(QPen(tok().borderStrong, 1));
    p.setBrush(tok().surface2);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 14, 14);
    p.setPen(tok().text);
    p.drawText(rect(), Qt::AlignCenter, m_text);
}

} // namespace mom
