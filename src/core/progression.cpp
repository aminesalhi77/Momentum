// src/core/progression.cpp
#include "progression.h"

#include <QCoreApplication>
#include <cmath>

namespace mom {

namespace {
QString tr(const char *s) { return QCoreApplication::translate("Progression", s); }
double roundTo(double v, double step) { return step > 0 ? std::round(v / step) * step : v; }
}

QPair<int, int> Progression::repRange(Goal g, const Exercise &e)
{
    if (e.timed) return {qMax(10, e.defaultReps - 15), e.defaultReps + 30};
    if (!e.weighted) return {qMax(5, e.defaultReps - 3), e.defaultReps + 8};
    switch (g) {
    case Goal::Strength: return {3, 6};
    case Goal::Muscle: return {8, 12};
    case Goal::FatLoss: return {10, 15};
    case Goal::Endurance: return {15, 20};
    case Goal::General: return {8, 12};
    }
    return {8, 12};
}

OverloadSuggestion Progression::suggest(const Exercise &e, const QVector<SetEntry> &last, Goal goal)
{
    OverloadSuggestion s;
    const auto range = repRange(goal, e);
    s.sets = e.defaultSets;
    if (last.isEmpty()) {
        s.reps = e.weighted ? range.first : e.defaultReps;
        s.weightKg = e.defaultWeightKg;
        s.reason = tr("First time: start light and own the movement.");
        return s;
    }
    int minReps = INT_MAX, formSum = 0, rated = 0;
    double weight = 0;
    for (const SetEntry &x : last) {
        minReps = qMin(minReps, x.reps);
        weight = qMax(weight, x.weightKg);
        if (x.formScore > 0) { formSum += x.formScore; ++rated; }
    }
    const double avgForm = rated ? double(formSum) / rated : 3.5;
    s.sets = qMax(e.defaultSets, int(last.size()));
    s.weightKg = weight;

    if (avgForm < 3.0) {
        s.reps = minReps;
        s.reason = tr("Form dipped last time: repeat the load and clean it up.");
        return s;
    }
    if (e.timed) {
        s.reps = minReps + 10;
        s.reason = tr("+10 s on every set.");
        return s;
    }
    if (!e.weighted || e.weightStepKg <= 0) {
        s.reps = minReps + (minReps >= range.second ? 2 : 1);
        s.reason = tr("Beat last time by a rep or two.");
        return s;
    }
    if (minReps >= range.second) {
        s.weightKg = roundTo(weight + e.weightStepKg, e.weightStepKg / 2.0);
        s.reps = range.first;
        s.reason = tr("You hit the top of the range on every set: add weight.");
    } else {
        s.reps = qMax(range.first, minReps + 1);
        s.reason = tr("Same weight, one more rep per set.");
    }
    return s;
}

QVector<Recommendation> Progression::warmup(MuscleMask m)
{
    QVector<Recommendation> out;
    out.push_back({"jumping_jack", tr("Raise the heart rate"), 30, false});
    if (m & (MQuads | MGlutes | MHamstrings | MCalves)) {
        out.push_back({"bodyweight_squat", tr("Groove the squat pattern"), 12, false});
        out.push_back({"glute_bridge", tr("Wake up the glutes"), 10, false});
    }
    if (m & (MChest | MFrontDelt | MSideDelt | MTriceps)) {
        out.push_back({"arm_circles", tr("Open the shoulders"), 30, true});
        out.push_back({"push_up", tr("Easy push-ups to prime the press"), 8, false});
    }
    if (m & (MLats | MTraps | MRearDelt | MBiceps)) {
        out.push_back({"cat_cow", tr("Mobilise the spine"), 8, false});
        out.push_back({{}, tr("Scapular pulls / band pull-aparts"), 12, false});
    }
    if (m & (MLowerBack | MHamstrings))
        out.push_back({"toe_touch", tr("Gentle hamstring hinge"), 20, true});
    out.push_back({{}, tr("Two ramp-up sets at 40% and 70% of your first working weight"), 2, false});
    return out;
}

QVector<Recommendation> Progression::cooldown(MuscleMask m)
{
    QVector<Recommendation> out;
    if (m & (MHamstrings | MLowerBack | MGlutes))
        out.push_back({"toe_touch", tr("Hamstring stretch"), 40, true});
    if (m & (MQuads))
        out.push_back({{}, tr("Standing quad stretch, each leg"), 30, true});
    if (m & (MChest | MFrontDelt))
        out.push_back({{}, tr("Doorway chest stretch"), 30, true});
    if (m & (MLats | MTraps | MRearDelt))
        out.push_back({"cat_cow", tr("Slow cat-cow to decompress"), 8, false});
    if (m & (MCalves))
        out.push_back({{}, tr("Wall calf stretch, each leg"), 30, true});
    if (m & (MCardio))
        out.push_back({{}, tr("Walk it off until breathing settles"), 120, true});
    out.push_back({{}, tr("Box breathing: 4 s in, 4 s hold, 4 s out"), 60, true});
    return out;
}

} // namespace mom
