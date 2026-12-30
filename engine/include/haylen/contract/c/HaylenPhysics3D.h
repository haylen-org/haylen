// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `53d8c3f74d3e5e23cfacab21948b17b0efcdaf94c8adb4a8401510d2c17a5ec0`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAnimation3D.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenDebug.h"

#ifdef __cplusplus
extern "C" {
#endif

// The 3D physics of the engine, which the built-in plugin `haylen.physics3d` provides: the backends that simulate the worlds of an app and make their shapes, which plugins add and the app chooses by name, the simulation of one world with its bodies, joints and soft bodies as handles, the motions of its characters and vehicles, and the step hooks that plugins add to the worlds.

// A piece of a saved state.
typedef struct HaylenPhysics3DStatePiece3D {
    HaylenStruct header;
    HaylenBytes data;
} HaylenPhysics3DStatePiece3D;

// The id of the type of `HaylenPhysics3DStatePiece3D`, the hash of `haylen.physics3d.StatePiece3D`.
static const uint64_t HAYLEN_PHYSICS3D_STATE_PIECE3D_TYPE = 0xFD4FFAA689C68434ULL;

// The position and the rotation of a body, a character, a wheel or a shape that a query places.
typedef struct HaylenPhysics3DBodyTransform3D {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenQuat rotation;
} HaylenPhysics3DBodyTransform3D;

// The id of the type of `HaylenPhysics3DBodyTransform3D`, the hash of `haylen.physics3d.BodyTransform3D`.
static const uint64_t HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE = 0x19848F10190D7FE5ULL;

// A child of a compound where it stands in the compound.
typedef struct HaylenPhysics3DShapeChild3D {
    HaylenStruct header;
    HaylenObject shape;
    HaylenVec3 position;
    HaylenQuat rotation;
} HaylenPhysics3DShapeChild3D;

// The id of the type of `HaylenPhysics3DShapeChild3D`, the hash of `haylen.physics3d.ShapeChild3D`.
static const uint64_t HAYLEN_PHYSICS3D_SHAPE_CHILD3D_TYPE = 0x09F757A8DCBFEA14ULL;

// What a backend of 3D physics offers besides the bodies, their steps and their events, which every backend simulates. An app that asks for a capability that its backend does not name gets the error `unsupported`.
typedef struct HaylenPhysics3DPhysicsCapabilities3D {
    HaylenStruct header;
    bool joints;
    bool jointDrives;
    bool articulations;
    bool ignoredPairs;
    bool rayQueries;
    bool shapeQueries;
    bool contactFilter;
    bool characters;
    bool rigidCharacters;
    bool wheeledVehicles;
    bool trackedVehicles;
    bool softBodies;
    bool buoyancy;
    bool snapshots;
    bool mutableCompounds;
    bool motionLocks;
    bool motionQuality;
    bool combineRules;
    bool originShift;
    bool debugDrawing;
} HaylenPhysics3DPhysicsCapabilities3D;

// The id of the type of `HaylenPhysics3DPhysicsCapabilities3D`, the hash of `haylen.physics3d.PhysicsCapabilities3D`.
static const uint64_t HAYLEN_PHYSICS3D_PHYSICS_CAPABILITIES3D_TYPE = 0x032AAB599AD17792ULL;

// What a shape weighs and where it lies, at the density it was made with.
typedef struct HaylenPhysics3DShape3DFacts {
    HaylenStruct header;
    HaylenBox3D bounds;
    HaylenVec3 centerOfMass;
    float volume;
    float mass;
    bool solid;
} HaylenPhysics3DShape3DFacts;

// The id of the type of `HaylenPhysics3DShape3DFacts`, the hash of `haylen.physics3d.Shape3D.Facts`.
static const uint64_t HAYLEN_PHYSICS3D_SHAPE3D_FACTS_TYPE = 0xC4789DF0CD78CB1DULL;

// A corner of a triangle.
typedef struct HaylenPhysics3DShape3DCorner {
    HaylenStruct header;
    HaylenVec3 point;
} HaylenPhysics3DShape3DCorner;

// The id of the type of `HaylenPhysics3DShape3DCorner`, the hash of `haylen.physics3d.Shape3D.Corner`.
static const uint64_t HAYLEN_PHYSICS3D_SHAPE3D_CORNER_TYPE = 0x2B4636721D9DBDBFULL;

// What happened to a contact or a body in a step.
enum HaylenPhysics3DContactFilter3DContactKind { HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_KIND_CONTACT_BEGIN = 0, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_KIND_CONTACT_PERSIST = 1, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_KIND_CONTACT_END = 2, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_KIND_HIT = 3, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_KIND_SENSOR_BEGIN = 4, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_KIND_SENSOR_END = 5, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_KIND_WAKE = 6, HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_KIND_SLEEP = 7 };

// A point where two bodies touch.
typedef struct HaylenPhysics3DContactFilter3DContactPoint {
    HaylenStruct header;
    HaylenVec3 point;
    float separation;
    float normalImpulse;
} HaylenPhysics3DContactFilter3DContactPoint;

// The id of the type of `HaylenPhysics3DContactFilter3DContactPoint`, the hash of `haylen.physics3d.ContactFilter3D.ContactPoint`.
static const uint64_t HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_POINT_TYPE = 0xA63BD897BF53EF89ULL;

// A contact of two bodies, or an event of one body that names it first.
typedef struct HaylenPhysics3DContactFilter3DContact {
    HaylenStruct header;
    uint32_t kind;
    HaylenHandle first;
    HaylenHandle second;
    HaylenVec3 normal;
    float speed;
    float tangentImpulse;
    const HaylenPhysics3DContactFilter3DContactPoint* points;
    size_t pointsCount;
} HaylenPhysics3DContactFilter3DContact;

// The id of the type of `HaylenPhysics3DContactFilter3DContact`, the hash of `haylen.physics3d.ContactFilter3D.Contact`.
static const uint64_t HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_TYPE = 0xD920BBBFFEE5C23DULL;

// The friction and restitution of one contact.
typedef struct HaylenPhysics3DContactFilter3DContactMaterial {
    HaylenStruct header;
    float friction;
    float restitution;
} HaylenPhysics3DContactFilter3DContactMaterial;

// The id of the type of `HaylenPhysics3DContactFilter3DContactMaterial`, the hash of `haylen.physics3d.ContactFilter3D.ContactMaterial`.
static const uint64_t HAYLEN_PHYSICS3D_CONTACT_FILTER3D_CONTACT_MATERIAL_TYPE = 0x336F4D27855A0228ULL;

// Where a character stands.
enum HaylenPhysics3DCharacterMotion3DGroundState { HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_GROUND_STATE_ON_GROUND = 0, HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_GROUND_STATE_ON_STEEP_GROUND = 1, HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_GROUND_STATE_NOT_SUPPORTED = 2, HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_GROUND_STATE_IN_AIR = 3 };

// Whether a new shape needs room.
enum HaylenPhysics3DCharacterMotion3DFit { HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_FIT_CHECKED = 0, HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_FIT_FORCED = 1 };

// The motion of one step.
typedef struct HaylenPhysics3DCharacterMotion3DMove {
    HaylenStruct header;
    HaylenVec3 velocity;
    HaylenVec3 gravity;
    float deltaSeconds;
} HaylenPhysics3DCharacterMotion3DMove;

// The id of the type of `HaylenPhysics3DCharacterMotion3DMove`, the hash of `haylen.physics3d.CharacterMotion3D.Move`.
static const uint64_t HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_MOVE_TYPE = 0x95980B04BBE831CBULL;

// The ground under a character.
typedef struct HaylenPhysics3DCharacterMotion3DGround {
    HaylenStruct header;
    uint32_t state;
    HaylenVec3 position;
    HaylenVec3 normal;
    HaylenVec3 velocity;
    HaylenHandle body;
} HaylenPhysics3DCharacterMotion3DGround;

// The id of the type of `HaylenPhysics3DCharacterMotion3DGround`, the hash of `haylen.physics3d.CharacterMotion3D.Ground`.
static const uint64_t HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_GROUND_TYPE = 0x7A2067584B795331ULL;

// A new character.
typedef struct HaylenPhysics3DCharacterMotion3DOptions {
    HaylenStruct header;
    HaylenObject shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    HaylenVec3 up;
    float maxSlopeAngle;
    float stepHeight;
    float floorDistance;
    float mass;
    float strength;
    float padding;
    float recoverySpeed;
    float predictiveDistance;
    bool gravity;
    uint32_t category;
    uint32_t mask;
    bool innerBody;
    HaylenObject innerShape;
    bool enabled;
} HaylenPhysics3DCharacterMotion3DOptions;

// The id of the type of `HaylenPhysics3DCharacterMotion3DOptions`, the hash of `haylen.physics3d.CharacterMotion3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_OPTIONS_TYPE = 0xEBCD57C3BDB9C7D0ULL;

// A new rigid character.
typedef struct HaylenPhysics3DRigidCharacterMotion3DOptions {
    HaylenStruct header;
    HaylenObject shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    HaylenVec3 up;
    float maxSlopeAngle;
    float mass;
    float friction;
    float gravityScale;
    uint32_t category;
    uint32_t mask;
} HaylenPhysics3DRigidCharacterMotion3DOptions;

// The id of the type of `HaylenPhysics3DRigidCharacterMotion3DOptions`, the hash of `haylen.physics3d.RigidCharacterMotion3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_RIGID_CHARACTER_MOTION3D_OPTIONS_TYPE = 0xD850F1EC7F0C6A99ULL;

// How a gearbox shifts.
enum HaylenPhysics3DWheeledVehicleMotion3DGearboxMode { HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_GEARBOX_MODE_AUTO = 0, HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_GEARBOX_MODE_MANUAL = 1 };

// What the driver of a wheeled vehicle does.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DInput {
    HaylenStruct header;
    float forward;
    float right;
    float brake;
    float handBrake;
} HaylenPhysics3DWheeledVehicleMotion3DInput;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DInput`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.Input`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_INPUT_TYPE = 0x75FC02B9508F28CBULL;

// Where a wheel of a vehicle stands and what it touches.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DWheelState {
    HaylenStruct header;
    HaylenPhysics3DBodyTransform3D transform;
    bool contact;
    HaylenHandle ground;
    HaylenVec3 contactPoint;
    HaylenVec3 contactNormal;
    float suspensionLength;
    float angularVelocity;
    float steerAngle;
    float longitudinalSlip;
    float lateralSlip;
} HaylenPhysics3DWheeledVehicleMotion3DWheelState;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DWheelState`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.WheelState`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_WHEEL_STATE_TYPE = 0xEF3ECE152FCF0611ULL;

// The engine of a vehicle.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine {
    HaylenStruct header;
    float maxTorque;
    float minRPM;
    float maxRPM;
    float inertia;
    float angularDamping;
} HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.VehicleEngine`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_VEHICLE_ENGINE_TYPE = 0x736DC675CA12FFC1ULL;

// The gearbox of a vehicle.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DGearbox {
    HaylenStruct header;
    uint32_t mode;
    const float* gearRatios;
    size_t gearRatiosCount;
    const float* reverseGearRatios;
    size_t reverseGearRatiosCount;
    float switchTime;
    float clutchReleaseTime;
    float switchLatency;
    float shiftUpRPM;
    float shiftDownRPM;
    float clutchStrength;
} HaylenPhysics3DWheeledVehicleMotion3DGearbox;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DGearbox`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.Gearbox`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_GEARBOX_TYPE = 0x289F5E2A2777225BULL;

// A wheel of a wheeled vehicle.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DWheel {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenVec3 suspensionDirection;
    HaylenVec3 steeringAxis;
    HaylenVec3 up;
    HaylenVec3 forward;
    float suspensionMinLength;
    float suspensionMaxLength;
    float suspensionFrequency;
    float suspensionDamping;
    float radius;
    float width;
    float maxSteerAngle;
    float maxBrakeTorque;
    float maxHandBrakeTorque;
    const HaylenVec2* longitudinalFriction;
    size_t longitudinalFrictionCount;
    const HaylenVec2* lateralFriction;
    size_t lateralFrictionCount;
} HaylenPhysics3DWheeledVehicleMotion3DWheel;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DWheel`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.Wheel`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_WHEEL_TYPE = 0x0BA5B58E9A72E1ACULL;

// A differential of a wheeled vehicle.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DDifferential {
    HaylenStruct header;
    bool hasLeftWheel;
    uint32_t leftWheel;
    bool hasRightWheel;
    uint32_t rightWheel;
    float ratio;
    float leftRightSplit;
    float limitedSlipRatio;
    float engineTorqueRatio;
} HaylenPhysics3DWheeledVehicleMotion3DDifferential;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DDifferential`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.Differential`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_DIFFERENTIAL_TYPE = 0xD5A7E8FF99F22C44ULL;

// A bar that keeps a wheeled vehicle from rolling.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar {
    HaylenStruct header;
    uint32_t leftWheel;
    uint32_t rightWheel;
    float stiffness;
} HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.AntiRollBar`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_ANTI_ROLL_BAR_TYPE = 0x8F766F925CF3FD5FULL;

// How a vehicle of two wheels leans.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DLean {
    HaylenStruct header;
    float maxAngle;
    float springConstant;
    float springDamping;
} HaylenPhysics3DWheeledVehicleMotion3DLean;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DLean`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.Lean`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_LEAN_TYPE = 0x3AF568462A3FBA1DULL;

// A new wheeled vehicle on its chassis.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DOptions {
    HaylenStruct header;
    HaylenObject shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    float mass;
    bool hasCenterOfMass;
    HaylenVec3 centerOfMass;
    uint32_t category;
    uint32_t mask;
    HaylenVec3 up;
    HaylenVec3 forward;
    float maxPitchRollAngle;
    const HaylenPhysics3DWheeledVehicleMotion3DWheel* wheels;
    size_t wheelsCount;
    HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine engine;
    HaylenPhysics3DWheeledVehicleMotion3DGearbox gearbox;
    const HaylenPhysics3DWheeledVehicleMotion3DDifferential* differentials;
    size_t differentialsCount;
    float differentialLimitedSlipRatio;
    const HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar* antiRollBars;
    size_t antiRollBarsCount;
    bool hasLean;
    HaylenPhysics3DWheeledVehicleMotion3DLean lean;
    float steeringSpeed;
    float highSpeedLock;
    float highSpeed;
    float tractionControl;
} HaylenPhysics3DWheeledVehicleMotion3DOptions;

// The id of the type of `HaylenPhysics3DWheeledVehicleMotion3DOptions`, the hash of `haylen.physics3d.WheeledVehicleMotion3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_OPTIONS_TYPE = 0xD6AAEBAFF5103CF5ULL;

// What the driver of a tracked vehicle does.
typedef struct HaylenPhysics3DTrackedVehicleMotion3DInput {
    HaylenStruct header;
    float forward;
    float leftRatio;
    float rightRatio;
    float brake;
} HaylenPhysics3DTrackedVehicleMotion3DInput;

// The id of the type of `HaylenPhysics3DTrackedVehicleMotion3DInput`, the hash of `haylen.physics3d.TrackedVehicleMotion3D.Input`.
static const uint64_t HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_INPUT_TYPE = 0xDBECB61A9E38232BULL;

// A wheel of a tracked vehicle.
typedef struct HaylenPhysics3DTrackedVehicleMotion3DWheel {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenVec3 suspensionDirection;
    HaylenVec3 up;
    HaylenVec3 forward;
    float suspensionMinLength;
    float suspensionMaxLength;
    float suspensionFrequency;
    float suspensionDamping;
    float radius;
    float width;
    float longitudinalFriction;
    float lateralFriction;
} HaylenPhysics3DTrackedVehicleMotion3DWheel;

// The id of the type of `HaylenPhysics3DTrackedVehicleMotion3DWheel`, the hash of `haylen.physics3d.TrackedVehicleMotion3D.Wheel`.
static const uint64_t HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_WHEEL_TYPE = 0x76EA6099B25F4B0CULL;

// A track of a tracked vehicle.
typedef struct HaylenPhysics3DTrackedVehicleMotion3DTrack {
    HaylenStruct header;
    const uint32_t* wheels;
    size_t wheelsCount;
    uint32_t drivenWheel;
    float inertia;
    float angularDamping;
    float maxBrakeTorque;
    float differentialRatio;
} HaylenPhysics3DTrackedVehicleMotion3DTrack;

// The id of the type of `HaylenPhysics3DTrackedVehicleMotion3DTrack`, the hash of `haylen.physics3d.TrackedVehicleMotion3D.Track`.
static const uint64_t HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_TRACK_TYPE = 0xCB84B7C03886082CULL;

// A new tracked vehicle on its chassis.
typedef struct HaylenPhysics3DTrackedVehicleMotion3DOptions {
    HaylenStruct header;
    HaylenObject shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    float mass;
    bool hasCenterOfMass;
    HaylenVec3 centerOfMass;
    uint32_t category;
    uint32_t mask;
    HaylenVec3 up;
    HaylenVec3 forward;
    float maxPitchRollAngle;
    const HaylenPhysics3DTrackedVehicleMotion3DWheel* wheels;
    size_t wheelsCount;
    HaylenPhysics3DTrackedVehicleMotion3DTrack leftTrack;
    HaylenPhysics3DTrackedVehicleMotion3DTrack rightTrack;
    HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine engine;
    HaylenPhysics3DWheeledVehicleMotion3DGearbox gearbox;
} HaylenPhysics3DTrackedVehicleMotion3DOptions;

// The id of the type of `HaylenPhysics3DTrackedVehicleMotion3DOptions`, the hash of `haylen.physics3d.TrackedVehicleMotion3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_OPTIONS_TYPE = 0x43C58974309CAD55ULL;

// How a body moves.
enum HaylenPhysics3DSimulation3DBodyType { HAYLEN_PHYSICS3D_SIMULATION3D_BODY_TYPE_STATIC = 0, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_TYPE_KINEMATIC = 1, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_TYPE_DYNAMIC = 2 };

