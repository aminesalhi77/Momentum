// src/widgets/fx.h — motion toolkit: shared animation clock, particle system, ripple button,
// slide+fade page stack, 12-column responsive grid, animated background, star rating.
#pragma once

#include <QElapsedTimer>
#include <QPointer>
#include <QPushButton>
#include <QSet>
#include <QStackedWidget>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>
#include <QBoxLayout>

namespace mom {

// One timer drives every idle animation in the app (30 fps, 60 fps while bursts run).
class AnimClock : public QObject {
    Q_OBJECT
public:
    static AnimClock &instance();
    double now() const { return m_elapsed.elapsed() / 1000.0; }
    void subscribe(QWidget *w);
    void unsubscribe(QWidget *w);
    void requestFast(bool on);           // particle bursts ask for 60 fps
signals:
    void tick(double t, double dt);
private:
    AnimClock();
    QTimer m_timer;
    QElapsedTimer m_elapsed;
    double m_last = 0;
    QSet<QWidget *> m_subs;
    int m_fast = 0;
};

struct Particle {
    QPointF pos, vel;
    double life = 0, maxLife = 1, size = 3, rot = 0, vrot = 0, drag = 0.0, gravity = 0.0;
    QColor color;
    int shape = 0;                       // 0 dot, 1 confetti rect, 2 spark (streak), 3 star
};

class ParticleSystem {
public:
    void burst(const QPointF &at, int n, const QVector<QColor> &colors, double speed = 260, double spread = 360,
               double dirDeg = -90, int shape = 2, double gravity = 380);
    void confetti(const QRectF &area, int n, const QVector<QColor> &colors);
    void step(double dt);
    void paint(QPainter *p) const;
    bool active() const { return !m_p.isEmpty(); }
    void clear() { m_p.clear(); }
private:
    QVector<Particle> m_p;
};

class RippleButton : public QPushButton {
    Q_OBJECT
    Q_PROPERTY(double ripple READ ripple WRITE setRipple)
public:
    explicit RippleButton(QWidget *parent = nullptr);
    explicit RippleButton(const QString &text, QWidget *parent = nullptr);
    double ripple() const { return m_ripple; }
    void setRipple(double r) { m_ripple = r; update(); }
protected:
    void mousePressEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;
private:
    void startRipple(const QPointF &at);
    QPointF m_origin;
    double m_ripple = 1.0;
    double m_hover = 0.0;
    QVariantAnimation m_anim, m_hoverAnim;
};

// QStackedWidget with slide + fade page transitions.
class AnimatedStack : public QStackedWidget {
    Q_OBJECT
public:
    explicit AnimatedStack(QWidget *parent = nullptr);
    void slideTo(int index);
    void slideTo(QWidget *w) { slideTo(indexOf(w)); }
    bool animating() const { return m_overlay != nullptr; }
signals:
    void transitionFinished(int index);
private:
    QWidget *m_overlay = nullptr;
};

// Children carry a "span" property "lg,md,sm" (12-column units) and are packed row by row.
// Breakpoints: < 980 px → sm, < 1500 px → md, else lg. Scales from 1280×720 to 4K.
class ResponsiveGrid : public QWidget {
    Q_OBJECT
public:
    explicit ResponsiveGrid(QWidget *parent = nullptr);
    void addItem(QWidget *w, int lg, int md = 12, int sm = 12);
    void relayout();
protected:
    void resizeEvent(QResizeEvent *e) override;
    void showEvent(QShowEvent *e) override;
private:
    int m_lastBp = -1;
};

// Slow floating dust behind the pages. Repaints only the small rects around each mote.
class BackgroundField : public QWidget {
    Q_OBJECT
public:
    explicit BackgroundField(QWidget *parent = nullptr);
    void setTint(const QColor &c) { m_tint = c; update(); }
protected:
    void paintEvent(QPaintEvent *e) override;
private:
    struct Mote { QPointF p; double r, speed, phase; };
    QVector<Mote> m_motes;
    QColor m_tint;
    double m_t = 0;
};

class StarRating : public QWidget {
    Q_OBJECT
public:
    explicit StarRating(QWidget *parent = nullptr);
    int value() const { return m_value; }
    void setValue(int v);
    QSize sizeHint() const override { return {5 * 34, 34}; }
signals:
    void valueChanged(int v);
protected:
    void paintEvent(QPaintEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
private:
    int m_value = 0, m_hover = 0;
};


// Phone / narrow-window layout. MainWindow flips the whole UI into compact mode below ~820 px:
// marked side-by-side layouts stack vertically, page margins tighten and wide minimum widths relax.
namespace adaptive {
constexpr int kCompactWidth = 820;
bool compact();
void setCompact(bool on);
// Marks a horizontal layout that should become vertical in compact mode.
inline QBoxLayout *stackOnPhone(QBoxLayout *l) { l->setProperty("adaptive", true); return l; }
// TalkBack / screen readers: gives every button without a spoken name one (its text, or its
// tooltip when the text is only a symbol such as "+", "−" or "✕").
void labelForScreenReaders(QWidget *root);
// Hides w in compact mode (desktop-only decoration).
inline void desktopOnly(QWidget *w) { w->setProperty("desktopOnly", true); }
// Applies the current mode to every layout and widget under root (pages, dialogs).
void apply(QWidget *root, bool compact);
} // namespace adaptive

} // namespace mom
