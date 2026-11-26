// src/pages/workoutpages.cpp
#include "workoutpages.h"
#include "platform.h"
#include "fx.h"
#include "trainingwidgets.h"
#include "appsettings.h"
#include "artwidgets.h"
#include "exercisecatalog.h"
#include "gauges.h"
#include "leagues.h"
#include "rigplayer.h"
#include "exporter.h"
#include "soundservice.h"
#include "theme.h"
#include "trophy.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QButtonGroup>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

namespace mom {

namespace {
// small gold seal with a tick, used for completed quests on the summary screen
QPixmap questSeal(int size, qreal dpr)
{
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r(2, 2, size - 4, size - 4);
    QRadialGradient g(r.center() - QPointF(size * 0.15, size * 0.18), size * 0.7);
    g.setColorAt(0, QColor(0xFDE68A));
    g.setColorAt(0.55, QColor(0xF59E0B));
    g.setColorAt(1, QColor(0x92400E));
    p.setPen(QPen(QColor(0x78350F), 1.2));
    p.setBrush(g);
    QPainterPath star;
    for (int i = 0; i < 24; ++i) {     // scalloped rosette edge
        const double a = i * M_PI / 12, rad = (i % 2 ? 0.44 : 0.5) * r.width();
        const QPointF pt = r.center() + QPointF(std::cos(a) * rad, std::sin(a) * rad);
        i ? star.lineTo(pt) : star.moveTo(pt);
    }
    star.closeSubpath();
    p.drawPath(star);
    QPainterPath tick;
    tick.moveTo(r.left() + r.width() * 0.28, r.top() + r.height() * 0.52);
    tick.lineTo(r.left() + r.width() * 0.44, r.top() + r.height() * 0.68);
    tick.lineTo(r.left() + r.width() * 0.73, r.top() + r.height() * 0.34);
    p.setPen(QPen(QColor(0x451A03), size * 0.10, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(tick);
    return pm;
}
} // namespace

namespace {

QLabel *label(const QString &text, const char *role, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    if (role) l->setProperty("role", role);
    return l;
}

QFrame *card(QWidget *parent)
{
    auto *f = new QFrame(parent);
    f->setProperty("card", "true");
    return f;
}

RippleButton *button(const QString &text, const QString &tip, QWidget *parent, const char *kind = nullptr)
{
    auto *b = new RippleButton(text, parent);
    b->setToolTip(tip);
    if (kind) b->setProperty("kind", kind);
    return b;
}

QString planText(const PlanItem &p, const Exercise &e)
{
    if (e.timed) return QObject::tr("%1  —  %2 × %3 s").arg(e.name).arg(p.sets).arg(p.reps);
    if (e.weighted || p.weightKg > 0)
        return QObject::tr("%1  —  %2 × %3 @ %4 kg").arg(e.name).arg(p.sets).arg(p.reps).arg(p.weightKg, 0, 'g', 4);
    return QObject::tr("%1  —  %2 × %3").arg(e.name).arg(p.sets).arg(p.reps);
}

} // namespace

QPixmap exerciseThumb(const Exercise &e, const QSize &size, qreal dpr)
{
    static QHash<QString, QPixmap> cache;
    const QString key = e.poseId + QString::number(size.width()) + 'x' + QString::number(size.height()) + QString::number(dpr);
    if (cache.contains(key)) return cache.value(key);
    QPixmap pm(size * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    art::RigRenderer rr;
    const ExerciseRig *rig = PoseLibrary::find(e.poseId);
    rr.setExercise(rig ? rig : &PoseLibrary::fallback(), e.primary, e.secondary);
    art::RigRenderOptions o;
    o.view = rig ? rig->preferredView : 0;
    o.floor = false;
    rr.paint(&p, QRectF(QPointF(0, 0), QSizeF(size)), 0.45f, o);
    p.end();
    cache.insert(key, pm);
    return pm;
}

// ================================================================ ExerciseCard

ExerciseCard::ExerciseCard(const Exercise &e, QWidget *parent) : QWidget(parent), m_ex(e)
{
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(adaptive::compact() ? 140 : 200, adaptive::compact() ? 196 : 240);
    setToolTip(e.description);
    setAccessibleName(e.name);
}

void ExerciseCard::enterEvent(QEnterEvent *)
{
    m_hover = true;
    if (!m_live) {
        m_live = std::make_unique<art::RigRenderer>();
        const ExerciseRig *rig = PoseLibrary::find(m_ex.poseId);
        m_live->setExercise(rig ? rig : &PoseLibrary::fallback(), m_ex.primary, m_ex.secondary);
    }
    AnimClock::instance().subscribe(this);
    disconnect(m_tick);
    m_tick = connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double, double dt) {
        if (!m_hover || !m_live) return;
        m_phase = std::fmod(m_phase + dt / m_live->rig()->loopSeconds, 1.0);
        update();
    });
    update();
}

void ExerciseCard::leaveEvent(QEvent *)
{
    m_hover = false;
    disconnect(m_tick);
    AnimClock::instance().unsubscribe(this);
    m_phase = 0.45;
    update();
}

void ExerciseCard::mousePressEvent(QMouseEvent *) { emit clicked(m_ex); }

void ExerciseCard::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Space) emit clicked(m_ex);
    else QWidget::keyPressEvent(e);
}

void ExerciseCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const QRectF r = QRectF(rect()).adjusted(2, 2, -2, -2);
    QPainterPath clip;
    clip.addRoundedRect(r, 20, 20);
    p.setPen(QPen(m_hover || hasFocus() ? t.accent : t.border, hasFocus() ? 2 : 1));
    p.setBrush(t.surface);
    p.drawPath(clip);
    const bool small = r.width() < 220;     // phone grid: picture, name and muscles only
    const QRectF art(r.left(), r.top(), r.width(), r.height() * (small ? 0.68 : 0.62));
    p.save();
    p.setClipPath(clip);
    p.fillRect(art, Qt::white);
    if (m_hover && m_live) {
        art::RigRenderOptions o;
        o.view = m_live->rig()->preferredView;
        o.floor = false;
        m_live->paint(&p, art, float(m_phase), o);
    } else {
        const QPixmap pm = exerciseThumb(m_ex, art.size().toSize(), devicePixelRatioF());
        p.drawPixmap(art.topLeft(), pm);
    }
    p.restore();
    QFont f = font();
    f.setPixelSize(Theme::instance().px(small ? 14 : 15));
    f.setBold(true);
    p.setFont(f);
    p.setPen(t.text);
    const double pad = small ? 10 : 14;
    p.drawText(QRectF(r.left() + pad, art.bottom() + 6, r.width() - 2 * pad, 22), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetrics(f).elidedText(m_ex.name, Qt::ElideRight, int(r.width() - 2 * pad)));
    if (small) {
        f.setPixelSize(Theme::instance().px(11));
        f.setBold(false);
        p.setFont(f);
        p.setPen(t.textMuted);
        p.drawText(QRectF(r.left() + pad, art.bottom() + 28, r.width() - 2 * pad, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   QFontMetrics(f).elidedText(muscleNames(m_ex.primary).join(QStringLiteral(", ")), Qt::ElideRight, int(r.width() - 2 * pad)));
        return;
    }
    f.setPixelSize(Theme::instance().px(11));
    f.setBold(true);
    p.setFont(f);
    double x = r.left() + 14;
    for (const QString &chip : {categoryName(m_ex.category), modeName(m_ex.mode)}) {
        const double w = QFontMetrics(f).horizontalAdvance(chip) + 16;
        const QRectF cr(x, art.bottom() + 36, w, 20);
        p.setPen(QPen(t.borderStrong, 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(cr, 10, 10);
        p.setPen(t.textMuted);
        p.drawText(cr, Qt::AlignCenter, chip);
        x += w + 6;
    }
    f.setBold(false);
    p.setFont(f);
    p.setPen(t.textFaint);
    p.drawText(QRectF(r.left() + 14, art.bottom() + 60, r.width() - 28, 18), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetrics(f).elidedText(muscleNames(m_ex.primary).join(QStringLiteral(", ")), Qt::ElideRight, int(r.width() - 28)));
}

// ================================================================ ExerciseDialog

ExerciseDialog::ExerciseDialog(AppContext *ctx, const Exercise &e, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(e.name);
    resize(980, 640);
    auto *root = new QHBoxLayout(this);
    adaptive::stackOnPhone(root);
    root->setSpacing(ThemeTokens::s5);
    auto *player = new RigPlayer(this);
    player->setExercise(e);
    player->setAvatarLook(ctx->settings().previewUsesAvatar(), ctx->snapshot().profile.look);
    root->addWidget(player, 3);
    auto *side = new QVBoxLayout();
    side->setSpacing(10);
    side->addWidget(label(e.name, "h1", this));
    side->addWidget(label(QStringLiteral("%1 · %2").arg(categoryName(e.category), modeName(e.mode)), "eyebrow", this));
    auto *desc = label(e.description, "muted", this);
    desc->setWordWrap(true);
    side->addWidget(desc);
    const QLocale loc;
    auto *facts = new QFormLayout();
    facts->addRow(tr("Difficulty"), new QLabel(QStringLiteral("× %1").arg(RankingEngine::difficultyMultiplier(e), 0, 'f', 2), this));
    if (e.bodyweightFactor > 0)
        facts->addRow(tr("Bodyweight load"), new QLabel(tr("%1% of your weight").arg(qRound(e.bodyweightFactor * 100)), this));
    facts->addRow(tr("Default"), new QLabel(e.timed ? tr("%1 × %2 s").arg(e.defaultSets).arg(e.defaultReps)
                                                    : tr("%1 × %2").arg(e.defaultSets).arg(e.defaultReps), this));
    const double bw = ctx->snapshot().profile.weightKg > 0 ? ctx->snapshot().profile.weightKg : 75;
    const double xp = RankingEngine::exerciseScore(e, e.defaultReps, e.defaultSets, e.defaultWeightKg, 4, bw) * RankingEngine::kXpScale;
    facts->addRow(tr("≈ XP (default sets)"), new QLabel(loc.toString(qRound(xp)), this));
    side->addLayout(facts);
    side->addWidget(makeProgressPanel(ctx, e, this), 1);
    side->addStretch();
    auto *add = button(tr("Add to workout"), tr("Add this exercise to the workout builder"), this, "primary");
    connect(add, &QPushButton::clicked, this, [this, e] { emit addToWorkout(e); accept(); });
    side->addWidget(add);
    auto *close = button(tr("Close"), tr("Close (Esc)"), this);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    side->addWidget(close);
    root->addLayout(side, 2);
}

// ================================================================ LibraryPage

LibraryPage::LibraryPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    setProperty("page", true);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 28, 32, 0);
    root->setSpacing(14);
    auto *head = new QHBoxLayout();
    adaptive::stackOnPhone(head);
    auto *titles = new QVBoxLayout();
    titles->addWidget(label(tr("Exercise Library"), "h1", this));
    titles->addWidget(label(platform::isMobile() ? tr("Tap an exercise to watch the coach and see the details.")
                                                 : tr("Hover a card to watch the movement. Click for the full preview with controls."),
                             "muted", this));
    head->addLayout(titles, 1);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search exercises or muscles…"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(240);
    m_search->setAccessibleName(tr("Search"));
    head->addWidget(m_search);
    root->addLayout(head);
    // filters: one row of chips (where you train + which muscles), scrolls sideways on phones
    auto *chipHost = new QWidget(this);
    auto *chips = new QHBoxLayout(chipHost);
    chips->setContentsMargins(0, 0, 0, 0);
    auto *modeGroup = new QButtonGroup(this), *muscleGroup = new QButtonGroup(this);
    for (const auto &[key, text] : {std::pair<QString, QString>{"all", tr("All")}, {"gym", tr("Gym")}, {"home", tr("Home")}}) {
        auto *b = button(text, tr("Show %1 exercises").arg(text.toLower()), chipHost, "chip");
        b->setCheckable(true);
        b->setChecked(key == m_mode);
        modeGroup->addButton(b);
        b->setProperty("noShrink", true);
        b->setMinimumWidth(b->sizeHint().width());
        connect(b, &QPushButton::clicked, this, [this, k = key] { m_mode = k; rebuild(); });
        chips->addWidget(b);
    }
    auto *sep = new QFrame(chipHost);
    sep->setFrameShape(QFrame::VLine);
    sep->setFixedWidth(1);
    chips->addWidget(sep);
    const QVector<QPair<QString, quint32>> groups{
        {tr("Any muscle"), 0u}, {tr("Chest"), MChest}, {tr("Back"), MLats | MTraps | MLowerBack | MRearDelt},
        {tr("Shoulders"), MFrontDelt | MSideDelt | MRearDelt}, {tr("Arms"), MBiceps | MTriceps | MForearms},
        {tr("Core"), MAbs | MObliques}, {tr("Legs"), MGlutes | MQuads | MHamstrings | MCalves}, {tr("Cardio"), MCardio}};
    for (const auto &g : groups) {
        auto *b = button(g.first, tr("Show exercises for: %1").arg(g.first), chipHost, "chip");
        b->setCheckable(true);
        b->setChecked(g.second == m_muscleFilter);
        muscleGroup->addButton(b);
        b->setProperty("noShrink", true);
        b->setMinimumWidth(b->sizeHint().width());
        connect(b, &QPushButton::clicked, this, [this, m = g.second] { m_muscleFilter = m; rebuild(); });
        chips->addWidget(b);
    }
    chips->addStretch();
    auto *chipScroll = new QScrollArea(this);
    chipScroll->setWidget(chipHost);
    chipScroll->setWidgetResizable(true);
    chipScroll->setFrameShape(QFrame::NoFrame);
    chipScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    chipScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    chipScroll->setFixedHeight(chipHost->sizeHint().height() + 4);
    chipScroll->viewport()->setAutoFillBackground(false);
    chipHost->setAutoFillBackground(false);
    root->addWidget(chipScroll);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    m_container = new QWidget(scroll);
    m_grid = new QGridLayout(m_container);
    m_grid->setSpacing(14);
    m_grid->setContentsMargins(0, 0, 4, 24);
    scroll->setWidget(m_container);
    root->addWidget(scroll, 1);
    connect(m_search, &QLineEdit::textChanged, this, &LibraryPage::rebuild);
    connect(m_ctx, &AppContext::snapshotChanged, this, [this] {
        if (m_ctx->snapshot().exercises.size() != m_lastCount) rebuild();
    });
    rebuild();
}

void LibraryPage::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    const int cols = adaptive::compact() ? 2 : qMax(2, (width() - 64) / 240);
    if (cols != m_cols) rebuild();
}

