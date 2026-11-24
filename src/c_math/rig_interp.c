/* src/c_math/rig_interp.c — see rig_interp.h for conventions. */
#include "rig_interp.h"

#include <math.h>
#include <string.h>

#define RIG_PI 3.14159265358979323846f
#define DEG2RAD(d) ((d) * (RIG_PI / 180.0f))
#define RAD2DEG(r) ((r) * (180.0f / RIG_PI))

void rig_default_dims(RigDims *d)
{
    d->trunk = 0.50f;  d->neck = 0.08f;  d->headR = 0.115f;
    d->upperArm = 0.29f; d->foreArm = 0.27f;
    d->thigh = 0.43f;  d->shin = 0.42f;
    d->footFwd = 0.16f; d->footBack = 0.05f; d->ankleH = 0.07f;
    d->shoulderHalf = 0.18f; d->hipHalf = 0.09f;
    d->chestHalfDepth = 0.11f; d->waistHalfDepth = 0.095f;
    d->torsoHalfWidthTop = 0.17f; d->torsoHalfWidthBottom = 0.14f;
}

void rig_default_params(RigSolveParams *p)
{
    p->anchorX = 0.0f; p->anchorY = 2.2f;
    p->armBend = -1;   p->legBend = 1;
}

float rig_ease(int mode, float t)
{
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    switch (mode) {
    case RIG_EASE_IN_OUT_CUBIC:
        return t < 0.5f ? 4.0f * t * t * t : 1.0f - powf(-2.0f * t + 2.0f, 3.0f) * 0.5f;
    case RIG_EASE_IN_OUT_SINE:
        return -(cosf(RIG_PI * t) - 1.0f) * 0.5f;
    case RIG_EASE_OUT_BACK: {
        const float c1 = 1.70158f, c3 = c1 + 1.0f;
        const float u = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }
    case RIG_EASE_LINEAR:
    default:
        return t;
    }
}

float rig_interp_bone(float a, float b, float t, int ease)
{
    return a + (b - a) * rig_ease(ease, t);
}

void rig_interp_pose(const RigKeyframe *keys, int count, float phase, RigPose *out)
{
    int i, k = 0;
    float t0, t1, u, e;
    const float *pa, *pb;
    float *po;

    if (count <= 0) { memset(out, 0, sizeof *out); return; }
    if (count == 1) { *out = keys[0].pose; return; }

    phase -= floorf(phase);                      /* wrap into [0,1) */

    /* find segment start: last key with t <= phase (or the final key for wrap) */
    if (phase < keys[0].t) {
        k = count - 1;                           /* wrap segment last -> first */
    } else {
        for (i = 0; i < count; ++i)
            if (keys[i].t <= phase) k = i;
    }

    if (k == count - 1) {
        t0 = keys[k].t;
        t1 = keys[0].t + 1.0f;
        if (phase < t0) phase += 1.0f;
        pa = (const float *)&keys[k].pose;
        pb = (const float *)&keys[0].pose;
    } else {
        t0 = keys[k].t;
        t1 = keys[k + 1].t;
        pa = (const float *)&keys[k].pose;
        pb = (const float *)&keys[k + 1].pose;
    }

    u = (t1 - t0) > 1e-6f ? (phase - t0) / (t1 - t0) : 0.0f;
    e = rig_ease(keys[k].ease, u);
    po = (float *)out;

    for (i = 0; i < RIG_POSE_FLOATS; ++i)
        po[i] = pa[i] + (pb[i] - pa[i]) * e;

    /* prop phase always advances linearly so ropes/sleds keep constant speed */
    out->prop = keys[k].pose.prop + (((k == count - 1) ? keys[0].pose.prop : keys[k + 1].pose.prop)
                                      - keys[k].pose.prop) * u;
}

