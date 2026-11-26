// src/widgets/fx.cpp
#include "fx.h"
#include <QLayout>
#include <QFormLayout>
#include <QLabel>
#include <QAbstractButton>
#include <QComboBox>
#include <QLineEdit>
#include <QScrollArea>
#include "emblem.h"
#include "theme.h"

#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QRandomGenerator>
#include <QStyleOption>
#include <QtMath>

namespace mom {

// ================================================================ AnimClock

AnimClock &AnimClock::instance()
{
    static AnimClock c;
    return c;
}

AnimClock::AnimClock()
{
    m_elapsed.start();
    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        const double t = now();
        const double dt = qMin(0.1, t - m_last);
        m_last = t;
        emit tick(t, dt);
    });
}

void AnimClock::subscribe(QWidget *w)
{
    m_subs.insert(w);
    connect(w, &QObject::destroyed, this, [this, w] { unsubscribe(w); });
    if (!m_timer.isActive()) {
        m_last = now();
        m_timer.start();
    }
}

void AnimClock::unsubscribe(QWidget *w)
{
    m_subs.remove(w);
    if (m_subs.isEmpty()) m_timer.stop();
}

void AnimClock::requestFast(bool on)
{
    m_fast = qMax(0, m_fast + (on ? 1 : -1));
    m_timer.setInterval(m_fast > 0 ? 16 : 33);
}

// ================================================================ ParticleSystem

void ParticleSystem::burst(const QPointF &at, int n, const QVector<QColor> &colors, double speed, double spread,
                           double dirDeg, int shape, double gravity)
{
    auto *rng = QRandomGenerator::global();
    for (int i = 0; i < n; ++i) {
        Particle p;
        p.pos = at;
        const double a = qDegreesToRadians(dirDeg + (rng->generateDouble() - 0.5) * spread);
        const double v = speed * (0.35 + 0.65 * rng->generateDouble());
        p.vel = QPointF(std::cos(a) * v, std::sin(a) * v);
        p.maxLife = 0.6 + 0.9 * rng->generateDouble();
        p.size = 2.0 + 3.5 * rng->generateDouble();
        p.color = colors.isEmpty() ? Qt::white : colors[rng->bounded(int(colors.size()))];
        p.shape = shape;
        p.gravity = gravity;
        p.drag = 1.6;
        p.vrot = (rng->generateDouble() - 0.5) * 720;
        m_p.push_back(p);
    }
}

void ParticleSystem::confetti(const QRectF &area, int n, const QVector<QColor> &colors)
{
    auto *rng = QRandomGenerator::global();
    for (int i = 0; i < n; ++i) {
        Particle p;
        p.pos = QPointF(area.left() + area.width() * rng->generateDouble(), area.top() - 20 - 200 * rng->generateDouble());
        p.vel = QPointF((rng->generateDouble() - 0.5) * 120, 80 + 160 * rng->generateDouble());
        p.maxLife = 2.4 + 1.6 * rng->generateDouble();
        p.size = 5 + 5 * rng->generateDouble();
        p.color = colors[rng->bounded(int(colors.size()))];
        p.shape = 1;
        p.gravity = 140;
        p.drag = 0.6;
        p.rot = 360 * rng->generateDouble();
        p.vrot = (rng->generateDouble() - 0.5) * 540;
        m_p.push_back(p);
    }
}

void ParticleSystem::step(double dt)
{
    for (Particle &p : m_p) {
        p.life += dt;
        p.vel *= std::exp(-p.drag * dt);
        p.vel.ry() += p.gravity * dt;
        if (p.shape == 1) p.vel.rx() += std::sin(p.life * 6 + p.rot) * 30 * dt;   // flutter
        p.pos += p.vel * dt;
        p.rot += p.vrot * dt;
    }
    m_p.erase(std::remove_if(m_p.begin(), m_p.end(), [](const Particle &p) { return p.life >= p.maxLife; }), m_p.end());
}

