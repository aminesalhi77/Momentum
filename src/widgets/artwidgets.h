// src/widgets/artwidgets.h — live, animated wrappers around the procedural painters.
#pragma once

#include "avatar.h"
#include "fx.h"

#include <QPixmap>
#include <QVariantAnimation>
#include <QWidget>

namespace mom {

// Skull-dumbbell mark: embers in the sockets flicker; hover opens the jaw, click roars.
class LogoWidget : public QWidget {
    Q_OBJECT
public:
    explicit LogoWidget(QWidget *parent = nullptr);
    void setWordmark(bool on) { m_wordmark = on; updateGeometry(); update(); }
    void setIconMode(bool on) { m_icon = on; update(); }
    void setHorizontal(bool on) { m_horizontal = on; updateGeometry(); update(); }
    void roar();
    QSize sizeHint() const override;
protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
private:
    bool m_wordmark = false, m_icon = false, m_horizontal = false;
    double m_t = 0, m_jaw = 0, m_flare = 0;
    QVariantAnimation m_jawAnim, m_flareAnim;
};

// League emblem: shine sweep, glow pulse, float, embers. Hover tilts it, click spins it,
// playRankUp() flips it in from edge-on with an overshoot.
class EmblemWidget : public QWidget {
    Q_OBJECT
    Q_PROPERTY(double spin READ spin WRITE setSpin)
public:
    explicit EmblemWidget(QWidget *parent = nullptr);
    void setLeague(int index);
    int league() const { return m_league; }
    void setLocked(bool l) { m_locked = l; update(); }
    void setShowNumeral(bool s) { m_numeral = s; update(); }
    void setAnimated(bool a);
    double spin() const { return m_spin; }
    void setSpin(double s) { m_spin = s; update(); }
    void playRankUp();
    QSize sizeHint() const override { return {120, 120}; }
protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
private:
    int m_league = 0;
    bool m_locked = false, m_numeral = true, m_animated = true;
    double m_t = 0, m_spin = 0, m_hover = 0;
    QMetaObject::Connection m_tick;
    QVariantAnimation m_hoverAnim;
};

// The user's avatar: breathing, weight shift, blinking, pose blends, celebrate, click-to-flex.
class AvatarWidget : public QWidget {
    Q_OBJECT
    Q_PROPERTY(double celebrate READ celebrate WRITE setCelebrate)
    Q_PROPERTY(double poseBlend READ poseBlend WRITE setPoseBlend)
public:
    explicit AvatarWidget(QWidget *parent = nullptr);
    void setLook(const AvatarLook &look, int leagueIndex);
    void setPose(int poseId);                  // animated blend to a new pose
    void previewPose(int poseId);              // editor: override pose with a blend
    void setAuraVisible(bool on) { m_aura = on; update(); }
    void setInteractive(bool on) { m_interactive = on; }
    void setMood(int mood) { m_spec.mood = mood; update(); }
    void playCelebrate();
    double celebrate() const { return m_celebrate; }
    void setCelebrate(double c) { m_celebrate = c; update(); }
    double poseBlend() const { return m_blend; }
    void setPoseBlend(double b) { m_blend = b; update(); }
    QSize sizeHint() const override { return {220, 220}; }
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
private:
    void blendTo(int pose, int ms = 650);
    art::AvatarSpec m_spec;
    double m_t = 0, m_celebrate = 0, m_blend = 1.0;
    int m_from = -1, m_shown = 0;
    bool m_aura = true, m_interactive = true;
};

// Trophy tile: still most of the time (cached), comes alive on hover (lift + turntable spin),
// shimmers when the room asks, and drops in with a particle burst when unlocked.
class TrophyWidget : public QWidget {
    Q_OBJECT
    Q_PROPERTY(double appear READ appear WRITE setAppear)
public:
    explicit TrophyWidget(const QString &key, QWidget *parent = nullptr);
    QString key() const { return m_key; }
    void setUnlocked(bool on, const QDateTime &when = {});
    void setNew(bool n) { m_new = n; update(); }
    void shimmer();
    void playUnlock();
    // locked trophies: how close (0..1) the user is; < 0 hides the ring
    void setProgress(double p) { m_progress = p; update(); }
    double appear() const { return m_appear; }
    void setAppear(double a) { m_appear = a; update(); }
    QSize sizeHint() const override { return {150, 190}; }
signals:
    void clicked(const QString &key);
protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
private:
    void ensureTicking(bool on);
    QString m_key, m_title;
    bool m_unlocked = false, m_new = false, m_ticking = false;
    double m_hover = 0, m_phase = 0.6, m_spin = 0, m_appear = 1.0, m_shimmer = -1, m_t = 0, m_progress = -1;
    QVariantAnimation m_hoverAnim;
    QMetaObject::Connection m_tick;
    ParticleSystem m_particles;
    QPixmap m_cache;
    QSize m_cacheSize;
};

QString trophyTitle(const QString &key);
QString trophyDescription(const QString &key);

} // namespace mom
