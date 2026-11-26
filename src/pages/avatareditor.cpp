// src/pages/avatareditor.cpp
#include "avatareditor.h"
#include "fx.h"
#include "portrait.h"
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
#include <QGridLayout>
#include <QScrollArea>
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


// ---------------------------------------------------------------- portrait choice tile

PortraitChoice::PortraitChoice(QWidget *parent) : QAbstractButton(parent)
{
    setCheckable(true);
    setFixedSize(64, 64);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
}

void PortraitChoice::setPicture(const QPixmap &pm, bool locked, const QString &tip)
{
    m_pm = pm;
    m_locked = locked;
    setToolTip(tip);
    setAccessibleName(tip);
    setEnabled(!locked);
    update();
}

void PortraitChoice::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(3, 3, -3, -3);
    if (m_locked) p.setOpacity(0.35);
    p.drawPixmap(r.topLeft(), m_pm);
    p.setOpacity(1.0);
    if (m_locked) {   // padlock
        const QPointF c = r.center();
        p.setPen(QPen(Qt::white, 2.4));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(c.x() - 7, c.y() - 13, 14, 16), 0, 180 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(c.x() - 10, c.y() - 5, 20, 15), 3, 3);
    }
    if (isChecked() || hasFocus()) {
        p.setPen(QPen(hasFocus() ? tok().focus : tok().accent, 3));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5));
    }
}

// ---------------------------------------------------------------- editor

namespace {
constexpr int kSlots = int(art::PortraitSlot::Count);
const art::PortraitSlot kItemSlots[] = {art::PortraitSlot::EyeShape, art::PortraitSlot::Brows, art::PortraitSlot::Nose,
                                        art::PortraitSlot::Cheeks, art::PortraitSlot::Jaw,
                                        art::PortraitSlot::Hair, art::PortraitSlot::Beard, art::PortraitSlot::Headwear,
                                        art::PortraitSlot::Eyewear, art::PortraitSlot::FacePaint, art::PortraitSlot::Neckwear,
                                        art::PortraitSlot::Background};

int &field(AvatarLook &l, art::PortraitSlot s)
{
    switch (s) {
    case art::PortraitSlot::Species: return l.species;
    case art::PortraitSlot::Headwear: return l.headwear;
    case art::PortraitSlot::Eyewear: return l.glasses;
    case art::PortraitSlot::FacePaint: return l.facePaint;
    case art::PortraitSlot::Neckwear: return l.neckwear;
    case art::PortraitSlot::Background: return l.background;
    case art::PortraitSlot::Hair: return l.hairStyle;
    case art::PortraitSlot::Beard: return l.beard;
    case art::PortraitSlot::EyeShape: return l.eyeShape;
    case art::PortraitSlot::Nose: return l.noseShape;
    case art::PortraitSlot::Cheeks: return l.cheekShape;
    case art::PortraitSlot::Jaw: return l.jawShape;
    case art::PortraitSlot::Brows: return l.browStyle;
    case art::PortraitSlot::Count: break;
    }
    return l.species;
}

QLabel *eyebrow(const QString &t, QWidget *parent)
{
    auto *l = new QLabel(t, parent);
    l->setProperty("role", "eyebrow");
    return l;
}
} // namespace

