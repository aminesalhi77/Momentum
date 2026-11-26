// src/pages/progressphotos.h — progress photos: add a photo (camera roll / files), see them as a
// dated grid, and compare two side by side with the body weight logged closest to each date.
// Photos stay on the device: <data>/photos/<profile id>/yyyy-MM-dd_HHmmss.jpg (max 1600 px).
#pragma once

#include "appcontext.h"

#include <QWidget>

class QListWidget;
class QLabel;

namespace mom {

class ProgressPhotos : public QWidget {
    Q_OBJECT
public:
    explicit ProgressPhotos(AppContext *ctx, QWidget *parent = nullptr);
    void refresh();
    QString folder() const;
private:
    void addPhoto();
    void compare();
    void removeSelected();
    QString weightNear(const QDate &d) const;
    AppContext *m_ctx;
    QListWidget *m_list;
    QLabel *m_empty;
};

} // namespace mom
