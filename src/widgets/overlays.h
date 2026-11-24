// src/widgets/overlays.h — full-window celebration layers and the idle screensaver.
#pragma once

#include "fx.h"
#include "models.h"

#include <QPixmap>
#include <QWidget>

class QSequentialAnimationGroup;

namespace mom {

// Rank-up banner: scrim fades in, light rays spin, the new emblem rises while flipping in,
// particles explode, the league name slams in and the avatar hits its celebration pose.
class RankUpOverlay : public QWidget {
    Q_OBJECT
    Q_PROPERTY(double t READ t WRITE setT)
    Q_PROPERTY(double fade READ fade WRITE setFade)
public:
    explicit RankUpOverlay(QWidget *parent);
    void play(int fromLeague, int toLeague, const AvatarLook &look);
    double t() const { return m_t; }
    void setT(double v);
    double fade() const { return m_fade; }
    void setFade(double f) { m_fade = f; update(); }
signals:
    void closed();
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
private:
    void close();
    int m_from = 0, m_to = 0;
    AvatarLook m_look;
    double m_t = 0, m_fade = 0, m_clock = 0;
    bool m_burst = false;
    ParticleSystem m_particles;
    QSequentialAnimationGroup *m_seq = nullptr;
};

// Trophy unlock card with confetti; shows a queue of trophies one after another.
class TrophyUnlockOverlay : public QWidget {
    Q_OBJECT
    Q_PROPERTY(double appear READ appear WRITE setAppear)
public:
    explicit TrophyUnlockOverlay(QWidget *parent);
    void showTrophies(const QStringList &keys);
    double appear() const { return m_appear; }
    void setAppear(double a) { m_appear = a; update(); }
signals:
    void closed();
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void resizeEvent(QResizeEvent *) override;
private:
    void next();
    QStringList m_queue;
    QString m_current;
    double m_appear = 0, m_clock = 0;
    ParticleSystem m_particles;
    class RippleButton *m_button = nullptr;
};

// Idle mode: the rank card floats over a dim, drifting particle field. Any input dismisses it.
class ScreensaverOverlay : public QWidget {
    Q_OBJECT
public:
    explicit ScreensaverOverlay(QWidget *parent);
    void showCard(const QImage &card);
signals:
    void dismissed();
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
private:
    QPixmap m_card;
    double m_t = 0, m_shownAt = 0;
    ParticleSystem m_particles;
    double m_spawn = 0;
};

// Small bottom toast for confirmations and warnings.
class Toast : public QWidget {
    Q_OBJECT
public:
    explicit Toast(QWidget *parent);
    void showMessage(const QString &text, int ms = 3200);
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QString m_text;
    double m_k = 0;
};

} // namespace mom