AvatarEditor::AvatarEditor(QWidget *parent) : QWidget(parent)
{
    auto *root = new QHBoxLayout(this);
    adaptive::stackOnPhone(root);
    root->setSpacing(ThemeTokens::s5);
    root->setContentsMargins(0, 0, 0, 0);

    auto *left = new QVBoxLayout();
    m_preview = new AvatarWidget(this);
    m_preview->setMinimumSize(200, 200);
    m_preview->setMaximumSize(320, 320);
    left->addWidget(m_preview, 0, Qt::AlignHCenter);
    m_unlockHint = new QLabel(this);
    m_unlockHint->setProperty("role", "faint");
    m_unlockHint->setWordWrap(true);
    m_unlockHint->setAlignment(Qt::AlignHCenter);
    left->addWidget(m_unlockHint);
    left->addStretch(1);
    root->addLayout(left, 2);

    auto *right = new QVBoxLayout();
    right->setSpacing(ThemeTokens::s2);

    // character grid
    right->addWidget(eyebrow(tr("CHARACTER"), this));
    auto *gridHost = new QWidget(this);
    auto *grid = new QGridLayout(gridHost);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(6);
    m_groups[int(art::PortraitSlot::Species)] = new QButtonGroup(this);
    for (int i = 0; i < art::slotCount(art::PortraitSlot::Species); ++i) {
        auto *b = new PortraitChoice(gridHost);
        m_groups[int(art::PortraitSlot::Species)]->addButton(b, i);
        grid->addWidget(b, i / 8, i % 8);
        m_tiles[int(art::PortraitSlot::Species)] << b;
    }
    grid->setColumnStretch(8, 1);
    auto *gridScroll = new QScrollArea(this);   // two rows of 8; scrolls sideways on phones
    gridScroll->setWidget(gridHost);
    gridScroll->setWidgetResizable(true);
    gridScroll->setFrameShape(QFrame::NoFrame);
    gridScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    gridScroll->setFixedHeight(2 * 64 + 6 + 18);
    gridScroll->viewport()->setAutoFillBackground(false);
    gridHost->setAutoFillBackground(false);
    right->addWidget(gridScroll);

    // colours
    right->addWidget(eyebrow(tr("COLOURS"), this));
    auto *form = new QFormLayout();
    form->setHorizontalSpacing(ThemeTokens::s3);
    QVector<QColor> skins, eyes, hairs, shirts;
    QStringList skinNames, eyeNames, hairNames, shirtNames;
    for (int i = 0; i < art::skinToneCount(); ++i) { skins << art::skinColor(i); skinNames << tr("Skin tone %1").arg(i + 1); }
    for (int i = 0; i < art::eyeColorCount(); ++i) { eyes << art::eyeColor(i); eyeNames << art::eyeColorName(i); }
    for (int i = 0; i < art::hairColorCount(); ++i) { hairs << art::hairColor(i); hairNames << tr("Hair colour %1").arg(i + 1); }
    const QStringList fabric{tr("Slate"), tr("Red"), tr("Blue"), tr("Green"), tr("Violet"), tr("Midnight")};
    for (int i = 0; i < 6; ++i) { shirts << art::outfitBaseColor(i); shirtNames << fabric.value(i); }
    m_skin = new SwatchRow(skins, skinNames, this);
    m_eyes = new SwatchRow(eyes, eyeNames, this);
    m_hairColor = new SwatchRow(hairs, hairNames, this);
    m_outfitColor = new SwatchRow(shirts, shirtNames, this);
    form->addRow(tr("Skin / fur"), m_skin);
    form->addRow(tr("Eyes"), m_eyes);
    form->addRow(tr("Hair / mane"), m_hairColor);
    form->addRow(tr("Shirt"), m_outfitColor);
    right->addLayout(form);

    // item rows: a scrolling strip of live thumbnails per slot
    for (art::PortraitSlot slot : kItemSlots) {
        const int si = int(slot);
        auto *title = eyebrow(art::slotName(slot).toUpper(), this);
        right->addWidget(title);
        auto *strip = new QWidget(this);
        auto *row = new QHBoxLayout(strip);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(4);
        m_groups[si] = new QButtonGroup(this);
        for (int i = 0; i < art::slotCount(slot); ++i) {
            auto *b = new PortraitChoice(strip);
            m_groups[si]->addButton(b, i);
            row->addWidget(b);
            m_tiles[si] << b;
        }
        row->addStretch();
        auto *scroll = new QScrollArea(this);
        scroll->setWidget(strip);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll->setFixedHeight(84);
        scroll->viewport()->setAutoFillBackground(false);
        strip->setAutoFillBackground(false);
        right->addWidget(scroll);
        m_rows[si] = {title, scroll};
    }
    right->addStretch(1);
    root->addLayout(right, 5);

    for (int si = 0; si < kSlots; ++si) {
        if (!m_groups[si]) continue;
        connect(m_groups[si], &QButtonGroup::idClicked, this, [this, si](int id) {
            if (m_syncing) return;
            field(m_look, art::PortraitSlot(si)) = id;
            emitChange();
        });
    }
    auto swatch = [this](SwatchRow *r, int AvatarLook::*member) {
        connect(r, &SwatchRow::changed, this, [this, member](int i) {
            if (m_syncing) return;
            m_look.*member = i;
            emitChange();
        });
    };
    swatch(m_skin, &AvatarLook::skinTone);
    swatch(m_eyes, &AvatarLook::eyeColor);
    swatch(m_hairColor, &AvatarLook::hairColor);
    swatch(m_outfitColor, &AvatarLook::outfitColor);
    m_thumbTimer.setSingleShot(true);
    m_thumbTimer.setInterval(60);
    connect(&m_thumbTimer, &QTimer::timeout, this, &AvatarEditor::refreshThumbnails);
}