// How a body moves through what lies on its way.
enum HaylenPhysics3DSimulation3DMotionQuality { HAYLEN_PHYSICS3D_SIMULATION3D_MOTION_QUALITY_DISCRETE = 0, HAYLEN_PHYSICS3D_SIMULATION3D_MOTION_QUALITY_LINEAR_CAST = 1 };

// How the materials of two bodies combine into the material of their contact.
enum HaylenPhysics3DSimulation3DCombineRule { HAYLEN_PHYSICS3D_SIMULATION3D_COMBINE_RULE_AVERAGE = 0, HAYLEN_PHYSICS3D_SIMULATION3D_COMBINE_RULE_MINIMUM = 1, HAYLEN_PHYSICS3D_SIMULATION3D_COMBINE_RULE_MULTIPLY = 2, HAYLEN_PHYSICS3D_SIMULATION3D_COMBINE_RULE_MAXIMUM = 3 };

// Who a body belongs to.
enum HaylenPhysics3DSimulation3DBodyOwner { HAYLEN_PHYSICS3D_SIMULATION3D_BODY_OWNER_WORLD = 0, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_OWNER_CHARACTER = 1, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_OWNER_VEHICLE = 2, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_OWNER_ARTICULATION = 3 };

// A vector of a body.
enum HaylenPhysics3DSimulation3DBodyVector { HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VECTOR_LINEAR_VELOCITY = 0, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VECTOR_ANGULAR_VELOCITY = 1, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VECTOR_CENTER_OF_MASS = 2, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VECTOR_INERTIA = 3, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VECTOR_WORLD_CENTER = 4 };

// A number of a body.
enum HaylenPhysics3DSimulation3DBodyValue { HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VALUE_MASS = 0, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VALUE_LINEAR_DAMPING = 1, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VALUE_ANGULAR_DAMPING = 2, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VALUE_GRAVITY_SCALE = 3, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VALUE_MAX_LINEAR_SPEED = 4, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VALUE_MAX_ANGULAR_SPEED = 5, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VALUE_FRICTION = 6, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_VALUE_RESTITUTION = 7 };

// A switch of a body.
enum HaylenPhysics3DSimulation3DBodyFlag { HAYLEN_PHYSICS3D_SIMULATION3D_BODY_FLAG_SLEEP_ENABLED = 0, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_FLAG_AWAKE = 1, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_FLAG_SENSOR = 2, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_FLAG_COLLIDE_WITH_STATIC = 3, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_FLAG_ENHANCED_INTERNAL_EDGE_REMOVAL = 4, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_FLAG_ENABLED = 5 };

// How a push moves a body.
enum HaylenPhysics3DSimulation3DPushKind { HAYLEN_PHYSICS3D_SIMULATION3D_PUSH_KIND_FORCE = 0, HAYLEN_PHYSICS3D_SIMULATION3D_PUSH_KIND_IMPULSE = 1, HAYLEN_PHYSICS3D_SIMULATION3D_PUSH_KIND_TORQUE = 2, HAYLEN_PHYSICS3D_SIMULATION3D_PUSH_KIND_ANGULAR_IMPULSE = 3 };

// A part of the material of a body.
enum HaylenPhysics3DSimulation3DBodyMaterial { HAYLEN_PHYSICS3D_SIMULATION3D_BODY_MATERIAL_FRICTION = 0, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_MATERIAL_RESTITUTION = 1 };

// What a joint holds.
enum HaylenPhysics3DSimulation3DJointType { HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_FIXED = 0, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_POINT = 1, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_DISTANCE = 2, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_HINGE = 3, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_SLIDER = 4, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_CONE = 5, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_SWING_TWIST = 6, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_SIX_DOF = 7, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_PATH = 8, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_GEAR = 9, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_RACK_AND_PINION = 10, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_TYPE_PULLEY = 11 };

// An axis of a six degrees joint.
enum HaylenPhysics3DSimulation3DJointAxis { HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_AXIS_X = 0, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_AXIS_Y = 1, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_AXIS_Z = 2, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_AXIS_ROTATION_X = 3, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_AXIS_ROTATION_Y = 4, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_AXIS_ROTATION_Z = 5 };

// How a six degrees joint holds an axis.
enum HaylenPhysics3DSimulation3DAxisMode { HAYLEN_PHYSICS3D_SIMULATION3D_AXIS_MODE_FREE = 0, HAYLEN_PHYSICS3D_SIMULATION3D_AXIS_MODE_LIMITED = 1, HAYLEN_PHYSICS3D_SIMULATION3D_AXIS_MODE_FIXED = 2 };

// How a spring is given.
enum HaylenPhysics3DSimulation3DSpringMode { HAYLEN_PHYSICS3D_SIMULATION3D_SPRING_MODE_FREQUENCY = 0, HAYLEN_PHYSICS3D_SIMULATION3D_SPRING_MODE_STIFFNESS = 1, HAYLEN_PHYSICS3D_SIMULATION3D_SPRING_MODE_ACCELERATION = 2 };

// What a motor drives.
enum HaylenPhysics3DSimulation3DMotorState { HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_STATE_OFF = 0, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_STATE_VELOCITY = 1, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_STATE_POSITION = 2 };

// How a body on a path turns.
enum HaylenPhysics3DSimulation3DPathRotation { HAYLEN_PHYSICS3D_SIMULATION3D_PATH_ROTATION_FREE = 0, HAYLEN_PHYSICS3D_SIMULATION3D_PATH_ROTATION_AROUND_TANGENT = 1, HAYLEN_PHYSICS3D_SIMULATION3D_PATH_ROTATION_AROUND_NORMAL = 2, HAYLEN_PHYSICS3D_SIMULATION3D_PATH_ROTATION_AROUND_BINORMAL = 3, HAYLEN_PHYSICS3D_SIMULATION3D_PATH_ROTATION_WITH_PATH = 4, HAYLEN_PHYSICS3D_SIMULATION3D_PATH_ROTATION_FIXED = 5 };

// A number of a joint.
enum HaylenPhysics3DSimulation3DJointValue { HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_LOWER = 0, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_UPPER = 1, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_FRICTION = 2, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_HALF_CONE_ANGLE = 3, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_PLANE_HALF_CONE_ANGLE = 4, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_RATIO = 5, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_ANGLE = 6, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_POSITION = 7, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_LENGTH = 8, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_VALUE_FRACTION = 9 };

// A motor of a joint.
enum HaylenPhysics3DSimulation3DMotorSlot { HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_SLOT_MAIN = 0, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_SLOT_SWING = 1, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_SLOT_X = 2, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_SLOT_Y = 3, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_SLOT_Z = 4, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_SLOT_ROTATION_X = 5, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_SLOT_ROTATION_Y = 6, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_SLOT_ROTATION_Z = 7 };

// The kind of the curve of a path.
enum HaylenPhysics3DSimulation3DSplineKind { HAYLEN_PHYSICS3D_SIMULATION3D_SPLINE_KIND_LINEAR = 0, HAYLEN_PHYSICS3D_SIMULATION3D_SPLINE_KIND_CATMULL_ROM = 1, HAYLEN_PHYSICS3D_SIMULATION3D_SPLINE_KIND_QUADRATIC_BEZIER = 2, HAYLEN_PHYSICS3D_SIMULATION3D_SPLINE_KIND_BEZIER = 3, HAYLEN_PHYSICS3D_SIMULATION3D_SPLINE_KIND_B_SPLINE = 4, HAYLEN_PHYSICS3D_SIMULATION3D_SPLINE_KIND_NURBS = 5 };

// Which hit of a cast to return.
enum HaylenPhysics3DSimulation3DCollect { HAYLEN_PHYSICS3D_SIMULATION3D_COLLECT_CLOSEST = 0, HAYLEN_PHYSICS3D_SIMULATION3D_COLLECT_ANY = 1 };

// A number of a soft body.
enum HaylenPhysics3DSimulation3DSoftBodyValue { HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_VALUE_PRESSURE = 0, HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_VALUE_LINEAR_DAMPING = 1, HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_VALUE_MAX_LINEAR_SPEED = 2, HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_VALUE_GRAVITY_SCALE = 3, HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_VALUE_FRICTION = 4, HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_VALUE_RESTITUTION = 5, HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_VALUE_VERTEX_RADIUS = 6, HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_VALUE_VOLUME = 7 };

// What a reading of the vertices of a soft body holds.
enum HaylenPhysics3DSimulation3DVertexData { HAYLEN_PHYSICS3D_SIMULATION3D_VERTEX_DATA_POSITION = 0, HAYLEN_PHYSICS3D_SIMULATION3D_VERTEX_DATA_VELOCITY = 1, HAYLEN_PHYSICS3D_SIMULATION3D_VERTEX_DATA_NORMAL = 2 };

// The settings of a world, in meters and seconds.
typedef struct HaylenPhysics3DSimulation3DSettings {
    HaylenStruct header;
    HaylenVec3 gravity;
    int32_t collisionSteps;
    int32_t velocitySteps;
    int32_t positionSteps;
    bool sleepEnabled;
    float timeBeforeSleep;
    float sleepVelocity;
    float speculativeContactDistance;
    float penetrationSlop;
    float restitutionThreshold;
    float hitThreshold;
    int32_t maxBodies;
    int32_t maxBodyPairs;
    int32_t maxContactConstraints;
    int32_t threads;
    bool interpolate;
    bool enhancedInternalEdgeRemoval;
} HaylenPhysics3DSimulation3DSettings;

// The id of the type of `HaylenPhysics3DSimulation3DSettings`, the hash of `haylen.physics3d.Simulation3D.Settings`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SETTINGS_TYPE = 0xC445DB88DCD0926DULL;

// What a world holds and what its last step cost.
typedef struct HaylenPhysics3DSimulation3DStats {
    HaylenStruct header;
    int32_t bodies;
    int32_t softBodies;
    int32_t activeBodies;
    int32_t stepThreads;
    float stepTime;
    uint64_t temporaryMemory;
    uint64_t temporaryMemoryPeak;
} HaylenPhysics3DSimulation3DStats;

// The id of the type of `HaylenPhysics3DSimulation3DStats`, the hash of `haylen.physics3d.Simulation3D.Stats`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_STATS_TYPE = 0x2431D7FB8ABCD1D3ULL;

// The limits that a step ran into, whose contacts it left out.
typedef struct HaylenPhysics3DSimulation3DStepReport {
    HaylenStruct header;
    bool bodyPairsFull;
    bool contactConstraintsFull;
} HaylenPhysics3DSimulation3DStepReport;

// The id of the type of `HaylenPhysics3DSimulation3DStepReport`, the hash of `haylen.physics3d.Simulation3D.StepReport`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_STEP_REPORT_TYPE = 0x912EF675F15CA198ULL;

// The axes that a body cannot move or turn along.
typedef struct HaylenPhysics3DSimulation3DMotionLocks {
    HaylenStruct header;
    bool x;
    bool y;
    bool z;
    bool rotationX;
    bool rotationY;
    bool rotationZ;
} HaylenPhysics3DSimulation3DMotionLocks;

// The id of the type of `HaylenPhysics3DSimulation3DMotionLocks`, the hash of `haylen.physics3d.Simulation3D.MotionLocks`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_MOTION_LOCKS_TYPE = 0xDEF4A9629E02229AULL;

// The events that a body reports.
typedef struct HaylenPhysics3DSimulation3DEvents {
    HaylenStruct header;
    bool contact;
    bool persist;
    bool hit;
    bool sensor;
    bool sleep;
} HaylenPhysics3DSimulation3DEvents;

// The id of the type of `HaylenPhysics3DSimulation3DEvents`, the hash of `haylen.physics3d.Simulation3D.Events`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_EVENTS_TYPE = 0xF4AC5A1A33BE07C1ULL;

// Which bodies collide.
typedef struct HaylenPhysics3DSimulation3DFilter {
    HaylenStruct header;
    uint32_t category;
    uint32_t mask;
    int32_t group;
} HaylenPhysics3DSimulation3DFilter;

// The id of the type of `HaylenPhysics3DSimulation3DFilter`, the hash of `haylen.physics3d.Simulation3D.Filter`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_FILTER_TYPE = 0xAD73F3100D4437B2ULL;

// A new body, whose chain carries the structs that a backend of a plugin reads while it makes the body, such as the material of a solver of its own, which a backend that does not know a struct marked as required refuses with `unsupported`.
typedef struct HaylenPhysics3DSimulation3DBodyOptions {
    HaylenStruct header;
    uint32_t type;
    HaylenObject shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    HaylenVec3 linearVelocity;
    HaylenVec3 angularVelocity;
    uint32_t motionQuality;
    HaylenPhysics3DSimulation3DMotionLocks locks;
    bool hasMass;
    float mass;
    bool hasInertia;
    HaylenVec3 inertia;
    bool hasCenterOfMass;
    HaylenVec3 centerOfMass;
    float linearDamping;
    float angularDamping;
    float gravityScale;
    float maxLinearSpeed;
    float maxAngularSpeed;
    float friction;
    float restitution;
    uint32_t frictionCombine;
    uint32_t restitutionCombine;
    bool sleepEnabled;
    bool sensor;
    bool collideWithStatic;
    bool enhancedInternalEdgeRemoval;
    bool enabled;
    HaylenPhysics3DSimulation3DFilter filter;
    HaylenPhysics3DSimulation3DEvents events;
} HaylenPhysics3DSimulation3DBodyOptions;

// The id of the type of `HaylenPhysics3DSimulation3DBodyOptions`, the hash of `haylen.physics3d.Simulation3D.BodyOptions`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_BODY_OPTIONS_TYPE = 0xCF1844DDFF66DC52ULL;

// A surface of water that floats a body for the next step.
typedef struct HaylenPhysics3DSimulation3DWater {
    HaylenStruct header;
    HaylenVec3 surface;
    HaylenVec3 normal;
    float buoyancy;
    float linearDrag;
    float angularDrag;
    HaylenVec3 flow;
    HaylenVec3 gravity;
    float deltaSeconds;
    bool wake;
} HaylenPhysics3DSimulation3DWater;

// The id of the type of `HaylenPhysics3DSimulation3DWater`, the hash of `haylen.physics3d.Simulation3D.Water`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_WATER_TYPE = 0x184307C7491E6CAFULL;

// A push of a body.
typedef struct HaylenPhysics3DSimulation3DPush {
    HaylenStruct header;
    uint32_t kind;
    HaylenVec3 value;
    bool hasPoint;
    HaylenVec3 point;
    bool wake;
} HaylenPhysics3DSimulation3DPush;

// The id of the type of `HaylenPhysics3DSimulation3DPush`, the hash of `haylen.physics3d.Simulation3D.Push`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_PUSH_TYPE = 0x074210190BAE4004ULL;

// The part of the shape of a body that a new shape changes.
typedef struct HaylenPhysics3DSimulation3DShapeChange {
    HaylenStruct header;
    bool hasBox;
    HaylenBox3D box;
} HaylenPhysics3DSimulation3DShapeChange;

// The id of the type of `HaylenPhysics3DSimulation3DShapeChange`, the hash of `haylen.physics3d.Simulation3D.ShapeChange`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SHAPE_CHANGE_TYPE = 0x0C097F8C4E143F6DULL;

// A force and a torque about the center of mass of a body.
typedef struct HaylenPhysics3DSimulation3DForces {
    HaylenStruct header;
    HaylenVec3 force;
    HaylenVec3 torque;
} HaylenPhysics3DSimulation3DForces;

// The id of the type of `HaylenPhysics3DSimulation3DForces`, the hash of `haylen.physics3d.Simulation3D.Forces`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_FORCES_TYPE = 0x9ECC4D3560107100ULL;

// A spring.
typedef struct HaylenPhysics3DSimulation3DSpring {
    HaylenStruct header;
    uint32_t mode;
    float frequency;
    float stiffness;
    float damping;
} HaylenPhysics3DSimulation3DSpring;

// The id of the type of `HaylenPhysics3DSimulation3DSpring`, the hash of `haylen.physics3d.Simulation3D.Spring`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SPRING_TYPE = 0xDB7282220588A5EDULL;

// A motor of a joint.
typedef struct HaylenPhysics3DSimulation3DMotor {
    HaylenStruct header;
    uint32_t state;
    float targetVelocity;
    float targetPosition;
    float maxForce;
    float maxTorque;
    HaylenPhysics3DSimulation3DSpring spring;
} HaylenPhysics3DSimulation3DMotor;

// The id of the type of `HaylenPhysics3DSimulation3DMotor`, the hash of `haylen.physics3d.Simulation3D.Motor`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_TYPE = 0x5BB7C8310C8AA1C9ULL;

// How a six degrees joint holds an axis.
typedef struct HaylenPhysics3DSimulation3DAxisSettings {
    HaylenStruct header;
    uint32_t mode;
    float lower;
    float upper;
    HaylenPhysics3DSimulation3DSpring limitSpring;
    float friction;
    HaylenPhysics3DSimulation3DMotor motor;
} HaylenPhysics3DSimulation3DAxisSettings;

// The id of the type of `HaylenPhysics3DSimulation3DAxisSettings`, the hash of `haylen.physics3d.Simulation3D.AxisSettings`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_AXIS_SETTINGS_TYPE = 0x4BD7DFFCD40F3CCCULL;

// The load that held a joint in the last step.
typedef struct HaylenPhysics3DSimulation3DLoad {
    HaylenStruct header;
    float force;
    float torque;
} HaylenPhysics3DSimulation3DLoad;

// The id of the type of `HaylenPhysics3DSimulation3DLoad`, the hash of `haylen.physics3d.Simulation3D.Load`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_LOAD_TYPE = 0xCEC12DF5975AF8DCULL;

// The curve of a path.
typedef struct HaylenPhysics3DSimulation3DSpline {
    HaylenStruct header;
    uint32_t kind;
    const HaylenVec3* points;
    size_t pointsCount;
    bool closed;
    float alpha;
    float tension;
    int32_t degree;
    const float* weights;
    size_t weightsCount;
    const float* knots;
    size_t knotsCount;
} HaylenPhysics3DSimulation3DSpline;

// The id of the type of `HaylenPhysics3DSimulation3DSpline`, the hash of `haylen.physics3d.Simulation3D.Spline`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SPLINE_TYPE = 0xCE83289494DAA7F1ULL;

