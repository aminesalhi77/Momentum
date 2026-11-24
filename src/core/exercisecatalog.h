// src/core/exercisecatalog.h — built-in exercises + JSON plugin import/export.
#pragma once

#include "models.h"

#include <QJsonObject>
#include <QStringList>
#include <QVector>

namespace mom {

class ExerciseCatalog {
public:
    static const QVector<Exercise> &builtins();
    static const Exercise *builtin(const QString &slug);

    static QJsonObject toJson(const Exercise &e);
    // Returns false and fills `error` if a required field is missing or invalid.
    static bool fromJson(const QJsonObject &o, Exercise *out, QString *error);

    // Plugin file format: { "momentumExercises": 1, "exercises": [ {...}, ... ] }
    static QVector<Exercise> loadPluginFile(const QString &path, QStringList *errors);
    static bool savePluginFile(const QString &path, const QVector<Exercise> &list, QString *error);

    static MuscleMask muscleFromKey(const QString &key);
    static QString muscleKey(Muscle m);
};

} // namespace mom