void AvatarEditor::setLook(const AvatarLook &look, int leagueIndex)
{
    m_look = look;
    m_league = leagueIndex;
    sync();
}

void AvatarEditor::emitChange()
{
    m_preview->setLook(m_look, m_league);
    sync();
    emit lookChanged(m_look);
}

void AvatarEditor::sync()
{
    m_syncing = true;
    m_preview->setLook(m_look, m_league);
    m_skin->setValue(m_look.skinTone);
    m_eyes->setValue(m_look.eyeColor);
    m_hairColor->setValue(m_look.hairColor);
    m_outfitColor->setValue(m_look.outfitColor);
    for (int si = 0; si < kSlots; ++si) {
        if (!m_groups[si]) continue;
        if (auto *b = m_groups[si]->button(field(m_look, art::PortraitSlot(si)))) b->setChecked(true);
        if (m_rows[si].title) {
            const bool on = art::slotApplies(art::PortraitSlot(si), m_look.species);
            m_rows[si].title->setVisible(on);
            m_rows[si].strip->setVisible(on);
        }
    }
    m_syncing = false;
    m_thumbTimer.start();
}

void AvatarEditor::refreshThumbnails()
{
    const qreal dpr = devicePixelRatioF();
    int nextUnlock = 1 << 30;
    for (int si = 0; si < kSlots; ++si) {
        const art::PortraitSlot slot = art::PortraitSlot(si);
        for (int i = 0; i < m_tiles[si].size(); ++i) {
            art::PortraitSpec ps;
            ps.look = m_look;
            field(ps.look, slot) = i;
            ps.leagueIndex = m_league;
            ps.frame = false;
            ps.background = slot == art::PortraitSlot::Background;
            // face shapes are subtle at 58 px: show those as a close-up of the face
            if (slot >= art::PortraitSlot::EyeShape) ps.zoom = slot == art::PortraitSlot::Jaw || slot == art::PortraitSlot::Cheeks ? 1.35 : 1.9;
            const int unlock = art::slotUnlockLeague(slot, i);
            const int reward = art::seasonRewardBit(slot, i);
            const bool locked = !art::itemUnlocked(slot, i, m_look, m_league);
            if (locked && !reward) nextUnlock = qMin(nextUnlock, unlock);
            const QString name = art::slotItemName(slot, i);
            const QString why = reward ? tr("%1 — season reward: reach %2 in a season").arg(name, reward == 1 ? tr("Challenger") : tr("Champion"))
                                       : tr("%1 — unlocks at %2").arg(name, Leagues::at(qMin(unlock, Leagues::kCount - 1)).name());
            m_tiles[si][i]->setPicture(art::portraitPixmap(ps, 58, dpr), locked, locked ? why : name);
        }
    }
    m_unlockHint->setText(nextUnlock < Leagues::kCount
                              ? tr("Next unlock at %1: new characters and gear arrive as you climb.").arg(Leagues::at(nextUnlock).name())
                              : tr("Everything unlocked. Legendary."));
}

} // namespace mom