void ParticleSystem::paint(QPainter *p) const
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);
    for (const Particle &q : m_p) {
        const double k = 1.0 - q.life / q.maxLife;
        QColor c = q.color;
        c.setAlphaF(qMin(1.0, k * 1.4) * c.alphaF());
        switch (q.shape) {
        case 1: {
            p->save();
            p->translate(q.pos);
            p->rotate(q.rot);
            p->scale(1.0, std::abs(std::cos(qDegreesToRadians(q.rot * 1.7))));    // tumbling paper
            p->setBrush(c);
            p->drawRect(QRectF(-q.size / 2, -q.size * 0.3, q.size, q.size * 0.6));
            p->restore();
            break;
        }
        case 2: {
            const QPointF tail = q.pos - q.vel * 0.035;
            p->setPen(QPen(c, q.size * 0.6, Qt::SolidLine, Qt::RoundCap));
            p->drawLine(tail, q.pos);
            p->setPen(Qt::NoPen);
            break;
        }
        case 3:
            p->setBrush(c);
            p->drawPath(art::starPath(q.pos, 4, q.size * 1.6 * k + 1, q.size * 0.35));
            break;
        default:
            p->setBrush(c);
            p->drawEllipse(q.pos, q.size * k + 0.5, q.size * k + 0.5);
        }
    }
    p->restore();
}

// ================================================================ RippleButton

RippleButton::RippleButton(QWidget *parent) : RippleButton(QString(), parent) {}

RippleButton::RippleButton(const QString &text, QWidget *parent) : QPushButton(text, parent)
{
    setCursor(Qt::PointingHandCursor);
    m_anim.setDuration(520);
    m_anim.setStartValue(0.0);
    m_anim.setEndValue(1.0);
    m_anim.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { setRipple(v.toDouble()); });
    m_hoverAnim.setDuration(160);
    connect(&m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_hover = v.toDouble(); update(); });
}

void RippleButton::startRipple(const QPointF &at)
{
    if (Theme::instance().reduceMotion()) return;
    m_origin = at;
    m_anim.stop();
    m_anim.start();
}

void RippleButton::mousePressEvent(QMouseEvent *e)
{
    startRipple(e->position());
    QPushButton::mousePressEvent(e);
}

void RippleButton::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Space || e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)
        startRipple(rect().center());
    QPushButton::keyPressEvent(e);
}

void RippleButton::enterEvent(QEnterEvent *e)
{
    m_hoverAnim.stop();
    m_hoverAnim.setStartValue(m_hover);
    m_hoverAnim.setEndValue(1.0);
    m_hoverAnim.start();
    QPushButton::enterEvent(e);
}

void RippleButton::leaveEvent(QEvent *e)
{
    m_hoverAnim.stop();
    m_hoverAnim.setStartValue(m_hover);
    m_hoverAnim.setEndValue(0.0);
    m_hoverAnim.start();
    QPushButton::leaveEvent(e);
}

void RippleButton::paintEvent(QPaintEvent *e)
{
    QPushButton::paintEvent(e);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), ThemeTokens::rMd, ThemeTokens::rMd);
    p.setClipPath(clip);
    const bool primary = property("kind").toString() == QLatin1String("primary");
    if (m_hover > 0.01) {   // soft sheen that follows hover
        QLinearGradient g(rect().topLeft(), rect().bottomLeft());
        g.setColorAt(0, QColor(255, 255, 255, int(28 * m_hover)));
        g.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(rect(), g);
    }
    if (m_ripple < 1.0) {
        const double maxR = std::hypot(width(), height());
        QColor c = primary ? QColor(255, 255, 255) : tok().accent;
        c.setAlphaF(0.30 * (1.0 - m_ripple));
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawEllipse(m_origin, maxR * m_ripple, maxR * m_ripple);
    }
}

// ================================================================ AnimatedStack

namespace {
class TransitionOverlay : public QWidget {
public:
    TransitionOverlay(QWidget *parent, QPixmap from, QPixmap to, int dir)
        : QWidget(parent), m_from(std::move(from)), m_to(std::move(to)), m_dir(dir)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    double t = 0;
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const double e = QEasingCurve(QEasingCurve::OutCubic).valueForProgress(t);
        const double dx = width() * 0.18 * m_dir;
        p.setOpacity(1.0 - e);
        p.drawPixmap(QPointF(-dx * e, 0), m_from);
        p.setOpacity(e);
        p.drawPixmap(QPointF(dx * (1.0 - e), 0), m_to);
    }
private:
    QPixmap m_from, m_to;
    int m_dir;
};
} // namespace