int rig_ik_two_bone(float rootX, float rootY, float targetX, float targetY,
                    float len1, float len2, int bendSign,
                    float *outAngle1, float *outAngle2)
{
    float dx = targetX - rootX, dy = targetY - rootY;
    float d = sqrtf(dx * dx + dy * dy);
    const float minD = fabsf(len1 - len2) + 1e-4f;
    const float maxD = len1 + len2 - 1e-4f;
    int reachable = 1;
    float base, cosA, a, ex, ey;

    if (len1 <= 1e-6f || len2 <= 1e-6f) {        /* degenerate (fully abducted limb) */
        base = RAD2DEG(atan2f(dy, dx));
        *outAngle1 = base; *outAngle2 = base;
        return 0;
    }
    if (d < minD) { d = minD; reachable = 0; }
    if (d > maxD) { d = maxD; reachable = 0; }

    base = atan2f(dy, dx);
    cosA = (len1 * len1 + d * d - len2 * len2) / (2.0f * len1 * d);
    if (cosA > 1.0f) cosA = 1.0f;
    if (cosA < -1.0f) cosA = -1.0f;
    a = acosf(cosA);

    *outAngle1 = RAD2DEG(base + (bendSign >= 0 ? a : -a));
    ex = rootX + cosf(DEG2RAD(*outAngle1)) * len1;
    ey = rootY + sinf(DEG2RAD(*outAngle1)) * len1;
    {
        /* second bone points from the joint towards the (clamped) target */
        float tx = rootX + cosf(base) * d, ty = rootY + sinf(base) * d;
        *outAngle2 = RAD2DEG(atan2f(ty - ey, tx - ex));
    }
    return reachable;
}

/* ---- internal helpers ------------------------------------------------------ */