void LibraryPage::rebuild()
{
    m_cols = adaptive::compact() ? 2 : qMax(2, (width() - 64) / 240);   // phones: two compact cards per row
    while (QLayoutItem *it = m_grid->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    QVector<Exercise> list = m_ctx->snapshot().exercises;
    if (list.isEmpty()) list = ExerciseCatalog::builtins();
    m_lastCount = int(m_ctx->snapshot().exercises.size());
    const QString q = m_search->text().trimmed().toLower();
    int i = 0;
    for (const Exercise &e : list) {
        if (m_mode == QLatin1String("gym") && e.mode == TrainingMode::Home) continue;
        if (m_mode == QLatin1String("home") && e.mode == TrainingMode::Gym) continue;
        if (m_muscleFilter && !(e.allMuscles() & m_muscleFilter)) continue;
        if (!q.isEmpty() && !e.name.toLower().contains(q) && !muscleNames(e.allMuscles()).join(' ').toLower().contains(q)) continue;
        auto *c = new ExerciseCard(e, m_container);
        connect(c, &ExerciseCard::clicked, this, [this](const Exercise &ex) {
            ExerciseDialog dlg(m_ctx, ex, window());
            connect(&dlg, &ExerciseDialog::addToWorkout, this, &LibraryPage::addToWorkout);
            if (adaptive::compact()) {   // phone: full-screen sheet, player above the details
                adaptive::apply(&dlg, true);
                dlg.setWindowState(Qt::WindowMaximized);
            }
            dlg.exec();
        });
        m_grid->addWidget(c, i / m_cols, i % m_cols);
        ++i;
    }
    if (i == 0) m_grid->addWidget(label(tr("No exercises match."), "muted", m_container), 0, 0);
    m_grid->setRowStretch(i / m_cols + 1, 1);
}

// ================================================================ PlanList

PlanList::PlanList(QWidget *parent) : QListWidget(parent)
{
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setSelectionMode(QAbstractItemView::SingleSelection);
}

void PlanList::dragEnterEvent(QDragEnterEvent *e) { e->acceptProposedAction(); }
void PlanList::dragMoveEvent(QDragMoveEvent *e) { e->acceptProposedAction(); }

void PlanList::dropEvent(QDropEvent *e)
{
    auto *src = qobject_cast<QListWidget *>(e->source());
    if (src && src != this && src->currentItem()) {
        const QModelIndex at = indexAt(e->position().toPoint());
        emit exerciseDropped(src->currentItem()->data(Qt::UserRole).toInt(), at.isValid() ? at.row() : count());
        e->acceptProposedAction();
        return;
    }
    QListWidget::dropEvent(e);
    emit reordered();
}

// ================================================================ BuilderPage

BuilderPage::BuilderPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    setProperty("page", true);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 28, 32, 24);
    root->setSpacing(14);
    auto *head = new QHBoxLayout();
    adaptive::stackOnPhone(head);
    auto *titles = new QVBoxLayout();
    titles->addWidget(label(tr("Build your workout"), "h1", this));
    titles->addWidget(label(platform::isMobile() ? tr("Tap an exercise to add it to your plan. Hold and drag inside the plan to reorder.")
                                                 : tr("Drag exercises into your plan (or double-click). Drag inside the plan to reorder."),
                             "muted", this));
    head->addLayout(titles, 1);
    for (const auto &[mode, text] : {std::pair<TrainingMode, QString>{TrainingMode::Gym, tr("Gym")}, {TrainingMode::Home, tr("Home")}}) {
        auto *b = button(text, tr("%1 exercises").arg(text), this, "chip");
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setProperty("mode", int(mode));
        connect(b, &QPushButton::clicked, this, [this, m = mode] { m_mode = m; rebuildLibrary(); });
        head->addWidget(b);
        m_modeButtons << b;
    }
    auto *templates = new QComboBox(this);
    templates->addItem(tr("Templates…"));
    templates->addItem(tr("Push day"), QStringList{"bench_press", "overhead_press", "dip", "lateral_raise", "tricep_extension"});
    templates->addItem(tr("Pull day"), QStringList{"deadlift", "pull_up", "barbell_row", "face_pull", "bicep_curl"});
    templates->addItem(tr("Leg day"), QStringList{"barbell_squat", "romanian_deadlift", "leg_press", "leg_curl", "calf_raise"});
    templates->addItem(tr("Home full body"), QStringList{"push_up", "bodyweight_squat", "lunge", "plank", "burpee", "mountain_climber"});
    templates->addItem(tr("Home cardio"), QStringList{"jumping_jack", "jump_rope", "burpee", "mountain_climber"});
    templates->setToolTip(tr("Start from a template"));
    connect(templates, &QComboBox::activated, this, [this, templates](int i) {
        if (i > 0) applyTemplate(templates->itemData(i).toStringList());
        templates->setCurrentIndex(0);
    });
    head->addWidget(templates);
    root->addLayout(head);

    auto *body = new QHBoxLayout();
    adaptive::stackOnPhone(body);
    body->setSpacing(16);
    // library column
    auto *libCard = card(this);
    auto *ll = new QVBoxLayout(libCard);
    ll->setContentsMargins(16, 14, 16, 14);
    ll->addWidget(label(tr("EXERCISES"), "eyebrow", libCard));
    m_search = new QLineEdit(libCard);
    m_search->setPlaceholderText(tr("Search…"));
    m_search->setClearButtonEnabled(true);
    ll->addWidget(m_search);
    m_library = new QListWidget(libCard);
    m_library->setDragEnabled(true);
    m_library->setDragDropMode(QAbstractItemView::DragOnly);
    m_library->setIconSize(QSize(56, 56));
    m_library->setToolTip(tr("Drag to the plan or double-click to add"));
    ll->addWidget(m_library, 1);
    body->addWidget(libCard, 4);
    // plan column
    auto *planCard = card(this);
    auto *pl = new QVBoxLayout(planCard);
    pl->setContentsMargins(16, 14, 16, 14);
    pl->addWidget(label(tr("YOUR PLAN"), "eyebrow", planCard));
    m_planList = new PlanList(planCard);
    m_planList->setIconSize(QSize(48, 48));
    m_planList->setToolTip(tr("Drop exercises here · drag to reorder · Delete to remove"));
    pl->addWidget(m_planList, 1);
    m_summary = label(QString(), "muted", planCard);
    pl->addWidget(m_summary);
    body->addWidget(planCard, 5);
    // editor column
    auto *editCard = card(this);
    auto *el = new QVBoxLayout(editCard);
    el->setContentsMargins(18, 14, 18, 14);
    el->setSpacing(10);
    el->addWidget(label(tr("SETS & LOAD"), "eyebrow", editCard));
    m_editTitle = label(tr("Select an exercise in your plan"), "title", editCard);
    m_editTitle->setWordWrap(true);
    el->addWidget(m_editTitle);
    m_editor = new QWidget(editCard);
    auto *ef = new QFormLayout(m_editor);
    ef->setContentsMargins(0, 0, 0, 0);
    m_sets = new QSpinBox(m_editor);
    m_sets->setRange(1, 12);
    m_reps = new QSpinBox(m_editor);
    m_reps->setRange(1, 600);
    m_weight = new QDoubleSpinBox(m_editor);
    m_weight->setRange(0, 500);
    m_weight->setSingleStep(2.5);
    m_weight->setSuffix(tr(" kg"));
    ef->addRow(tr("Sets"), m_sets);
    ef->addRow(tr("Reps / seconds"), m_reps);
    ef->addRow(tr("Weight"), m_weight);
    el->addWidget(m_editor);
    m_suggestion = label(QString(), "muted", editCard);
    m_suggestion->setWordWrap(true);
    el->addWidget(m_suggestion);
    m_apply = button(tr("Apply suggestion"), tr("Use the progressive-overload suggestion"), editCard);
    m_remove = button(tr("Remove"), tr("Remove from plan (Delete)"), editCard, "danger");
    el->addWidget(m_apply);
    el->addWidget(m_remove);
    el->addStretch();
    el->addWidget(label(tr("WARM-UP"), "eyebrow", editCard));
    m_warmup = label(QString(), "faint", editCard);
    m_warmup->setWordWrap(true);
    el->addWidget(m_warmup);
    body->addWidget(editCard, 4);
    root->addLayout(body, 1);

    auto *foot = new QHBoxLayout();
    foot->addStretch();
    m_start = button(tr("Start workout ▶"), tr("Start the live workout (Ctrl+Enter)"), this, "primary");
    m_start->setMinimumWidth(220);
    m_start->setShortcut(QKeySequence(QStringLiteral("Ctrl+Return")));
    foot->addWidget(m_start);
    root->addLayout(foot);

    connect(m_search, &QLineEdit::textChanged, this, &BuilderPage::rebuildLibrary);
    connect(m_library, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        const Exercise e = m_ctx->snapshot().exById.value(it->data(Qt::UserRole).toInt());
        if (e.id >= 0) addExercise(e);
    });
    connect(m_planList, &PlanList::exerciseDropped, this, [this](int id, int row) {
        const Exercise e = m_ctx->snapshot().exById.value(id);
        if (e.id < 0) return;
        addExercise(e);
        if (row < m_plan.size() - 1) { m_plan.move(m_plan.size() - 1, row); rebuildPlan(); selectPlanRow(row); }
    });
    connect(m_planList, &PlanList::reordered, this, [this] {
        QVector<PlanItem> reordered;
        for (int i = 0; i < m_planList->count(); ++i) reordered << m_plan.value(m_planList->item(i)->data(Qt::UserRole + 1).toInt());
        m_plan = reordered;
        rebuildPlan();
    });
    connect(m_planList, &QListWidget::currentRowChanged, this, &BuilderPage::selectPlanRow);
    auto edit = [this] {
        const int r = m_planList->currentRow();
        if (m_syncing || r < 0 || r >= m_plan.size()) return;
        m_plan[r].sets = m_sets->value();
        m_plan[r].reps = m_reps->value();
        m_plan[r].weightKg = m_weight->value();
        m_planList->item(r)->setText(planText(m_plan[r], m_ctx->snapshot().exById.value(m_plan[r].exerciseId)));
        rebuildPlan();
    };
    connect(m_sets, &QSpinBox::valueChanged, this, edit);
    connect(m_reps, &QSpinBox::valueChanged, this, edit);
    connect(m_weight, &QDoubleSpinBox::valueChanged, this, edit);
    connect(m_apply, &QPushButton::clicked, this, [this] {
        m_sets->setValue(m_lastSuggestion.sets);
        m_reps->setValue(m_lastSuggestion.reps);
        m_weight->setValue(m_lastSuggestion.weightKg);
    });
    connect(m_remove, &QPushButton::clicked, this, [this] {
        const int r = m_planList->currentRow();
        if (r < 0) return;
        m_plan.removeAt(r);
        rebuildPlan();
        selectPlanRow(qMin(r, int(m_plan.size()) - 1));
    });
    new QShortcut(QKeySequence::Delete, m_planList, [this] { m_remove->click(); });
    connect(m_start, &QPushButton::clicked, this, [this] {
        if (m_plan.isEmpty()) return;
        ActiveWorkout w;
        w.mode = m_mode;
        w.plan = m_plan;
        emit startRequested(w);
    });
    connect(m_ctx, &AppContext::snapshotChanged, this, &BuilderPage::rebuildLibrary);
    selectPlanRow(-1);
}

