// src/pages/progressphotos.cpp — see progressphotos.h
#include "progressphotos.h"

#include "filebridge.h"
#include "fx.h"
#include "theme.h"

#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace mom {

namespace {
QDate dateOf(const QString &file)
{
    return QDate::fromString(QFileInfo(file).baseName().left(10), QStringLiteral("yyyy-MM-dd"));
}
} // namespace

ProgressPhotos::ProgressPhotos(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    auto *l = new QVBoxLayout(this);
    l->setContentsMargins(0, 16, 0, 0);
    l->setSpacing(12);
    auto *head = new QHBoxLayout();
    auto *title = new QLabel(tr("Progress photos"), this);
    title->setProperty("role", "title");
    head->addWidget(title, 1);
    auto *add = new RippleButton(tr("+ Add photo"), this);
    add->setProperty("kind", "primary");
    auto *cmp = new RippleButton(tr("Compare"), this);
    auto *del = new RippleButton(tr("Delete"), this);
    del->setProperty("kind", "ghost");
    head->addWidget(add);
    head->addWidget(cmp);
    head->addWidget(del);
    l->addLayout(head);
    auto *hint = new QLabel(tr("Same spot, same light, every 2–4 weeks. Select two photos to compare them; with none selected you see your first and latest."), this);
    hint->setProperty("role", "faint");
    hint->setWordWrap(true);
    l->addWidget(hint);
    m_empty = new QLabel(tr("No photos yet. Your first one is the \"before\" you'll be glad you took."), this);
    m_empty->setProperty("role", "muted");
    m_empty->setWordWrap(true);
    l->addWidget(m_empty);
    m_list = new QListWidget(this);
    m_list->setViewMode(QListView::IconMode);
    m_list->setIconSize(QSize(132, 176));
    m_list->setGridSize(QSize(150, 214));
    m_list->setResizeMode(QListView::Adjust);
    m_list->setMovement(QListView::Static);
    m_list->setSelectionMode(QAbstractItemView::MultiSelection);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setAccessibleName(tr("Progress photos"));
    l->addWidget(m_list, 1);
    connect(add, &QPushButton::clicked, this, &ProgressPhotos::addPhoto);
    connect(cmp, &QPushButton::clicked, this, &ProgressPhotos::compare);
    connect(del, &QPushButton::clicked, this, &ProgressPhotos::removeSelected);
    connect(m_ctx, &AppContext::snapshotChanged, this, [this] { if (isVisible()) refresh(); });
}

QString ProgressPhotos::folder() const
{
    const QString d = m_ctx->dataDir() + QStringLiteral("/photos/%1").arg(m_ctx->profileId());
    QDir().mkpath(d);
    return d;
}

void ProgressPhotos::refresh()
{
    m_list->clear();
    const QFileInfoList files = QDir(folder()).entryInfoList({QStringLiteral("*.jpg")}, QDir::Files, QDir::Name | QDir::Reversed);
    for (const QFileInfo &fi : files) {
        QImageReader r(fi.absoluteFilePath());
        r.setAutoTransform(true);
        const QSize s = r.size();
        if (s.isValid()) r.setScaledSize(s.scaled(QSize(264, 352), Qt::KeepAspectRatio));
        auto *it = new QListWidgetItem(QIcon(QPixmap::fromImage(r.read())), QLocale().toString(dateOf(fi.fileName()), QLocale::ShortFormat));
        it->setData(Qt::UserRole, fi.absoluteFilePath());
        m_list->addItem(it);
    }
    m_empty->setVisible(files.isEmpty());
}

void ProgressPhotos::addPhoto()
{
    const QString src = files::openSource(this, tr("Add a progress photo"), tr("Images (*.jpg *.jpeg *.png *.heic *.webp)"));
    if (src.isEmpty()) return;
    QImageReader r(src);
    r.setAutoTransform(true);   // phone photos carry their rotation in EXIF
    QImage img = r.read();
    if (img.isNull()) { QMessageBox::warning(this, tr("Progress photo"), tr("That file isn't an image Momentum can read.")); return; }
    if (qMax(img.width(), img.height()) > 1600) img = img.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    const QString dst = folder() + QStringLiteral("/%1.jpg").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HHmmss")));
    if (!img.save(dst, "JPG", 88)) { QMessageBox::warning(this, tr("Progress photo"), tr("Could not save the photo.")); return; }
    emit m_ctx->toast(tr("Photo added"));
    refresh();
}

QString ProgressPhotos::weightNear(const QDate &d) const
{
    const Measurement *best = nullptr;
    for (const Measurement &m : m_ctx->snapshot().measurements)
        if (m.weightKg > 0 && (!best || qAbs(m.date.daysTo(d)) < qAbs(best->date.daysTo(d)))) best = &m;
    return best && qAbs(best->date.daysTo(d)) <= 21 ? tr("%1 kg").arg(QLocale().toString(best->weightKg, 'f', 1)) : QString();
}

void ProgressPhotos::compare()
{
    QStringList pick;
    for (QListWidgetItem *it : m_list->selectedItems()) pick << it->data(Qt::UserRole).toString();
    if (pick.size() != 2) {
        if (m_list->count() < 2) { emit m_ctx->toast(tr("Add at least two photos to compare.")); return; }
        pick = {m_list->item(m_list->count() - 1)->data(Qt::UserRole).toString(), m_list->item(0)->data(Qt::UserRole).toString()};
    }
    std::sort(pick.begin(), pick.end());   // file names start with the date: oldest first
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Before and after"));
    auto *row = new QHBoxLayout(&dlg);
    for (int i = 0; i < 2; ++i) {
        auto *col = new QVBoxLayout();
        QImageReader r(pick[i]);
        r.setAutoTransform(true);
        const QSize s = r.size();
        if (s.isValid()) r.setScaledSize(s.scaled(QSize(520, 700), Qt::KeepAspectRatio));
        auto *pic = new QLabel(&dlg);
        pic->setPixmap(QPixmap::fromImage(r.read()));
        pic->setAlignment(Qt::AlignCenter);
        pic->setScaledContents(false);
        col->addWidget(pic, 1);
        const QDate d = dateOf(pick[i]);
        const QString w = weightNear(d);
        auto *cap = new QLabel(QStringLiteral("<b>%1</b> · %2%3").arg(i ? tr("After") : tr("Before"), QLocale().toString(d, QLocale::ShortFormat),
                                                                   w.isEmpty() ? QString() : QStringLiteral(" · ") + w), &dlg);
        cap->setAlignment(Qt::AlignCenter);
        col->addWidget(cap);
        row->addLayout(col);
    }
    const int days = int(dateOf(pick[0]).daysTo(dateOf(pick[1])));
    dlg.setWindowTitle(tr("Before and after · %n day(s) apart", nullptr, days));
    if (adaptive::compact()) dlg.setWindowState(Qt::WindowMaximized);
    dlg.exec();
}

void ProgressPhotos::removeSelected()
{
    const QList<QListWidgetItem *> sel = m_list->selectedItems();
    if (sel.isEmpty()) { emit m_ctx->toast(tr("Select the photos to delete first.")); return; }
    if (QMessageBox::question(this, tr("Delete photos"), tr("Delete %n photo(s) from this device?", nullptr, int(sel.size()))) != QMessageBox::Yes) return;
    for (QListWidgetItem *it : sel) QFile::remove(it->data(Qt::UserRole).toString());
    refresh();
}

} // namespace mom