static RigVec3 v3(float x, float y, float z) { RigVec3 r; r.x = x; r.y = y; r.z = z; return r; }
static RigVec3 vadd(RigVec3 a, RigVec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static RigVec3 vscale(RigVec3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }

/* direction from sagittal angle a (deg) and abduction phi (deg) for side s */
static RigVec3 dir3(float a, float phi, int side)
{
    const float ca = cosf(DEG2RAD(a)), sa = sinf(DEG2RAD(a));
    const float cp = cosf(DEG2RAD(phi)), sp = sinf(DEG2RAD(phi));
    const float lat = (side == RIG_LEFT) ? 1.0f : -1.0f;
    return v3(ca * cp, sa * cp, lat * sp);
}

static RigVec3 dir2(float a) { return v3(cosf(DEG2RAD(a)), sinf(DEG2RAD(a)), 0.0f); }

static void place_foot(RigSkeleton *s, const RigDims *d, int side, float shinAngle, float ankleDeg)
{
    const int A = side == RIG_LEFT ? RJ_ANKLE_L : RJ_ANKLE_R;
    const int H = side == RIG_LEFT ? RJ_HEEL_L : RJ_HEEL_R;
    const int T = side == RIG_LEFT ? RJ_TOE_L : RJ_TOE_R;
    const float fa = shinAngle + 90.0f + ankleDeg;
    const RigVec3 f = dir2(fa), n = dir2(fa - 90.0f);
    s->j[H] = vadd(s->j[A], vadd(vscale(f, -d->footBack), vscale(n, d->ankleH)));
    s->j[T] = vadd(s->j[A], vadd(vscale(f, d->footFwd), vscale(n, d->ankleH)));
}

static void place_leg_fk(RigSkeleton *s, const RigDims *d, const RigPose *p, int side)
{
    const int H = side == RIG_LEFT ? RJ_HIP_L : RJ_HIP_R;
    const int K = side == RIG_LEFT ? RJ_KNEE_L : RJ_KNEE_R;
    const int A = side == RIG_LEFT ? RJ_ANKLE_L : RJ_ANKLE_R;
    const float thighA = s->trunkAngle + 180.0f + p->hipFlex[side];
    const float shinA = thighA - p->knee[side];
    s->j[K] = vadd(s->j[H], vscale(dir3(thighA, p->hipAbd[side], side), d->thigh));
    s->j[A] = vadd(s->j[K], vscale(dir3(shinA, p->hipAbd[side], side), d->shin));
    place_foot(s, d, side, shinA, p->ankle[side]);
}

static void place_leg_ik(RigSkeleton *s, const RigDims *d, const RigPose *p, int side, int bend)
{
    const int H = side == RIG_LEFT ? RJ_HIP_L : RJ_HIP_R;
    const int K = side == RIG_LEFT ? RJ_KNEE_L : RJ_KNEE_R;
    const int A = side == RIG_LEFT ? RJ_ANKLE_L : RJ_ANKLE_R;
    const float phi = p->hipAbd[side];
    const float cp = cosf(DEG2RAD(phi));
    float a1, a2;
    rig_ik_two_bone(s->j[H].x, s->j[H].y, p->footX[side], p->footY[side],
                    d->thigh * cp, d->shin * cp, bend, &a1, &a2);
    s->j[K] = vadd(s->j[H], vscale(dir3(a1, phi, side), d->thigh));
    s->j[A] = vadd(s->j[K], vscale(dir3(a2, phi, side), d->shin));
    /* with leg IK the ankle value is the foot's world pitch (0 = flat on the floor) */
    place_foot(s, d, side, -90.0f, p->ankle[side]);
}

static void place_arm_fk(RigSkeleton *s, const RigDims *d, const RigPose *p, int side)
{
    const int S = side == RIG_LEFT ? RJ_SHOULDER_L : RJ_SHOULDER_R;
    const int E = side == RIG_LEFT ? RJ_ELBOW_L : RJ_ELBOW_R;
    const int W = side == RIG_LEFT ? RJ_HAND_L : RJ_HAND_R;
    const float upA = s->trunkAngle + 180.0f + p->shFlex[side];
    const float foA = upA + p->elbow[side];
    const float phiU = p->shAbd[side], phiF = p->shAbd[side] + p->elbowAbd[side];
    s->j[E] = vadd(s->j[S], vscale(dir3(upA, phiU, side), d->upperArm));
    s->j[W] = vadd(s->j[E], vscale(dir3(foA, phiF, side), d->foreArm));
}

static void place_arm_ik(RigSkeleton *s, const RigDims *d, const RigPose *p, int side,
                         float tx, float ty, int bend)
{
    const int S = side == RIG_LEFT ? RJ_SHOULDER_L : RJ_SHOULDER_R;
    const int E = side == RIG_LEFT ? RJ_ELBOW_L : RJ_ELBOW_R;
    const int W = side == RIG_LEFT ? RJ_HAND_L : RJ_HAND_R;
    const float phiU = p->shAbd[side], phiF = p->shAbd[side] + p->elbowAbd[side];
    float a1, a2;
    rig_ik_two_bone(s->j[S].x, s->j[S].y, tx, ty,
                    d->upperArm * cosf(DEG2RAD(phiU)), d->foreArm * cosf(DEG2RAD(phiF)),
                    bend, &a1, &a2);
    s->j[E] = vadd(s->j[S], vscale(dir3(a1, phiU, side), d->upperArm));
    s->j[W] = vadd(s->j[E], vscale(dir3(a2, phiF, side), d->foreArm));
}

static void translate(RigSkeleton *s, float dx, float dy)
{
    int i;
    for (i = 0; i < RJ_COUNT; ++i) { s->j[i].x += dx; s->j[i].y += dy; }
}

static void place_trunk(RigSkeleton *s, const RigDims *d, const RigPose *p, RigVec3 pelvis)
{
    RigVec3 up, shoulderBase;
    s->trunkAngle = 90.0f - p->lean;
    s->headAngle = s->trunkAngle - p->neck;
    up = dir2(s->trunkAngle);
    s->j[RJ_PELVIS] = pelvis;
    s->j[RJ_NECK] = vadd(pelvis, vscale(up, d->trunk));
    s->j[RJ_HEAD] = vadd(s->j[RJ_NECK], vscale(dir2(s->headAngle), d->neck + d->headR));
    shoulderBase = vadd(s->j[RJ_NECK], vscale(up, -0.035f));
    s->j[RJ_SHOULDER_L] = vadd(shoulderBase, v3(0, 0, d->shoulderHalf));
    s->j[RJ_SHOULDER_R] = vadd(shoulderBase, v3(0, 0, -d->shoulderHalf));
    s->j[RJ_HIP_L] = vadd(pelvis, v3(0, 0, d->hipHalf));
    s->j[RJ_HIP_R] = vadd(pelvis, v3(0, 0, -d->hipHalf));
}

void rig_solve(const RigPose *p, const RigDims *d, unsigned flags,
               const RigSolveParams *params, RigSkeleton *s)
{
    RigSolveParams defp;
    const unsigned anchor = flags & RIG_ANCHOR_MASK;
    int side, i;

    if (!params) { rig_default_params(&defp); params = &defp; }
    memset(s, 0, sizeof *s);

    if (anchor == RIG_ANCHOR_ROOT) {
        place_trunk(s, d, p, v3(p->rootX, p->rootY, 0.0f));
        for (side = 0; side < 2; ++side) {
            if (flags & RIG_IK_LEGS) place_leg_ik(s, d, p, side, params->legBend);
            else place_leg_fk(s, d, p, side);
        }
    } else {
        place_trunk(s, d, p, v3(0.0f, 0.0f, 0.0f));
        for (side = 0; side < 2; ++side) place_leg_fk(s, d, p, side);
    }

    for (side = 0; side < 2; ++side) place_arm_fk(s, d, p, side);

    if (anchor == RIG_ANCHOR_FEET) {
        const int feet[4] = { RJ_HEEL_L, RJ_TOE_L, RJ_HEEL_R, RJ_TOE_R };
        float minY = 1e9f, meanX = 0.5f * (s->j[RJ_ANKLE_L].x + s->j[RJ_ANKLE_R].x);
        for (i = 0; i < 4; ++i) if (s->j[feet[i]].y < minY) minY = s->j[feet[i]].y;
        translate(s, p->rootX - meanX, p->rootY - minY);
    } else if (anchor == RIG_ANCHOR_HANDS) {
        const float hx = 0.5f * (s->j[RJ_HAND_L].x + s->j[RJ_HAND_R].x);
        const float hy = 0.5f * (s->j[RJ_HAND_L].y + s->j[RJ_HAND_R].y);
        translate(s, params->anchorX - hx, params->anchorY - hy);
    }

    if (anchor != RIG_ANCHOR_HANDS) {
        if (flags & RIG_IK_ARMS_BACKBAR) {
            const RigVec3 up = dir2(s->trunkAngle), fwd = dir2(s->trunkAngle - 90.0f);
            const RigVec3 bar = vadd(s->j[RJ_NECK], vadd(vscale(fwd, -0.10f), vscale(up, -0.05f)));
            for (side = 0; side < 2; ++side)
                place_arm_ik(s, d, p, side, bar.x, bar.y, params->armBend);
        } else if (flags & RIG_IK_ARMS) {
            for (side = 0; side < 2; ++side)
                place_arm_ik(s, d, p, side, p->handX, p->handY, params->armBend);
        }
    }

    if (p->lift != 0.0f) translate(s, 0.0f, p->lift);
}

void rig_project_point(RigVec3 p, int view, float *sx, float *sy, float *depth)
{
    if (view == RIG_VIEW_FRONT) {
        /* camera in front of the character: character's left appears on screen right */
        *sx = p.z; *sy = p.y; *depth = p.x;
    } else {
        /* camera on the character's right side, character faces screen right */
        *sx = p.x; *sy = p.y; *depth = -p.z;
    }
}

void rig_project(const RigSkeleton *s, int view, float out[RJ_COUNT][2], float depth[RJ_COUNT])
{
    int i;
    for (i = 0; i < RJ_COUNT; ++i)
        rig_project_point(s->j[i], view, &out[i][0], &out[i][1], &depth[i]);
}