AnimatedStack::AnimatedStack(QWidget *parent) : QStackedWidget(parent) {}

void AnimatedStack::slideTo(int index)
{
    if (index < 0 || index >= count() || index == currentIndex() || m_overlay) {
        if (index >= 0 && index < count() && !m_overlay) setCurrentIndex(index);
        return;
    }
    const int ms = Theme::instance().animMs(320);
    QWidget *from = currentWidget();
    QWidget *to = widget(index);
    if (ms == 0 || !from || !isVisible()) {
        setCurrentIndex(index);
        emit transitionFinished(index);
        return;
    }
    to->setGeometry(rect());
    to->ensurePolished();
    if (to->layout()) to->layout()->activate();
    const QPixmap pf = from->grab();
    const QPixmap pt = to->grab();
    auto *ov = new TransitionOverlay(this, pf, pt, index > currentIndex() ? 1 : -1);
    ov->setGeometry(rect());
    ov->show();
    ov->raise();
    m_overlay = ov;
    from->hide();
    auto *anim = new QVariantAnimation(this);
    anim->setDuration(ms);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    connect(anim, &QVariantAnimation::valueChanged, ov, [ov](const QVariant &v) { ov->t = v.toDouble(); ov->update(); });
    connect(anim, &QVariantAnimation::finished, this, [this, index, ov] {
        setCurrentIndex(index);          // QStackedLayout shows the new page and keeps the old one hidden
        ov->deleteLater();
        m_overlay = nullptr;
        emit transitionFinished(index);
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// ================================================================ ResponsiveGrid

ResponsiveGrid::ResponsiveGrid(QWidget *parent) : QWidget(parent)
{
    auto *g = new QGridLayout(this);
    g->setContentsMargins(0, 0, 0, 0);
    g->setHorizontalSpacing(ThemeTokens::s4);
    g->setVerticalSpacing(ThemeTokens::s4);
    for (int c = 0; c < 12; ++c) g->setColumnStretch(c, 1);
}

void ResponsiveGrid::addItem(QWidget *w, int lg, int md, int sm)
{
    w->setParent(this);
    w->setProperty("span", QStringLiteral("%1,%2,%3").arg(lg).arg(md).arg(sm));
    m_lastBp = -1;
    relayout();
}

void ResponsiveGrid::relayout()
{
    auto *g = qobject_cast<QGridLayout *>(layout());
    if (!g) return;
    const int w = width() > 0 ? width() : 1280;
    const int bp = w < 980 ? 2 : w < 1500 ? 1 : 0;
    if (bp == m_lastBp && g->count() > 0) return;
    m_lastBp = bp;
    while (g->count() > 0) delete g->takeAt(0);
    int row = 0, col = 0;
    for (QObject *o : children()) {
        auto *cw = qobject_cast<QWidget *>(o);
        if (!cw || cw->isWindow() || !cw->property("span").isValid()) continue;
        const QStringList parts = cw->property("span").toString().split(',');
        const int span = qBound(1, parts.value(bp, parts.value(0, "12")).toInt(), 12);
        if (col + span > 12) { ++row; col = 0; }
        g->addWidget(cw, row, col, 1, span);
        col += span;
        if (col >= 12) { ++row; col = 0; }
    }
}

void ResponsiveGrid::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    relayout();
}

void ResponsiveGrid::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    m_lastBp = -1;
    relayout();
}

// ================================================================ BackgroundField

BackgroundField::BackgroundField(QWidget *parent) : QWidget(parent), m_tint(tok().accent)
{
    // NB: no WA_TransparentForMouseEvents here — this is the window's root and the attribute would
    // also swallow mouse input for every page inside it.
    auto *rng = QRandomGenerator::global();
    for (int i = 0; i < 34; ++i)
        m_motes.push_back({QPointF(rng->generateDouble(), rng->generateDouble()), 0.8 + 2.2 * rng->generateDouble(),
                           0.004 + 0.012 * rng->generateDouble(), rng->generateDouble() * 6.28});
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double, double dt) {
        // phones: no floating motes (they showed through translucent fields and cost battery)
        if (!isVisible() || Theme::instance().reduceMotion() || !window()->isActiveWindow() || property("compact").toBool()) return;
        m_t += dt;
        for (Mote &m : m_motes) {
            const QPointF old(m.p.x() * width(), m.p.y() * height());
            m.p.ry() -= m.speed * dt;
            m.p.rx() += 0.002 * std::sin(m_t * 0.6 + m.phase) * dt * 10;
            if (m.p.y() < -0.02) m.p = QPointF(QRandomGenerator::global()->generateDouble(), 1.02);
            const QPointF now(m.p.x() * width(), m.p.y() * height());
            const int pad = int(m.r * 3 + 3);
            update(QRect(old.toPoint(), now.toPoint()).normalized().adjusted(-pad, -pad, pad, pad));
        }
    });
}