void BuilderPage::startNow()
{
    if (m_plan.isEmpty()) return;
    ActiveWorkout w;
    w.mode = m_mode;
    w.plan = m_plan;
    emit startRequested(w);
}

void BuilderPage::prepare(TrainingMode mode)
{
    m_mode = mode;
    for (RippleButton *b : m_modeButtons) b->setChecked(b->property("mode").toInt() == int(mode));
    rebuildLibrary();
    rebuildPlan();
}

void BuilderPage::rebuildLibrary()
{
    m_library->clear();
    const QString q = m_search->text().trimmed().toLower();
    for (const Exercise &e : m_ctx->snapshot().exercises) {
        if (m_mode == TrainingMode::Gym && e.mode == TrainingMode::Home) continue;
        if (m_mode == TrainingMode::Home && e.mode == TrainingMode::Gym) continue;
        if (!q.isEmpty() && !e.name.toLower().contains(q)) continue;
        auto *it = new QListWidgetItem(QIcon(exerciseThumb(e, QSize(56, 56), devicePixelRatioF())),
                                       e.name + QStringLiteral("\n") + categoryName(e.category));
        it->setData(Qt::UserRole, e.id);
        it->setToolTip(e.description);
        m_library->addItem(it);
    }
}

void BuilderPage::addExercise(const Exercise &e)
{
    PlanItem p;
    p.exerciseId = e.id;
    p.slug = e.slug;
    p.sets = e.defaultSets;
    p.reps = e.defaultReps;
    p.weightKg = e.defaultWeightKg;
    m_plan.push_back(p);
    rebuildPlan();
    selectPlanRow(int(m_plan.size()) - 1);
    // pre-fill with the progressive-overload suggestion when there's history
    const int pid = m_ctx->profileId(), exId = e.id, row = int(m_plan.size()) - 1;
    const Goal goal = m_ctx->snapshot().profile.goal;
    m_ctx->db().run([pid, exId](Database &db) { return db.lastSetsFor(pid, exId); })
        .then(this, [this, e, row, goal](const QVector<SetEntry> &last) {
            if (row >= m_plan.size() || m_plan[row].exerciseId != e.id || last.isEmpty()) return;
            const OverloadSuggestion s = Progression::suggest(e, last, goal);
            m_plan[row].sets = s.sets;
            m_plan[row].reps = s.reps;
            m_plan[row].weightKg = s.weightKg;
            rebuildPlan();
            selectPlanRow(m_planList->currentRow());
        });
}

void BuilderPage::applyTemplate(const QStringList &slugs)
{
    m_plan.clear();
    rebuildPlan();
    for (const QString &slug : slugs)
        for (const Exercise &e : m_ctx->snapshot().exercises)
            if (e.slug == slug) addExercise(e);
}

void BuilderPage::applyProgramDay(const ProgramDay &day)
{
    QStringList slugs;
    for (const ProgramItem &it : day.items) slugs << it.slug;
    applyTemplate(slugs);
    for (PlanItem &p : m_plan)
        for (const ProgramItem &it : day.items)
            if (it.slug == p.slug) { p.sets = it.sets; p.reps = it.reps; }
    rebuildPlan();
}

void BuilderPage::rebuildPlan()
{
    const int keep = m_planList->currentRow();
    QSignalBlocker b(m_planList);
    m_planList->clear();
    double xp = 0;
    const double bw = m_ctx->snapshot().profile.weightKg;
    for (int i = 0; i < m_plan.size(); ++i) {
        const Exercise e = m_ctx->snapshot().exById.value(m_plan[i].exerciseId);
        auto *it = new QListWidgetItem(QIcon(exerciseThumb(e, QSize(48, 48), devicePixelRatioF())), planText(m_plan[i], e));
        it->setData(Qt::UserRole + 1, i);
        m_planList->addItem(it);
        xp += RankingEngine::exerciseScore(e, m_plan[i].reps, m_plan[i].sets, m_plan[i].weightKg, 4, bw) * RankingEngine::kXpScale;
    }
    m_planList->setCurrentRow(qMin(keep, m_planList->count() - 1));
    int sets = 0;
    for (const PlanItem &p : m_plan) sets += p.sets;
    m_summary->setText(m_plan.isEmpty() ? tr("Empty plan. Pick a template or drag exercises in.")
                                        : tr("%1 exercises · %2 sets · ≈ %3 base XP (before streak & consistency)")
                                              .arg(m_plan.size()).arg(sets).arg(qRound(xp)));
    m_start->setEnabled(!m_plan.isEmpty());
    updateWarmup();
}

