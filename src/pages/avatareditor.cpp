// src/pages/avatareditor.cpp
#include "avatareditor.h"
#include "fx.h"
#include "rendered.h"
#include "artwidgets.h"
#include "avatar.h"
#include "leagues.h"
#include "theme.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace mom {

namespace {
class SwatchButton : public QAbstractButton {
public:
    SwatchButton(const QColor &c, QWidget *parent) : QAbstractButton(parent), m_c(c)
    {
        setCheckable(true);
        setFixedSize(30, 30);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r = QRectF(rect()).adjusted(3, 3, -3, -3);
        if (isChecked() || hasFocus()) {
            p.setPen(QPen(hasFocus() ? tok().focus : tok().accent, 2.2));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QRectF(rect()).adjusted(1, 1, -1, -1));
        }
        QRadialGradient g(r.center() - QPointF(r.width() * 0.2, r.height() * 0.2), r.width());
        g.setColorAt(0, m_c.lighter(125));
        g.setColorAt(1, m_c.darker(115));
        p.setPen(QPen(QColor(0, 0, 0, 80), 1));
        p.setBrush(g);
        p.drawEllipse(r.adjusted(2, 2, -2, -2));
    }
private:
    QColor m_c;
};

QComboBox *combo(QWidget *parent, const QString &tip)
{
    auto *c = new QComboBox(parent);
    c->setToolTip(tip);
    c->setAccessibleName(tip);
    return c;
}

void lockItem(QComboBox *c, int row, bool locked, const QString &why)
{
    auto *model = qobject_cast<QStandardItemModel *>(c->model());
    if (!model) return;
    QStandardItem *it = model->item(row);
    it->setEnabled(!locked);
    it->setToolTip(locked ? why : QString());
    if (locked && !it->text().startsWith(QStringLiteral("🔒"))) it->setText(QStringLiteral("🔒 ") + it->text());
    if (!locked && it->text().startsWith(QStringLiteral("🔒 "))) it->setText(it->text().mid(3));
}
} // namespace

SwatchRow::SwatchRow(const QVector<QColor> &colors, const QStringList &names, QWidget *parent) : QWidget(parent)
{
    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(4);
    m_group = new QButtonGroup(this);
    m_group->setExclusive(true);
    for (int i = 0; i < colors.size(); ++i) {
        auto *b = new SwatchButton(colors[i], this);
        b->setToolTip(names.value(i));
        b->setAccessibleName(names.value(i));
        m_group->addButton(b, i);
        lay->addWidget(b);
    }
    lay->addStretch();
    connect(m_group, &QButtonGroup::idClicked, this, &SwatchRow::changed);
}

int SwatchRow::value() const { return qMax(0, m_group->checkedId()); }

void SwatchRow::setValue(int i)
{
    if (auto *b = m_group->button(i)) b->setChecked(true);
}

