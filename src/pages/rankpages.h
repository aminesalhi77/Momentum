// src/pages/rankpages.h — rank ladder (all 55 leagues on a path), trophy room, leaderboard.
#pragma once

#include "appcontext.h"

#include <QHash>
#include <QPixmap>
#include <QWidget>
#include <memory>

class QScrollArea;
class QTimer;

namespace Ui { class TrophyRoomPage; class LeaderboardPage; }

namespace mom {

class TrophyWidget;

class LadderView : public QWidget {
    Q_OBJECT
public:
    explicit LadderView(QWidget *parent = nullptr);
    void setState(int currentLeague, qint64 rankXp, const AvatarLook &look);
    QPointF nodeCenter(int index) const;
    QSize sizeHint() const override;
protected:
    void paintEvent(QPaintEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
private:
    int nodeAt(const QPointF &p) const;
    QPixmap emblem(int index, bool locked);
    int m_current = 0;
    qint64 m_xp = 0;
    AvatarLook m_look;
    QPixmap m_avatar;
    QHash<int, QPixmap> m_cache;
    double m_t = 0;
    int m_hover = -1;
};

class LadderPage : public QWidget {
    Q_OBJECT
public:
    explicit LadderPage(AppContext *ctx, QWidget *parent = nullptr);
protected:
    void showEvent(QShowEvent *e) override;
private:
    AppContext *m_ctx;
    QScrollArea *m_scroll;
    LadderView *m_view;
};

class TrophyRoomPage : public QWidget {
    Q_OBJECT
public:
    explicit TrophyRoomPage(AppContext *ctx, QWidget *parent = nullptr);
    ~TrophyRoomPage() override;
protected:
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void changeEvent(QEvent *e) override;
private:
    void refresh();
    void relayout();
    AppContext *m_ctx;
    std::unique_ptr<Ui::TrophyRoomPage> ui;
    QVector<TrophyWidget *> m_tiles;
    QString m_filter = QStringLiteral("all");
    QTimer *m_shimmer;
    int m_cols = 0;
};

class LeaderboardPage : public QWidget {
    Q_OBJECT
public:
    explicit LeaderboardPage(AppContext *ctx, QWidget *parent = nullptr);
    ~LeaderboardPage() override;
protected:
    void showEvent(QShowEvent *e) override;
    void changeEvent(QEvent *e) override;
private:
    struct Row { QString syncId, name; int league = 0; qint64 xp = 0; int streak = 0; AvatarLook look; bool you = false, local = false, friendRow = false; };
    void reload();
    void sync();
    void addFromFile();
    void showRow(int row);
    AppContext *m_ctx;
    std::unique_ptr<Ui::LeaderboardPage> ui;
    QVector<Row> m_rows;
};

} // namespace mom