void BackgroundField::paintEvent(QPaintEvent *e)
{
    QPainter p(this);
    p.setClipRegion(e->region());
    const ThemeTokens &t = tok();
    QRadialGradient bg(QPointF(width() * 0.75, -height() * 0.1), qMax(width(), height()) * 1.1);
    QColor glow = m_tint;
    glow.setAlphaF(Theme::instance().mode() == Theme::Mode::Dark ? 0.07 : 0.05);
    bg.setColorAt(0, glow);
    bg.setColorAt(1, t.bg);
    p.fillRect(rect(), t.bg);
    p.fillRect(rect(), bg);
    if (Theme::instance().mode() == Theme::Mode::HighContrast || property("compact").toBool()) return;
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    for (const Mote &m : m_motes) {
        QColor c = m_tint;
        c.setAlphaF(0.10 + 0.10 * std::sin(m_t * 1.3 + m.phase));
        p.setBrush(c);
        p.drawEllipse(QPointF(m.p.x() * width(), m.p.y() * height()), m.r, m.r);
    }
}

// ================================================================ StarRating

StarRating::StarRating(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Rate your form for this set (1–5). Adds a form bonus of -20% … +20% XP."));
}

void StarRating::setValue(int v)
{
    v = qBound(0, v, 5);
    if (v == m_value) return;
    m_value = v;
    update();
    emit valueChanged(v);
}

void StarRating::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double s = qMin(width() / 5.0, double(height()));
    const int shown = m_hover > 0 ? m_hover : m_value;
    for (int i = 0; i < 5; ++i) {
        const QPointF c(s * (i + 0.5), height() / 2.0);
        const QPainterPath star = art::starPath(c, 5, s * 0.42, s * 0.18);
        p.setPen(QPen(i < shown ? tok().accent : tok().borderStrong, 1.5));
        p.setBrush(i < shown ? tok().accent : Qt::transparent);
        p.drawPath(star);
    }
    if (hasFocus()) {
        p.setPen(QPen(tok().focus, 1.5, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 6, 6);
    }
}

void StarRating::mouseMoveEvent(QMouseEvent *e)
{
    m_hover = qBound(1, int(e->position().x() / (width() / 5.0)) + 1, 5);
    update();
}

void StarRating::mousePressEvent(QMouseEvent *e)
{
    setValue(qBound(1, int(e->position().x() / (width() / 5.0)) + 1, 5));
}

void StarRating::leaveEvent(QEvent *)
{
    m_hover = 0;
    update();
}

void StarRating::keyPressEvent(QKeyEvent *e)
{
    if (e->key() >= Qt::Key_1 && e->key() <= Qt::Key_5) setValue(e->key() - Qt::Key_0);
    else if (e->key() == Qt::Key_Left) setValue(m_value - 1);
    else if (e->key() == Qt::Key_Right) setValue(m_value + 1);
    else QWidget::keyPressEvent(e);
}


// ================================================================ adaptive (phone layout)

