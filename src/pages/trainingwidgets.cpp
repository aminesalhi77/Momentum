// src/pages/trainingwidgets.cpp
#include "trainingwidgets.h"
#include "appcontext.h"
#include "fx.h"
#include "gauges.h"
#include "theme.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>

namespace mom {

namespace {
QLabel *lab(const QString &t, const char *role, QWidget *p)
{
    auto *l = new QLabel(t, p);
    l->setProperty("role", role);
    l->setWordWrap(true);
    return l;
}

QColor plateColor(double kg)
{
    // IWF competition colours
    if (kg >= 25) return QColor(0xD7263D);
    if (kg >= 20) return QColor(0x2563EB);
    if (kg >= 15) return QColor(0xEAB308);
    if (kg >= 10) return QColor(0x16A34A);
    if (kg >= 5) return QColor(0xF1F5F9);
    if (kg >= 2.5) return QColor(0x1F2937);
    return QColor(0x94A3B8);
}

QString kg(double v)
{
    return QLocale().toString(v, 'f', std::abs(v - std::round(v)) < 0.01 ? 0 : (std::abs(v * 2 - std::round(v * 2)) < 0.01 ? 1 : 2));
}
} // namespace

// ================================================================ PlateView

PlateView::PlateView(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(120);
    setAccessibleName(tr("Plates on the bar"));
}

void PlateView::setLoad(const PlateLoad &l, double barKg)
{
    m_load = l;
    m_bar = barKg;
    update();
}

void PlateView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(8, 8, -8, -8);
    const double cy = r.center().y();
    const double h = r.height();
    // bar: shaft in the middle, sleeves to both sides
    QLinearGradient steel(0, cy - h * 0.05, 0, cy + h * 0.05);
    steel.setColorAt(0, QColor(0xE2E8F0));
    steel.setColorAt(0.5, QColor(0x94A3B8));
    steel.setColorAt(1, QColor(0x475569));
    p.setPen(Qt::NoPen);
    p.setBrush(steel);
    p.drawRoundedRect(QRectF(r.left(), cy - h * 0.035, r.width(), h * 0.07), 3, 3);
    const double collar = r.width() * 0.30;
    for (int side : {-1, 1}) {
        const double x0 = r.center().x() + side * collar;
        p.setBrush(QColor(0xCBD5E1));
        p.drawRoundedRect(QRectF(x0 - (side < 0 ? 10 : 0), cy - h * 0.09, 10, h * 0.18), 2, 2);
        double x = x0 + side * 12;
        for (double plate : m_load.perSide) {
            const double ph = h * (0.42 + 0.58 * std::min(1.0, plate / 25.0));
            const double pw = std::max(7.0, r.width() * (plate >= 10 ? 0.028 : 0.018));
            const QRectF pr(side > 0 ? x : x - pw, cy - ph / 2, pw, ph);
            QLinearGradient g(pr.topLeft(), pr.topRight());
            const QColor c = plateColor(plate);
            g.setColorAt(0, c.lighter(125));
            g.setColorAt(1, c.darker(150));
            p.setBrush(g);
            p.setPen(QPen(QColor(0, 0, 0, 120), 1));
            p.drawRoundedRect(pr, 3, 3);
            x += side * (pw + 2);
        }
    }
}

// ================================================================ PlateCalculatorDialog

PlateCalculatorDialog::PlateCalculatorDialog(double targetKg, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("Plate calculator"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 18);
    root->setSpacing(12);
    root->addWidget(lab(tr("Plate calculator"), "h2", this));
    auto *form = new QFormLayout();
    m_target = new QDoubleSpinBox(this);
    m_target->setRange(0, 500);
    m_target->setSingleStep(2.5);
    m_target->setSuffix(tr(" kg"));
    m_target->setValue(targetKg);
    m_bar = new QComboBox(this);
    m_bar->addItem(tr("Olympic bar · 20 kg"), 20.0);
    m_bar->addItem(tr("Women's bar · 15 kg"), 15.0);
    m_bar->addItem(tr("Technique bar · 10 kg"), 10.0);
    form->addRow(tr("Total weight"), m_target);
    form->addRow(tr("Bar"), m_bar);
    root->addLayout(form);
    m_view = new PlateView(this);
    root->addWidget(m_view, 1);
    m_text = lab(QString(), "title", this);
    m_text->setAlignment(Qt::AlignCenter);
    root->addWidget(m_text);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    bb->button(QDialogButtonBox::Ok)->setText(tr("Use this weight"));
    bb->button(QDialogButtonBox::Ok)->setProperty("kind", "primary");
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(bb);
    connect(m_target, &QDoubleSpinBox::valueChanged, this, &PlateCalculatorDialog::recompute);
    connect(m_bar, &QComboBox::currentIndexChanged, this, &PlateCalculatorDialog::recompute);
    resize(520, 420);
    recompute();
}

double PlateCalculatorDialog::target() const { return m_target->value(); }

