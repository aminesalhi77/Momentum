// src/core/training.h — strength maths and training programs (no Qt Widgets: unit-testable).
#pragma once

#include "models.h"

#include <QDate>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>

namespace mom {

// Estimated one-rep max (Epley; 1 rep = the weight itself, capped at 12 reps where it stops being useful).
double estimatedOneRepMax(double weightKg, int reps);

// What "progress" means for an exercise: load (e1RM), reps (bodyweight) or seconds (holds).
enum class ProgressMetric { OneRepMax, Reps, Seconds };
ProgressMetric progressMetricFor(const Exercise &e);
QString progressMetricUnit(ProgressMetric m);

struct ExerciseRecords {
    int sessions = 0;
    double bestE1rm = 0, bestWeight = 0, bestSessionVolume = 0;
    int bestReps = 0;                    // most reps (or seconds) in one set
    QDate lastTrained;
    QVector<QPointF> history;            // x = julian day, y = best metric value that session
};
ExerciseRecords exerciseRecords(const QVector<WorkoutSession> &sessions, const Exercise &e);

// Personal records set in `session` compared with every earlier session.
struct PersonalRecord {
    int exerciseId = -1;
    QString kind;                        // "e1rm" | "weight" | "reps" | "volume"
    double value = 0, previous = 0;
};
QVector<PersonalRecord> personalRecords(const QVector<WorkoutSession> &history, const WorkoutSession &session,
                                        const QHash<int, Exercise> &exercisesById);

// Plates per side for a barbell load. Returns the plates (heaviest first) and what can't be loaded.
struct PlateLoad {
    QVector<double> perSide;
    double remainder = 0;                // > 0 when the target isn't reachable with the plate set
    double achieved = 0;
};
PlateLoad platesFor(double targetKg, double barKg = 20.0,
                    const QVector<double> &available = {25, 20, 15, 10, 5, 2.5, 1.25});
bool usesBarbell(const Exercise &e);

// ---- training programs --------------------------------------------------------------------------
struct ProgramItem { QString slug; int sets = 3; int reps = 8; };
struct ProgramDay { QString name; QVector<ProgramItem> items; TrainingMode mode = TrainingMode::Gym; };
struct Program {
    QString key, name, level, description;
    int daysPerWeek = 3;
    QVector<ProgramDay> days;            // rotated in order
};

class Programs {
public:
    static const QVector<Program> &all();
    static const Program *find(const QString &key);
};

} // namespace mom
