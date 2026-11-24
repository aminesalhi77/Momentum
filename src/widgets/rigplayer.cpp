// src/widgets/rigplayer.cpp
#include "rigplayer.h"
#include "fx.h"
#include "theme.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QSlider>
#include <QVBoxLayout>
#include <QtMath>

namespace mom {

RigView::RigView(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(200, 200);
    setAccessibleName(tr("Exercise preview"));
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double, double dt) {
        if (!isVisible() || !m_playing) return;
        const double before = m_phase;
        m_phase = std::fmod(m_phase + dt * m_speed / m_loopSeconds, 1.0);
        if (m_phase < before) emit repCompleted();
        emit phaseChanged(m_phase);
        update();
    });
}

void RigView::setExercise(const Exercise &e)
{
    m_ex = e;
    const ExerciseRig *rig = PoseLibrary::find(e.poseId);
    if (!rig) rig = &PoseLibrary::fallback();
    m_renderer.setExercise(rig, e.primary, e.secondary);
    m_loopSeconds = rig->loopSeconds;
    m_view = rig->preferredView;
    m_opt.view = m_view;
    m_phase = 0;
    setToolTip(e.description);
    update();
}

void RigView::setPlaying(bool on)
{
    m_playing = on;
    update();
}

void RigView::toggleView()
{
    // squash to edge-on, swap the camera, open again
    auto *g = new QSequentialAnimationGroup(this);
    auto *close = new QPropertyAnimation(this, "flip");
    close->setDuration(Theme::instance().animMs(160));
    close->setStartValue(1.0);
    close->setEndValue(0.0);
    close->setEasingCurve(QEasingCurve::InCubic);
    auto *open = new QPropertyAnimation(this, "flip");
    open->setDuration(Theme::instance().animMs(220));
    open->setStartValue(0.0);
    open->setEndValue(1.0);
    open->setEasingCurve(QEasingCurve::OutBack);
    connect(close, &QPropertyAnimation::finished, this, [this] { m_view = 1 - m_view; m_opt.view = m_view; });
    g->addAnimation(close);
    g->addAnimation(open);
    g->start(QAbstractAnimation::DeleteWhenStopped);
    if (Theme::instance().reduceMotion()) { m_view = 1 - m_view; m_opt.view = m_view; }
}

void RigView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const QRectF r = rect();
    // studio backdrop: spotlight + vignette
    QRadialGradient spot(QPointF(r.center().x(), r.height() * 0.38), r.width() * 0.75);
    spot.setColorAt(0, Theme::instance().mode() == Theme::Mode::Light ? QColor(0x334155) : QColor(0x1E293B));
    spot.setColorAt(1, Theme::instance().mode() == Theme::Mode::Light ? QColor(0x0F172A) : QColor(0x060B16));
    if (!m_compact) {
        QPainterPath clip;
        clip.addRoundedRect(r, 20, 20);
        p.setClipPath(clip);
    }
    p.fillRect(r, spot);
    p.save();
    p.translate(r.center().x(), 0);
    p.scale(qMax(0.02, m_flip), 1.0);
    p.translate(-r.center().x(), 0);
    m_renderer.paint(&p, r, float(m_phase), m_opt);
    p.restore();
    if (!m_compact) {
        QFont f = font();
        f.setPixelSize(Theme::instance().px(11));
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255, 140));
        p.drawText(r.adjusted(14, 10, -14, -10), Qt::AlignTop | Qt::AlignRight,
                   m_view == 0 ? tr("ANGLE VIEW") : tr("FRONT VIEW"));
        if (!m_playing) p.drawText(r.adjusted(14, 10, -14, -10), Qt::AlignTop | Qt::AlignLeft, tr("PAUSED"));
    }
    Q_UNUSED(t);
}

// ---------------------------------------------------------------- RigPlayer