AvatarEditor::AvatarEditor(QWidget *parent) : QWidget(parent)
{
    auto *root = new QHBoxLayout(this);
    adaptive::stackOnPhone(root);
    root->setSpacing(ThemeTokens::s5);
    root->setContentsMargins(0, 0, 0, 0);

    m_preview = new AvatarWidget(this);
    m_preview->setMinimumSize(240, 380);
    root->addWidget(m_preview, 4);

    auto *form = new QFormLayout();
    form->setVerticalSpacing(10);
    form->setHorizontalSpacing(16);
    root->addLayout(form, 6);

    QVector<QColor> skins, eyes, hairs, fabrics;
    for (int i = 0; i < art::skinToneCount(); ++i) skins << art::skinColor(i);
    QStringList eyeNames;
    for (int i = 0; i < art::eyeColorCount(); ++i) { eyes << art::eyeColor(i); eyeNames << art::eyeColorName(i); }
    for (int i = 0; i < art::hairColorCount(); ++i) hairs << art::hairColor(i);
    for (int i = 0; i < 6; ++i) fabrics << art::outfitBaseColor(i).lighter(140);
    QStringList skinNames;
    for (int i = 0; i < skins.size(); ++i) skinNames << tr("Skin tone %1").arg(i + 1);
    QStringList hairNames;
    for (int i = 0; i < hairs.size(); ++i) hairNames << tr("Hair colour %1").arg(i + 1);

    m_skin = new SwatchRow(skins, skinNames, this);
    m_eyes = new SwatchRow(eyes, eyeNames, this);
    m_hairColor = new SwatchRow(hairs, hairNames, this);
    m_outfitColor = new SwatchRow(fabrics, {tr("Slate"), tr("Red"), tr("Blue"), tr("Green"), tr("Violet"), tr("Midnight")}, this);

    m_hairStyle = combo(this, tr("Hair style"));
    for (int i = 0; i < art::hairStyleCount(); ++i) m_hairStyle->addItem(art::hairStyleName(i));
    m_beard = combo(this, tr("Facial hair"));
    for (int i = 0; i < art::beardCount(); ++i) m_beard->addItem(art::beardName(i));
    m_glasses = combo(this, tr("Glasses"));
    for (int i = 0; i < art::glassesCount(); ++i) m_glasses->addItem(art::glassesName(i));
    m_outfit = combo(this, tr("Outfit — new outfits unlock as you rank up"));
    for (int i = 0; i < art::outfitCount(); ++i) m_outfit->addItem(art::outfitName(i));
    m_pose = combo(this, tr("Pose — new poses unlock as you rank up"));
    for (int i = 0; i < art::poseCount(); ++i) m_pose->addItem(art::poseName(i));

    auto slider = [this](int lo, int hi, const QString &tip) {
        auto *s = new QSlider(Qt::Horizontal, this);
        s->setRange(lo, hi);
        s->setToolTip(tip);
        s->setAccessibleName(tip);
        return s;
    };
    m_height = slider(150, 210, tr("Height (cm)"));
    m_weight = slider(45, 150, tr("Weight (kg)"));
    m_heightLabel = new QLabel(this);
    m_weightLabel = new QLabel(this);
    m_bmiLabel = new QLabel(this);
    m_bmiLabel->setProperty("role", "faint");
    auto row = [this](QSlider *s, QLabel *l) {
        auto *w = new QWidget(this);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(s, 1);
        l->setMinimumWidth(64);
        h->addWidget(l);
        return w;
    };

    auto *eyebrow = new QLabel(tr("BODY"), this);
    eyebrow->setProperty("role", "eyebrow");
    form->addRow(eyebrow);
    form->addRow(tr("Skin"), m_skin);
    form->addRow(tr("Height"), row(m_height, m_heightLabel));
    form->addRow(tr("Weight"), row(m_weight, m_weightLabel));
    form->addRow(QString(), m_bmiLabel);
    if (art::hasRenderedAvatar()) {
        // the 3D-rendered athlete has a sculpted head: face and hair options don't apply
        for (QWidget *w : std::initializer_list<QWidget *>{m_eyes, m_hairStyle, m_hairColor, m_beard, m_glasses}) w->hide();
    } else {
        auto *face = new QLabel(tr("FACE & HAIR"), this);
        face->setProperty("role", "eyebrow");
        form->addRow(face);
        form->addRow(tr("Eyes"), m_eyes);
        form->addRow(tr("Hair"), m_hairStyle);
        form->addRow(tr("Hair colour"), m_hairColor);
        form->addRow(tr("Beard"), m_beard);
        form->addRow(tr("Glasses"), m_glasses);
    }
    auto *style = new QLabel(tr("STYLE"), this);
    style->setProperty("role", "eyebrow");
    form->addRow(style);
    form->addRow(tr("Outfit"), m_outfit);
    form->addRow(tr("Fabric"), m_outfitColor);
    form->addRow(tr("Pose"), m_pose);

    connect(m_skin, &SwatchRow::changed, this, [this](int v) { m_look.skinTone = v; emitChange(); });
    connect(m_eyes, &SwatchRow::changed, this, [this](int v) { m_look.eyeColor = v; emitChange(); });
    connect(m_hairColor, &SwatchRow::changed, this, [this](int v) { m_look.hairColor = v; emitChange(); });
    connect(m_outfitColor, &SwatchRow::changed, this, [this](int v) { m_look.outfitColor = v; emitChange(); });
    connect(m_hairStyle, &QComboBox::currentIndexChanged, this, [this](int v) { m_look.hairStyle = v; emitChange(); });
    connect(m_beard, &QComboBox::currentIndexChanged, this, [this](int v) { m_look.beard = v; emitChange(); });
    connect(m_glasses, &QComboBox::currentIndexChanged, this, [this](int v) { m_look.glasses = v; emitChange(); });
    connect(m_outfit, &QComboBox::currentIndexChanged, this, [this](int v) { m_look.outfitId = v; emitChange(); });
    connect(m_pose, &QComboBox::currentIndexChanged, this, [this](int v) {
        m_look.poseId = v;
        if (!m_syncing) m_preview->setPose(v);
        emitChange();
    });
    connect(m_height, &QSlider::valueChanged, this, [this](int v) { m_look.heightCm = v; emitChange(); });
    connect(m_weight, &QSlider::valueChanged, this, [this](int v) { m_look.weightKg = v; emitChange(); });
}

void AvatarEditor::setLook(const AvatarLook &look, int leagueIndex)
{
    m_look = look;
    m_league = leagueIndex;
    sync();
}

void AvatarEditor::sync()
{
    m_syncing = true;
    m_skin->setValue(m_look.skinTone);
    m_eyes->setValue(m_look.eyeColor);
    m_hairColor->setValue(m_look.hairColor);
    m_outfitColor->setValue(m_look.outfitColor);
    m_hairStyle->setCurrentIndex(m_look.hairStyle);
    m_beard->setCurrentIndex(m_look.beard);
    m_glasses->setCurrentIndex(m_look.glasses);
    for (int i = 0; i < art::outfitCount(); ++i) {
        const int need = art::outfitUnlockLeague(i);
        lockItem(m_outfit, i, need > m_league, tr("Unlocks at %1").arg(Leagues::at(need).name()));
    }
    for (int i = 0; i < art::poseCount(); ++i) {
        const int need = art::poseUnlockLeague(i);
        lockItem(m_pose, i, need > m_league, tr("Unlocks at %1").arg(Leagues::at(need).name()));
    }
    m_outfit->setCurrentIndex(m_look.outfitId);
    m_pose->setCurrentIndex(m_look.poseId);
    m_height->setValue(int(m_look.heightCm));
    m_weight->setValue(int(m_look.weightKg));
    emitChange();           // refresh labels + preview, but don't report a user edit (would re-save in a loop)
    m_syncing = false;
}

void AvatarEditor::emitChange()
{
    m_heightLabel->setText(tr("%1 cm").arg(int(m_look.heightCm)));
    m_weightLabel->setText(tr("%1 kg").arg(int(m_look.weightKg)));
    const double h = m_look.heightCm / 100.0;
    const double bmi = m_look.weightKg / (h * h);
    m_bmiLabel->setText(tr("Build: BMI %1 · muscle definition comes from your league").arg(bmi, 0, 'f', 1));
    m_preview->setLook(art::evolveLook(m_look, m_league), m_league);
    if (!m_syncing) emit lookChanged(m_look);
}

} // namespace mom