// A new joint, between the first body and the second one or the world.
typedef struct HaylenPhysics3DSimulation3DJointOptions {
    HaylenStruct header;
    uint32_t type;
    HaylenHandle first;
    HaylenHandle second;
    HaylenVec3 point;
    bool hasSecondPoint;
    HaylenVec3 secondPoint;
    HaylenVec3 axis;
    HaylenVec3 normal;
    HaylenVec3 secondAxis;
    bool hasLower;
    float lower;
    bool hasUpper;
    float upper;
    HaylenPhysics3DSimulation3DSpring limitSpring;
    float friction;
    float halfConeAngle;
    float planeHalfConeAngle;
    HaylenPhysics3DSimulation3DMotor motor;
    HaylenPhysics3DSimulation3DMotor swingMotor;
    HaylenQuat targetRotation;
    HaylenVec3 targetAngularVelocity;
    const HaylenPhysics3DSimulation3DAxisSettings* axes;
    size_t axesCount;
    bool hasPath;
    HaylenPhysics3DSimulation3DSpline path;
    uint32_t pathRotation;
    float pathFraction;
    float ratio;
    HaylenHandle firstJoint;
    HaylenHandle secondJoint;
    HaylenVec3 fixedPoint;
    HaylenVec3 secondFixedPoint;
    int32_t priority;
    int32_t velocitySteps;
    int32_t positionSteps;
    bool collideConnected;
    bool enabled;
    bool hasBreakForce;
    float breakForce;
    bool hasBreakTorque;
    float breakTorque;
} HaylenPhysics3DSimulation3DJointOptions;

// The id of the type of `HaylenPhysics3DSimulation3DJointOptions`, the hash of `haylen.physics3d.Simulation3D.JointOptions`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_OPTIONS_TYPE = 0xD0AD820200775672ULL;

// A degree that a joint holds a body at, in the world, for the solve of an articulation that the body carries.
typedef struct HaylenPhysics3DSimulation3DJointRow {
    HaylenStruct header;
    HaylenHandle joint;
    HaylenHandle other;
    bool turn;
    bool otherTurn;
    HaylenVec3 point;
    HaylenVec3 otherPoint;
    HaylenVec3 direction;
    HaylenVec3 otherDirection;
    float depth;
    float velocity;
    float lower;
    float upper;
    bool hasSpring;
    HaylenPhysics3DSimulation3DSpring spring;
} HaylenPhysics3DSimulation3DJointRow;

// The id of the type of `HaylenPhysics3DSimulation3DJointRow`, the hash of `haylen.physics3d.Simulation3D.JointRow`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_ROW_TYPE = 0x7EDCBD8F8B070BE8ULL;

// The bodies of a joint.
typedef struct HaylenPhysics3DSimulation3DJointBodies {
    HaylenStruct header;
    HaylenHandle first;
    HaylenHandle second;
} HaylenPhysics3DSimulation3DJointBodies;

// The id of the type of `HaylenPhysics3DSimulation3DJointBodies`, the hash of `haylen.physics3d.Simulation3D.JointBodies`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_BODIES_TYPE = 0x207D034D7F7BC4BCULL;

// A body.
typedef struct HaylenPhysics3DSimulation3DBodyEntry {
    HaylenStruct header;
    HaylenHandle body;
} HaylenPhysics3DSimulation3DBodyEntry;

// The id of the type of `HaylenPhysics3DSimulation3DBodyEntry`, the hash of `haylen.physics3d.Simulation3D.BodyEntry`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_BODY_ENTRY_TYPE = 0x46889AACBCB9B180ULL;

// A joint.
typedef struct HaylenPhysics3DSimulation3DJointEntry {
    HaylenStruct header;
    HaylenHandle joint;
} HaylenPhysics3DSimulation3DJointEntry;

// The id of the type of `HaylenPhysics3DSimulation3DJointEntry`, the hash of `haylen.physics3d.Simulation3D.JointEntry`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_ENTRY_TYPE = 0xA856A1E1C1B0A6A0ULL;

// A soft body.
typedef struct HaylenPhysics3DSimulation3DSoftBodyEntry {
    HaylenStruct header;
    HaylenHandle softBody;
} HaylenPhysics3DSimulation3DSoftBodyEntry;

// The id of the type of `HaylenPhysics3DSimulation3DSoftBodyEntry`, the hash of `haylen.physics3d.Simulation3D.SoftBodyEntry`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_ENTRY_TYPE = 0x35B1F3C9A20D39C8ULL;

// A ray of a finite length.
typedef struct HaylenPhysics3DSimulation3DRay {
    HaylenStruct header;
    HaylenVec3 origin;
    HaylenVec3 direction;
    float length;
} HaylenPhysics3DSimulation3DRay;

// The id of the type of `HaylenPhysics3DSimulation3DRay`, the hash of `haylen.physics3d.Simulation3D.Ray`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_RAY_TYPE = 0xBCA9F0654F9B6B04ULL;

// A sphere.
typedef struct HaylenPhysics3DSimulation3DSphere {
    HaylenStruct header;
    HaylenVec3 center;
    float radius;
} HaylenPhysics3DSimulation3DSphere;

// The id of the type of `HaylenPhysics3DSimulation3DSphere`, the hash of `haylen.physics3d.Simulation3D.Sphere`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SPHERE_TYPE = 0x83659C759EB08F85ULL;

// The filter of a query.
typedef struct HaylenPhysics3DSimulation3DQueryFilter {
    HaylenStruct header;
    uint32_t mask;
    bool sensors;
    const HaylenHandle* ignored;
    size_t ignoredCount;
} HaylenPhysics3DSimulation3DQueryFilter;

// The id of the type of `HaylenPhysics3DSimulation3DQueryFilter`, the hash of `haylen.physics3d.Simulation3D.QueryFilter`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE = 0xEF10695D31840BA6ULL;

// A hit of a query, where a cast fills the fraction along its length and an overlap fills the depth.
typedef struct HaylenPhysics3DSimulation3DHit {
    HaylenStruct header;
    bool found;
    HaylenHandle body;
    HaylenVec3 point;
    HaylenVec3 normal;
    float fraction;
    float depth;
    bool hasChild;
    uint32_t child;
} HaylenPhysics3DSimulation3DHit;

// The id of the type of `HaylenPhysics3DSimulation3DHit`, the hash of `haylen.physics3d.Simulation3D.Hit`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_HIT_TYPE = 0x65EF4F651E734A15ULL;

// A shape that moves through the world.
typedef struct HaylenPhysics3DSimulation3DShapeCast {
    HaylenStruct header;
    HaylenObject shape;
    HaylenPhysics3DBodyTransform3D start;
    HaylenVec3 motion;
} HaylenPhysics3DSimulation3DShapeCast;

// The id of the type of `HaylenPhysics3DSimulation3DShapeCast`, the hash of `haylen.physics3d.Simulation3D.ShapeCast`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SHAPE_CAST_TYPE = 0x44E9ACD38E5600FEULL;

// A shape where it stands.
typedef struct HaylenPhysics3DSimulation3DPlacedShape {
    HaylenStruct header;
    HaylenObject shape;
    HaylenPhysics3DBodyTransform3D transform;
} HaylenPhysics3DSimulation3DPlacedShape;

// The id of the type of `HaylenPhysics3DSimulation3DPlacedShape`, the hash of `haylen.physics3d.Simulation3D.PlacedShape`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_PLACED_SHAPE_TYPE = 0x14CD26F4564FBB36ULL;

// The air that drags the faces of a soft body for the next step.
typedef struct HaylenPhysics3DSimulation3DAir {
    HaylenStruct header;
    HaylenVec3 velocity;
    float drag;
    bool acceleration;
    float deltaSeconds;
} HaylenPhysics3DSimulation3DAir;

// The id of the type of `HaylenPhysics3DSimulation3DAir`, the hash of `haylen.physics3d.Simulation3D.Air`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_AIR_TYPE = 0x2C094064FE6E80F4ULL;

// The joints that skin a soft body.
typedef struct HaylenPhysics3DSimulation3DSkin {
    HaylenStruct header;
    const HaylenMat4* matrices;
    size_t matricesCount;
    bool hard;
} HaylenPhysics3DSimulation3DSkin;

// The id of the type of `HaylenPhysics3DSimulation3DSkin`, the hash of `haylen.physics3d.Simulation3D.Skin`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SKIN_TYPE = 0xDEFE9630E7874889ULL;

// A new soft body.
typedef struct HaylenPhysics3DSimulation3DSoftBodyOptions {
    HaylenStruct header;
    HaylenObject shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    int32_t iterations;
    float pressure;
    float linearDamping;
    float maxLinearSpeed;
    float gravityScale;
    float friction;
    float restitution;
    float vertexRadius;
    bool sleepEnabled;
    bool doubleSided;
    HaylenPhysics3DSimulation3DFilter filter;
} HaylenPhysics3DSimulation3DSoftBodyOptions;

// The id of the type of `HaylenPhysics3DSimulation3DSoftBodyOptions`, the hash of `haylen.physics3d.Simulation3D.SoftBodyOptions`.
static const uint64_t HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_OPTIONS_TYPE = 0x6F3EB51C6C56367AULL;

// The geometry of a shape.
enum HaylenPhysics3DBackend3DShapeKind { HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_SPHERE = 0, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_BOX = 1, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_CAPSULE = 2, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_TAPERED_CAPSULE = 3, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_CYLINDER = 4, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_TAPERED_CYLINDER = 5, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_CONVEX_HULL = 6, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_MESH = 7, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_HEIGHT_FIELD = 8, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_PLANE = 9, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_STATIC_COMPOUND = 10, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_MUTABLE_COMPOUND = 11, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_SCALED = 12, HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_OFFSET_CENTER_OF_MASS = 13 };

// How the faces of a template resist bending.
enum HaylenPhysics3DBackend3DBend { HAYLEN_PHYSICS3D_BACKEND3D_BEND_NONE = 0, HAYLEN_PHYSICS3D_BACKEND3D_BEND_DISTANCE = 1, HAYLEN_PHYSICS3D_BACKEND3D_BEND_DIHEDRAL = 2 };

// How the vertices of a template stay near the pinned ones.
enum HaylenPhysics3DBackend3DTether { HAYLEN_PHYSICS3D_BACKEND3D_TETHER_NONE = 0, HAYLEN_PHYSICS3D_BACKEND3D_TETHER_STRAIGHT = 1, HAYLEN_PHYSICS3D_BACKEND3D_TETHER_GEODESIC = 2 };

// A shape that the engine checked, which takes the fields that its kind names.
typedef struct HaylenPhysics3DBackend3DShapeSettings {
    HaylenStruct header;
    uint32_t kind;
    float density;
    float radius;
    HaylenVec3 size;
    float height;
    float topRadius;
    float bottomRadius;
    bool hasConvexRadius;
    float convexRadius;
    const HaylenVec3* points;
    size_t pointsCount;
    const float* positions;
    size_t positionsCount;
    const uint32_t* indices;
    size_t indicesCount;
    const float* heights;
    size_t heightsCount;
    int32_t sampleCount;
    HaylenVec3 scale;
    HaylenVec3 offset;
    const uint32_t* holes;
    size_t holesCount;
    HaylenVec3 normal;
    float distance;
    float halfExtent;
    const HaylenPhysics3DShapeChild3D* children;
    size_t childrenCount;
    HaylenObject shape;
} HaylenPhysics3DBackend3DShapeSettings;

// The id of the type of `HaylenPhysics3DBackend3DShapeSettings`, the hash of `haylen.physics3d.Backend3D.ShapeSettings`.
static const uint64_t HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_SETTINGS_TYPE = 0x2FAECF5830BC83BFULL;

// An edge of a template.
typedef struct HaylenPhysics3DBackend3DEdge {
    HaylenStruct header;
    uint32_t first;
    uint32_t second;
    bool bend;
} HaylenPhysics3DBackend3DEdge;

// The id of the type of `HaylenPhysics3DBackend3DEdge`, the hash of `haylen.physics3d.Backend3D.Edge`.
static const uint64_t HAYLEN_PHYSICS3D_BACKEND3D_EDGE_TYPE = 0x44A01BDBBC47FF60ULL;

// The weight of a joint on a skinned vertex.
typedef struct HaylenPhysics3DBackend3DSkinWeight {
    HaylenStruct header;
    uint32_t joint;
    float weight;
} HaylenPhysics3DBackend3DSkinWeight;

// The id of the type of `HaylenPhysics3DBackend3DSkinWeight`, the hash of `haylen.physics3d.Backend3D.SkinWeight`.
static const uint64_t HAYLEN_PHYSICS3D_BACKEND3D_SKIN_WEIGHT_TYPE = 0xEDE4E12A717D6794ULL;

// A vertex that the joints of a skeleton hold near their pose.
typedef struct HaylenPhysics3DBackend3DSkinnedVertex {
    HaylenStruct header;
    uint32_t vertex;
    const HaylenPhysics3DBackend3DSkinWeight* weights;
    size_t weightsCount;
    float maxDistance;
    bool hasBackStopDistance;
    float backStopDistance;
    float backStopRadius;
} HaylenPhysics3DBackend3DSkinnedVertex;

// The id of the type of `HaylenPhysics3DBackend3DSkinnedVertex`, the hash of `haylen.physics3d.Backend3D.SkinnedVertex`.
static const uint64_t HAYLEN_PHYSICS3D_BACKEND3D_SKINNED_VERTEX_TYPE = 0x80FC5465B263ED01ULL;

// A template of soft bodies that the engine checked.
typedef struct HaylenPhysics3DBackend3DSoftBodyShapeSettings {
    HaylenStruct header;
    const HaylenVec3* vertices;
    size_t verticesCount;
    const uint32_t* faces;
    size_t facesCount;
    const HaylenPhysics3DBackend3DEdge* edges;
    size_t edgesCount;
    const uint32_t* tetrahedra;
    size_t tetrahedraCount;
    const uint32_t* pinned;
    size_t pinnedCount;
    float mass;
    float stretchCompliance;
    float shearCompliance;
    uint32_t bend;
    float bendCompliance;
    float volumeCompliance;
    uint32_t tether;
    float tetherStretch;
    const HaylenMat4* inverseBinds;
    size_t inverseBindsCount;
    const HaylenPhysics3DBackend3DSkinnedVertex* skinned;
    size_t skinnedCount;
} HaylenPhysics3DBackend3DSoftBodyShapeSettings;

// The id of the type of `HaylenPhysics3DBackend3DSoftBodyShapeSettings`, the hash of `haylen.physics3d.Backend3D.SoftBodyShapeSettings`.
static const uint64_t HAYLEN_PHYSICS3D_BACKEND3D_SOFT_BODY_SHAPE_SETTINGS_TYPE = 0x528E730BC86218E7ULL;

// The body that the component of a node built.
typedef struct HaylenPhysics3DBodies3DBodyOfNode {
    HaylenStruct header;
    HaylenHandle world;
    HaylenHandle body;
} HaylenPhysics3DBodies3DBodyOfNode;

// The id of the type of `HaylenPhysics3DBodies3DBodyOfNode`, the hash of `haylen.physics3d.Bodies3D.BodyOfNode`.
static const uint64_t HAYLEN_PHYSICS3D_BODIES3D_BODY_OF_NODE_TYPE = 0x866919CFB14A25F8ULL;

// The node whose component built a body.
typedef struct HaylenPhysics3DBodies3DNodeOfBody {
    HaylenStruct header;
    uint64_t tree;
    uint64_t node;
} HaylenPhysics3DBodies3DNodeOfBody;

// The id of the type of `HaylenPhysics3DBodies3DNodeOfBody`, the hash of `haylen.physics3d.Bodies3D.NodeOfBody`.
static const uint64_t HAYLEN_PHYSICS3D_BODIES3D_NODE_OF_BODY_TYPE = 0x38364AFB47FF16E0ULL;

// The mass of a body.
typedef struct HaylenPhysics3DBodies3DMass {
    HaylenStruct header;
    float mass;
    HaylenVec3 center;
    HaylenVec3 inertia;
} HaylenPhysics3DBodies3DMass;

// The id of the type of `HaylenPhysics3DBodies3DMass`, the hash of `haylen.physics3d.Bodies3D.Mass`.
static const uint64_t HAYLEN_PHYSICS3D_BODIES3D_MASS_TYPE = 0x4920D4BA0492D9FDULL;

// How a force or an impulse acts, whose zero value pushes the center of mass and wakes the body.
typedef struct HaylenPhysics3DBodies3DPushOptions {
    HaylenStruct header;
    bool hasPoint;
    HaylenVec3 point;
    bool keepsAsleep;
} HaylenPhysics3DBodies3DPushOptions;

// The id of the type of `HaylenPhysics3DBodies3DPushOptions`, the hash of `haylen.physics3d.Bodies3D.PushOptions`.
static const uint64_t HAYLEN_PHYSICS3D_BODIES3D_PUSH_OPTIONS_TYPE = 0x4A4336388A5E2A61ULL;

// A new character, whose every option counts as it is.
typedef struct HaylenPhysics3DCharacters3DOptions {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    HaylenVec3 up;
    float maxSlopeAngle;
    float stepHeight;
    float floorDistance;
    float mass;
    float strength;
    float padding;
    float recoverySpeed;
    float predictiveDistance;
    bool gravity;
    uint32_t category;
    uint32_t mask;
    bool innerBody;
    HaylenHandle innerShape;
    bool enabled;
} HaylenPhysics3DCharacters3DOptions;

// The id of the type of `HaylenPhysics3DCharacters3DOptions`, the hash of `haylen.physics3d.Characters3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_CHARACTERS3D_OPTIONS_TYPE = 0xA13E87F39554D71DULL;

// A new rigid character, whose every option counts as it is.
typedef struct HaylenPhysics3DCharacters3DRigidOptions {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    HaylenVec3 up;
    float maxSlopeAngle;
    float mass;
    float friction;
    float gravityScale;
    uint32_t category;
    uint32_t mask;
} HaylenPhysics3DCharacters3DRigidOptions;

