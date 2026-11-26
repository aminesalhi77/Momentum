// src/pages/avatareditor.h — portrait customisation: character (species), colours and items
// (hair, beard, headwear, eyewear, face paint, neckwear, background) as live thumbnails.
// Items your league hasn't unlocked yet are dimmed with the league that unlocks them.
#pragma once

#include "models.h"

#include <QAbstractButton>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

class QButtonGroup;
class QComboBox;
class QLabel;
class QSlider;

namespace mom {

class AvatarWidget;

class SwatchRow : public QWidget {
    Q_OBJECT
public:
    SwatchRow(const QVector<QColor> &colors, const QStringList &names, QWidget *parent = nullptr);
    int value() const;
    void setValue(int i);
signals:
    void changed(int index);
private:
    QButtonGroup *m_group;
};

// A portrait thumbnail you can pick (locked ones are dimmed with a padlock).
class PortraitChoice : public QAbstractButton {
    Q_OBJECT
public:
    explicit PortraitChoice(QWidget *parent = nullptr);
    void setPicture(const QPixmap &pm, bool locked, const QString &tip);
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QPixmap m_pm;
    bool m_locked = false;
};

class AvatarEditor : public QWidget {
    Q_OBJECT
public:
    explicit AvatarEditor(QWidget *parent = nullptr);
    void setLook(const AvatarLook &look, int leagueIndex);
    AvatarLook look() const { return m_look; }
    AvatarWidget *preview() const { return m_preview; }
signals:
    void lookChanged(const AvatarLook &look);
private:
    void sync();
    void emitChange();
    void refreshThumbnails();
    struct Row { QWidget *title = nullptr, *strip = nullptr; };
    AvatarLook m_look;
    int m_league = 0;
    AvatarWidget *m_preview;
    QLabel *m_unlockHint;
    SwatchRow *m_skin, *m_eyes, *m_hairColor, *m_outfitColor;
    static constexpr int kSlotCount = 13;   // art::PortraitSlot::Count
    QButtonGroup *m_groups[kSlotCount] = {};
    QVector<PortraitChoice *> m_tiles[kSlotCount];
    Row m_rows[kSlotCount];
    QTimer m_thumbTimer;
    bool m_syncing = false;
};

} // namespace mom