void BuilderPage::selectPlanRow(int row)
{
    const bool valid = row >= 0 && row < m_plan.size();
    m_editor->setEnabled(valid);
    m_apply->setVisible(false);
    m_remove->setEnabled(valid);
    if (!valid) {
        m_editTitle->setText(tr("Select an exercise in your plan"));
        m_suggestion->clear();
        return;
    }
    if (m_planList->currentRow() != row) m_planList->setCurrentRow(row);
    const PlanItem &p = m_plan[row];
    const Exercise e = m_ctx->snapshot().exById.value(p.exerciseId);
    m_syncing = true;
    m_editTitle->setText(e.name);
    m_sets->setValue(p.sets);
    m_reps->setValue(p.reps);
    m_weight->setValue(p.weightKg);
    m_weight->setEnabled(e.weighted || e.bodyweightFactor > 0);
    m_reps->setSuffix(e.timed ? tr(" s") : QString());
    m_syncing = false;
    const int pid = m_ctx->profileId();
    const Goal goal = m_ctx->snapshot().profile.goal;
    m_ctx->db().run([pid, id = e.id](Database &db) { return db.lastSetsFor(pid, id); })
        .then(this, [this, e, goal, row](const QVector<SetEntry> &last) {
            if (m_planList->currentRow() != row) return;
            m_lastSuggestion = Progression::suggest(e, last, goal);
            const QString load = e.timed ? tr("%1 × %2 s").arg(m_lastSuggestion.sets).arg(m_lastSuggestion.reps)
                                         : tr("%1 × %2 @ %3 kg").arg(m_lastSuggestion.sets).arg(m_lastSuggestion.reps).arg(m_lastSuggestion.weightKg);
            m_suggestion->setText(tr("<b>Next:</b> %1<br>%2").arg(load, m_lastSuggestion.reason));
            m_apply->setVisible(!last.isEmpty());
        });
}

void BuilderPage::updateWarmup()
{
    MuscleMask worked = 0;
    for (const PlanItem &p : m_plan) worked |= m_ctx->snapshot().exById.value(p.exerciseId).allMuscles();
    QStringList lines;
    for (const Recommendation &r : Progression::warmup(worked))
        lines << QStringLiteral("• %1 — %2").arg(r.text, r.seconds ? tr("%1 s").arg(r.amount) : tr("×%1").arg(r.amount));
    m_warmup->setText(worked ? lines.join('\n') : tr("Add exercises to get a warm-up tailored to the muscles you'll train."));
}

// ================================================================ LivePage

LivePage::LivePage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    setProperty("page", true);
    setFocusPolicy(Qt::StrongFocus);
    auto *root = new QHBoxLayout(this);
    adaptive::stackOnPhone(root);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(20);
    m_player = new RigPlayer(this);
    root->addWidget(m_player, 3);

    auto *panel = card(this);
    panel->setMinimumWidth(380);
    panel->setMaximumWidth(480);
    auto *pl = new QVBoxLayout(panel);
    pl->setContentsMargins(22, 18, 22, 18);
    pl->setSpacing(10);
    auto *top = new QHBoxLayout();
    m_progress = label(QString(), "eyebrow", panel);
    m_timer = label(QStringLiteral("00:00"), "title", panel);
    m_timer->setToolTip(tr("Session time"));
    top->addWidget(m_progress, 1);
    top->addWidget(m_timer);
    pl->addLayout(top);
    m_name = label(QString(), "h2", panel);
    m_name->setWordWrap(true);
    pl->addWidget(m_name);
    m_target = label(QString(), "muted", panel);
    m_target->setWordWrap(true);
    pl->addWidget(m_target);

    m_setPanel = new QWidget(panel);
    auto *sp = new QVBoxLayout(m_setPanel);
    sp->setContentsMargins(0, 6, 0, 0);
    sp->setSpacing(10);
    auto *counter = new QHBoxLayout();
    m_minus = button(QStringLiteral("−"), tr("One rep less (−)"), m_setPanel);
    m_plus = button(QStringLiteral("+"), tr("One rep more (+)"), m_setPanel);
    for (RippleButton *b : {m_minus, m_plus}) b->setFixedSize(56, 56);
    auto *numCol = new QVBoxLayout();
    m_reps = label(QStringLiteral("0"), "display", m_setPanel);
    m_reps->setAlignment(Qt::AlignCenter);
    m_repsUnit = label(tr("REPS"), "eyebrow", m_setPanel);
    m_repsUnit->setAlignment(Qt::AlignCenter);
    numCol->addWidget(m_reps);
    numCol->addWidget(m_repsUnit);
    counter->addWidget(m_minus);
    counter->addLayout(numCol, 1);
    counter->addWidget(m_plus);
    sp->addLayout(counter);
    m_autoCount = button(tr("Count with the preview"), tr("Each loop of the animation adds a rep — follow along"), m_setPanel, "chip");
    m_autoCount->setCheckable(true);
    m_holdButton = button(tr("▶ Start hold"), tr("Time a hold (plank, rope…)"), m_setPanel, "chip");
    auto *aux = new QHBoxLayout();
    aux->addWidget(m_autoCount);
    aux->addWidget(m_holdButton);
    aux->addStretch();
    sp->addLayout(aux);
    auto *form = new QFormLayout();
    m_weight = new QDoubleSpinBox(m_setPanel);
    m_weight->setRange(0, 500);
    m_weight->setSingleStep(2.5);
    m_weight->setSuffix(tr(" kg"));
    m_weight->setAccessibleName(tr("Weight"));
    m_form = new StarRating(m_setPanel);
    m_plates = button(tr("Plates"), tr("Plate calculator: what to load on each side"), m_setPanel, "chip");
    connect(m_plates, &QPushButton::clicked, this, [this] {
        PlateCalculatorDialog dlg(m_weight->value(), window());
        if (adaptive::compact()) dlg.setWindowState(Qt::WindowMaximized);
        if (dlg.exec() == QDialog::Accepted) m_weight->setValue(dlg.target());
    });
    auto *weightRow = new QHBoxLayout();
    weightRow->addWidget(m_weight, 1);
    weightRow->addWidget(m_plates);
    form->addRow(tr("Weight"), weightRow);
    form->addRow(tr("Form"), m_form);
    sp->addLayout(form);
    m_complete = button(tr("Complete set ✓"), tr("Log this set (Space)"), m_setPanel, "primary");
    m_complete->setMinimumHeight(48);
    sp->addWidget(m_complete);
    pl->addWidget(m_setPanel);

    m_restPanel = new QWidget(panel);
    auto *rp = new QVBoxLayout(m_restPanel);
    rp->setContentsMargins(0, 0, 0, 0);
    m_rest = new RestTimerRing(m_restPanel);
    m_rest->setMinimumHeight(190);
    rp->addWidget(m_rest);
    // up next: the coach already demonstrates the next set while you rest
    rp->addWidget(label(tr("UP NEXT"), "eyebrow", m_restPanel), 0, Qt::AlignHCenter);
    m_nextTitle = label(QString(), "title", m_restPanel);
    m_nextTitle->setAlignment(Qt::AlignHCenter);
    m_nextTitle->setWordWrap(true);
    rp->addWidget(m_nextTitle);
    m_nextPreview = new RigView(m_restPanel);
    m_nextPreview->setCompact(true);
    m_nextPreview->setMuscles(false);
    m_nextPreview->setMinimumSize(200, 170);
    m_nextPreview->setMaximumHeight(240);
    rp->addWidget(m_nextPreview);
    auto *restBtns = new QHBoxLayout();
    m_addRest = button(tr("+15 s"), tr("Add 15 seconds"), m_restPanel, "chip");
    m_skipRest = button(tr("Skip rest"), tr("Start the next set now (S)"), m_restPanel, "chip");
    restBtns->addStretch();
    restBtns->addWidget(m_addRest);
    restBtns->addWidget(m_skipRest);
    restBtns->addStretch();
    rp->addLayout(restBtns);
    m_restPanel->hide();
    pl->addWidget(m_restPanel);

    m_hint = label(QString(), "faint", panel);
    m_hint->setWordWrap(true);
    pl->addWidget(m_hint);
    m_doneList = label(QString(), "muted", panel);
    m_doneList->setWordWrap(true);
    pl->addWidget(m_doneList, 1);
    auto *nav = new QHBoxLayout();
    m_prev = button(tr("◀ Prev"), tr("Previous exercise"), panel, "ghost");
    m_undo = button(tr("Undo set"), tr("Remove the last logged set"), panel, "ghost");
    m_next = button(tr("Next ▶"), tr("Next exercise (N)"), panel, "ghost");
    nav->addWidget(m_prev);
    nav->addWidget(m_undo);
    nav->addWidget(m_next);
    pl->addLayout(nav);
    m_finish = button(tr("Finish workout"), tr("Finish and collect XP"), panel);
    pl->addWidget(m_finish);
    root->addWidget(panel, 2);

    connect(m_minus, &QPushButton::clicked, this, [this] { setReps(m_repCount - 1); });
    connect(m_plus, &QPushButton::clicked, this, [this] { setReps(m_repCount + 1); });
    connect(m_player->view(), &RigView::repCompleted, this, [this] {
        if (m_autoCount->isChecked() && m_setPanel->isVisible()) {
            setReps(m_repCount + 1);
            m_ctx->sound().play(QStringLiteral("click"));
            platform::vibrate(15);
            // coach voice counts down the last reps of the target
            const ActiveWorkout &w = m_ctx->workouts().current();
            if (w.isValid() && !w.plan.isEmpty()) {
                const int target = w.plan[qBound(0, w.currentItem, int(w.plan.size()) - 1)].reps;
                const int left = target - m_repCount;
                if (left == 3) m_ctx->sound().say(tr("Three more"));
                else if (left == 1) m_ctx->sound().say(tr("Last one"));
                else if (left == 0) m_ctx->sound().say(tr("Done. Log the set"));
            }
        }
    });
    connect(m_holdButton, &QPushButton::clicked, this, [this] {
        m_holding = !m_holding;
        m_holdButton->setText(m_holding ? tr("■ Stop hold") : tr("▶ Start hold"));
        if (m_holding) { m_holdStart = AnimClock::instance().now(); m_ctx->sound().play(QStringLiteral("go")); }
    });
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double) {
        if (!isVisible() || !m_ctx->workouts().active()) return;
        const qint64 secs = m_ctx->workouts().current().startedAt.secsTo(QDateTime::currentDateTime());
        m_timer->setText(QStringLiteral("%1:%2").arg(secs / 60, 2, 10, QChar('0')).arg(secs % 60, 2, 10, QChar('0')));
        if (m_holding) setReps(int(t - m_holdStart));
    });
    connect(m_complete, &QPushButton::clicked, this, &LivePage::completeSet);
    connect(m_rest, &RestTimerRing::countdownTick, this, [this](int left) {
        if (left > 0 && left <= 3) m_ctx->sound().play(QStringLiteral("tick"));
    });
    connect(m_rest, &RestTimerRing::finished, this, [this] {
        m_ctx->sound().play(QStringLiteral("go"));
        platform::vibrate(140);   // rest over: feel it with the phone in a pocket
        {
            const ActiveWorkout &w = m_ctx->workouts().current();
            if (w.isValid() && !w.plan.isEmpty()) {
                const PlanItem &p = w.plan[qBound(0, w.currentItem, int(w.plan.size()) - 1)];
                const auto &ex = m_ctx->snapshot().exById;
                m_ctx->sound().say(ex.contains(p.exerciseId) ? tr("Go! %1, %2 reps").arg(ex.value(p.exerciseId).name).arg(p.reps)
                                                             : tr("Go!"));
            }
        }
        endRest();
        m_complete->setFocus();
    });
    connect(m_addRest, &QPushButton::clicked, this, [this] { m_rest->addSeconds(15); });
    connect(m_skipRest, &QPushButton::clicked, this, [this] { m_rest->stop(); emit m_rest->finished(); });
    connect(m_prev, &QPushButton::clicked, this, [this] {
        m_ctx->workouts().setCurrentItem(m_ctx->workouts().current().currentItem - 1);
        loadCurrent();
    });
    connect(m_next, &QPushButton::clicked, this, [this] {
        m_ctx->workouts().setCurrentItem(m_ctx->workouts().current().currentItem + 1);
        loadCurrent();
    });
    connect(m_undo, &QPushButton::clicked, this, [this] { m_ctx->workouts().undoLastSet(); loadCurrent(); });
    connect(m_finish, &QPushButton::clicked, this, &LivePage::finishWorkout);
}