// The id of the type of `HaylenPhysics3DCharacters3DRigidOptions`, the hash of `haylen.physics3d.Characters3D.RigidOptions`.
static const uint64_t HAYLEN_PHYSICS3D_CHARACTERS3D_RIGID_OPTIONS_TYPE = 0x432EB6B767A08E3AULL;

// The settings of a rigid character that change while it lives, while the others are those of its body.
typedef struct HaylenPhysics3DCharacters3DRigidSettings {
    HaylenStruct header;
    HaylenVec3 up;
    float maxSlopeAngle;
} HaylenPhysics3DCharacters3DRigidSettings;

// The id of the type of `HaylenPhysics3DCharacters3DRigidSettings`, the hash of `haylen.physics3d.Characters3D.RigidSettings`.
static const uint64_t HAYLEN_PHYSICS3D_CHARACTERS3D_RIGID_SETTINGS_TYPE = 0xB57DED622DAAD169ULL;

// A character of a world.
typedef struct HaylenPhysics3DCharacters3DCharacterEntry {
    HaylenStruct header;
    HaylenHandle character;
} HaylenPhysics3DCharacters3DCharacterEntry;

// The id of the type of `HaylenPhysics3DCharacters3DCharacterEntry`, the hash of `haylen.physics3d.Characters3D.CharacterEntry`.
static const uint64_t HAYLEN_PHYSICS3D_CHARACTERS3D_CHARACTER_ENTRY_TYPE = 0x08058D20869075DCULL;

// What a field does to the bodies inside it.
enum HaylenPhysics3DForceFields3DKind { HAYLEN_PHYSICS3D_FORCE_FIELDS3D_KIND_RADIAL = 0, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_KIND_DIRECTIONAL = 1, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_KIND_VORTEX = 2, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_KIND_WIND = 3, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_KIND_BUOYANCY = 4 };

// How the strength of a field fades with the distance from its center.
enum HaylenPhysics3DForceFields3DFalloff { HAYLEN_PHYSICS3D_FORCE_FIELDS3D_FALLOFF_NONE = 0, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_FALLOFF_LINEAR = 1, HAYLEN_PHYSICS3D_FORCE_FIELDS3D_FALLOFF_INVERSE_SQUARE = 2 };

// A box that water never reaches, such as the hold of a boat below the water line, so the bodies whose center of mass lies inside float on nothing.
typedef struct HaylenPhysics3DForceFields3DExclusion {
    HaylenStruct header;
    HaylenHandle body;
    HaylenVec3 position;
    HaylenQuat rotation;
    HaylenVec3 size;
} HaylenPhysics3DForceFields3DExclusion;

// The id of the type of `HaylenPhysics3DForceFields3DExclusion`, the hash of `haylen.physics3d.ForceFields3D.Exclusion`.
static const uint64_t HAYLEN_PHYSICS3D_FORCE_FIELDS3D_EXCLUSION_TYPE = 0xCB279575967651B9ULL;

// A wave of the surface of water.
typedef struct HaylenPhysics3DForceFields3DWave {
    HaylenStruct header;
    HaylenVec2 direction;
    float wavelength;
    float amplitude;
    float steepness;
    float phase;
} HaylenPhysics3DForceFields3DWave;

// The id of the type of `HaylenPhysics3DForceFields3DWave`, the hash of `haylen.physics3d.ForceFields3D.Wave`.
static const uint64_t HAYLEN_PHYSICS3D_FORCE_FIELDS3D_WAVE_TYPE = 0x454B1B561E2D8D6EULL;

// A field over a sphere or a box, whose every option counts as it is.
typedef struct HaylenPhysics3DForceFields3DOptions {
    HaylenStruct header;
    uint32_t kind;
    HaylenVec3 position;
    HaylenQuat rotation;
    float radius;
    HaylenVec3 size;
    float strength;
    HaylenVec3 direction;
    uint32_t falloff;
    float minDistance;
    bool acceleration;
    bool replaceGravity;
    float linearDrag;
    float angularDrag;
    float airDrag;
    float density;
    HaylenVec3 flow;
    const HaylenPhysics3DForceFields3DWave* waves;
    size_t wavesCount;
    const HaylenVec2* flowMap;
    size_t flowMapCount;
    uint32_t flowMapColumns;
    const HaylenPhysics3DForceFields3DExclusion* exclusions;
    size_t exclusionsCount;
    uint32_t mask;
    bool enabled;
} HaylenPhysics3DForceFields3DOptions;

// The id of the type of `HaylenPhysics3DForceFields3DOptions`, the hash of `haylen.physics3d.ForceFields3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_FORCE_FIELDS3D_OPTIONS_TYPE = 0x1D0E29ECD2819223ULL;

// What a field does now.
typedef struct HaylenPhysics3DForceFields3DState {
    HaylenStruct header;
    HaylenBox3D bounds;
    uint32_t bodyCount;
} HaylenPhysics3DForceFields3DState;

// The id of the type of `HaylenPhysics3DForceFields3DState`, the hash of `haylen.physics3d.ForceFields3D.State`.
static const uint64_t HAYLEN_PHYSICS3D_FORCE_FIELDS3D_STATE_TYPE = 0xA6F2DC878E40BD58ULL;

// A new joint, whose type reads the fields that it has, while the others may stay zero. The points and the axes are in world space as the bodies stand when the joint is made, and its angles and positions count from there.
typedef struct HaylenPhysics3DJoints3DOptions {
    HaylenStruct header;
    uint32_t type;
    HaylenHandle first;
    HaylenHandle second;
    HaylenVec3 point;
    HaylenVec3 secondPoint;
    bool hasSecondPoint;
    HaylenVec3 axis;
    HaylenVec3 normal;
    HaylenVec3 secondAxis;
    bool hasLimits;
    float lower;
    float upper;
    HaylenPhysics3DSimulation3DSpring limitSpring;
    float friction;
    float halfConeAngle;
    float planeHalfConeAngle;
    HaylenPhysics3DSimulation3DMotor motor;
    HaylenPhysics3DSimulation3DMotor swingMotor;
    HaylenQuat targetRotation;
    HaylenVec3 targetAngularVelocity;
    const HaylenPhysics3DSimulation3DAxisSettings* axes;
    size_t axesCount;
    bool hasPath;
    HaylenPhysics3DSimulation3DSpline path;
    uint32_t pathRotation;
    float pathFraction;
    float ratio;
    HaylenHandle firstJoint;
    HaylenHandle secondJoint;
    HaylenVec3 fixedPoint;
    HaylenVec3 secondFixedPoint;
    int32_t priority;
    int32_t velocitySteps;
    int32_t positionSteps;
    bool collideConnected;
    bool disabled;
    float breakForce;
    float breakTorque;
} HaylenPhysics3DJoints3DOptions;

// The id of the type of `HaylenPhysics3DJoints3DOptions`, the hash of `haylen.physics3d.Joints3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_JOINTS3D_OPTIONS_TYPE = 0x19B41801B6DB8068ULL;

// What breaks a joint.
typedef struct HaylenPhysics3DJoints3DBreakLimits {
    HaylenStruct header;
    float force;
    float torque;
} HaylenPhysics3DJoints3DBreakLimits;

// The id of the type of `HaylenPhysics3DJoints3DBreakLimits`, the hash of `haylen.physics3d.Joints3D.BreakLimits`.
static const uint64_t HAYLEN_PHYSICS3D_JOINTS3D_BREAK_LIMITS_TYPE = 0xE33C4EE16C638A3DULL;

// A joint with its world.
typedef struct HaylenPhysics3DJoints3DJointOfWorld {
    HaylenStruct header;
    HaylenHandle world;
    HaylenHandle joint;
} HaylenPhysics3DJoints3DJointOfWorld;

// The id of the type of `HaylenPhysics3DJoints3DJointOfWorld`, the hash of `haylen.physics3d.Joints3D.JointOfWorld`.
static const uint64_t HAYLEN_PHYSICS3D_JOINTS3D_JOINT_OF_WORLD_TYPE = 0xA7DB415CB7E5B439ULL;

// A part of a new ragdoll on a bone.
typedef struct HaylenPhysics3DRagdolls3DPart {
    HaylenStruct header;
    HaylenString bone;
    HaylenHandle shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    bool hasMass;
    float mass;
    HaylenVec3 axis;
    float swingLimit;
    float twistLower;
    float twistUpper;
} HaylenPhysics3DRagdolls3DPart;

// The id of the type of `HaylenPhysics3DRagdolls3DPart`, the hash of `haylen.physics3d.Ragdolls3D.Part`.
static const uint64_t HAYLEN_PHYSICS3D_RAGDOLLS3D_PART_TYPE = 0x493CAF1B3A5D4F14ULL;

// A new ragdoll, whose every option counts as it is.
typedef struct HaylenPhysics3DRagdolls3DOptions {
    HaylenStruct header;
    HaylenHandle skeleton;
    const HaylenPhysics3DRagdolls3DPart* parts;
    size_t partsCount;
    HaylenPhysics3DBodyTransform3D placement;
    float motorFrequency;
    float motorDamping;
    float maxMotorTorque;
    float linearDamping;
    float angularDamping;
    HaylenPhysics3DSimulation3DFilter filter;
} HaylenPhysics3DRagdolls3DOptions;

// The id of the type of `HaylenPhysics3DRagdolls3DOptions`, the hash of `haylen.physics3d.Ragdolls3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_RAGDOLLS3D_OPTIONS_TYPE = 0x9458081818E98585ULL;

// A part of a ragdoll.
typedef struct HaylenPhysics3DRagdolls3DPartState {
    HaylenStruct header;
    HaylenString bone;
    HaylenHandle body;
    HaylenHandle joint;
} HaylenPhysics3DRagdolls3DPartState;

// The id of the type of `HaylenPhysics3DRagdolls3DPartState`, the hash of `haylen.physics3d.Ragdolls3D.PartState`.
static const uint64_t HAYLEN_PHYSICS3D_RAGDOLLS3D_PART_STATE_TYPE = 0xDAED6248C0A51DA9ULL;

// A ragdoll of a world.
typedef struct HaylenPhysics3DRagdolls3DRagdollEntry {
    HaylenStruct header;
    HaylenHandle ragdoll;
} HaylenPhysics3DRagdolls3DRagdollEntry;

// The id of the type of `HaylenPhysics3DRagdolls3DRagdollEntry`, the hash of `haylen.physics3d.Ragdolls3D.RagdollEntry`.
static const uint64_t HAYLEN_PHYSICS3D_RAGDOLLS3D_RAGDOLL_ENTRY_TYPE = 0xF4EF4DDBDE2B4DECULL;

// A ragdoll with its world.
typedef struct HaylenPhysics3DRagdolls3DRagdollOfWorld {
    HaylenStruct header;
    HaylenHandle world;
    HaylenHandle ragdoll;
} HaylenPhysics3DRagdolls3DRagdollOfWorld;

// The id of the type of `HaylenPhysics3DRagdolls3DRagdollOfWorld`, the hash of `haylen.physics3d.Ragdolls3D.RagdollOfWorld`.
static const uint64_t HAYLEN_PHYSICS3D_RAGDOLLS3D_RAGDOLL_OF_WORLD_TYPE = 0x0390F9777CD2EEBFULL;

// How an occlusion muffles the voices, whose every option counts as it is.
typedef struct HaylenPhysics3DSoundOcclusions3DOptions {
    HaylenStruct header;
    float direct;
    float reverb;
    float spread;
    float smoothing;
    uint32_t mask;
    bool sensors;
    const HaylenHandle* ignore;
    size_t ignoreCount;
} HaylenPhysics3DSoundOcclusions3DOptions;

// The id of the type of `HaylenPhysics3DSoundOcclusions3DOptions`, the hash of `haylen.physics3d.SoundOcclusions3D.Options`.
static const uint64_t HAYLEN_PHYSICS3D_SOUND_OCCLUSIONS3D_OPTIONS_TYPE = 0x0C64EE8F68EDD148ULL;

// What a vehicle rides on.
enum HaylenPhysics3DVehicles3DKind { HAYLEN_PHYSICS3D_VEHICLES3D_KIND_WHEELED = 0, HAYLEN_PHYSICS3D_VEHICLES3D_KIND_TRACKED = 1 };

// A new vehicle on wheels, whose every option counts as it is.
typedef struct HaylenPhysics3DVehicles3DWheeledOptions {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    float mass;
    bool hasCenterOfMass;
    HaylenVec3 centerOfMass;
    uint32_t category;
    uint32_t mask;
    HaylenVec3 up;
    HaylenVec3 forward;
    float maxPitchRollAngle;
    const HaylenPhysics3DWheeledVehicleMotion3DWheel* wheels;
    size_t wheelsCount;
    HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine engine;
    HaylenPhysics3DWheeledVehicleMotion3DGearbox gearbox;
    const HaylenPhysics3DWheeledVehicleMotion3DDifferential* differentials;
    size_t differentialsCount;
    float differentialLimitedSlipRatio;
    const HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar* antiRollBars;
    size_t antiRollBarsCount;
    bool hasLean;
    HaylenPhysics3DWheeledVehicleMotion3DLean lean;
    float steeringSpeed;
    float highSpeedLock;
    float highSpeed;
    float tractionControl;
} HaylenPhysics3DVehicles3DWheeledOptions;

// The id of the type of `HaylenPhysics3DVehicles3DWheeledOptions`, the hash of `haylen.physics3d.Vehicles3D.WheeledOptions`.
static const uint64_t HAYLEN_PHYSICS3D_VEHICLES3D_WHEELED_OPTIONS_TYPE = 0x3CBB3D93AE77E66AULL;

// A new vehicle on tracks, whose every option counts as it is.
typedef struct HaylenPhysics3DVehicles3DTrackedOptions {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenVec3 position;
    HaylenQuat rotation;
    float mass;
    bool hasCenterOfMass;
    HaylenVec3 centerOfMass;
    uint32_t category;
    uint32_t mask;
    HaylenVec3 up;
    HaylenVec3 forward;
    float maxPitchRollAngle;
    const HaylenPhysics3DTrackedVehicleMotion3DWheel* wheels;
    size_t wheelsCount;
    HaylenPhysics3DTrackedVehicleMotion3DTrack leftTrack;
    HaylenPhysics3DTrackedVehicleMotion3DTrack rightTrack;
    HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine engine;
    HaylenPhysics3DWheeledVehicleMotion3DGearbox gearbox;
} HaylenPhysics3DVehicles3DTrackedOptions;

// The id of the type of `HaylenPhysics3DVehicles3DTrackedOptions`, the hash of `haylen.physics3d.Vehicles3D.TrackedOptions`.
static const uint64_t HAYLEN_PHYSICS3D_VEHICLES3D_TRACKED_OPTIONS_TYPE = 0xD1D0E55843A2FCFAULL;

// What the driver does. Each kind of vehicle reads its own fields and leaves the others.
typedef struct HaylenPhysics3DVehicles3DInput {
    HaylenStruct header;
    float forward;
    float right;
    float brake;
    float handBrake;
    float leftRatio;
    float rightRatio;
} HaylenPhysics3DVehicles3DInput;

// The id of the type of `HaylenPhysics3DVehicles3DInput`, the hash of `haylen.physics3d.Vehicles3D.Input`.
static const uint64_t HAYLEN_PHYSICS3D_VEHICLES3D_INPUT_TYPE = 0x785FE9819834F2D2ULL;

// A vehicle of a world.
typedef struct HaylenPhysics3DVehicles3DVehicleEntry {
    HaylenStruct header;
    HaylenHandle vehicle;
    uint32_t kind;
} HaylenPhysics3DVehicles3DVehicleEntry;

// The id of the type of `HaylenPhysics3DVehicles3DVehicleEntry`, the hash of `haylen.physics3d.Vehicles3D.VehicleEntry`.
static const uint64_t HAYLEN_PHYSICS3D_VEHICLES3D_VEHICLE_ENTRY_TYPE = 0x62C26D84BCF350DAULL;

// A vehicle with its world.
typedef struct HaylenPhysics3DVehicles3DVehicleOfWorld {
    HaylenStruct header;
    HaylenHandle world;
    HaylenHandle vehicle;
} HaylenPhysics3DVehicles3DVehicleOfWorld;

// The id of the type of `HaylenPhysics3DVehicles3DVehicleOfWorld`, the hash of `haylen.physics3d.Vehicles3D.VehicleOfWorld`.
static const uint64_t HAYLEN_PHYSICS3D_VEHICLES3D_VEHICLE_OF_WORLD_TYPE = 0x84276BDAF79791D9ULL;

// When a hook runs in a step.
enum HaylenPhysics3DWorlds3DStepPhase { HAYLEN_PHYSICS3D_WORLDS3D_STEP_PHASE_BEFORE = 0, HAYLEN_PHYSICS3D_WORLDS3D_STEP_PHASE_AFTER = 1 };

// What happened in a step.
enum HaylenPhysics3DWorlds3DEventKind { HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_CONTACT_BEGIN = 0, HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_CONTACT_PERSIST = 1, HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_CONTACT_END = 2, HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_HIT = 3, HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_SENSOR_BEGIN = 4, HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_SENSOR_END = 5, HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_BODY_WAKE = 6, HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_BODY_SLEEP = 7, HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_JOINT_BREAK = 8 };

// A world that lives.
typedef struct HaylenPhysics3DWorlds3DWorld {
    HaylenStruct header;
    HaylenHandle world;
    HaylenString backend;
} HaylenPhysics3DWorlds3DWorld;

// The id of the type of `HaylenPhysics3DWorlds3DWorld`, the hash of `haylen.physics3d.Worlds3D.World`.
static const uint64_t HAYLEN_PHYSICS3D_WORLDS3D_WORLD_TYPE = 0x931CF9A84931B2E2ULL;

// Where a ray or a moving shape met the surface of a body.
typedef struct HaylenPhysics3DWorlds3DHit {
    HaylenStruct header;
    bool found;
    HaylenHandle body;
    bool hasShape;
    uint32_t shape;
    HaylenVec3 point;
    HaylenVec3 normal;
    float distance;
    float fraction;
} HaylenPhysics3DWorlds3DHit;

