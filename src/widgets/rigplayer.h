// src/widgets/rigplayer.h — animated exercise preview with playback controls:
// play/pause, 0.5× / 1× / 1.5×, scrub bar, side/front flip, muscle + skeleton overlays.
#pragma once

#include "models.h"
#include "rigrenderer.h"

#include <QWidget>

class QSlider;
class QPushButton;
class QLabel;

namespace mom {

class RigView : public QWidget {
    Q_OBJECT
    Q_PROPERTY(double flip READ flip WRITE setFlip)
public:
    explicit RigView(QWidget *parent = nullptr);
    void setExercise(const Exercise &e);
    void setPlaying(bool on);
    bool playing() const { return m_playing; }
    void setSpeed(double s) { m_speed = s; }
    double speed() const { return m_speed; }
    void setPhase(double ph) { m_phase = ph; update(); emit phaseChanged(m_phase); }
    double phase() const { return m_phase; }
    void toggleView();
    int view() const { return m_view; }
    void setMuscles(bool on) { m_opt.muscles = on; update(); }
    void setSkeleton(bool on) { m_opt.skeleton = on; update(); }
    void setAvatar(bool on, const AvatarLook &look) { m_opt.useAvatar = on; m_opt.look = look; update(); }
    void setCompact(bool c) { m_compact = c; }
    double flip() const { return m_flip; }
    void setFlip(double f) { m_flip = f; update(); }
    QSize sizeHint() const override { return {420, 420}; }
signals:
    void phaseChanged(double phase);
    void repCompleted();
protected:
    void paintEvent(QPaintEvent *) override;
private:
    art::RigRenderer m_renderer;
    art::RigRenderOptions m_opt;
    Exercise m_ex;
    double m_phase = 0, m_speed = 1.0, m_flip = 1.0;
    bool m_playing = true, m_compact = false;
    int m_view = 0;
    float m_loopSeconds = 2.0f;
};

class RigPlayer : public QWidget {
    Q_OBJECT
public:
    explicit RigPlayer(QWidget *parent = nullptr);
    RigView *view() const { return m_view; }
    void setExercise(const Exercise &e);
    void setAvatarLook(bool useAvatar, const AvatarLook &look);
private:
    RigView *m_view;
    QPushButton *m_play, *m_flip, *m_muscles, *m_skeleton;
    QList<QPushButton *> m_speeds;
    QSlider *m_scrub;
    QLabel *m_title, *m_muscleLabel;
};

} // namespace mom
