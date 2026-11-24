// src/pages/trainingwidgets.h — plate calculator, program picker and per-exercise progress.
#pragma once

#include "training.h"

#include <QDialog>
#include <QWidget>

class QDoubleSpinBox;
class QComboBox;
class QLabel;
class QListWidget;

namespace mom {

class AppContext;

// Barbell drawn from the side with colour-coded plates (competition colours).
class PlateView : public QWidget {
    Q_OBJECT
public:
    explicit PlateView(QWidget *parent = nullptr);
    void setLoad(const PlateLoad &l, double barKg);
    QSize sizeHint() const override { return {420, 150}; }
protected:
    void paintEvent(QPaintEvent *) override;
private:
    PlateLoad m_load;
    double m_bar = 20;
};

class PlateCalculatorDialog : public QDialog {
    Q_OBJECT
public:
    explicit PlateCalculatorDialog(double targetKg, QWidget *parent = nullptr);
    double target() const;
private:
    void recompute();
    QDoubleSpinBox *m_target;
    QComboBox *m_bar;
    PlateView *m_view;
    QLabel *m_text;
};

// Lists the training programs; accepted() with selectedKey().
class ProgramPickerDialog : public QDialog {
    Q_OBJECT
public:
    explicit ProgramPickerDialog(const QString &current, QWidget *parent = nullptr);
    QString selectedKey() const { return m_key; }
private:
    QString m_key;
};

// "Your progress" block for an exercise: records + trend chart (e1RM, reps or seconds).
QWidget *makeProgressPanel(AppContext *ctx, const Exercise &e, QWidget *parent);

} // namespace mom