// The id of the type of `HaylenPhysics3DWorlds3DHit`, the hash of `haylen.physics3d.Worlds3D.Hit`.
static const uint64_t HAYLEN_PHYSICS3D_WORLDS3D_HIT_TYPE = 0xFDEE7B650B17D5CFULL;

// Where a shape that stands still overlaps a body.
typedef struct HaylenPhysics3DWorlds3DShapeHit {
    HaylenStruct header;
    HaylenHandle body;
    bool hasShape;
    uint32_t shape;
    HaylenVec3 point;
    HaylenVec3 normal;
    float depth;
} HaylenPhysics3DWorlds3DShapeHit;

// The id of the type of `HaylenPhysics3DWorlds3DShapeHit`, the hash of `haylen.physics3d.Worlds3D.ShapeHit`.
static const uint64_t HAYLEN_PHYSICS3D_WORLDS3D_SHAPE_HIT_TYPE = 0x6BE64925C18CFFECULL;

// What two bodies, one body or a joint did in a step.
typedef struct HaylenPhysics3DWorlds3DEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenHandle first;
    HaylenHandle second;
    HaylenVec3 normal;
    float speed;
    float tangentImpulse;
    const HaylenPhysics3DContactFilter3DContactPoint* points;
    size_t pointsCount;
    HaylenHandle joint;
    HaylenPhysics3DSimulation3DLoad load;
} HaylenPhysics3DWorlds3DEvent;

// The id of the type of `HaylenPhysics3DWorlds3DEvent`, the hash of `haylen.physics3d.Worlds3D.Event`.
static const uint64_t HAYLEN_PHYSICS3D_WORLDS3D_EVENT_TYPE = 0xA1E35C6A2773981AULL;

// The events of one step of a world.
typedef struct HaylenPhysics3DWorlds3DStepEvents {
    HaylenStruct header;
    HaylenHandle world;
    const HaylenPhysics3DWorlds3DEvent* events;
    size_t eventsCount;
} HaylenPhysics3DWorlds3DStepEvents;

// The id of the type of `HaylenPhysics3DWorlds3DStepEvents`, the hash of `haylen.physics3d.Worlds3D.StepEvents`.
static const uint64_t HAYLEN_PHYSICS3D_WORLDS3D_STEP_EVENTS_TYPE = 0x4159EA43788E0F65ULL;

// A collision shape that a backend made for the bodies of its worlds, which many bodies share and which belongs to no world.
typedef struct HaylenPhysics3DShape3DTable {
    // Returns what the shape weighs and where it lies.
    void (*getFacts)(void* self, HaylenPhysics3DShape3DFacts* result);
    // Writes the corners of the triangles that draw the shape into the sink, three for each triangle.
    void (*readTriangles)(void* self, HaylenSink corners);
    // Lets go of the shape, which every holder that received it calls once.
    void (*release)(void* self);
} HaylenPhysics3DShape3DTable;

// A template of soft bodies that a backend made, which many soft bodies share and which belongs to no world.
typedef struct HaylenPhysics3DSoftBodyShape3DTable {
    // Lets go of the template, which every holder that received it calls once.
    void (*release)(void* self);
} HaylenPhysics3DSoftBodyShape3DTable;

// Takes part in the contacts of a simulation on the threads of its step, many at once, as the contact listeners of a world do: it tells whether two bodies whose filters collide may touch and changes the material of a contact that begins or continues.
typedef struct HaylenPhysics3DContactFilter3DTable {
    // Tells whether two bodies may touch in this step.
    bool (*validate)(void* self, HaylenHandle first, HaylenHandle second);
    // Returns the material of a contact that begins or continues, which starts as the bodies combine their own.
    HaylenResult (*adjust)(void* self, const HaylenPhysics3DContactFilter3DContact* contact, const HaylenPhysics3DContactFilter3DContactMaterial* material, HaylenPhysics3DContactFilter3DContactMaterial* result, HaylenError* error);
} HaylenPhysics3DContactFilter3DTable;

// The motion of a character that a simulation made, which walks on the bodies of its world by its own rules.
typedef struct HaylenPhysics3DCharacterMotion3DTable {
    // Moves the character by its velocity and the gravity over the time and returns the velocity it kept.
    HaylenResult (*move)(void* self, const HaylenPhysics3DCharacterMotion3DMove* motion, HaylenVec3* result, HaylenError* error);
    // Finds the ground under the character again where it stands.
    void (*refreshGround)(void* self);
    // Returns where the character stands.
    void (*getTransform)(void* self, HaylenPhysics3DBodyTransform3D* result);
    // Moves the character at once.
    HaylenResult (*setTransform)(void* self, const HaylenPhysics3DBodyTransform3D* value, HaylenError* error);
    // Returns the ground under the character.
    void (*getGround)(void* self, HaylenPhysics3DCharacterMotion3DGround* result);
    // Gives the character another shape of its backend, only where it fits where the character stands unless the fit forces it, and tells whether the character took it. A shape that the character has already changes nothing.
    HaylenResult (*setShape)(void* self, HaylenObject shape, uint32_t fit, bool* result, HaylenError* error);
    // Takes options that the character checked, keeping its shape and its place.
    HaylenResult (*configure)(void* self, const HaylenPhysics3DCharacterMotion3DOptions* options, HaylenError* error);
    // Returns the body that the character carries, or 0 without one.
    HaylenHandle (*getBodyId)(void* self);
    // Ends the motion, which the character calls once.
    void (*release)(void* self);
} HaylenPhysics3DCharacterMotion3DTable;

// The motion of a rigid character that a simulation made, a dynamic body with its rotation locked.
typedef struct HaylenPhysics3DRigidCharacterMotion3DTable {
    // Finds the ground under the character.
    void (*findGround)(void* self);
    // Returns the velocity.
    HaylenVec3 (*getVelocity)(void* self);
    // Sets the velocity.
    void (*setVelocity)(void* self, HaylenVec3 value);
    // Returns where the character stands.
    void (*getTransform)(void* self, HaylenPhysics3DBodyTransform3D* result);
    // Moves the character at once.
    HaylenResult (*setTransform)(void* self, const HaylenPhysics3DBodyTransform3D* value, HaylenError* error);
    // Returns the ground under the character.
    void (*getGround)(void* self, HaylenPhysics3DCharacterMotion3DGround* result);
    // Gives the character another shape of its backend, only where it fits where the character stands unless the fit forces it, and tells whether the character took it. A shape that the character has already changes nothing.
    HaylenResult (*setShape)(void* self, HaylenObject shape, uint32_t fit, bool* result, HaylenError* error);
    // Takes options that the character checked.
    HaylenResult (*configure)(void* self, const HaylenPhysics3DRigidCharacterMotion3DOptions* options, HaylenError* error);
    // Returns the body that the character carries, or 0 without one.
    HaylenHandle (*getBodyId)(void* self);
    // Ends the motion, which the character calls once.
    void (*release)(void* self);
} HaylenPhysics3DRigidCharacterMotion3DTable;

// The motion of a wheeled vehicle that a simulation made on its chassis.
typedef struct HaylenPhysics3DWheeledVehicleMotion3DTable {
    // Takes what the driver does.
    HaylenResult (*setInput)(void* self, const HaylenPhysics3DWheeledVehicleMotion3DInput* value, HaylenError* error);
    // Returns the turns of the engine each minute.
    float (*getEngineRPM)(void* self);
    // Returns the gear, negative for the gears backward and 0 for neutral.
    int32_t (*getGear)(void* self);
    // Shifts to a gear of a manual gearbox.
    void (*setGear)(void* self, int32_t value);
    // Returns the state of a wheel.
    void (*getWheel)(void* self, uint64_t index, HaylenPhysics3DWheeledVehicleMotion3DWheelState* result);
    // Ends the motion, which the vehicle calls once.
    void (*release)(void* self);
} HaylenPhysics3DWheeledVehicleMotion3DTable;

// The motion of a tracked vehicle that a simulation made on its chassis.
typedef struct HaylenPhysics3DTrackedVehicleMotion3DTable {
    // Takes what the driver does.
    HaylenResult (*setInput)(void* self, const HaylenPhysics3DTrackedVehicleMotion3DInput* value, HaylenError* error);
    // Returns the turns of the engine each minute.
    float (*getEngineRPM)(void* self);
    // Returns the gear, negative for the gears backward and 0 for neutral.
    int32_t (*getGear)(void* self);
    // Shifts to a gear of a manual gearbox.
    void (*setGear)(void* self, int32_t value);
    // Returns the state of a wheel.
    void (*getWheel)(void* self, uint64_t index, HaylenPhysics3DWheeledVehicleMotion3DWheelState* result);
    // Ends the motion, which the vehicle calls once.
    void (*release)(void* self);
} HaylenPhysics3DTrackedVehicleMotion3DTable;

