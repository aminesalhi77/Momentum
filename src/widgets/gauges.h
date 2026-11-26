// src/widgets/gauges.h — XP bar, streak ring, calendar heatmap, rest timer ring, line chart.
#pragma once

#include "fx.h"

#include <QDate>
#include <QMap>
#include <QDate>
#include <QSet>
#include <QWidget>

namespace mom {

// Animated XP bar. animateTo() can wrap through several league-ups; every wrap fires a
// particle burst from the bar's tip and emits leveledUp().
class XpBar : public QWidget {
    Q_OBJECT
    Q_PROPERTY(double value READ value WRITE setValue)
public:
    explicit XpBar(QWidget *parent = nullptr);
    void setLeague(int index);
    void setValueImmediate(double fraction);
    void animateTo(double fraction, int wraps = 0, int ms = 1400);
    double value() const { return m_value; }
    void setValue(double v);
    void setCaption(const QString &left, const QString &right) { m_left = left; m_right = right; update(); }
    QSize sizeHint() const override { return {320, 34}; }
signals:
    void leveledUp();
protected:
    void paintEvent(QPaintEvent *) override;
private:
    double m_value = 0, m_t = 0;
    int m_league = 0;
    QString m_left, m_right;
    ParticleSystem m_particles;
    bool m_ticking = false;
};

// Month calendar of the streak: trained days (crimson + flame), days a freeze token covered
// (ice blue), today ringed. Arrows at the top step through months.
class StreakCalendar : public QWidget {
    Q_OBJECT
public:
    explicit StreakCalendar(QWidget *parent = nullptr);
    void setDays(const QSet<QDate> &trained, const QSet<QDate> &frozen);
    void showMonth(const QDate &anyDayInMonth);
    QSize sizeHint() const override { return {340, 360}; }
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
private:
    QSet<QDate> m_trained, m_frozen;
    QDate m_month;
};

class StreakRing : public QWidget {
    Q_OBJECT
public:
    explicit StreakRing(QWidget *parent = nullptr);
    void setStreak(int current, int best, int freezeTokens, bool activeToday);
    QSize sizeHint() const override { return {170, 170}; }
protected:
    void paintEvent(QPaintEvent *) override;
private:
    int m_current = 0, m_best = 0, m_tokens = 0;
    bool m_today = false;
    double m_shown = 0, m_t = 0;
};

// GitHub-style 53-week heatmap of XP per day.
class HeatmapWidget : public QWidget {
    Q_OBJECT
public:
    explicit HeatmapWidget(QWidget *parent = nullptr);
    void setData(const QMap<QDate, qint64> &xpByDay);
    QSize sizeHint() const override { return {760, 150}; }
    QSize minimumSizeHint() const override { return {360, 120}; }
protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
private:
    QRectF cellRect(int week, int dow) const;
    QDate dateAt(const QPointF &p) const;
    QMap<QDate, qint64> m_data;
    qint64 m_max = 1;
    QDate m_hover;
    double m_reveal = 1.0;
};

// Rest countdown: sweeping ring, last-3-seconds pulse, sound cues via the tick() signal.
class RestTimerRing : public QWidget {
    Q_OBJECT
public:
    explicit RestTimerRing(QWidget *parent = nullptr);
    void start(int seconds);
    void addSeconds(int s);
    void stop();
    bool running() const { return m_running; }
    int remaining() const;
    QSize sizeHint() const override { return {200, 200}; }
signals:
    void countdownTick(int secondsLeft);
    void finished();
protected:
    void paintEvent(QPaintEvent *) override;
private:
    double m_total = 90, m_endAt = 0, m_now = 0;
    bool m_running = false;
    int m_lastSecond = -1;
};

// Minimal multi-series line chart (used when Qt Charts is not installed, and for sparklines).
class LineChart : public QWidget {
    Q_OBJECT
public:
    struct Series { QString name; QColor color; QVector<QPointF> points; };   // x = julian day
    explicit LineChart(QWidget *parent = nullptr);
    void setSeries(const QVector<Series> &s) { m_series = s; update(); }
    QSize sizeHint() const override { return {480, 240}; }
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QVector<Series> m_series;
};

} // namespace mom
