/* src/c_math/rig_interp.h
 *
 * Momentum 2D exercise rig — pure C99 pose maths.
 * Keyframe interpolation, forward kinematics, analytic two-bone IK and
 * orthographic projection (side / front view). No Qt, no allocation.
 *
 * Coordinate system (metres): x = forward, y = up, z = lateral (+ = character's left).
 * Sagittal angles are degrees, counter-clockwise from +x (forward = 0, up = 90, down = -90).
 */
#ifndef MOMENTUM_RIG_INTERP_H
#define MOMENTUM_RIG_INTERP_H

#ifdef __cplusplus
extern "C" {
#endif

enum { RIG_LEFT = 0, RIG_RIGHT = 1 };

typedef enum RigEase {
    RIG_EASE_LINEAR = 0,
    RIG_EASE_IN_OUT_CUBIC = 1,
    RIG_EASE_IN_OUT_SINE = 2,
    RIG_EASE_OUT_BACK = 3
} RigEase;

/* One full body pose. All angles in degrees. Index [0] = left, [1] = right. */
typedef struct RigPose {
    float rootX, rootY;   /* pelvis position (ROOT anchor) or offset (FEET anchor)  */
    float lean;           /* trunk pitch: 0 upright, +90 horizontal face-down        */
    float neck;           /* head pitch relative to trunk, + = chin down             */
    float shFlex[2];      /* shoulder flexion: 0 arm hanging, 90 forward, 180 up     */
    float shAbd[2];       /* shoulder abduction: 0 at side, 90 out sideways          */
    float elbow[2];       /* elbow flexion: 0 straight                               */
    float elbowAbd[2];    /* forearm abduction delta vs. upper arm (face pulls)      */
    float hipFlex[2];     /* hip flexion: 0 leg in line with trunk, 90 thigh forward */
    float hipAbd[2];      /* hip abduction                                           */
    float knee[2];        /* knee flexion: 0 straight                                */
    float ankle[2];       /* ankle: + dorsiflex, - plantar (IK legs: foot world pitch)*/
    float handX, handY;   /* IK target for both hands (RIG_IK_ARMS)                  */
    float footX[2];       /* IK target ankles x (RIG_IK_LEGS)                        */
    float footY[2];       /* IK target ankles y (RIG_IK_LEGS)                        */
    float lift;           /* vertical offset added last (jumps)                      */
    float prop;           /* prop phase (rope angle in degrees, sled travel...)      */
} RigPose;

#define RIG_POSE_FLOATS ((int)(sizeof(RigPose) / sizeof(float)))

typedef struct RigKeyframe {
    float t;              /* 0..1 position in loop                                   */
    int ease;             /* RigEase used from this key to the next                  */
    RigPose pose;
} RigKeyframe;

typedef struct RigDims {
    float trunk, neck, headR;
    float upperArm, foreArm;
    float thigh, shin;
    float footFwd, footBack, ankleH;
    float shoulderHalf, hipHalf;
    float chestHalfDepth, waistHalfDepth, torsoHalfWidthTop, torsoHalfWidthBottom;
} RigDims;

typedef enum RigJoint {
    RJ_PELVIS = 0, RJ_NECK, RJ_HEAD,
    RJ_SHOULDER_L, RJ_ELBOW_L, RJ_HAND_L,
    RJ_SHOULDER_R, RJ_ELBOW_R, RJ_HAND_R,
    RJ_HIP_L, RJ_KNEE_L, RJ_ANKLE_L, RJ_HEEL_L, RJ_TOE_L,
    RJ_HIP_R, RJ_KNEE_R, RJ_ANKLE_R, RJ_HEEL_R, RJ_TOE_R,
    RJ_COUNT
} RigJoint;

typedef struct RigVec3 { float x, y, z; } RigVec3;

typedef struct RigSkeleton {
    RigVec3 j[RJ_COUNT];
    float trunkAngle;     /* sagittal world angle of the spine (pelvis -> neck)      */
    float headAngle;      /* sagittal world angle of the head axis                   */
} RigSkeleton;

/* Solve flags */
enum {
    RIG_ANCHOR_ROOT  = 0x00,  /* pelvis placed at (rootX, rootY)                     */
    RIG_ANCHOR_FEET  = 0x01,  /* lowest foot point on ground, mean ankle x = rootX   */
    RIG_ANCHOR_HANDS = 0x02,  /* mean hand position = params.anchorX/anchorY         */
    RIG_ANCHOR_MASK  = 0x03,
    RIG_IK_ARMS      = 0x10,  /* hands reach (handX, handY)                          */
    RIG_IK_LEGS      = 0x20,  /* ankles reach (footX[s], footY[s])                   */
    RIG_IK_ARMS_BACKBAR = 0x40 /* hands reach a bar resting on the upper back        */
};

typedef struct RigSolveParams {
    float anchorX, anchorY;   /* RIG_ANCHOR_HANDS target                            */
    int armBend;              /* +1 / -1 : which side the elbows bend to            */
    int legBend;              /* +1 / -1 : which side the knees bend to (+1 fwd)    */
} RigSolveParams;

void  rig_default_dims(RigDims *d);
void  rig_default_params(RigSolveParams *p);

float rig_ease(int mode, float t);
/* Interpolates one bone angle (degrees) from a to b at t in [0,1] with easing. */
float rig_interp_bone(float a, float b, float t, int ease);
/* Samples a looping keyframe track at phase in [0,1). Keys must be sorted by t. */
void  rig_interp_pose(const RigKeyframe *keys, int count, float phase, RigPose *out);

/* Analytic two-bone IK in a plane. Returns 1 if target was reachable, 0 if clamped.
 * Outputs world angles (degrees) for the first and second bone. */
int   rig_ik_two_bone(float rootX, float rootY, float targetX, float targetY,
                      float len1, float len2, int bendSign,
                      float *outAngle1, float *outAngle2);

/* Forward kinematics + IK + anchoring. */
void  rig_solve(const RigPose *pose, const RigDims *dims, unsigned flags,
                const RigSolveParams *params, RigSkeleton *out);

typedef enum RigView { RIG_VIEW_SIDE = 0, RIG_VIEW_FRONT = 1 } RigView;

/* Orthographic projection: screen x right, screen y up (metres). depth: larger = nearer. */
void  rig_project_point(RigVec3 p, int view, float *sx, float *sy, float *depth);
void  rig_project(const RigSkeleton *s, int view, float out[RJ_COUNT][2], float depth[RJ_COUNT]);

#ifdef __cplusplus
}
#endif

#endif /* MOMENTUM_RIG_INTERP_H */