// The simulation of one 3D world, which a backend makes, in meters and seconds. The world checks every value before it reaches the simulation and calls it on the thread that steps the world, so a simulation trusts its input and needs no lock of its own, except the queries, which the threads of a batch run side by side while nothing changes the simulation. A body, a joint and a soft body are handles that name them while they live and never name what comes after them. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
typedef struct HaylenPhysics3DSimulation3DTable {
    // Advances the world by the time in the collision steps of its settings, allocating nothing once the lists of its events grew past the most events of a step.
    void (*step)(void* self, float deltaSeconds, HaylenPhysics3DSimulation3DStepReport* result);
    // Writes the events of the last step into the sink, with those that came between the steps, such as a body that the app woke, by kind and then by bodies, so the same steps repeat the same order.
    void (*readEvents)(void* self, HaylenSink events);
    // Takes the filter that takes part in the contacts of the steps, or none, which the world changes only between steps.
    // The pointer is null unless the backend names the capability `contactFilter`.
    HaylenResult (*setContactFilter)(void* self, HaylenObject filter, HaylenError* error);
    // Takes the settings that change while the world lives, the gravity, the steps, the sleep and the tuning of contacts, while the limits keep the values that the simulation was made with.
    HaylenResult (*configure)(void* self, const HaylenPhysics3DSimulation3DSettings* options, HaylenError* error);
    // Returns what the world holds and what its last step cost.
    void (*getStats)(void* self, HaylenPhysics3DSimulation3DStats* result);
    // Draws the shapes of the bodies and soft bodies, in colors that tell static, kinematic, dynamic and sleeping bodies apart, and the joints with their limits, in meters.
    // The pointer is null unless the backend names the capability `debugDrawing`.
    HaylenResult (*debugDraw)(void* self, HaylenObject target, HaylenError* error);
    // Moves every body, soft body and character by the opposite of the offset, so the point at the offset becomes the origin, without waking a body or changing a velocity.
    // The pointer is null unless the backend names the capability `originShift`.
    HaylenResult (*shiftOrigin)(void* self, HaylenVec3 offset, HaylenError* error);
    // Hashes the whole state that the simulation advances bit for bit.
    // The pointer is null unless the backend names the capability `snapshots`.
    HaylenResult (*computeStateHash)(void* self, uint64_t* result, HaylenError* error);
    // Writes the state that `computeStateHash` covers into the sink, in pieces that the caller appends in order, with everything else that the steps after a restore read: whether each body takes part, its type and every setting that the functions of bodies, soft bodies and joints change, the place and the ground of the characters, the contacts that the events follow and the bodies whose shape changed since the last step. The shapes stay out, since the world keeps them, as it keeps the options of characters.
    // The pointer is null unless the backend names the capability `snapshots`.
    HaylenResult (*saveState)(void* self, HaylenSink bytes, HaylenError* error);
    // Takes back a state that `saveState` wrote in a simulation of the same layout, and returns false for a state it cannot read to its end, after which the simulation may hold a part of it. The world first gives the bodies back the shapes and the characters the shapes and options that they had with that state, through `setBodyShape`, `setShape` and `configure`.
    // The pointer is null unless the backend names the capability `snapshots`.
    HaylenResult (*restoreState)(void* self, HaylenBytes state, bool* result, HaylenError* error);
    // Hashes which bodies, soft bodies, joints, vehicles and characters the simulation holds, so a state restores only into a simulation that holds the same.
    // The pointer is null unless the backend names the capability `snapshots`.
    HaylenResult (*computeLayoutHash)(void* self, uint64_t* result, HaylenError* error);
    // Makes a body of options that the world checked, failing with `invalid` and a sentence that says what to change when the simulation cannot hold it, and returns 0 when the world holds `maxBodies` already.
    HaylenResult (*addBody)(void* self, const HaylenPhysics3DSimulation3DBodyOptions* options, HaylenHandle* result, HaylenError* error);
    // Destroys a body with its joints.
    void (*removeBody)(void* self, HaylenHandle body);
    // Tells whether a body lives.
    bool (*isBodyValid)(void* self, HaylenHandle body);
    // Returns who a body belongs to.
    uint32_t (*getBodyOwner)(void* self, HaylenHandle body);
    // Hands a body to its owner, which it goes with.
    void (*setBodyOwner)(void* self, HaylenHandle body, uint32_t value);
    // Returns the slot of a body below `maxBodies`, where the world keeps its data of the body.
    uint64_t (*getBodySlot)(void* self, HaylenHandle body);
    // Returns how a body moves.
    uint32_t (*getBodyType)(void* self, HaylenHandle body);
    // Changes how a body moves.
    void (*setBodyType)(void* self, HaylenHandle body, uint32_t value);
    // Returns how a body moves through what lies on its way.
    // The pointer is null unless the backend names the capability `motionQuality`.
    uint32_t (*getMotionQuality)(void* self, HaylenHandle body);
    // Changes how a body moves through what lies on its way.
    // The pointer is null unless the backend names the capability `motionQuality`.
    HaylenResult (*setMotionQuality)(void* self, HaylenHandle body, uint32_t value, HaylenError* error);
    // Returns the locked axes of a body.
    // The pointer is null unless the backend names the capability `motionLocks`.
    void (*getMotionLocks)(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DMotionLocks* result);
    // Locks the axes of a body.
    // The pointer is null unless the backend names the capability `motionLocks`.
    HaylenResult (*setMotionLocks)(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DMotionLocks* value, HaylenError* error);
    // Returns where a body stands.
    void (*getBodyTransform)(void* self, HaylenHandle body, HaylenPhysics3DBodyTransform3D* result);
    // Moves a body at once.
    HaylenResult (*setBodyTransform)(void* self, HaylenHandle body, const HaylenPhysics3DBodyTransform3D* value, HaylenError* error);
    // Moves a kinematic or dynamic body to a transform over the seconds through its velocities.
    HaylenResult (*moveBody)(void* self, HaylenHandle body, const HaylenPhysics3DBodyTransform3D* target, float seconds, HaylenError* error);
    // Copies the transforms of the bodies into the view, seven numbers each: `x`, `y`, `z` and the `x`, `y`, `z` and `w` of the rotation.
    void (*readBodyTransforms)(void* self, const HaylenHandle* bodies, size_t bodiesCount, varn_dataview* values);
    // Moves the bodies to the transforms of the view, seven numbers each, as `readBodyTransforms` writes them.
    void (*writeBodyTransforms)(void* self, const HaylenHandle* bodies, size_t bodiesCount, varn_dataview* values);
    // Returns a vector of a body.
    HaylenVec3 (*getBodyVector)(void* self, HaylenHandle body, uint32_t which);
    // Sets a vector of a body.
    void (*setBodyVector)(void* self, HaylenHandle body, uint32_t which, HaylenVec3 value);
    // Returns a number of a body.
    float (*getBodyValue)(void* self, HaylenHandle body, uint32_t which);
    // Sets a number of a body.
    void (*setBodyValue)(void* self, HaylenHandle body, uint32_t which, float value);
    // Returns a switch of a body.
    bool (*hasBodyFlag)(void* self, HaylenHandle body, uint32_t which);
    // Turns a switch of a body on.
    void (*enableBodyFlag)(void* self, HaylenHandle body, uint32_t which);
    // Turns a switch of a body off.
    void (*disableBodyFlag)(void* self, HaylenHandle body, uint32_t which);
    // Returns how a part of the material of a body combines.
    // The pointer is null unless the backend names the capability `combineRules`.
    uint32_t (*getCombineRule)(void* self, HaylenHandle body, uint32_t which);
    // Changes how a part of the material of a body combines.
    // The pointer is null unless the backend names the capability `combineRules`.
    HaylenResult (*setCombineRule)(void* self, HaylenHandle body, uint32_t which, uint32_t value, HaylenError* error);
    // Forgets the mass, inertia and center of mass that were set, so the body takes them from its shape again.
    void (*resetMass)(void* self, HaylenHandle body);
    // Returns the velocity of the point of a body in the world.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The world works the velocity out from the velocities and the center of mass of the body."
    HaylenResult (*getVelocityAt)(void* self, HaylenHandle body, HaylenVec3 point, HaylenVec3* result, HaylenError* error);
    // Returns the inverse inertia of a dynamic body in the axes of the world, with nothing on the axes that its locks hold.
    // The pointer is null unless the backend names the capability `articulations`.
    HaylenResult (*getBodyInverseInertia)(void* self, HaylenHandle body, HaylenMat3* result, HaylenError* error);
    // Pushes a body.
    HaylenResult (*pushBody)(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DPush* push, HaylenError* error);
    // Returns the box that holds a body.
    HaylenBox3D (*getBodyBounds)(void* self, HaylenHandle body);
    // Floats a dynamic body for the next step and tells whether any of it lies under the surface.
    // The pointer is null unless the backend names the capability `buoyancy`.
    HaylenResult (*applyBuoyancy)(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DWater* water, bool* result, HaylenError* error);
    // Takes the force and the torque that pushes gave a dynamic body for the next step and clears them, so a helper that moves the body applies them itself.
    // The pointer is null unless the backend names the capability `articulations`.
    HaylenResult (*takeBodyForces)(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DForces* result, HaylenError* error);
    // Lets two bodies pass through each other until the pair is removed as often as it was added.
    // The pointer is null unless the backend names the capability `ignoredPairs`.
    HaylenResult (*addIgnoredPair)(void* self, HaylenHandle first, HaylenHandle second, HaylenError* error);
    // Removes a pair that `addIgnoredPair` added once.
    // The pointer is null unless the backend names the capability `ignoredPairs`.
    void (*removeIgnoredPair)(void* self, HaylenHandle first, HaylenHandle second);
    // Writes the degrees that the enabled joints of a body hold it at, in the order of the slots of the joints, so the solve of an articulation that the body carries holds them with the mass of the whole tree.
    // The pointer is null unless the backend names the capability `articulations`.
    HaylenResult (*readJointRows)(void* self, HaylenHandle body, HaylenSink rows, HaylenError* error);
    // Tells the world that the solve of an articulation held the joint in this step with the load, so the next step leaves the joint out and reports that load.
    // The pointer is null unless the backend names the capability `articulations`.
    HaylenResult (*markJointSolved)(void* self, HaylenHandle joint, const HaylenPhysics3DSimulation3DForces* load, HaylenError* error);
    // Returns the events that a body reports.
    void (*getBodyEvents)(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DEvents* result);
    // Changes the events that a body reports.
    HaylenResult (*setBodyEvents)(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DEvents* value, HaylenError* error);
    // Returns which bodies a body collides with.
    void (*getBodyFilter)(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DFilter* result);
    // Changes which bodies a body collides with.
    HaylenResult (*setBodyFilter)(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DFilter* value, HaylenError* error);
    // Returns the shape that a body took, or its own copy of a mutable compound with the children that the body holds now, which a later change of the body leaves as it is, since a saved state of the world shares it. The caller releases it.
    HaylenResult (*getBodyShape)(void* self, HaylenHandle body, HaylenObject* result, HaylenError* error);
    // Gives a body another shape of this backend and wakes the bodies around the shape before and the new one, or only those around the part that changed.
    HaylenResult (*setBodyShape)(void* self, HaylenHandle body, HaylenObject shape, const HaylenPhysics3DSimulation3DShapeChange* change, HaylenError* error);
    // Returns the children of the own copy of a mutable compound of a body.
    // The pointer is null unless the backend names the capability `mutableCompounds`.
    uint64_t (*getChildCount)(void* self, HaylenHandle body);
    // Adds a child to the own copy of a mutable compound of a body and returns its index.
    // The pointer is null unless the backend names the capability `mutableCompounds`.
    HaylenResult (*addChild)(void* self, HaylenHandle body, const HaylenPhysics3DShapeChild3D* child, uint64_t* result, HaylenError* error);
    // Removes a child of the own copy of a mutable compound of a body.
    // The pointer is null unless the backend names the capability `mutableCompounds`.
    HaylenResult (*removeChild)(void* self, HaylenHandle body, uint64_t index, HaylenError* error);
    // Moves a child of the own copy of a mutable compound of a body.
    // The pointer is null unless the backend names the capability `mutableCompounds`.
    HaylenResult (*setChildTransform)(void* self, HaylenHandle body, uint64_t index, const HaylenPhysics3DBodyTransform3D* value, HaylenError* error);
    // Makes a joint of options that the world checked, failing with `invalid` and a sentence when the simulation cannot hold it.
    // The pointer is null unless the backend names the capability `joints`.
    HaylenResult (*addJoint)(void* self, const HaylenPhysics3DSimulation3DJointOptions* options, HaylenHandle* result, HaylenError* error);
    // Destroys a joint, with the gears and the racks and pinions that follow it.
    // The pointer is null unless the backend names the capability `joints`.
    void (*removeJoint)(void* self, HaylenHandle joint);
    // Tells whether a joint lives.
    // The pointer is null unless the backend names the capability `joints`.
    bool (*isJointValid)(void* self, HaylenHandle joint);
    // Returns what a joint holds.
    // The pointer is null unless the backend names the capability `joints`.
    uint32_t (*getJointType)(void* self, HaylenHandle joint);
    // Returns the bodies of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getJointBodies)(void* self, HaylenHandle joint, HaylenPhysics3DSimulation3DJointBodies* result);
    // Tells whether a joint holds its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    bool (*isJointEnabled)(void* self, HaylenHandle joint);
    // Lets a joint hold its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    void (*enableJoint)(void* self, HaylenHandle joint);
    // Lets a joint free its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    void (*disableJoint)(void* self, HaylenHandle joint);
    // Returns the order that a joint solves in.
    // The pointer is null unless the backend names the capability `joints`.
    int32_t (*getJointPriority)(void* self, HaylenHandle joint);
    // Changes the order that a joint solves in.
    // The pointer is null unless the backend names the capability `joints`.
    void (*setJointPriority)(void* self, HaylenHandle joint, int32_t value);
    // Returns the force and torque that held a joint in the last step.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getJointLoad)(void* self, HaylenHandle joint, HaylenPhysics3DSimulation3DLoad* result);
    // Returns a number of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    float (*getJointValue)(void* self, HaylenHandle joint, uint32_t which);
    // Sets a number of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*setJointValue)(void* self, HaylenHandle joint, uint32_t which, float value);
    // Sets both limits of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*setJointLimits)(void* self, HaylenHandle joint, float lower, float upper);
    // Returns the spring of the limits of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getLimitSpring)(void* self, HaylenHandle joint, HaylenPhysics3DSimulation3DSpring* result);
    // Changes the spring of the limits of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    HaylenResult (*setLimitSpring)(void* self, HaylenHandle joint, const HaylenPhysics3DSimulation3DSpring* value, HaylenError* error);
    // Returns a motor of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getJointMotor)(void* self, HaylenHandle joint, uint32_t slot, HaylenPhysics3DSimulation3DMotor* result);
    // Changes a motor of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    HaylenResult (*setJointMotor)(void* self, HaylenHandle joint, uint32_t slot, const HaylenPhysics3DSimulation3DMotor* value, HaylenError* error);
    // Returns the rotation that the motors of a joint drive.
    // The pointer is null unless the backend names the capability `jointDrives`.
    HaylenResult (*getTargetRotation)(void* self, HaylenHandle joint, HaylenQuat* result, HaylenError* error);
    // Changes the rotation that the motors of a joint drive.
    // The pointer is null unless the backend names the capability `jointDrives`.
    HaylenResult (*setTargetRotation)(void* self, HaylenHandle joint, HaylenQuat value, HaylenError* error);
    // Returns the angular velocity that the motors of a joint drive.
    // The pointer is null unless the backend names the capability `jointDrives`.
    HaylenResult (*getTargetAngularVelocity)(void* self, HaylenHandle joint, HaylenVec3* result, HaylenError* error);
    // Changes the angular velocity that the motors of a joint drive.
    // The pointer is null unless the backend names the capability `jointDrives`.
    HaylenResult (*setTargetAngularVelocity)(void* self, HaylenHandle joint, HaylenVec3 value, HaylenError* error);
    // Returns how a six degrees joint holds an axis.
    // The pointer is null unless the backend names the capability `jointDrives`.
    HaylenResult (*getJointAxis)(void* self, HaylenHandle joint, uint32_t axis, HaylenPhysics3DSimulation3DAxisSettings* result, HaylenError* error);
    // Changes how a six degrees joint holds an axis.
    // The pointer is null unless the backend names the capability `jointDrives`.
    HaylenResult (*setJointAxis)(void* self, HaylenHandle joint, uint32_t axis, const HaylenPhysics3DSimulation3DAxisSettings* value, HaylenError* error);
    // Makes the motion of a character of options that the character checked, which collides with the bodies whose category its mask takes and with the other characters of the simulation.
    // The pointer is null unless the backend names the capability `characters`.
    HaylenResult (*createCharacter)(void* self, const HaylenPhysics3DCharacterMotion3DOptions* options, HaylenObject* result, HaylenError* error);
    // Makes the motion of a rigid character of options that the character checked, a dynamic body with its rotation locked.
    // The pointer is null unless the backend names the capability `rigidCharacters`.
    HaylenResult (*createRigidCharacter)(void* self, const HaylenPhysics3DRigidCharacterMotion3DOptions* options, HaylenObject* result, HaylenError* error);
    // Makes the motion of a wheeled vehicle of options that the vehicle checked on its chassis, a dynamic body that then belongs to the vehicle.
    // The pointer is null unless the backend names the capability `wheeledVehicles`.
    HaylenResult (*createWheeledVehicle)(void* self, HaylenHandle chassis, const HaylenPhysics3DWheeledVehicleMotion3DOptions* options, HaylenObject* result, HaylenError* error);
    // Makes the motion of a tracked vehicle of options that the vehicle checked on its chassis.
    // The pointer is null unless the backend names the capability `trackedVehicles`.
    HaylenResult (*createTrackedVehicle)(void* self, HaylenHandle chassis, const HaylenPhysics3DTrackedVehicleMotion3DOptions* options, HaylenObject* result, HaylenError* error);
    // Makes a soft body of options that the world checked and returns 0 when the world holds `maxBodies` already, which never reaches the queries, the events or the contact filter.
    // The pointer is null unless the backend names the capability `softBodies`.
    HaylenResult (*addSoftBody)(void* self, const HaylenPhysics3DSimulation3DSoftBodyOptions* options, HaylenHandle* result, HaylenError* error);
    // Destroys a soft body.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*destroySoftBody)(void* self, HaylenHandle softBody);
    // Tells whether a soft body lives.
    // The pointer is null unless the backend names the capability `softBodies`.
    bool (*isSoftBodyValid)(void* self, HaylenHandle softBody);
    // Returns the box that holds a soft body.
    // The pointer is null unless the backend names the capability `softBodies`.
    HaylenBox3D (*getSoftBodyBounds)(void* self, HaylenHandle softBody);
    // Tells whether a soft body is awake.
    // The pointer is null unless the backend names the capability `softBodies`.
    bool (*isSoftBodyAwake)(void* self, HaylenHandle softBody);
    // Wakes a soft body.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*wakeSoftBody)(void* self, HaylenHandle softBody);
    // Puts a soft body to sleep.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*sleepSoftBody)(void* self, HaylenHandle softBody);
    // Returns the steps of the solver of a soft body.
    // The pointer is null unless the backend names the capability `softBodies`.
    int32_t (*getSoftBodyIterations)(void* self, HaylenHandle softBody);
    // Changes the steps of the solver of a soft body.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*setSoftBodyIterations)(void* self, HaylenHandle softBody, int32_t value);
    // Returns a number of a soft body.
    // The pointer is null unless the backend names the capability `softBodies`.
    float (*getSoftBodyValue)(void* self, HaylenHandle softBody, uint32_t which);
    // Sets a number of a soft body.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*setSoftBodyValue)(void* self, HaylenHandle softBody, uint32_t which, float value);
    // Returns which bodies a soft body collides with.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*getSoftBodyFilter)(void* self, HaylenHandle softBody, HaylenPhysics3DSimulation3DFilter* result);
    // Changes which bodies a soft body collides with.
    // The pointer is null unless the backend names the capability `softBodies`.
    HaylenResult (*setSoftBodyFilter)(void* self, HaylenHandle softBody, const HaylenPhysics3DSimulation3DFilter* value, HaylenError* error);
    // Copies three numbers of each vertex of a soft body into the view.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*readSoftBodyVertices)(void* self, HaylenHandle softBody, uint32_t which, varn_dataview* values);
    // Gives the vertices of a soft body the velocities of the view, three numbers each.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*writeSoftBodyVelocities)(void* self, HaylenHandle softBody, varn_dataview* values);
    // Tells whether a vertex of a soft body is pinned.
    // The pointer is null unless the backend names the capability `softBodies`.
    bool (*isSoftBodyVertexPinned)(void* self, HaylenHandle softBody, uint32_t vertex);
    // Pins a vertex of a soft body, which stops.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*pinSoftBodyVertex)(void* self, HaylenHandle softBody, uint32_t vertex);
    // Frees a pinned vertex of a soft body, which takes its share of the mass of the template.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*unpinSoftBodyVertex)(void* self, HaylenHandle softBody, uint32_t vertex);
    // Gives a pinned vertex the velocity that takes it to the target in the seconds.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*moveSoftBodyVertex)(void* self, HaylenHandle softBody, uint32_t vertex, HaylenVec3 target, float seconds);
    // Drags the faces of an awake soft body toward the velocity of the air for the next step, each by the part of its area that faces the air.
    // The pointer is null unless the backend names the capability `softBodies`.
    HaylenResult (*blowSoftBody)(void* self, HaylenHandle softBody, const HaylenPhysics3DSimulation3DAir* air, HaylenError* error);
    // Skins the vertices of a soft body by the matrices of its joints in the world.
    // The pointer is null unless the backend names the capability `softBodies`.
    HaylenResult (*skinSoftBody)(void* self, HaylenHandle softBody, const HaylenPhysics3DSimulation3DSkin* skin, HaylenError* error);
    // Writes the soft bodies whose bounds overlap the box and whose category the mask takes into the sink.
    // The pointer is null unless the backend names the capability `softBodies`.
    void (*collectSoftBodies)(void* self, HaylenBox3D box, uint32_t mask, HaylenSink softBodies);
    // Writes the bodies that are awake into the sink.
    void (*collectActiveBodies)(void* self, HaylenSink bodies);
    // Writes every rigid body into the sink, in the order of their slots.
    void (*collectBodies)(void* self, HaylenSink bodies);
    // Writes every joint into the sink, in the order of their slots.
    // The pointer is null unless the backend names the capability `joints`.
    void (*collectJoints)(void* self, HaylenSink joints);
    // Returns the box that holds every body, which is empty without bodies.
    HaylenBox3D (*getBounds)(void* self);
    // Returns the closest hit of a ray, or any hit, which a query that changes nothing runs on any thread beside the other queries.
    // The pointer is null unless the backend names the capability `rayQueries`.
    HaylenResult (*castRay)(void* self, const HaylenPhysics3DSimulation3DRay* ray, uint32_t collect, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DSimulation3DHit* result, HaylenError* error);
    // Writes every hit of a ray into the sink, sorted from the start of the ray.
    // The pointer is null unless the backend names the capability `rayQueries`.
    HaylenResult (*castRayAll)(void* self, const HaylenPhysics3DSimulation3DRay* ray, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Returns the closest hit of a shape of this backend that moves, or any hit.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*castShape)(void* self, const HaylenPhysics3DSimulation3DShapeCast* cast, uint32_t collect, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DSimulation3DHit* result, HaylenError* error);
    // Writes every hit of a shape that moves into the sink, sorted from its start.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*castShapeAll)(void* self, const HaylenPhysics3DSimulation3DShapeCast* cast, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Writes every part of a body that a shape overlaps where it stands into the sink, with the depth of each overlap.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*collideShape)(void* self, const HaylenPhysics3DSimulation3DPlacedShape* placed, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Writes the points where a shape touches the parts of the bodies near it into the sink, as the contacts of bodies take them, sorted by body, part and place.
    // The pointer is null unless the backend names the capability `articulations`.
    HaylenResult (*collideContacts)(void* self, const HaylenPhysics3DSimulation3DPlacedShape* placed, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Writes the bodies whose shape holds the point into the sink, each once.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*queryPoint)(void* self, HaylenVec3 point, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies whose shape overlaps the sphere into the sink, each once.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*querySphere)(void* self, const HaylenPhysics3DSimulation3DSphere* sphere, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies whose bounds overlap the box into the sink, which the broad phase alone answers.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*queryBox)(void* self, HaylenBox3D box, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Ends the simulation with its bodies, joints and soft bodies, which the world calls once.
    void (*release)(void* self);
} HaylenPhysics3DSimulation3DTable;

// A physics engine that simulates 3D worlds by name, such as the built-in `jolt`, and makes the shapes and the templates of soft bodies that the worlds of its own share.
typedef struct HaylenPhysics3DBackend3DTable {
    // Returns the name.
    HaylenString (*getName)(void* self);
    // Returns what the simulations of the backend offer besides the bodies, which stays the same while the backend lives.
    // The pointer may be null. The backend simulates the bodies alone.
    void (*getCapabilities)(void* self, HaylenPhysics3DPhysicsCapabilities3D* result);
    // Makes the simulation of a new world with settings that the world checked.
    HaylenResult (*createSimulation)(void* self, const HaylenPhysics3DSimulation3DSettings* options, HaylenObject* result, HaylenError* error);
    // Makes a shape of settings that the engine checked, on any thread, failing with `invalid` and a sentence that says what to change when the backend cannot hold the shape.
    HaylenResult (*createShape)(void* self, const HaylenPhysics3DBackend3DShapeSettings* options, HaylenObject* result, HaylenError* error);
    // Makes a template of soft bodies of settings that the engine checked, on any thread.
    // The pointer is null unless the backend names the capability `softBodies`.
    HaylenResult (*createSoftBodyShape)(void* self, const HaylenPhysics3DBackend3DSoftBodyShapeSettings* options, HaylenObject* result, HaylenError* error);
} HaylenPhysics3DBackend3DTable;

// Runs at a phase of every step of a world, such as a plugin that pushes the bodies of a world before it advances. The hook may call every function of `Worlds3D`, `Bodies3D`, `Joints3D`, `Characters3D`, `Vehicles3D` and `Ragdolls3D` on the world: it casts rays, moves and pushes bodies, drives joints and vehicles and changes the gravity. Hooks run in the order in which they were added, so the same steps reach the same state on every device.
typedef struct HaylenPhysics3DStepHook3DTable {
    // Runs at the phase of the step.
    HaylenResult (*run)(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error);
} HaylenPhysics3DStepHook3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DBackends3DTable`.
static const char HAYLEN_PHYSICS3D_BACKENDS3D_SERVICE[] = "haylen.physics3d.Backends3D";

// The backends that simulate the 3D worlds of an app, by name, with the built-in `jolt` among them. The key `physics3d.backend` of `haylen.json` chooses the backend of new worlds and shapes, which is the first one added without it, and a backend that leaves destroys the worlds that it simulates.
typedef struct HaylenPhysics3DBackends3DTable {
    // Adds a backend under the owner, failing with `invalid` for a name that another backend holds.
    HaylenResult (*add)(void* self, HaylenObject backend, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a backend and destroys the worlds that it simulates.
    HaylenResult (*remove)(void* self, HaylenHandle backend, HaylenError* error);
    // Returns the backend of a name, such as the built-in `jolt` that a backend of a plugin wraps, which stays valid while the backend is added.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenPhysics3DBackends3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DBodies3DTable`.
static const char HAYLEN_PHYSICS3D_BODIES3D_SERVICE[] = "haylen.physics3d.Bodies3D";

// The bodies of the 3D worlds, such as the body that a component `body3d` of a node built, which plugins read, move and push. A body is known by its world and its handle, as the hits and the events of `Worlds3D` name it, and a body that was destroyed fails with `stale`. The type, the shape, the material and the filter of the body of a node are properties of its component, which `haylen.nodes.Trees` sets.
typedef struct HaylenPhysics3DBodies3DTable {
    // Returns the body that the component `body3d` of a node built. The component builds its body at the next frame after it was added, so a node that is new has none yet.
    HaylenResult (*findOfNode)(void* self, uint64_t tree, uint64_t node, HaylenPhysics3DBodies3DBodyOfNode* result, HaylenError* error);
    // Returns the node whose component `body3d` built a body, such as the body that a ray hit.
    HaylenResult (*findNode)(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics3DBodies3DNodeOfBody* result, HaylenError* error);
    // Returns where a body stands.
    HaylenResult (*getTransform)(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics3DBodyTransform3D* result, HaylenError* error);
    // Places a body at once, which suits spawning and respawning. Bodies that push and carry others move with `moveTo`.
    HaylenResult (*setTransform)(void* self, HaylenHandle world, HaylenHandle body, const HaylenPhysics3DBodyTransform3D* transform, HaylenError* error);
    // Gives a body the velocity that brings it to a transform after a time, normally one step, so a kinematic platform pushes and carries what touches it.
    HaylenResult (*moveTo)(void* self, HaylenHandle world, HaylenHandle body, const HaylenPhysics3DBodyTransform3D* transform, float seconds, HaylenError* error);
    // Returns the velocity of the center of mass of a body.
    HaylenResult (*getLinearVelocity)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3* result, HaylenError* error);
    // Changes the velocity of the center of mass of a body.
    HaylenResult (*setLinearVelocity)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 velocity, HaylenError* error);
    // Returns how fast a body turns.
    HaylenResult (*getAngularVelocity)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3* result, HaylenError* error);
    // Changes how fast a body turns.
    HaylenResult (*setAngularVelocity)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 velocity, HaylenError* error);
    // Returns the velocity of a point of the world that moves with a body, which includes its turn.
    HaylenResult (*getVelocityAt)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 point, HaylenVec3* result, HaylenError* error);
    // Returns the mass of a body, which is zero for a body that no push moves.
    HaylenResult (*getMass)(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics3DBodies3DMass* result, HaylenError* error);
    // Pushes a dynamic body for the time of the next step, in newtons, so a push that lasts applies its force before every step.
    HaylenResult (*applyForce)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 force, const HaylenPhysics3DBodies3DPushOptions* options, HaylenError* error);
    // Changes the velocity of a dynamic body at once by an impulse divided by its mass, such as a jump or a blast.
    HaylenResult (*applyImpulse)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 impulse, const HaylenPhysics3DBodies3DPushOptions* options, HaylenError* error);
    // Turns a dynamic body for the time of the next step.
    HaylenResult (*applyTorque)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 torque, const HaylenPhysics3DBodies3DPushOptions* options, HaylenError* error);
    // Changes the turn of a dynamic body at once.
    HaylenResult (*applyAngularImpulse)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 impulse, HaylenError* error);
    // Tells whether a body moves or may move in the next step, while a body that came to rest sleeps until something wakes it.
    HaylenResult (*isAwake)(void* self, HaylenHandle world, HaylenHandle body, bool* result, HaylenError* error);
    // Wakes a body, so the next step moves it.
    HaylenResult (*wake)(void* self, HaylenHandle world, HaylenHandle body, HaylenError* error);
    // Puts a body to sleep, which stops it until something wakes it, such as a push or a body that touches it.
    HaylenResult (*sleep)(void* self, HaylenHandle world, HaylenHandle body, HaylenError* error);
    // Returns a body as an object of the registered type `Body3D`, whose every property `haylen.core.Types` reads and writes and which reaches a script as a [`Body3D`](../lua-api/physics3d.md#body3d). The object is valid until the next call of this function. A script receives the body once it holds its world, which `physics3d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenHandle body, HaylenInstance* result, HaylenError* error);
    // Returns the body that a script or another plugin hands over as an object of the registered type `Body3D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenPhysics3DBodies3DBodyOfNode* result, HaylenError* error);
} HaylenPhysics3DBodies3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DCharacters3DTable`.
static const char HAYLEN_PHYSICS3D_CHARACTERS3D_SERVICE[] = "haylen.physics3d.Characters3D";

// The characters that walk through the 3D worlds, of two kinds, which plugins make and move, whoever made them: a plugin, a script or C++. A character walks by its own rules at the velocity that a plugin gives it: it climbs slopes and stairs, sticks to the floor, rides what it stands on and pushes bodies, and every step of its world moves it. A rigid character is a dynamic body that keeps upright, which the solver moves and pushes as any other body. A character that a plugin made goes when the plugin releases it, when its owner ends or when its world ends, and the handle of a character that is gone fails with `stale`. A function that the kind of a character lacks fails with `invalid`.
typedef struct HaylenPhysics3DCharacters3DTable {
    // Returns the options that a character of a script has by default, without a shape, which a plugin changes before `create`.
    void (*getDefaultOptions)(void* self, HaylenPhysics3DCharacters3DOptions* result);
    // Returns the options that a rigid character of a script has by default, without a shape, which a plugin changes before `createRigid`.
    void (*getDefaultRigidOptions)(void* self, HaylenPhysics3DCharacters3DRigidOptions* result);
    // Makes a character in a world. The errors of the values are those of the characters of scripts.
    HaylenResult (*create)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DCharacters3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a rigid character in a world.
    HaylenResult (*createRigid)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DCharacters3DRigidOptions* options, HaylenHandle* result, HaylenError* error);
    // Takes a character and its body out of the world, also one that a script made.
    HaylenResult (*release)(void* self, HaylenHandle character, HaylenError* error);
    // Writes every character of a world into the sink, whoever made it: those that walk by their own rules first, and those of each kind in the order they were made. A character has one handle for as long as it lives.
    HaylenResult (*listCharacters)(void* self, HaylenHandle world, HaylenSink characters, HaylenError* error);
    // Returns the character that a body moves with, such as the body that a ray hit.
    HaylenResult (*findOfBody)(void* self, HaylenHandle world, HaylenHandle body, HaylenHandle* result, HaylenError* error);
    // Tells whether a character is a rigid one.
    HaylenResult (*isRigid)(void* self, HaylenHandle character, bool* result, HaylenError* error);
    // Returns the velocity of a character, which the walls and the ground that it met took their part from.
    HaylenResult (*getVelocity)(void* self, HaylenHandle character, HaylenVec3* result, HaylenError* error);
    // Changes the velocity of a character, such as from the stick of a gamepad in each step or for a jump.
    HaylenResult (*setVelocity)(void* self, HaylenHandle character, HaylenVec3 velocity, HaylenError* error);
    // Moves a character by its velocity now, as the step of its world does, such as in a world that does not step. A rigid character moves only with its world.
    HaylenResult (*update)(void* self, HaylenHandle character, float seconds, HaylenError* error);
    // Returns where a character stands.
    HaylenResult (*getTransform)(void* self, HaylenHandle character, HaylenPhysics3DBodyTransform3D* result, HaylenError* error);
    // Places a character at once.
    HaylenResult (*setTransform)(void* self, HaylenHandle character, const HaylenPhysics3DBodyTransform3D* transform, HaylenError* error);
    // Returns the ground under a character, whose velocity a jump from a moving platform keeps.
    HaylenResult (*getGround)(void* self, HaylenHandle character, HaylenPhysics3DCharacterMotion3DGround* result, HaylenError* error);
    // Gives a character another shape unless it would overlap what stands around it, such as standing up under a low ceiling.
    HaylenResult (*switchShape)(void* self, HaylenHandle character, HaylenHandle shape, bool* result, HaylenError* error);
    // Returns the body of a character, which the queries that look around the character ignore.
    HaylenResult (*getBody)(void* self, HaylenHandle character, HaylenHandle* result, HaylenError* error);
    // Changes every option of a character but its shapes, its place and its body, which keep what they have.
    HaylenResult (*configure)(void* self, HaylenHandle character, const HaylenPhysics3DCharacters3DOptions* options, HaylenError* error);
    // Changes the up direction and the steepest slope of a rigid character.
    HaylenResult (*configureRigid)(void* self, HaylenHandle character, const HaylenPhysics3DCharacters3DRigidSettings* options, HaylenError* error);
    // Returns a character as an object of the registered type `Character3D` or `RigidCharacter3D`, whose every property `haylen.core.Types` reads and writes and which reaches a script as a [`Character3D`](../lua-api/physics3d.md#character3d) or a [`RigidCharacter3D`](../lua-api/physics3d.md#rigidcharacter3d). The object is valid while the character lives. A script receives the character once it holds its world, which `physics3d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle character, HaylenInstance* result, HaylenError* error);
    // Returns the character that a script or another plugin hands over as an object of the registered type `Character3D` or `RigidCharacter3D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenHandle* result, HaylenError* error);
} HaylenPhysics3DCharacters3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DForceFields3DTable`.
static const char HAYLEN_PHYSICS3D_FORCE_FIELDS3D_SERVICE[] = "haylen.physics3d.ForceFields3D";

// The force fields that plugins add to the 3D worlds: areas that push the bodies inside them in every step, such as a magnet, wind or water, without a call for each body, with the regions that they leave out. A field that was removed, or whose owner or world ended, fails with `stale`.
typedef struct HaylenPhysics3DForceFields3DTable {
    // Returns the options that a field has by default in a script, which a plugin changes before `add`. They hold no area.
    void (*getDefaultOptions)(void* self, HaylenPhysics3DForceFields3DOptions* result);
    // Adds a field to a world. The errors of its values are those of the fields of scripts, such as an area without a size or an exclusion without one.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DForceFields3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Changes every option of a field, such as the regions that it leaves out while a door opens, and wakes the bodies that it reached and the ones that it reaches. An exclusion that the field held already leaves once its body was removed.
    HaylenResult (*configure)(void* self, HaylenHandle field, const HaylenPhysics3DForceFields3DOptions* options, HaylenError* error);
    // Returns where a field lies and how many bodies it acts on.
    HaylenResult (*getState)(void* self, HaylenHandle field, HaylenPhysics3DForceFields3DState* result, HaylenError* error);
    // Removes a field and wakes the bodies that rested in it.
    HaylenResult (*remove)(void* self, HaylenHandle field, HaylenError* error);
} HaylenPhysics3DForceFields3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DJoints3DTable`.
static const char HAYLEN_PHYSICS3D_JOINTS3D_SERVICE[] = "haylen.physics3d.Joints3D";