void LivePage::keyPressEvent(QKeyEvent *e)
{
    switch (e->key()) {
    case Qt::Key_Space: if (m_setPanel->isVisible()) completeSet(); return;
    case Qt::Key_Plus: case Qt::Key_Equal: setReps(m_repCount + 1); return;
    case Qt::Key_Minus: setReps(m_repCount - 1); return;
    case Qt::Key_N: m_next->click(); return;
    case Qt::Key_S: if (m_restPanel->isVisible()) m_skipRest->click(); return;
    default: QWidget::keyPressEvent(e);
    }
}

void LivePage::begin()
{
    m_finishing = false;
    endRest();
    loadCurrent();
    setFocus();
}

int LivePage::setsDoneFor(int planIndex) const
{
    const ActiveWorkout &w = m_ctx->workouts().current();
    if (planIndex < 0 || planIndex >= w.plan.size()) return 0;
    int n = 0;
    for (const SetEntry &s : w.done)
        if (s.exerciseId == w.plan[planIndex].exerciseId) ++n;
    return n;
}

void LivePage::setReps(int r)
{
    m_repCount = qMax(0, r);
    m_reps->setText(QString::number(m_repCount));
}

void LivePage::loadCurrent()
{
    const ActiveWorkout &w = m_ctx->workouts().current();
    if (!w.isValid()) return;
    const int i = qBound(0, w.currentItem, int(w.plan.size()) - 1);
    const PlanItem &p = w.plan[i];
    const Exercise e = m_ctx->snapshot().exById.value(p.exerciseId);
    m_player->setExercise(e);
    m_player->setAvatarLook(m_ctx->settings().previewUsesAvatar(), m_ctx->snapshot().profile.look);
    const int done = setsDoneFor(i);
    m_progress->setText(tr("EXERCISE %1 OF %2 · %3").arg(i + 1).arg(w.plan.size()).arg(modeName(w.mode).toUpper()));
    m_name->setText(e.name);
    m_target->setText(e.timed ? tr("Set %1 of %2 · target %3 s").arg(qMin(done + 1, p.sets)).arg(p.sets).arg(p.reps)
                              : tr("Set %1 of %2 · target %3 reps%4").arg(qMin(done + 1, p.sets)).arg(p.sets).arg(p.reps)
                                    .arg(p.weightKg > 0 ? tr(" @ %1 kg").arg(p.weightKg) : QString()));
    m_repsUnit->setText(e.timed ? tr("SECONDS") : tr("REPS"));
    m_holdButton->setVisible(e.timed);
    m_autoCount->setVisible(!e.timed);
    m_weight->setEnabled(e.weighted || e.bodyweightFactor > 0);
    m_weight->setValue(p.weightKg);
    m_plates->setVisible(usesBarbell(e));
    setReps(e.timed ? 0 : p.reps);
    m_form->setValue(0);
    m_prev->setEnabled(i > 0);
    m_next->setEnabled(i < w.plan.size() - 1);
    m_hint->setText(done >= p.sets ? tr("All planned sets done — extra sets still count. Press Next or Finish.")
                                   : tr("Space = complete set · +/− = reps · F = flip view"));
    QStringList lines;
    for (const SetEntry &s : w.done)
        if (s.exerciseId == p.exerciseId)
            lines << tr("Set %1: %2%3%4").arg(s.setIndex + 1).arg(s.reps).arg(e.timed ? tr(" s") : tr(" reps"))
                         .arg(s.weightKg > 0 ? tr(" @ %1 kg").arg(s.weightKg) : QString())
                     + (s.formScore ? QStringLiteral("  ") + QString(s.formScore, QChar(0x2605)) : QString());
    m_doneList->setText(lines.isEmpty() ? tr("No sets logged for this exercise yet.") : lines.join('\n'));
    m_finish->setEnabled(!w.done.isEmpty());
    m_undo->setEnabled(!w.done.isEmpty());
}