RigPlayer::RigPlayer(QWidget *parent) : QWidget(parent)
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(ThemeTokens::s2);
    m_view = new RigView(this);
    lay->addWidget(m_view, 1);

    auto *controls = new QHBoxLayout();          // transport | view toggles; stacks on phones
    adaptive::stackOnPhone(controls);
    controls->setSpacing(ThemeTokens::s2);
    auto *bar = new QHBoxLayout();
    bar->setSpacing(ThemeTokens::s2);
    auto *toggles = new QHBoxLayout();
    toggles->setSpacing(ThemeTokens::s2);
    auto mk = [this](const QString &text, const QString &tip, bool checkable = false) {
        auto *b = new RippleButton(text, this);
        b->setProperty("kind", "chip");
        b->setCheckable(checkable);
        b->setToolTip(tip);
        b->setAccessibleName(tip);
        return b;
    };
    m_play = mk(tr("❚❚ Pause"), tr("Play / pause the preview (P)"));
    m_play->setShortcut(QKeySequence(Qt::Key_P));
    bar->addWidget(m_play);
    auto *speeds = new QButtonGroup(this);
    for (const auto &[label, sp] : {std::pair<QString, double>{QStringLiteral("0.5×"), 0.5}, {QStringLiteral("1×"), 1.0}, {QStringLiteral("1.5×"), 1.5}}) {
        auto *b = mk(label, tr("Playback speed %1").arg(label), true);
        b->setChecked(sp == 1.0);
        speeds->addButton(b);
        connect(b, &QPushButton::clicked, this, [this, s = sp] { m_view->setSpeed(s); });
        bar->addWidget(b);
        m_speeds << b;
    }
    m_scrub = new QSlider(Qt::Horizontal, this);
    m_scrub->setRange(0, 1000);
    m_scrub->setToolTip(tr("Scrub through one repetition"));
    m_scrub->setAccessibleName(tr("Scrub"));
    bar->addWidget(m_scrub, 1);
    m_flip = mk(tr("⟲ Flip"), tr("Toggle side / front view (F)"));
    m_flip->setShortcut(QKeySequence(Qt::Key_F));
    m_muscles = mk(tr("Muscles"), tr("Highlight the worked muscles (M)"), true);
    m_muscles->setChecked(true);
    m_muscles->setShortcut(QKeySequence(Qt::Key_M));
    m_skeleton = mk(tr("Skeleton"), tr("Show the rig skeleton (K)"), true);
    m_skeleton->setShortcut(QKeySequence(Qt::Key_K));
    toggles->addWidget(m_flip);
    toggles->addWidget(m_muscles);
    toggles->addWidget(m_skeleton);
    toggles->addStretch();
    controls->addLayout(bar, 1);
    controls->addLayout(toggles);
    lay->addLayout(controls);
    m_muscleLabel = new QLabel(this);
    m_muscleLabel->setProperty("role", "faint");
    m_muscleLabel->setWordWrap(true);
    lay->addWidget(m_muscleLabel);
    m_title = nullptr;

    connect(m_play, &QPushButton::clicked, this, [this] {
        m_view->setPlaying(!m_view->playing());
        m_play->setText(m_view->playing() ? tr("❚❚ Pause") : tr("▶ Play"));
    });
    connect(m_flip, &QPushButton::clicked, m_view, &RigView::toggleView);
    connect(m_muscles, &QPushButton::toggled, m_view, &RigView::setMuscles);
    connect(m_skeleton, &QPushButton::toggled, m_view, &RigView::setSkeleton);
    connect(m_view, &RigView::phaseChanged, this, [this](double ph) {
        if (!m_scrub->isSliderDown()) {
            QSignalBlocker b(m_scrub);
            m_scrub->setValue(int(ph * 1000));
        }
    });
    connect(m_scrub, &QSlider::sliderPressed, this, [this] {
        m_view->setPlaying(false);
        m_play->setText(tr("▶ Play"));
    });
    connect(m_scrub, &QSlider::valueChanged, this, [this](int v) {
        if (m_scrub->isSliderDown() || !m_view->playing()) m_view->setPhase(v / 1000.0);
    });
}

void RigPlayer::setExercise(const Exercise &e)
{
    m_view->setExercise(e);
    QStringList prim = muscleNames(e.primary), sec = muscleNames(e.secondary);
    m_muscleLabel->setText(tr("<span style='color:#ff5a36'>■</span> Primary: %1 &nbsp; "
                              "<span style='color:#fbbf24'>■</span> Secondary: %2")
                               .arg(prim.join(", "), sec.isEmpty() ? tr("—") : sec.join(", ")));
}

void RigPlayer::setAvatarLook(bool useAvatar, const AvatarLook &look) { m_view->setAvatar(useAvatar, look); }

} // namespace mom