// The joints of the 3D worlds, which plugins add between bodies, such as those that the `body3d` components of nodes built, read and drive. A joint is known by its world and its handle, and one that was removed, that broke or whose body is gone fails with `stale`. A number, a motor or an axis that the type of the joint lacks fails with `invalid` and a sentence that names the types that have it.
typedef struct HaylenPhysics3DJoints3DTable {
    // Adds a joint between two bodies, or between a body and the world. The errors of its values are those of the joints of scripts, such as a lower limit above the upper one.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DJoints3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Removes a joint, also one that a script added, with the gears and the racks and pinions that follow it.
    HaylenResult (*remove)(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error);
    // Writes the joints of a body into the sink, whoever added them. It looks through every joint of the world.
    HaylenResult (*listJoints)(void* self, HaylenHandle world, HaylenHandle body, HaylenSink joints, HaylenError* error);
    // Returns what a joint holds.
    HaylenResult (*getType)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t* result, HaylenError* error);
    // Returns the bodies of a joint.
    HaylenResult (*getBodies)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics3DSimulation3DJointBodies* result, HaylenError* error);
    // Tells whether a joint holds its bodies.
    HaylenResult (*isEnabled)(void* self, HaylenHandle world, HaylenHandle joint, bool* result, HaylenError* error);
    // Lets a joint hold its bodies again.
    HaylenResult (*enable)(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error);
    // Lets a joint free its bodies until `enable`.
    HaylenResult (*disable)(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error);
    // Returns how late the solver takes a joint in each pass.
    HaylenResult (*getPriority)(void* self, HaylenHandle world, HaylenHandle joint, int32_t* result, HaylenError* error);
    // Changes how late the solver takes a joint in each pass.
    HaylenResult (*setPriority)(void* self, HaylenHandle world, HaylenHandle joint, int32_t priority, HaylenError* error);
    // Returns the force and the torque that a joint held its bodies with in the last step.
    HaylenResult (*getLoad)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics3DSimulation3DLoad* result, HaylenError* error);
    // Returns what breaks a joint.
    HaylenResult (*getBreakLimits)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics3DJoints3DBreakLimits* result, HaylenError* error);
    // Changes what breaks a joint.
    HaylenResult (*setBreakLimits)(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics3DJoints3DBreakLimits* limits, HaylenError* error);
    // Returns a number of a joint, such as the angle of a hinge.
    HaylenResult (*getValue)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, float* result, HaylenError* error);
    // Changes the friction or a half angle of the cone of a joint. The other numbers only read.
    HaylenResult (*setValue)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, float value, HaylenError* error);
    // Changes both limits of a joint.
    HaylenResult (*setLimits)(void* self, HaylenHandle world, HaylenHandle joint, float lower, float upper, HaylenError* error);
    // Returns the spring that softens the limits of a joint.
    HaylenResult (*getLimitSpring)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics3DSimulation3DSpring* result, HaylenError* error);
    // Changes the spring that softens the limits of a joint.
    HaylenResult (*setLimitSpring)(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics3DSimulation3DSpring* spring, HaylenError* error);
    // Returns a motor of a joint.
    HaylenResult (*getMotor)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t slot, HaylenPhysics3DSimulation3DMotor* result, HaylenError* error);
    // Changes a motor of a joint, such as the hinge of a door that opens by itself.
    HaylenResult (*setMotor)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t slot, const HaylenPhysics3DSimulation3DMotor* motor, HaylenError* error);
    // Returns the rotation that the motors of position of a swing twist or a six degrees joint drive toward.
    HaylenResult (*getTargetRotation)(void* self, HaylenHandle world, HaylenHandle joint, HaylenQuat* result, HaylenError* error);
    // Changes the rotation that the motors of position of a swing twist or a six degrees joint drive toward, such as the pose of a limb.
    HaylenResult (*setTargetRotation)(void* self, HaylenHandle world, HaylenHandle joint, HaylenQuat rotation, HaylenError* error);
    // Returns the angular velocity that the motors of a swing twist joint drive at.
    HaylenResult (*getTargetAngularVelocity)(void* self, HaylenHandle world, HaylenHandle joint, HaylenVec3* result, HaylenError* error);
    // Changes the angular velocity that the motors of a swing twist joint drive at.
    HaylenResult (*setTargetAngularVelocity)(void* self, HaylenHandle world, HaylenHandle joint, HaylenVec3 velocity, HaylenError* error);
    // Returns how a six degrees joint holds an axis.
    HaylenResult (*getAxis)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t axis, HaylenPhysics3DSimulation3DAxisSettings* result, HaylenError* error);
    // Changes how a six degrees joint holds an axis.
    HaylenResult (*setAxis)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t axis, const HaylenPhysics3DSimulation3DAxisSettings* settings, HaylenError* error);
    // Returns a joint as an object of the registered type `Joint3D`, which `haylen.core.Types` reads and writes and which reaches a script as a [`Joint3D`](../lua-api/physics3d.md#joint3d). The object is valid until the next call of this function. A script receives the joint once it holds its world, which `physics3d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenHandle joint, HaylenInstance* result, HaylenError* error);
    // Returns the joint that a script or another plugin hands over as an object of the registered type `Joint3D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenPhysics3DJoints3DJointOfWorld* result, HaylenError* error);
} HaylenPhysics3DJoints3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DRagdolls3DTable`.
static const char HAYLEN_PHYSICS3D_RAGDOLLS3D_SERVICE[] = "haylen.physics3d.Ragdolls3D";

// The ragdolls of the 3D worlds, a dynamic body for each bone of a skeleton that has a part, which plugins add, pose and drive, whoever made them: a plugin, a script or C++. A ragdoll is known by its world and the body of its root part, the one part without an ancestor. Its bodies and its joints are those of `Bodies3D` and `Joints3D`. One that was removed fails with `stale`.
typedef struct HaylenPhysics3DRagdolls3DTable {
    // Returns the options that a ragdoll of a script has by default, without a skeleton. The list of its parts holds one part with its defaults, without a bone and a shape, which a plugin copies for each one that it needs.
    void (*getDefaultOptions)(void* self, HaylenPhysics3DRagdolls3DOptions* result);
    // Adds a ragdoll to a world, limp and in the rest pose of its skeleton. The errors of its values are those of the ragdolls of scripts, such as a part on a bone that the skeleton lacks.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DRagdolls3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Takes the bodies and the joints of a ragdoll out of the world, also of one that a script added.
    HaylenResult (*remove)(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenError* error);
    // Writes every ragdoll of a world into the sink, whoever made it, in the order they were made.
    HaylenResult (*listRagdolls)(void* self, HaylenHandle world, HaylenSink ragdolls, HaylenError* error);
    // Returns the ragdoll that a body is a part of, such as the body of the arm that a ray hit.
    HaylenResult (*findOfBody)(void* self, HaylenHandle world, HaylenHandle body, HaylenHandle* result, HaylenError* error);
    // Returns how many parts a ragdoll has.
    HaylenResult (*getPartCount)(void* self, HaylenHandle world, HaylenHandle ragdoll, uint64_t* result, HaylenError* error);
    // Returns a part of a ragdoll.
    HaylenResult (*getPart)(void* self, HaylenHandle world, HaylenHandle ragdoll, uint64_t index, HaylenPhysics3DRagdolls3DPartState* result, HaylenError* error);
    // Writes the bones of the skeleton of a ragdoll into the sink in the order of their indices, which is the order of the floats of a pose.
    HaylenResult (*getBones)(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenSink bones, HaylenError* error);
    // Places every part of a ragdoll at a pose, at rest, such as when it starts from the pose of an animation.
    HaylenResult (*setPose)(void* self, HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const HaylenPhysics3DBodyTransform3D* placement, HaylenError* error);
    // Moves every part of a kinematic ragdoll to a pose by the end of the seconds, so an animated character pushes what it touches and falls on from its motion once the ragdoll turns dynamic. A ragdoll that is not kinematic fails with `invalid`.
    HaylenResult (*moveToPose)(void* self, HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const HaylenPhysics3DBodyTransform3D* placement, float seconds, HaylenError* error);
    // Gives the motors of a ragdoll the rotations of a pose, which they drive toward by its strength.
    HaylenResult (*driveToPose)(void* self, HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, HaylenError* error);
    // Writes the pose that the bodies of a ragdoll stand in into a pose, so an animation blends from the fallen ragdoll. The bones without a part keep the local transforms that the pose came with.
    HaylenResult (*readPose)(void* self, HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, HaylenPhysics3DBodyTransform3D* result, HaylenError* error);
    // Tells whether a ragdoll follows `moveToPose` as kinematic bodies.
    HaylenResult (*isKinematic)(void* self, HaylenHandle world, HaylenHandle ragdoll, bool* result, HaylenError* error);
    // Turns the bodies of a ragdoll kinematic, so it follows `moveToPose` or the animator that it joined.
    HaylenResult (*makeKinematic)(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenError* error);
    // Turns the bodies of a ragdoll dynamic, so it falls and follows its motors, as it does when it was made.
    HaylenResult (*makeDynamic)(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenError* error);
    // Returns how hard the motors of a ragdoll follow their pose.
    HaylenResult (*getMotorStrength)(void* self, HaylenHandle world, HaylenHandle ragdoll, float* result, HaylenError* error);
    // Changes how hard the motors of a ragdoll follow their pose, so raising it over time blends a limp ragdoll into an animated stance.
    HaylenResult (*setMotorStrength)(void* self, HaylenHandle world, HaylenHandle ragdoll, float strength, HaylenError* error);
    // Joins a ragdoll to the animator of a node with the same skeleton, as a skeleton modifier of the animator, which `haylen.animation3d.Animators3D` fades and removes by its name. A kinematic ragdoll then follows the animation, and a dynamic one takes the animation as the pose of its motors while the animator shows where its bodies are. A ragdoll of another skeleton and a name that a modifier holds already fail with `invalid`.
    HaylenResult (*joinAnimator)(void* self, HaylenHandle world, HaylenHandle ragdoll, uint64_t tree, uint64_t node, HaylenString name, float weight, HaylenError* error);
    // Returns a ragdoll as an object of the registered type `Ragdoll3D`, whose every property `haylen.core.Types` reads and writes and which reaches a script as a [`Ragdoll3D`](../lua-api/physics3d.md#ragdoll3d). The object is valid while the ragdoll lives. A script receives the ragdoll once it holds its world, which `physics3d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenInstance* result, HaylenError* error);
    // Returns the ragdoll that a script or another plugin hands over as an object of the registered type `Ragdoll3D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenPhysics3DRagdolls3DRagdollOfWorld* result, HaylenError* error);
} HaylenPhysics3DRagdolls3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DShapes3DTable`.
static const char HAYLEN_PHYSICS3D_SHAPES3D_SERVICE[] = "haylen.physics3d.Shapes3D";

// The collision shapes that plugins make for the shape casts and overlaps of `Worlds3D`, as handles. The selected backend of `Backends3D` builds them, so they suit the worlds that the plugin makes. A shape never changes.
typedef struct HaylenPhysics3DShapes3DTable {
    // Makes a shape. The errors of its values are those of the shapes of scripts, such as a hull of points on one plane.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenPhysics3DBackend3DShapeSettings* options, HaylenHandle* result, HaylenError* error);
    // Lends a shape as the object that tells its bounds, its mass and its triangles and that the child of a compound takes.
    HaylenResult (*lend)(void* self, HaylenHandle shape, HaylenObject* result, HaylenError* error);
    // Lets go of a shape, which the compounds that hold it keep.
    HaylenResult (*release)(void* self, HaylenHandle shape, HaylenError* error);
} HaylenPhysics3DShapes3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DSoundOcclusions3DTable`.
static const char HAYLEN_PHYSICS3D_SOUND_OCCLUSIONS3D_SERVICE[] = "haylen.physics3d.SoundOcclusions3D";