namespace adaptive {
namespace {
bool g_compact = false;

void adaptLayout(QLayout *l, bool on)
{
    if (!l) return;
    if (!l->property("origMargins").isValid()) {
        const QMargins m = l->contentsMargins();
        l->setProperty("origMargins", QVariant::fromValue(QList<int>{m.left(), m.top(), m.right(), m.bottom()}));
        l->setProperty("origSpacing", l->spacing());
    }
    const QList<int> m = l->property("origMargins").value<QList<int>>();
    if (on) {
        auto c = [](int v) { return v > 16 ? 14 : v; };
        l->setContentsMargins(c(m[0]), c(m[1]), c(m[2]), c(m[3]));
        const int sp = l->property("origSpacing").toInt();
        if (sp > 16) l->setSpacing(12);
    } else {
        l->setContentsMargins(m[0], m[1], m[2], m[3]);
        if (l->property("origSpacing").toInt() >= 0) l->setSpacing(l->property("origSpacing").toInt());
    }
    if (auto *form = qobject_cast<QFormLayout *>(l)) {   // labels above fields on phones
        if (!form->property("origWrap").isValid()) form->setProperty("origWrap", int(form->rowWrapPolicy()));
        form->setRowWrapPolicy(on ? QFormLayout::WrapAllRows : QFormLayout::RowWrapPolicy(form->property("origWrap").toInt()));
    }
    if (auto *box = qobject_cast<QBoxLayout *>(l); box && box->property("adaptive").toBool())
        box->setDirection(on ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
}
} // namespace

void labelForScreenReaders(QWidget *root)
{
    if (!root) return;
    QList<QAbstractButton *> buttons = root->findChildren<QAbstractButton *>();
    if (auto *b = qobject_cast<QAbstractButton *>(root)) buttons << b;
    for (QAbstractButton *b : buttons) {
        if (!b->accessibleName().isEmpty()) continue;
        QString t = b->text();
        t.remove(QLatin1Char('&'));
        bool letters = false;
        for (QChar c : t) letters |= c.isLetterOrNumber();
        QString name = letters ? t : b->toolTip();
        name = name.section(QLatin1Char('('), 0, 0).trimmed();   // "One rep more (+)" -> "One rep more"
        if (!name.isEmpty()) b->setAccessibleName(name);
    }
}

bool compact() { return g_compact; }
void setCompact(bool on) { g_compact = on; }

void apply(QWidget *root, bool on)
{
    if (!root) return;
    adaptLayout(root->layout(), on);
    for (QLayout *l : root->findChildren<QLayout *>()) adaptLayout(l, on);
    QList<QWidget *> widgets = root->findChildren<QWidget *>();
    widgets.prepend(root);
    for (QWidget *w : widgets) {
        if (w->property("desktopOnly").toBool()) w->setVisible(!on);
        // fixed side panels (min 380 px …) would force horizontal scrolling on a phone
        if (!w->property("origMinW").isValid()) w->setProperty("origMinW", w->minimumWidth());
        const int mw = w->property("origMinW").toInt();
        if (mw > 240) w->setMinimumWidth(on ? 0 : mw);
        // long one-line texts: labels wrap, controls may shrink instead of widening the page
        if (auto *lab = qobject_cast<QLabel *>(w)) {
            if (!lab->property("origWrap").isValid()) lab->setProperty("origWrap", lab->wordWrap());
            // (text is often filled in later, so empty labels are switched too)
            if (!lab->property("origWrap").toBool() && lab->textFormat() != Qt::RichText) lab->setWordWrap(on);
        } else if (qobject_cast<QAbstractButton *>(w) || qobject_cast<QComboBox *>(w) || qobject_cast<QLineEdit *>(w)) {
            const bool fixedSize = w->maximumWidth() <= w->property("origMinW").toInt()   // swatches, icons
                                   || w->property("noShrink").toBool();                    // chips in scrolling rows
            if (mw <= 240 && !fixedSize) w->setMinimumWidth(on ? 1 : mw);
        }
        if (auto *sa = qobject_cast<QScrollArea *>(w))   // page scrollers only; tables keep theirs
            sa->setHorizontalScrollBarPolicy(on ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    }
}
} // namespace adaptive

} // namespace mom