void LivePage::completeSet()
{
    const ActiveWorkout &w = m_ctx->workouts().current();
    if (!w.isValid() || m_repCount <= 0) {
        m_hint->setText(tr("Count at least one rep first."));
        return;
    }
    if (m_holding) m_holdButton->click();
    platform::vibrate(35);
    const int i = qBound(0, w.currentItem, int(w.plan.size()) - 1);
    const PlanItem &p = w.plan[i];
    SetEntry s;
    s.exerciseId = p.exerciseId;
    s.exerciseSlug = p.slug;
    s.setIndex = setsDoneFor(i);
    s.reps = m_repCount;
    s.weightKg = m_weight->isEnabled() ? m_weight->value() : 0.0;
    s.formScore = m_form->value();
    s.completedAt = QDateTime::currentDateTime();
    m_ctx->workouts().logSet(s);
    m_ctx->sound().play(QStringLiteral("rest"));
    m_ctx->sound().say(tr("Nice set. Rest"));
    const bool exerciseDone = setsDoneFor(i) >= p.sets;
    if (exerciseDone && i < w.plan.size() - 1) m_ctx->workouts().setCurrentItem(i + 1);
    loadCurrent();
    const bool allDone = [&] {
        for (int k = 0; k < w.plan.size(); ++k) if (setsDoneFor(k) < w.plan[k].sets) return false;
        return true;
    }();
    if (allDone) {
        m_hint->setText(tr("Plan complete! Finish to collect your XP — or keep going."));
        m_ctx->sound().say(tr("Plan complete. Great work!"));
        m_finish->setProperty("kind", "primary");
        m_finish->style()->unpolish(m_finish);
        m_finish->style()->polish(m_finish);
        return;
    }
    showRest();
}

// Rest takes over the screen on phones: big countdown ring, then the next set's coach preview.
void LivePage::showRest()
{
    const ActiveWorkout &w = m_ctx->workouts().current();
    if (w.isValid() && !w.plan.isEmpty()) {
        const int i = qBound(0, w.currentItem, int(w.plan.size()) - 1);
        const PlanItem &p = w.plan[i];
        const Exercise e = m_ctx->snapshot().exById.value(p.exerciseId);
        const QString load = p.weightKg > 0 ? tr(" @ %1 kg").arg(p.weightKg) : QString();
        m_nextTitle->setText(tr("%1 · set %2 of %3 · %4 %5%6").arg(e.name).arg(setsDoneFor(i) + 1).arg(p.sets).arg(p.reps)
                                 .arg(e.timed ? tr("s") : tr("reps"), load));
        m_nextPreview->setExercise(e);
        m_nextPreview->setPlaying(true);
    }
    m_setPanel->hide();
    if (adaptive::compact()) {
        m_player->hide();
        m_rest->setMinimumHeight(260);
    }
    m_restPanel->show();
    m_rest->start(m_ctx->settings().restSeconds());
}

void LivePage::endRest()
{
    m_restPanel->hide();
    m_nextPreview->setPlaying(false);
    m_player->show();
    m_rest->setMinimumHeight(190);
    m_setPanel->show();
}

void LivePage::finishWorkout()
{
    if (m_finishing || m_ctx->workouts().current().done.isEmpty()) return;
    m_finishing = true;
    m_finish->setEnabled(false);
    m_finish->setText(tr("Scoring…"));
    m_rest->stop();
    m_ctx->workouts().finish().then(this, [this](const SessionResult &r) {
        m_finish->setText(tr("Finish workout"));
        m_finish->setProperty("kind", QVariant());
        m_finishing = false;
        if (!r.ok) {
            QMessageBox::warning(this, tr("Could not save workout"), r.error);
            return;
        }
        emit finished(r);
    });
}

// ================================================================ XpChipRow

XpChipRow::XpChipRow(QWidget *parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    setAccessibleName(tr("XP breakdown"));
}

QVector<QRectF> XpChipRow::layoutChips(double width) const
{
    QFont f = font();
    f.setPixelSize(Theme::instance().px(13));
    f.setBold(true);
    const QFontMetricsF fm(f);
    QVector<QRectF> out;
    double x = 0, y = 0;
    const double h = fm.height() + 12, gap = 8;
    for (const Chip &c : m_chips) {
        const double w = fm.horizontalAdvance(c.text) + 24;
        if (x > 0 && x + w > width) { x = 0; y += h + gap; }
        out << QRectF(x, y, w, h);
        x += w + gap;
    }
    return out;
}

int XpChipRow::heightForWidth(int w) const
{
    const QVector<QRectF> r = layoutChips(qMax(120, w));
    return r.isEmpty() ? 0 : int(r.last().bottom()) + 2;
}

void XpChipRow::setChips(const QVector<Chip> &chips)
{
    m_chips = chips;
    QStringList spoken;
    for (const Chip &c : chips) spoken << c.text;
    setAccessibleDescription(spoken.join(QStringLiteral(", ")));
    updateGeometry();
    if (Theme::instance().reduceMotion()) { m_t = 1.0; update(); return; }
    auto *a = new QVariantAnimation(this);
    a->setDuration(Theme::instance().animMs(500 + 180 * int(chips.size())));
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_t = v.toDouble(); update(); });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void XpChipRow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    QFont f = font();
    f.setPixelSize(Theme::instance().px(13));
    f.setBold(true);
    p.setFont(f);
    const QVector<QRectF> rs = layoutChips(width());
    const int n = int(m_chips.size());
    for (int i = 0; i < n; ++i) {
        // each chip pops in on its own slot of the animation
        const double start = n > 1 ? 0.55 * i / (n - 1) : 0.0;
        const double k = qBound(0.0, (m_t - start) / 0.45, 1.0);
        if (k <= 0) continue;
        const double e = 1 - std::pow(1 - k, 3);
        QRectF r = rs[i].translated(0, (1 - e) * 10);
        p.setOpacity(e);
        const bool acc = m_chips[i].accent;
        QColor fill = acc ? t.accent : t.surface2;
        if (acc) fill.setAlphaF(0.16);
        p.setPen(QPen(acc ? t.accent : t.borderStrong, 1));
        p.setBrush(fill);
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), r.height() / 2, r.height() / 2);
        p.setPen(acc ? t.accentHover : t.text);
        p.drawText(r, Qt::AlignCenter, m_chips[i].text);
    }
}

// ================================================================ SummaryPage