// The occlusions of sounds that plugins add to the 3D worlds, which muffle the voices of the mixer that bodies hide from the listener, such as a sound behind a wall. After every step an occlusion casts five rays from the listener to each voice that it follows, and the share of them that hit a body sets the occlusion of the voice. An occlusion that was removed, or whose owner or world ended, fails with `stale`.
typedef struct HaylenPhysics3DSoundOcclusions3DTable {
    // Returns the options that an occlusion has by default in a script, which a plugin changes before `add`.
    void (*getDefaultOptions)(void* self, HaylenPhysics3DSoundOcclusions3DOptions* result);
    // Adds an occlusion to a world, which follows no voice yet. It fails with `unsupported` in an app without the plugin of audio.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DSoundOcclusions3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Changes every option of an occlusion.
    HaylenResult (*configure)(void* self, HaylenHandle occlusion, const HaylenPhysics3DSoundOcclusions3DOptions* options, HaylenError* error);
    // Follows a voice that plays in the world of a 3D scene, until it ends. Following a voice twice does nothing.
    HaylenResult (*addVoice)(void* self, HaylenHandle occlusion, HaylenHandle voice, HaylenError* error);
    // Stops following a voice, which hears no obstacle again. A voice that the occlusion does not follow changes nothing.
    HaylenResult (*removeVoice)(void* self, HaylenHandle occlusion, HaylenHandle voice, HaylenError* error);
    // Returns the share of the rays to a voice that hit a body, smoothed, which is 0 for a voice that the occlusion does not follow.
    HaylenResult (*getBlocked)(void* self, HaylenHandle occlusion, HaylenHandle voice, float* result, HaylenError* error);
    // Removes an occlusion, whose voices hear no obstacle again.
    HaylenResult (*remove)(void* self, HaylenHandle occlusion, HaylenError* error);
} HaylenPhysics3DSoundOcclusions3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DVehicles3DTable`.
static const char HAYLEN_PHYSICS3D_VEHICLES3D_SERVICE[] = "haylen.physics3d.Vehicles3D";

// The vehicles of the 3D worlds, cars and motorcycles on wheels and tanks on tracks, which plugins add and drive, whoever made them: a plugin, a script, C++ or the component `vehicle3d` of a node. A vehicle is known by its world and the body of its chassis, which `Bodies3D` moves and `findNode` of `Bodies3D` leads to the node of. One that was removed fails with `stale`. A function that the kind of a vehicle lacks fails with `invalid`.
typedef struct HaylenPhysics3DVehicles3DTable {
    // Returns the options that a vehicle on wheels of a script has by default, without a shape. Its lists hold one wheel, one differential and one anti-roll bar with their defaults, which a plugin copies for each one that it needs, and `lean` holds the defaults of a motorcycle.
    void (*getDefaultWheeledOptions)(void* self, HaylenPhysics3DVehicles3DWheeledOptions* result);
    // Returns the options that a vehicle on tracks of a script has by default, without a shape. The list of its wheels holds one wheel with its defaults, which a plugin copies for each one that it needs, and its tracks name no wheels.
    void (*getDefaultTrackedOptions)(void* self, HaylenPhysics3DVehicles3DTrackedOptions* result);
    // Adds a vehicle on wheels to a world. The errors of its values are those of the vehicles of scripts, such as differentials whose shares of the engine do not add up to 1.
    HaylenResult (*addWheeled)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DVehicles3DWheeledOptions* options, HaylenHandle* result, HaylenError* error);
    // Adds a vehicle on tracks to a world. The errors of its values are those of the vehicles of scripts, such as a wheel without a track.
    HaylenResult (*addTracked)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DVehicles3DTrackedOptions* options, HaylenHandle* result, HaylenError* error);
    // Takes a vehicle and its chassis out of the world, also one that a script added. The vehicle of a node fails with `invalid`, since it goes with its component, which `haylen.nodes.Trees` removes.
    HaylenResult (*remove)(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenError* error);
    // Writes every vehicle of a world into the sink, whoever made it: those on wheels first, and those of each kind in the order they were made.
    HaylenResult (*listVehicles)(void* self, HaylenHandle world, HaylenSink vehicles, HaylenError* error);
    // Returns the vehicle that the component `vehicle3d` of a node built. The component builds it at the next frame after it was added, and builds another one, with another chassis, when a property of it or of a wheel changes.
    HaylenResult (*findOfNode)(void* self, uint64_t tree, uint64_t node, HaylenPhysics3DVehicles3DVehicleOfWorld* result, HaylenError* error);
    // Tells what a vehicle rides on.
    HaylenResult (*getKind)(void* self, HaylenHandle world, HaylenHandle vehicle, uint32_t* result, HaylenError* error);
    // Returns what the driver of a vehicle does, where the fields of the other kind of vehicle hold their defaults.
    HaylenResult (*getInput)(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenPhysics3DVehicles3DInput* result, HaylenError* error);
    // Drives a vehicle until the next input. The vehicle of a node keeps the input when it builds again.
    HaylenResult (*setInput)(void* self, HaylenHandle world, HaylenHandle vehicle, const HaylenPhysics3DVehicles3DInput* input, HaylenError* error);
    // Returns the steering that the wheels of a vehicle follow now, which eases toward the steering of its input within the lock of its speed.
    HaylenResult (*getSteering)(void* self, HaylenHandle world, HaylenHandle vehicle, float* result, HaylenError* error);
    // Returns the turns of the engine of a vehicle each minute.
    HaylenResult (*getEngineRPM)(void* self, HaylenHandle world, HaylenHandle vehicle, float* result, HaylenError* error);
    // Returns the gear of a vehicle.
    HaylenResult (*getGear)(void* self, HaylenHandle world, HaylenHandle vehicle, int32_t* result, HaylenError* error);
    // Shifts a manual gearbox. A gear that the vehicle does not have fails with `invalid`.
    HaylenResult (*setGear)(void* self, HaylenHandle world, HaylenHandle vehicle, int32_t gear, HaylenError* error);
    // Returns how many wheels a vehicle has.
    HaylenResult (*getWheelCount)(void* self, HaylenHandle world, HaylenHandle vehicle, uint64_t* result, HaylenError* error);
    // Returns where a wheel of a vehicle stands and what it touches, such as for its smoke, its tracks in the snow or its model.
    HaylenResult (*getWheel)(void* self, HaylenHandle world, HaylenHandle vehicle, uint64_t index, HaylenPhysics3DWheeledVehicleMotion3DWheelState* result, HaylenError* error);
    // Returns a vehicle as an object of the registered type `WheeledVehicle3D` or `TrackedVehicle3D`, whose every property `haylen.core.Types` reads and writes and which reaches a script as a [`WheeledVehicle3D`](../lua-api/physics3d.md#wheeledvehicle3d) or a [`TrackedVehicle3D`](../lua-api/physics3d.md#trackedvehicle3d). The object is valid while the vehicle lives. A script receives the vehicle once it holds its world, which `physics3d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenInstance* result, HaylenError* error);
    // Returns the vehicle that a script or another plugin hands over as an object of the registered type `WheeledVehicle3D` or `TrackedVehicle3D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenPhysics3DVehicles3DVehicleOfWorld* result, HaylenError* error);
} HaylenPhysics3DVehicles3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics3DWorlds3DTable`.
static const char HAYLEN_PHYSICS3D_WORLDS3D_SERVICE[] = "haylen.physics3d.Worlds3D";

// The 3D physics worlds that the plugin made for the worlds of nodes, as handles, with their gravity, the rays and shapes that ask what they hold, the events of their steps and the step hooks that plugins add to them. A step hook and a listener of `listen` run inside a step, where they may call every function of this service, of `Bodies3D`, of `Joints3D`, of `Characters3D`, of `Vehicles3D` and of `Ragdolls3D` on the world. While the backend itself advances the bodies, such as in a contact filter, those calls fail with `invalid`.
typedef struct HaylenPhysics3DWorlds3DTable {
    // Writes the worlds that live into the sink.
    void (*listWorlds)(void* self, HaylenSink worlds);
    // Returns the physics world of the world of nodes that holds a tree of 3D nodes, which the plugin makes with the settings of `physics3d` of `haylen.json` the first time something asks for it. The world ends with its world of nodes.
    HaylenResult (*getOfTree)(void* self, uint64_t tree, HaylenHandle* result, HaylenError* error);
    // Returns the gravity of a world.
    HaylenResult (*getGravity)(void* self, HaylenHandle world, HaylenVec3* result, HaylenError* error);
    // Changes the gravity of a world, which wakes its bodies.
    HaylenResult (*setGravity)(void* self, HaylenHandle world, HaylenVec3 gravity, HaylenError* error);
    // Moves a world by one step, with its step hooks and the listeners of its events. No world moves by itself, so whoever runs the simulation steps it, such as a network model that plays steps again after a restore. A world that the scripts of the app step moves by both.
    HaylenResult (*step)(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error);
    // Returns the closest hit of a ray.
    HaylenResult (*raycast)(void* self, HaylenHandle world, const HaylenPhysics3DSimulation3DRay* ray, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DWorlds3DHit* result, HaylenError* error);
    // Returns any hit of a ray, which stops at the first one that it finds and suits a line of sight.
    HaylenResult (*raycastAny)(void* self, HaylenHandle world, const HaylenPhysics3DSimulation3DRay* ray, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DWorlds3DHit* result, HaylenError* error);
    // Writes every hit of a ray into the sink, sorted from the start of the ray.
    HaylenResult (*raycastAll)(void* self, HaylenHandle world, const HaylenPhysics3DSimulation3DRay* ray, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Casts many rays in one call on the workers of the engine and writes the closest hit of each one, so thousands of rays cost a fraction of separate calls. The views hold floats of 32 bits, as the batches of rays of scripts do. It takes at most 1048576 rays.
    HaylenResult (*raycastBatch)(void* self, HaylenHandle world, varn_dataview* rays, const HaylenPhysics3DSimulation3DQueryFilter* filter, varn_dataview* hits, varn_dataview* bodies, HaylenError* error);
    // Returns the closest hit of a shape that moves from where it starts. A shape that overlaps a body where it starts hits it at the distance 0, and a shape that does not move hits nothing.
    HaylenResult (*castShape)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* start, HaylenVec3 motion, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DWorlds3DHit* result, HaylenError* error);
    // Returns any hit of a shape that moves, which stops at the first one that it finds.
    HaylenResult (*castShapeAny)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* start, HaylenVec3 motion, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DWorlds3DHit* result, HaylenError* error);
    // Writes every hit of a shape that moves into the sink, sorted from its start.
    HaylenResult (*castShapeAll)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* start, HaylenVec3 motion, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Writes where a shape that stands still overlaps the parts of bodies into the sink, with how deep it reaches and the way out.
    HaylenResult (*collideShape)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* transform, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Writes the bodies that a shape overlaps where it stands into the sink, each once.
    HaylenResult (*overlapShape)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* transform, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies that hold a point into the sink, each once.
    HaylenResult (*queryPoint)(void* self, HaylenHandle world, HaylenVec3 point, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies that overlap a sphere into the sink, each once.
    HaylenResult (*querySphere)(void* self, HaylenHandle world, HaylenVec3 center, float radius, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies whose bounds overlap a box into the sink, each once, which costs the least and may find a body whose shape stays outside.
    HaylenResult (*queryBox)(void* self, HaylenHandle world, HaylenBox3D box, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Calls a function at the end of every step of a world that had events, with all of them in one list, until the owner ends or the world does. The bodies report the events that their switches ask for, such as `contactEvents` of `body3d`.
    HaylenResult (*listen)(void* self, HaylenHandle world, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Adds a hook that runs at a phase of every step of a world until it is removed, its owner ends or the world ends.
    HaylenResult (*addStepHook)(void* self, HaylenHandle world, uint32_t phase, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a hook.
    HaylenResult (*removeStepHook)(void* self, HaylenHandle hook, HaylenError* error);
    // Makes the part that saves the state of a world, every body with its contacts, joints and helpers, exact to the bit, for `haylen.core.Snapshots` or a store of `haylen.core.SnapshotStores`. The part stays until its owner ends, so add it to the snapshots under the same owner.
    HaylenResult (*makeSnapshotPart)(void* self, HaylenHandle world, HaylenOwner owner, HaylenObject* result, HaylenError* error);
    // Adds a filter that takes part in the contacts of a world until it is removed, its owner ends or the world ends, such as the one of a wall that bodies pass from one side. The world asks its filters on the threads of its step, many at once and in the order they were added, after the rules of its groups. Two bodies touch only when every filter takes them, and each filter receives the material that the one before it left. The world asks again in each step in which the bounds of two bodies overlap, and bodies that sleep are not asked. The kind of the contact is `contactBegin` for one that begins and for one that continues alike. A filter calls nothing of the physics and answers by the bodies of the contact and by data of its own that stays the same during a step, so a step gives the same result however many threads run it and on every machine of a match.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The physics of the app take no contact filter of a plugin."
    HaylenResult (*addContactFilter)(void* self, HaylenHandle world, HaylenObject filter, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a contact filter, which the world never asks again. It fails with `invalid` while the bodies of the world move.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The physics of the app take no contact filter of a plugin."
    HaylenResult (*removeContactFilter)(void* self, HaylenHandle filter, HaylenError* error);
} HaylenPhysics3DWorlds3DTable;

#ifdef __cplusplus
}
#endif
