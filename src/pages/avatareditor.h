// src/pages/avatareditor.h — avatar customisation: skin, eyes, hair style + colour, beard,
// glasses, height, weight, outfit (+ colour) and pose, with a live animated preview.
// Rank-locked outfits and poses show the league that unlocks them.
#pragma once

#include "models.h"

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
    AvatarLook m_look;
    int m_league = 0;
    AvatarWidget *m_preview;
    SwatchRow *m_skin, *m_eyes, *m_hairColor, *m_outfitColor;
    QComboBox *m_hairStyle, *m_beard, *m_glasses, *m_outfit, *m_pose;
    QSlider *m_height, *m_weight;
    QLabel *m_heightLabel, *m_weightLabel, *m_bmiLabel;
    bool m_syncing = false;
};

} // namespace mom