SummaryPage::SummaryPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    setProperty("page", true);
    auto *root = new QHBoxLayout(this);
    adaptive::stackOnPhone(root);
    root->setContentsMargins(40, 32, 40, 32);
    root->setSpacing(28);
    auto *left = new QVBoxLayout();
    left->setSpacing(12);
    left->addWidget(label(tr("WORKOUT COMPLETE"), "eyebrow", this));
    m_xp = label(QStringLiteral("+0 XP"), "display", this);
    left->addWidget(m_xp);
    m_breakdown = new XpChipRow(this);
    left->addWidget(m_breakdown);
    auto *barRow = new QHBoxLayout();
    m_emblem = new EmblemWidget(this);
    m_emblem->setFixedSize(110, 110);
    barRow->addWidget(m_emblem);
    auto *barCol = new QVBoxLayout();
    m_leagueLabel = label(QString(), "h2", this);
    m_bar = new XpBar(this);
    barCol->addWidget(m_leagueLabel);
    barCol->addWidget(m_bar);
    barRow->addLayout(barCol, 1);
    left->addLayout(barRow);
    m_stats = label(QString(), "title", this);
    left->addWidget(m_stats);
    left->addWidget(label(tr("QUESTS & TROPHIES"), "eyebrow", this));
    m_questBox = new QWidget(this);
    m_questLayout = new QVBoxLayout(m_questBox);
    m_questLayout->setContentsMargins(0, 0, 0, 0);
    m_questLayout->setSpacing(6);
    left->addWidget(m_questBox);
    left->addWidget(label(tr("COOL-DOWN"), "eyebrow", this));
    m_cooldown = label(QString(), "faint", this);
    m_cooldown->setWordWrap(true);
    left->addWidget(m_cooldown);
    left->addStretch();
    auto *btns = new QHBoxLayout();
    auto *share = button(tr("Export rank card"), tr("Save a shareable PNG"), this);
    auto *story = button(tr("Share story"), tr("A 1080×1920 story card of this workout"), this);
    auto *done = button(tr("Back to dashboard"), tr("Done (Enter)"), this, "primary");
    done->setDefault(true);
    btns->addWidget(story);
    btns->addWidget(share);
    btns->addStretch();
    btns->addWidget(done);
    left->addLayout(btns);
    root->addLayout(left, 3);
    m_avatar = new AvatarWidget(this);
    m_avatar->setMinimumSize(180, 180);
    m_avatar->setMaximumSize(300, 300);
    root->addWidget(m_avatar, 2, Qt::AlignCenter);
    connect(done, &QPushButton::clicked, this, &SummaryPage::done);
    connect(share, &QPushButton::clicked, this, &SummaryPage::exportRankCard);
    connect(story, &QPushButton::clicked, this, [this] {
        QStringList lines;
        QHash<int, QPair<int, int>> per;   // exercise → sets, reps
        QVector<int> order;
        for (const SetEntry &e : m_last.session.sets) {
            if (!per.contains(e.exerciseId)) order << e.exerciseId;
            per[e.exerciseId].first += 1;
            per[e.exerciseId].second += e.reps;
        }
        for (int id : order)
            lines << tr("%1 — %2 sets, %3 reps").arg(m_ctx->snapshot().exById.value(id).name).arg(per[id].first).arg(per[id].second);
        emit shareStory(Exporter::renderStoryCard(m_last, m_ctx->card(), lines));
    });
}

// Crimson "PR" seal for personal records on the summary.
static QPixmap prBadge(int size, qreal dpr)
{
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QRadialGradient g(QPointF(size * 0.35, size * 0.3), size * 0.8);
    g.setColorAt(0, QColor(0xFF6B78));
    g.setColorAt(1, QColor(0xB3121F));
    p.setPen(QPen(QColor(255, 255, 255, 60), 1));
    p.setBrush(g);
    p.drawEllipse(QRectF(1, 1, size - 2, size - 2));
    QFont f;
    f.setPixelSize(int(size * 0.40));
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, 0, size, size), Qt::AlignCenter, QStringLiteral("PR"));
    return pm;
}

void SummaryPage::present(const SessionResult &r)
{
    m_last = r;
    const QLocale loc;
    m_emblem->setLeague(r.newLeague);
    m_leagueLabel->setText(Leagues::at(r.newLeague).name());
    m_bar->setLeague(r.oldLeague);
    m_bar->setValueImmediate(r.oldProgress);
    m_bar->setCaption(tr("%1 XP").arg(loc.toString(r.oldXp)), tr("+%1").arg(loc.toString(r.newXp - r.oldXp)));
    QTimer::singleShot(Theme::instance().animMs(500), this, [this, r] {
        m_bar->setLeague(r.newLeague);
        m_bar->animateTo(r.newProgress, r.newLeague - r.oldLeague, 1600);
    });
    // count the XP up
    auto *count = new QVariantAnimation(this);
    count->setDuration(Theme::instance().animMs(1500));
    count->setStartValue(0);
    count->setEndValue(int(r.sessionXp + r.bonusXp));
    count->setEasingCurve(QEasingCurve::OutCubic);
    connect(count, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_xp->setText(tr("+%1 XP").arg(QLocale().toString(v.toInt()))); });
    count->start(QAbstractAnimation::DeleteWhenStopped);
    if (Theme::instance().reduceMotion()) m_xp->setText(tr("+%1 XP").arg(loc.toString(r.sessionXp + r.bonusXp)));

    QVector<XpChipRow::Chip> chips{{tr("Workout %1 pts").arg(loc.toString(qRound(r.baseScore))), false}};
    if (r.streakMult > 1.004) chips.push_back({tr("Streak ×%1").arg(loc.toString(r.streakMult, 'f', 2)), true});
    if (r.consistency > 1.004) chips.push_back({tr("Consistency ×%1").arg(loc.toString(r.consistency, 'f', 2)), true});
    if (r.bonusXp > 0) chips.push_back({tr("Bonus +%1").arg(loc.toString(r.bonusXp)), true});
    m_breakdown->setChips(chips);
    const qint64 secs = r.session.startedAt.secsTo(r.session.endedAt);
    m_stats->setText(tr("%1 · %2 sets · %3 kg moved · streak %4 days")
                         .arg(secs < 60 ? tr("under 1 min") : tr("%1 min").arg(secs / 60)).arg(r.session.sets.size()).arg(loc.toString(qRound64(r.session.totalVolumeKg))).arg(r.streak));
    // rebuild the reward list: drawn icons (quest seal / real trophy art), never emoji
    while (QLayoutItem *it = m_questLayout->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    const qreal dpr = devicePixelRatioF();
    auto addRow = [&](const QPixmap &icon, const QString &text) {
        auto *row = new QWidget(m_questBox);
        auto *h = new QHBoxLayout(row);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        auto *ic = new QLabel(row);
        ic->setPixmap(icon);
        ic->setFixedSize(30, 30);
        h->addWidget(ic);
        auto *tx = label(text, "muted", row);
        tx->setWordWrap(true);
        h->addWidget(tx, 1);
        m_questLayout->addWidget(row);
    };
    for (const QuestReward &qr : r.quests) addRow(questSeal(30, dpr), tr("%1  (+%2 XP)").arg(qr.title).arg(qr.xp));
    for (const QString &t : r.newTrophies) addRow(art::trophyPixmap(t, 30, {}, dpr), tr("Trophy unlocked: %1").arg(trophyTitle(t)));
    const QVector<PersonalRecord> prs = personalRecords(m_ctx->snapshot().sessions, r.session, m_ctx->snapshot().exById);
    for (const PersonalRecord &pr : prs) {
        const QString name = m_ctx->snapshot().exById.value(pr.exerciseId).name;
        QString what;
        if (pr.kind == QLatin1String("e1rm")) what = tr("new best est. 1RM %1 kg (was %2)").arg(pr.value, 0, 'f', 1).arg(pr.previous, 0, 'f', 1);
        else if (pr.kind == QLatin1String("weight")) what = tr("heaviest set %1 kg (was %2)").arg(pr.value, 0, 'f', 1).arg(pr.previous, 0, 'f', 1);
        else if (pr.kind == QLatin1String("volume")) what = tr("best session volume %1 kg").arg(loc.toString(qRound64(pr.value)));
        else what = tr("most reps %1 (was %2)").arg(int(pr.value)).arg(int(pr.previous));
        addRow(prBadge(30, dpr), tr("Personal record · %1: %2").arg(name, what));
    }
    if (!prs.isEmpty()) platform::vibrate(70);
    if (r.quests.isEmpty() && r.newTrophies.isEmpty() && prs.isEmpty())
        m_questLayout->addWidget(label(tr("No quests completed this time — check the dashboard for today's."), "muted", m_questBox));
    QStringList cd;
    for (const Recommendation &c : Progression::cooldown(r.worked))
        cd << QStringLiteral("• %1 — %2").arg(c.text, c.seconds ? tr("%1 s").arg(c.amount) : tr("×%1").arg(c.amount));
    m_cooldown->setText(cd.join('\n'));
    m_avatar->setLook(art::evolveLook(m_ctx->snapshot().profile.look, r.newLeague), r.newLeague);
    QTimer::singleShot(Theme::instance().animMs(700), m_avatar, &AvatarWidget::playCelebrate);
}

} // namespace mom