void PlateCalculatorDialog::recompute()
{
    const double bar = m_bar->currentData().toDouble();
    const PlateLoad l = platesFor(m_target->value(), bar);
    m_view->setLoad(l, bar);
    QStringList parts;
    for (double p : l.perSide) parts << kg(p);
    QString t = parts.isEmpty() ? tr("Just the bar (%1 kg)").arg(kg(bar)) : tr("Each side: %1").arg(parts.join(QStringLiteral(" + ")));
    if (l.remainder > 0.01) t += QStringLiteral("\n") + tr("Closest loadable: %1 kg").arg(kg(l.achieved));
    m_text->setText(t);
}

// ================================================================ ProgramPickerDialog

ProgramPickerDialog::ProgramPickerDialog(const QString &current, QWidget *parent) : QDialog(parent), m_key(current)
{
    setWindowTitle(tr("Training programs"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 18);
    root->setSpacing(12);
    root->addWidget(lab(tr("Pick a training program"), "h2", this));
    root->addWidget(lab(tr("Momentum lines up each day's workout for you. You can still edit it before starting."), "muted", this));
    for (const Program &p : Programs::all()) {
        auto *card = new QFrame(this);
        card->setProperty("card", "soft");
        auto *g = new QGridLayout(card);
        g->setContentsMargins(16, 12, 16, 12);
        g->addWidget(lab(p.name, "title", card), 0, 0);
        g->addWidget(lab(tr("%1 · %2 days a week · %3-day rotation").arg(p.level).arg(p.daysPerWeek).arg(p.days.size()),
                         "eyebrow", card), 1, 0);
        g->addWidget(lab(p.description, "muted", card), 2, 0);
        auto *pick = new QPushButton(p.key == current ? tr("Current") : tr("Choose"), card);
        pick->setProperty("kind", p.key == current ? "ghost" : "primary");
        pick->setEnabled(p.key != current);
        g->addWidget(pick, 0, 1, 3, 1, Qt::AlignVCenter);
        g->setColumnStretch(0, 1);
        connect(pick, &QPushButton::clicked, this, [this, key = p.key] { m_key = key; accept(); });
        root->addWidget(card);
    }
    auto *row = new QHBoxLayout();
    if (!current.isEmpty()) {
        auto *stop = new QPushButton(tr("Stop program"), this);
        stop->setProperty("kind", "danger");
        connect(stop, &QPushButton::clicked, this, [this] { m_key.clear(); accept(); });
        row->addWidget(stop);
    }
    row->addStretch();
    auto *close = new QPushButton(tr("Close"), this);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    row->addWidget(close);
    root->addLayout(row);
    resize(620, 640);
}

// ================================================================ progress panel

QWidget *makeProgressPanel(AppContext *ctx, const Exercise &e, QWidget *parent)
{
    auto *w = new QWidget(parent);
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 8, 0, 0);
    l->setSpacing(8);
    l->addWidget(lab(QCoreApplication::translate("Training", "YOUR PROGRESS"), "eyebrow", w));
    const ExerciseRecords r = exerciseRecords(ctx->snapshot().sessions, e);
    if (r.sessions == 0) {
        l->addWidget(lab(QCoreApplication::translate("Training", "No sets logged yet. Your records and trend appear here after the first session."),
                         "faint", w));
        return w;
    }
    const ProgressMetric m = progressMetricFor(e);
    auto *grid = new QGridLayout();
    grid->setHorizontalSpacing(18);
    auto stat = [&](int col, const QString &value, const QString &label) {
        auto *v = lab(value, "stat", w);
        auto *t = lab(label, "faint", w);
        grid->addWidget(v, 0, col);
        grid->addWidget(t, 1, col);
    };
    const QLocale loc;
    if (m == ProgressMetric::OneRepMax) {
        stat(0, QStringLiteral("%1 kg").arg(kg(r.bestE1rm)), QCoreApplication::translate("Training", "best est. 1RM"));
        stat(1, QStringLiteral("%1 kg").arg(kg(r.bestWeight)), QCoreApplication::translate("Training", "heaviest set"));
        stat(2, QStringLiteral("%1 kg").arg(loc.toString(qRound64(r.bestSessionVolume))), QCoreApplication::translate("Training", "best session volume"));
    } else {
        stat(0, QString::number(r.bestReps) + (m == ProgressMetric::Seconds ? QStringLiteral(" s") : QString()),
             m == ProgressMetric::Seconds ? QCoreApplication::translate("Training", "longest hold")
                                          : QCoreApplication::translate("Training", "most reps in a set"));
        stat(1, QString::number(r.sessions), QCoreApplication::translate("Training", "sessions"));
    }
    l->addLayout(grid);
    if (r.history.size() >= 2) {
        auto *chart = new LineChart(w);
        chart->setMinimumHeight(150);
        chart->setSeries({{progressMetricUnit(m), tok().accent, r.history}});
        l->addWidget(chart, 1);
    }
    l->addWidget(lab(QCoreApplication::translate("Training", "%1 sessions · last trained %2")
                         .arg(r.sessions).arg(loc.toString(r.lastTrained, QLocale::ShortFormat)), "faint", w));
    return w;
}

} // namespace mom
