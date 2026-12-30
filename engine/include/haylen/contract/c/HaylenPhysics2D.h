// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `5f2e300d0efadb8831dfe4c0d18b11bbe9fb28c355ebb9c70e9fee418bd32c26`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenDebug.h"

#ifdef __cplusplus
extern "C" {
#endif

// The 2D physics of the engine, which the built-in plugin `haylen.physics2d` provides: the backends that simulate the worlds of an app, which plugins add and the app chooses by name, the simulation of one world with its bodies, joints and parts as handles, the worlds of the app with their bodies, joints and characters, the shapes of bodies as handles, and the step hooks and helpers that plugins add to the worlds.

// A piece of a saved state.
typedef struct HaylenPhysics2DStatePiece2D {
    HaylenStruct header;
    HaylenBytes data;
} HaylenPhysics2DStatePiece2D;

// The id of the type of `HaylenPhysics2DStatePiece2D`, the hash of `haylen.physics2d.StatePiece2D`.
static const uint64_t HAYLEN_PHYSICS2D_STATE_PIECE2D_TYPE = 0xD772541904F794EAULL;

// What a backend of 2D physics offers besides the bodies, their steps and their events, which every backend simulates. An app that asks for a capability that its backend does not name gets the error `unsupported`.
typedef struct HaylenPhysics2DPhysicsCapabilities2D {
    HaylenStruct header;
    bool joints;
    bool rayQueries;
    bool shapeQueries;
    bool contacts;
    bool contactFilter;
    bool shapeParts;
    bool characters;
    bool snapshots;
    bool oneWayPlatforms;
    bool motionLocks;
    bool massSettings;
    bool mutableCompounds;
    bool debugDrawing;
} HaylenPhysics2DPhysicsCapabilities2D;

// The id of the type of `HaylenPhysics2DPhysicsCapabilities2D`, the hash of `haylen.physics2d.PhysicsCapabilities2D`.
static const uint64_t HAYLEN_PHYSICS2D_PHYSICS_CAPABILITIES2D_TYPE = 0xBC126FAB5A25768EULL;

// A point where two bodies touch.
typedef struct HaylenPhysics2DContactFilter2DContactPoint {
    HaylenStruct header;
    HaylenVec2 point;
    float separation;
    float normalImpulse;
    float tangentImpulse;
} HaylenPhysics2DContactFilter2DContactPoint;

// The id of the type of `HaylenPhysics2DContactFilter2DContactPoint`, the hash of `haylen.physics2d.ContactFilter2D.ContactPoint`.
static const uint64_t HAYLEN_PHYSICS2D_CONTACT_FILTER2D_CONTACT_POINT_TYPE = 0x4559BDBD4F9D5429ULL;

// A contact of two bodies, whose handles are 0 for a part that is gone. An event of a sensor names the sensor first and the visitor second, without points, and an event of one body names it first.
typedef struct HaylenPhysics2DContactFilter2DContact {
    HaylenStruct header;
    HaylenHandle first;
    HaylenHandle second;
    bool hasFirstChild;
    uint32_t firstChild;
    bool hasSecondChild;
    uint32_t secondChild;
    HaylenVec2 normal;
    float speed;
    const HaylenPhysics2DContactFilter2DContactPoint* points;
    size_t pointsCount;
} HaylenPhysics2DContactFilter2DContact;

// The id of the type of `HaylenPhysics2DContactFilter2DContact`, the hash of `haylen.physics2d.ContactFilter2D.Contact`.
static const uint64_t HAYLEN_PHYSICS2D_CONTACT_FILTER2D_CONTACT_TYPE = 0x217D8FABC2465F1DULL;

// The friction and restitution of one contact, which start as the bodies combine their own.
typedef struct HaylenPhysics2DContactFilter2DContactMaterial {
    HaylenStruct header;
    float friction;
    float restitution;
} HaylenPhysics2DContactFilter2DContactMaterial;

// The id of the type of `HaylenPhysics2DContactFilter2DContactMaterial`, the hash of `haylen.physics2d.ContactFilter2D.ContactMaterial`.
static const uint64_t HAYLEN_PHYSICS2D_CONTACT_FILTER2D_CONTACT_MATERIAL_TYPE = 0xB58C84B019487A48ULL;

// What a character stands on.
enum HaylenPhysics2DCharacterMotion2DGroundState { HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_GROUND_STATE_ON_GROUND = 0, HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_GROUND_STATE_ON_STEEP_GROUND = 1, HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_GROUND_STATE_IN_AIR = 2 };

// Whether a new shape needs room.
enum HaylenPhysics2DCharacterMotion2DFit { HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_FIT_CHECKED = 0, HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_FIT_FORCED = 1 };

// Where the character stands after a move or a teleport, and what it touches.
typedef struct HaylenPhysics2DCharacterMotion2DState {
    HaylenStruct header;
    HaylenVec2 position;
    bool grounded;
    bool onWall;
    bool onCeiling;
} HaylenPhysics2DCharacterMotion2DState;

// The id of the type of `HaylenPhysics2DCharacterMotion2DState`, the hash of `haylen.physics2d.CharacterMotion2D.State`.
static const uint64_t HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_STATE_TYPE = 0x5B45886DC1053B7FULL;

// The ground under the feet.
typedef struct HaylenPhysics2DCharacterMotion2DGround {
    HaylenStruct header;
    uint32_t state;
    HaylenVec2 position;
    HaylenVec2 normal;
    HaylenVec2 velocity;
    HaylenHandle body;
} HaylenPhysics2DCharacterMotion2DGround;

// The id of the type of `HaylenPhysics2DCharacterMotion2DGround`, the hash of `haylen.physics2d.CharacterMotion2D.Ground`.
static const uint64_t HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_GROUND_TYPE = 0x34223BF5EE93B905ULL;

// The settings of a character that change while it lives.
typedef struct HaylenPhysics2DCharacterMotion2DOptions {
    HaylenStruct header;
    float maxSlopeAngle;
    float floorDistance;
} HaylenPhysics2DCharacterMotion2DOptions;

// The id of the type of `HaylenPhysics2DCharacterMotion2DOptions`, the hash of `haylen.physics2d.CharacterMotion2D.Options`.
static const uint64_t HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_OPTIONS_TYPE = 0x9AECCF8F0D92CCE4ULL;

// How a body moves.
enum HaylenPhysics2DSimulation2DBodyType { HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TYPE_STATIC = 0, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TYPE_KINEMATIC = 1, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TYPE_DYNAMIC = 2 };

// A number of a body, which the world reads and sets.
enum HaylenPhysics2DSimulation2DBodyValue { HAYLEN_PHYSICS2D_SIMULATION2D_BODY_VALUE_ANGULAR_VELOCITY = 0, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_VALUE_LINEAR_DAMPING = 1, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_VALUE_ANGULAR_DAMPING = 2, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_VALUE_GRAVITY_SCALE = 3, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_VALUE_CONTINUOUS_THRESHOLD = 4, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_VALUE_SLEEP_VELOCITY = 5 };

// A vector of a body, of which the world sets only the linear velocity.
enum HaylenPhysics2DSimulation2DBodyVector { HAYLEN_PHYSICS2D_SIMULATION2D_BODY_VECTOR_LINEAR_VELOCITY = 0, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_VECTOR_WORLD_CENTER = 1 };

// A switch of a body.
enum HaylenPhysics2DSimulation2DBodyFlag { HAYLEN_PHYSICS2D_SIMULATION2D_BODY_FLAG_BULLET = 0, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_FLAG_AWAKE = 1, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_FLAG_SLEEP_ENABLED = 2, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_FLAG_ENABLED = 3 };

// A push that lasts the next step, or one that changes the velocity at once.
enum HaylenPhysics2DSimulation2DPushKind { HAYLEN_PHYSICS2D_SIMULATION2D_PUSH_KIND_FORCE = 0, HAYLEN_PHYSICS2D_SIMULATION2D_PUSH_KIND_IMPULSE = 1 };

// What a joint keeps between its bodies.
enum HaylenPhysics2DSimulation2DJointType { HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_FIXED = 0, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_DISTANCE = 1, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_HINGE = 2, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_SLIDER = 3, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_WHEEL = 4, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_TARGET = 5, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_MOTOR = 6, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_FILTER = 7 };

// What the motor of a joint drives.
enum HaylenPhysics2DSimulation2DMotorState { HAYLEN_PHYSICS2D_SIMULATION2D_MOTOR_STATE_OFF = 0, HAYLEN_PHYSICS2D_SIMULATION2D_MOTOR_STATE_VELOCITY = 1, HAYLEN_PHYSICS2D_SIMULATION2D_MOTOR_STATE_POSITION = 2 };

// A number of a joint in world units, which the world checked the joint to have. The world sets only the break limits, the rest length and the angular offset.
enum HaylenPhysics2DSimulation2DJointValue { HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_LINEAR_SEPARATION = 0, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_ANGULAR_SEPARATION = 1, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_BREAK_FORCE = 2, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_BREAK_TORQUE = 3, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_ANGLE = 4, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_POSITION = 5, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_LENGTH = 6, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_LOWER = 7, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_UPPER = 8, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_REST_LENGTH = 9, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_MOTOR_FORCE = 10, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_MOTOR_TORQUE = 11, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_ANGULAR_OFFSET = 12, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VALUE_FRICTION = 13 };

// A point or a vector of a joint in world units. The world sets only the target of a target joint and the linear offset of a motor joint.
enum HaylenPhysics2DSimulation2DJointVector { HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VECTOR_POINT = 0, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VECTOR_SECOND_POINT = 1, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VECTOR_TARGET = 2, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_VECTOR_LINEAR_OFFSET = 3 };

// A kind of the events of the last step.
enum HaylenPhysics2DSimulation2DEvent { HAYLEN_PHYSICS2D_SIMULATION2D_EVENT_CONTACT_BEGIN = 0, HAYLEN_PHYSICS2D_SIMULATION2D_EVENT_CONTACT_PERSIST = 1, HAYLEN_PHYSICS2D_SIMULATION2D_EVENT_CONTACT_END = 2, HAYLEN_PHYSICS2D_SIMULATION2D_EVENT_CONTACT_HIT = 3, HAYLEN_PHYSICS2D_SIMULATION2D_EVENT_SENSOR_BEGIN = 4, HAYLEN_PHYSICS2D_SIMULATION2D_EVENT_SENSOR_END = 5, HAYLEN_PHYSICS2D_SIMULATION2D_EVENT_BODY_WAKE = 6, HAYLEN_PHYSICS2D_SIMULATION2D_EVENT_BODY_SLEEP = 7 };

// Which hit of a cast to return.
enum HaylenPhysics2DSimulation2DCollect { HAYLEN_PHYSICS2D_SIMULATION2D_COLLECT_CLOSEST = 0, HAYLEN_PHYSICS2D_SIMULATION2D_COLLECT_ANY = 1 };

// Whether the points of a part are in the space of its body or in the world.
enum HaylenPhysics2DSimulation2DSpace { HAYLEN_PHYSICS2D_SIMULATION2D_SPACE_BODY = 0, HAYLEN_PHYSICS2D_SIMULATION2D_SPACE_WORLD = 1 };

// The kind of one piece of the shape of a body.
enum HaylenPhysics2DSimulation2DPartKind { HAYLEN_PHYSICS2D_SIMULATION2D_PART_KIND_CIRCLE = 0, HAYLEN_PHYSICS2D_SIMULATION2D_PART_KIND_CAPSULE = 1, HAYLEN_PHYSICS2D_SIMULATION2D_PART_KIND_SEGMENT = 2, HAYLEN_PHYSICS2D_SIMULATION2D_PART_KIND_POLYGON = 3, HAYLEN_PHYSICS2D_SIMULATION2D_PART_KIND_CHAIN_SEGMENT = 4 };

// A soft spring.
typedef struct HaylenPhysics2DSimulation2DSpring {
    HaylenStruct header;
    float frequency;
    float damping;
} HaylenPhysics2DSimulation2DSpring;

// The id of the type of `HaylenPhysics2DSimulation2DSpring`, the hash of `haylen.physics2d.Simulation2D.Spring`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_SPRING_TYPE = 0x6499792EE4E07803ULL;

// The settings of a world, in world units, where a negative speed keeps the speed that the backend chooses.
typedef struct HaylenPhysics2DSimulation2DSettings {
    HaylenStruct header;
    HaylenVec2 gravity;
    float pixelsPerMeter;
    int32_t subSteps;
    int32_t threads;
    bool continuous;
    bool sleepEnabled;
    bool interpolate;
    HaylenPhysics2DSimulation2DSpring contactSpring;
    float contactPushSpeed;
    float maxLinearSpeed;
    float restitutionThreshold;
    float hitThreshold;
} HaylenPhysics2DSimulation2DSettings;

// The id of the type of `HaylenPhysics2DSimulation2DSettings`, the hash of `haylen.physics2d.Simulation2D.Settings`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_SETTINGS_TYPE = 0x45972F8AA9E364E3ULL;

// What a world holds and how long its last step took.
typedef struct HaylenPhysics2DSimulation2DStats {
    HaylenStruct header;
    int32_t bodies;
    int32_t activeBodies;
    int32_t shapes;
    int32_t contacts;
    int32_t joints;
    int32_t islands;
    float stepTime;
    float collideTime;
    float solveTime;
    float continuousTime;
    float sleepTime;
    float hookTime;
} HaylenPhysics2DSimulation2DStats;

// The id of the type of `HaylenPhysics2DSimulation2DStats`, the hash of `haylen.physics2d.Simulation2D.Stats`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_STATS_TYPE = 0x19BAD962587DAE8DULL;

// Where a body stands.
typedef struct HaylenPhysics2DSimulation2DBodyTransform {
    HaylenStruct header;
    HaylenVec2 position;
    float rotation;
} HaylenPhysics2DSimulation2DBodyTransform;

// The id of the type of `HaylenPhysics2DSimulation2DBodyTransform`, the hash of `haylen.physics2d.Simulation2D.BodyTransform`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE = 0xC87514E5DEA68FB2ULL;

// The events that a body reports after each step.
typedef struct HaylenPhysics2DSimulation2DEvents {
    HaylenStruct header;
    bool contact;
    bool persist;
    bool hit;
    bool sensor;
    bool sleep;
} HaylenPhysics2DSimulation2DEvents;

// The id of the type of `HaylenPhysics2DSimulation2DEvents`, the hash of `haylen.physics2d.Simulation2D.Events`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_EVENTS_TYPE = 0xB1CB2E741E0DF523ULL;

// The motions that a body never makes.
typedef struct HaylenPhysics2DSimulation2DMotionLocks {
    HaylenStruct header;
    bool x;
    bool y;
    bool rotation;
} HaylenPhysics2DSimulation2DMotionLocks;

// The id of the type of `HaylenPhysics2DSimulation2DMotionLocks`, the hash of `haylen.physics2d.Simulation2D.MotionLocks`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_MOTION_LOCKS_TYPE = 0x00E983422857DF78ULL;

// The mass of a body.
typedef struct HaylenPhysics2DSimulation2DMassData {
    HaylenStruct header;
    float mass;
    HaylenVec2 centerOfMass;
    float inertia;
} HaylenPhysics2DSimulation2DMassData;

// The id of the type of `HaylenPhysics2DSimulation2DMassData`, the hash of `haylen.physics2d.Simulation2D.MassData`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_MASS_DATA_TYPE = 0x50D4CA943DFBE80EULL;

// The material of the parts of a body.
typedef struct HaylenPhysics2DSimulation2DMaterial {
    HaylenStruct header;
    float density;
    float friction;
    float restitution;
    float rollingResistance;
    float tangentSpeed;
    HaylenVec2 oneWay;
} HaylenPhysics2DSimulation2DMaterial;

// The id of the type of `HaylenPhysics2DSimulation2DMaterial`, the hash of `haylen.physics2d.Simulation2D.Material`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_MATERIAL_TYPE = 0x1BD1BCE58D2886CBULL;

// Which parts touch each other.
typedef struct HaylenPhysics2DSimulation2DFilter {
    HaylenStruct header;
    uint32_t category;
    uint32_t mask;
    int32_t group;
} HaylenPhysics2DSimulation2DFilter;

// The id of the type of `HaylenPhysics2DSimulation2DFilter`, the hash of `haylen.physics2d.Simulation2D.Filter`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_FILTER_TYPE = 0x7E8580438209F950ULL;

// A new body, whose chain carries the structs that a backend of a plugin reads while it makes the body, such as the material of a solver of its own, which a backend that does not know a struct marked as required refuses with `unsupported`.
typedef struct HaylenPhysics2DSimulation2DBodyOptions {
    HaylenStruct header;
    uint32_t type;
    HaylenHandle shape;
    HaylenPhysics2DSimulation2DMaterial material;
    HaylenPhysics2DSimulation2DFilter filter;
    bool sensor;
    HaylenPhysics2DSimulation2DEvents events;
    HaylenVec2 position;
    float rotation;
    HaylenVec2 linearVelocity;
    float angularVelocity;
    float linearDamping;
    float angularDamping;
    float gravityScale;
    HaylenPhysics2DSimulation2DMotionLocks locks;
    bool bullet;
    float continuousThreshold;
    bool fastRotation;
    bool sleepEnabled;
    float sleepVelocity;
} HaylenPhysics2DSimulation2DBodyOptions;

// The id of the type of `HaylenPhysics2DSimulation2DBodyOptions`, the hash of `haylen.physics2d.Simulation2D.BodyOptions`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_BODY_OPTIONS_TYPE = 0x0BE53DE4170B7924ULL;

// The shape of a body with the material, filter, sensor flag and events that every part shares unless a child of a compound gives its own.
typedef struct HaylenPhysics2DSimulation2DBodyShape {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenPhysics2DSimulation2DMaterial material;
    HaylenPhysics2DSimulation2DFilter filter;
    bool sensor;
    HaylenPhysics2DSimulation2DEvents events;
} HaylenPhysics2DSimulation2DBodyShape;

// The id of the type of `HaylenPhysics2DSimulation2DBodyShape`, the hash of `haylen.physics2d.Simulation2D.BodyShape`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_BODY_SHAPE_TYPE = 0x41756AFABFC6A367ULL;

// A force or an impulse on a body.
typedef struct HaylenPhysics2DSimulation2DPush {
    HaylenStruct header;
    uint32_t kind;
    HaylenVec2 value;
    HaylenVec2 point;
    bool hasPoint;
    bool wake;
} HaylenPhysics2DSimulation2DPush;

// The id of the type of `HaylenPhysics2DSimulation2DPush`, the hash of `haylen.physics2d.Simulation2D.Push`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_PUSH_TYPE = 0x951743CFC00AE93EULL;

// A torque or an angular impulse on a body.
typedef struct HaylenPhysics2DSimulation2DTurn {
    HaylenStruct header;
    uint32_t kind;
    float value;
    bool wake;
} HaylenPhysics2DSimulation2DTurn;

// The id of the type of `HaylenPhysics2DSimulation2DTurn`, the hash of `haylen.physics2d.Simulation2D.Turn`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_TURN_TYPE = 0x8F7C47AC683E37DDULL;

// The air that passes a part.
typedef struct HaylenPhysics2DSimulation2DWind {
    HaylenStruct header;
    HaylenVec2 wind;
    float drag;
    float lift;
    bool wake;
} HaylenPhysics2DSimulation2DWind;

// The id of the type of `HaylenPhysics2DSimulation2DWind`, the hash of `haylen.physics2d.Simulation2D.Wind`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_WIND_TYPE = 0x0F006FA6678371ECULL;

// The load that a joint holds.
typedef struct HaylenPhysics2DSimulation2DLoad {
    HaylenStruct header;
    float force;
    float torque;
} HaylenPhysics2DSimulation2DLoad;

// The id of the type of `HaylenPhysics2DSimulation2DLoad`, the hash of `haylen.physics2d.Simulation2D.Load`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_LOAD_TYPE = 0x0169C67670C87236ULL;

// A joint that the last step removed because its load passed its break limits.
typedef struct HaylenPhysics2DSimulation2DBreak {
    HaylenStruct header;
    HaylenHandle joint;
    HaylenHandle first;
    HaylenHandle second;
    HaylenPhysics2DSimulation2DLoad load;
} HaylenPhysics2DSimulation2DBreak;

// The id of the type of `HaylenPhysics2DSimulation2DBreak`, the hash of `haylen.physics2d.Simulation2D.Break`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_BREAK_TYPE = 0xA272ED1099AFB5ADULL;

// A body that the last step moved.
typedef struct HaylenPhysics2DSimulation2DMove {
    HaylenStruct header;
    HaylenHandle body;
    HaylenPhysics2DSimulation2DBodyTransform transform;
} HaylenPhysics2DSimulation2DMove;

// The id of the type of `HaylenPhysics2DSimulation2DMove`, the hash of `haylen.physics2d.Simulation2D.Move`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_MOVE_TYPE = 0x2EF6C37CD37D1863ULL;

// One body of a list.
typedef struct HaylenPhysics2DSimulation2DBodyEntry {
    HaylenStruct header;
    HaylenHandle body;
} HaylenPhysics2DSimulation2DBodyEntry;

// The id of the type of `HaylenPhysics2DSimulation2DBodyEntry`, the hash of `haylen.physics2d.Simulation2D.BodyEntry`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_BODY_ENTRY_TYPE = 0x3AAA8041970FD6E2ULL;

// One joint of a list.
typedef struct HaylenPhysics2DSimulation2DJointEntry {
    HaylenStruct header;
    HaylenHandle joint;
} HaylenPhysics2DSimulation2DJointEntry;

// The id of the type of `HaylenPhysics2DSimulation2DJointEntry`, the hash of `haylen.physics2d.Simulation2D.JointEntry`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_ENTRY_TYPE = 0xB7426FFFC76749CAULL;

// The bodies of a joint.
typedef struct HaylenPhysics2DSimulation2DJointBodies {
    HaylenStruct header;
    HaylenHandle first;
    HaylenHandle second;
} HaylenPhysics2DSimulation2DJointBodies;

// The id of the type of `HaylenPhysics2DSimulation2DJointBodies`, the hash of `haylen.physics2d.Simulation2D.JointBodies`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_BODIES_TYPE = 0x834118740CE5336EULL;

// One outline of the parts of a body, in the world.
typedef struct HaylenPhysics2DSimulation2DOutline {
    HaylenStruct header;
    const HaylenVec2* points;
    size_t pointsCount;
    bool closed;
} HaylenPhysics2DSimulation2DOutline;

// The id of the type of `HaylenPhysics2DSimulation2DOutline`, the hash of `haylen.physics2d.Simulation2D.Outline`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_OUTLINE_TYPE = 0x9A2C639AE41E7478ULL;

// A part of a body: the center of a circle, the two centers of a capsule, the ends of a segment or of a segment of a chain, or the corners of a convex polygon with the normals of its sides, and its radius, which rounds the corners of a polygon too. The bounds are always in the world.
typedef struct HaylenPhysics2DSimulation2DPart {
    HaylenStruct header;
    HaylenHandle id;
    HaylenHandle body;
    uint32_t kind;
    const HaylenVec2* points;
    size_t pointsCount;
    const HaylenVec2* normals;
    size_t normalsCount;
    float radius;
    bool hasChild;
    uint32_t child;
    HaylenPhysics2DSimulation2DFilter filter;
    bool sensor;
    HaylenRect bounds;
} HaylenPhysics2DSimulation2DPart;

// The id of the type of `HaylenPhysics2DSimulation2DPart`, the hash of `haylen.physics2d.Simulation2D.Part`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_PART_TYPE = 0xFDE639CFFBA707CFULL;

// The point of the solid parts of a body closest to a point.
typedef struct HaylenPhysics2DSimulation2DClosestPoint {
    HaylenStruct header;
    bool found;
    HaylenVec2 point;
} HaylenPhysics2DSimulation2DClosestPoint;

// The id of the type of `HaylenPhysics2DSimulation2DClosestPoint`, the hash of `haylen.physics2d.Simulation2D.ClosestPoint`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_CLOSEST_POINT_TYPE = 0xD9D6EFB301AA7571ULL;

// The motor of a joint.
typedef struct HaylenPhysics2DSimulation2DMotor {
    HaylenStruct header;
    uint32_t state;
    float targetVelocity;
    float targetPosition;
    float maxForce;
    float maxTorque;
    HaylenPhysics2DSimulation2DSpring spring;
} HaylenPhysics2DSimulation2DMotor;

// The id of the type of `HaylenPhysics2DSimulation2DMotor`, the hash of `haylen.physics2d.Simulation2D.Motor`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_MOTOR_TYPE = 0x5C8CA81B68142C67ULL;

// A new joint between two bodies, or between a body and the world, whose chain carries the structs that a backend of a plugin reads while it makes the joint.
typedef struct HaylenPhysics2DSimulation2DJointOptions {
    HaylenStruct header;
    uint32_t type;
    HaylenHandle first;
    HaylenHandle second;
    HaylenVec2 point;
    HaylenVec2 secondPoint;
    bool hasSecondPoint;
    HaylenVec2 axis;
    float lower;
    float upper;
    HaylenPhysics2DSimulation2DMotor motor;
    HaylenPhysics2DSimulation2DSpring spring;
    float friction;
    float restLength;
    bool collideConnected;
    bool enabled;
    float breakForce;
    float breakTorque;
} HaylenPhysics2DSimulation2DJointOptions;

// The id of the type of `HaylenPhysics2DSimulation2DJointOptions`, the hash of `haylen.physics2d.Simulation2D.JointOptions`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_OPTIONS_TYPE = 0xDA0B073B821EB2ACULL;

// A new character around its kinematic body, which the character checked.
typedef struct HaylenPhysics2DSimulation2DCharacterOptions {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenVec2 position;
    float maxSlopeAngle;
    float stepHeight;
    float floorDistance;
    float strength;
    HaylenPhysics2DSimulation2DFilter filter;
} HaylenPhysics2DSimulation2DCharacterOptions;

// The id of the type of `HaylenPhysics2DSimulation2DCharacterOptions`, the hash of `haylen.physics2d.Simulation2D.CharacterOptions`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_CHARACTER_OPTIONS_TYPE = 0x7D9E908716D1DEF9ULL;

// A ray of a cast.
typedef struct HaylenPhysics2DSimulation2DRay {
    HaylenStruct header;
    HaylenVec2 origin;
    HaylenVec2 direction;
    float length;
} HaylenPhysics2DSimulation2DRay;

// The id of the type of `HaylenPhysics2DSimulation2DRay`, the hash of `haylen.physics2d.Simulation2D.Ray`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_RAY_TYPE = 0x8377DB97182BFF4AULL;

// The filter of a query.
typedef struct HaylenPhysics2DSimulation2DQueryFilter {
    HaylenStruct header;
    uint32_t mask;
    bool sensors;
    const HaylenHandle* ignored;
    size_t ignoredCount;
} HaylenPhysics2DSimulation2DQueryFilter;

// The id of the type of `HaylenPhysics2DSimulation2DQueryFilter`, the hash of `haylen.physics2d.Simulation2D.QueryFilter`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE = 0xC71B5586F9235994ULL;

// A hit of a cast and how far along the cast it lies.
typedef struct HaylenPhysics2DSimulation2DHit {
    HaylenStruct header;
    bool found;
    HaylenHandle body;
    bool hasChild;
    uint32_t child;
    HaylenVec2 point;
    HaylenVec2 normal;
    float distance;
} HaylenPhysics2DSimulation2DHit;

// The id of the type of `HaylenPhysics2DSimulation2DHit`, the hash of `haylen.physics2d.Simulation2D.Hit`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_HIT_TYPE = 0x63BA069796EC9727ULL;

// A shape that moves from where it starts.
typedef struct HaylenPhysics2DSimulation2DShapeCast {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenPhysics2DSimulation2DBodyTransform start;
    HaylenVec2 motion;
} HaylenPhysics2DSimulation2DShapeCast;

// The id of the type of `HaylenPhysics2DSimulation2DShapeCast`, the hash of `haylen.physics2d.Simulation2D.ShapeCast`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_SHAPE_CAST_TYPE = 0x5A8847929784E9CCULL;

// A circle of a query.
typedef struct HaylenPhysics2DSimulation2DCircle {
    HaylenStruct header;
    HaylenVec2 center;
    float radius;
} HaylenPhysics2DSimulation2DCircle;

// The id of the type of `HaylenPhysics2DSimulation2DCircle`, the hash of `haylen.physics2d.Simulation2D.Circle`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_CIRCLE_TYPE = 0x47237FA86A6794FEULL;

// A search for the bodies near a point, as the senses look.
typedef struct HaylenPhysics2DSimulation2DSearch {
    HaylenStruct header;
    HaylenVec2 center;
    float reach;
    uint32_t mask;
    HaylenHandle searcher;
} HaylenPhysics2DSimulation2DSearch;

// The id of the type of `HaylenPhysics2DSimulation2DSearch`, the hash of `haylen.physics2d.Simulation2D.Search`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_SEARCH_TYPE = 0x78698CACCC56A0D6ULL;

// A body near a point that a search found.
typedef struct HaylenPhysics2DSimulation2DNearby {
    HaylenStruct header;
    HaylenHandle body;
    HaylenVec2 point;
    uint32_t category;
} HaylenPhysics2DSimulation2DNearby;

// The id of the type of `HaylenPhysics2DSimulation2DNearby`, the hash of `haylen.physics2d.Simulation2D.Nearby`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_NEARBY_TYPE = 0xE2A4657EFC56535DULL;

// A line of sight between two points.
typedef struct HaylenPhysics2DSimulation2DLine {
    HaylenStruct header;
    HaylenVec2 from;
    HaylenVec2 to;
    uint32_t mask;
    HaylenHandle skipped;
    HaylenHandle alsoSkipped;
} HaylenPhysics2DSimulation2DLine;

// The id of the type of `HaylenPhysics2DSimulation2DLine`, the hash of `haylen.physics2d.Simulation2D.Line`.
static const uint64_t HAYLEN_PHYSICS2D_SIMULATION2D_LINE_TYPE = 0x372CB9768FBCFA7CULL;

// The body that the component of a node built.
typedef struct HaylenPhysics2DBodies2DBodyOfNode {
    HaylenStruct header;
    HaylenHandle world;
    HaylenHandle body;
} HaylenPhysics2DBodies2DBodyOfNode;

// The id of the type of `HaylenPhysics2DBodies2DBodyOfNode`, the hash of `haylen.physics2d.Bodies2D.BodyOfNode`.
static const uint64_t HAYLEN_PHYSICS2D_BODIES2D_BODY_OF_NODE_TYPE = 0x45A92D00BEB0E4A6ULL;

// The node whose component built a body.
typedef struct HaylenPhysics2DBodies2DNodeOfBody {
    HaylenStruct header;
    uint64_t tree;
    uint64_t node;
} HaylenPhysics2DBodies2DNodeOfBody;

// The id of the type of `HaylenPhysics2DBodies2DNodeOfBody`, the hash of `haylen.physics2d.Bodies2D.NodeOfBody`.
static const uint64_t HAYLEN_PHYSICS2D_BODIES2D_NODE_OF_BODY_TYPE = 0x34C222376ADB4E46ULL;

// The mass of a body.
typedef struct HaylenPhysics2DBodies2DMass {
    HaylenStruct header;
    float mass;
    HaylenVec2 center;
    float inertia;
} HaylenPhysics2DBodies2DMass;

// The id of the type of `HaylenPhysics2DBodies2DMass`, the hash of `haylen.physics2d.Bodies2D.Mass`.
static const uint64_t HAYLEN_PHYSICS2D_BODIES2D_MASS_TYPE = 0x76CF41B7A5310F13ULL;

// How a force or an impulse acts, whose zero value pushes the center of mass and wakes the body.
typedef struct HaylenPhysics2DBodies2DPushOptions {
    HaylenStruct header;
    bool hasPoint;
    HaylenVec2 point;
    bool keepsAsleep;
} HaylenPhysics2DBodies2DPushOptions;

// The id of the type of `HaylenPhysics2DBodies2DPushOptions`, the hash of `haylen.physics2d.Bodies2D.PushOptions`.
static const uint64_t HAYLEN_PHYSICS2D_BODIES2D_PUSH_OPTIONS_TYPE = 0x5A0B304D9B667CFFULL;

// A new rigid character, whose every option counts as it is.
typedef struct HaylenPhysics2DCharacters2DRigidOptions {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenVec2 position;
    float maxSlopeAngle;
    float mass;
    float friction;
    float gravityScale;
    HaylenPhysics2DSimulation2DFilter filter;
} HaylenPhysics2DCharacters2DRigidOptions;

// The id of the type of `HaylenPhysics2DCharacters2DRigidOptions`, the hash of `haylen.physics2d.Characters2D.RigidOptions`.
static const uint64_t HAYLEN_PHYSICS2D_CHARACTERS2D_RIGID_OPTIONS_TYPE = 0x49BBDB875F4108FCULL;

// The settings of a rigid character that change while it lives, while the others are those of its body.
typedef struct HaylenPhysics2DCharacters2DRigidSettings {
    HaylenStruct header;
    float maxSlopeAngle;
} HaylenPhysics2DCharacters2DRigidSettings;

// The id of the type of `HaylenPhysics2DCharacters2DRigidSettings`, the hash of `haylen.physics2d.Characters2D.RigidSettings`.
static const uint64_t HAYLEN_PHYSICS2D_CHARACTERS2D_RIGID_SETTINGS_TYPE = 0x6BF2CD0C9F557B37ULL;

// A character of a world.
typedef struct HaylenPhysics2DCharacters2DCharacterEntry {
    HaylenStruct header;
    HaylenHandle character;
} HaylenPhysics2DCharacters2DCharacterEntry;

// The id of the type of `HaylenPhysics2DCharacters2DCharacterEntry`, the hash of `haylen.physics2d.Characters2D.CharacterEntry`.
static const uint64_t HAYLEN_PHYSICS2D_CHARACTERS2D_CHARACTER_ENTRY_TYPE = 0xDCC9C395B5877FA6ULL;

// What a field does to the bodies inside it.
enum HaylenPhysics2DForceFields2DKind { HAYLEN_PHYSICS2D_FORCE_FIELDS2D_KIND_RADIAL = 0, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_KIND_DIRECTIONAL = 1, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_KIND_VORTEX = 2, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_KIND_BUOYANCY = 3, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_KIND_WIND = 4 };

// How the strength of a field fades with the distance from its center.
enum HaylenPhysics2DForceFields2DFalloff { HAYLEN_PHYSICS2D_FORCE_FIELDS2D_FALLOFF_NONE = 0, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_FALLOFF_LINEAR = 1, HAYLEN_PHYSICS2D_FORCE_FIELDS2D_FALLOFF_INVERSE_SQUARE = 2 };

// A rectangle that the field never reaches, such as the hold of a boat or a shelter from the wind, so it leaves alone the bodies whose center of mass lies inside.
typedef struct HaylenPhysics2DForceFields2DExclusion {
    HaylenStruct header;
    HaylenHandle body;
    HaylenVec2 position;
    float rotation;
    HaylenVec2 size;
} HaylenPhysics2DForceFields2DExclusion;

// The id of the type of `HaylenPhysics2DForceFields2DExclusion`, the hash of `haylen.physics2d.ForceFields2D.Exclusion`.
static const uint64_t HAYLEN_PHYSICS2D_FORCE_FIELDS2D_EXCLUSION_TYPE = 0x8FA775B73ECC10C1ULL;

// A field over a circle, a rectangle or a polygon, whose every option counts as it is.
typedef struct HaylenPhysics2DForceFields2DOptions {
    HaylenStruct header;
    uint32_t kind;
    HaylenVec2 position;
    float radius;
    HaylenVec2 size;
    const HaylenVec2* points;
    size_t pointsCount;
    float strength;
    HaylenVec2 direction;
    uint32_t falloff;
    float minDistance;
    bool acceleration;
    float density;
    float linearDrag;
    float angularDrag;
    float airDrag;
    float lift;
    HaylenVec2 flow;
    const HaylenPhysics2DForceFields2DExclusion* exclusions;
    size_t exclusionsCount;
    HaylenPhysics2DSimulation2DFilter filter;
    bool enabled;
} HaylenPhysics2DForceFields2DOptions;

// The id of the type of `HaylenPhysics2DForceFields2DOptions`, the hash of `haylen.physics2d.ForceFields2D.Options`.
static const uint64_t HAYLEN_PHYSICS2D_FORCE_FIELDS2D_OPTIONS_TYPE = 0x8AADB7B3D257101BULL;

// What a field does now.
typedef struct HaylenPhysics2DForceFields2DState {
    HaylenStruct header;
    HaylenRect bounds;
    uint32_t bodyCount;
} HaylenPhysics2DForceFields2DState;

// The id of the type of `HaylenPhysics2DForceFields2DState`, the hash of `haylen.physics2d.ForceFields2D.State`.
static const uint64_t HAYLEN_PHYSICS2D_FORCE_FIELDS2D_STATE_TYPE = 0xE7D52F0234E73E10ULL;

// A new joint, in which every field but the type and the first body may stay zero. The points and the axis are in world space as the bodies stand when the joint is made, and its angles and positions count from there.
typedef struct HaylenPhysics2DJoints2DOptions {
    HaylenStruct header;
    uint32_t type;
    HaylenHandle first;
    HaylenHandle second;
    HaylenVec2 point;
    HaylenVec2 secondPoint;
    bool hasSecondPoint;
    HaylenVec2 axis;
    bool hasLimits;
    float lower;
    float upper;
    bool hasMotor;
    HaylenPhysics2DSimulation2DMotor motor;
    HaylenPhysics2DSimulation2DSpring spring;
    float friction;
    float restLength;
    bool collideConnected;
    bool disabled;
    float breakForce;
    float breakTorque;
} HaylenPhysics2DJoints2DOptions;

// The id of the type of `HaylenPhysics2DJoints2DOptions`, the hash of `haylen.physics2d.Joints2D.Options`.
static const uint64_t HAYLEN_PHYSICS2D_JOINTS2D_OPTIONS_TYPE = 0x54CBCC42D5CB1026ULL;

// What breaks a joint.
typedef struct HaylenPhysics2DJoints2DBreakLimits {
    HaylenStruct header;
    float force;
    float torque;
} HaylenPhysics2DJoints2DBreakLimits;

// The id of the type of `HaylenPhysics2DJoints2DBreakLimits`, the hash of `haylen.physics2d.Joints2D.BreakLimits`.
static const uint64_t HAYLEN_PHYSICS2D_JOINTS2D_BREAK_LIMITS_TYPE = 0xE1306C61BD6E0CB3ULL;

// A joint with its world.
typedef struct HaylenPhysics2DJoints2DJointOfWorld {
    HaylenStruct header;
    HaylenHandle world;
    HaylenHandle joint;
} HaylenPhysics2DJoints2DJointOfWorld;

// The id of the type of `HaylenPhysics2DJoints2DJointOfWorld`, the hash of `haylen.physics2d.Joints2D.JointOfWorld`.
static const uint64_t HAYLEN_PHYSICS2D_JOINTS2D_JOINT_OF_WORLD_TYPE = 0xD39F429E58E84EB3ULL;

// The parts of a ragdoll.
enum HaylenPhysics2DRagdolls2DPart { HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_HEAD = 0, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_CHEST = 1, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_HIPS = 2, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_UPPER_ARM_LEFT = 3, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_LOWER_ARM_LEFT = 4, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_UPPER_ARM_RIGHT = 5, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_LOWER_ARM_RIGHT = 6, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_UPPER_LEG_LEFT = 7, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_LOWER_LEG_LEFT = 8, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_UPPER_LEG_RIGHT = 9, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_LOWER_LEG_RIGHT = 10 };

// A new ragdoll, whose every option counts as it is.
typedef struct HaylenPhysics2DRagdolls2DOptions {
    HaylenStruct header;
    HaylenVec2 position;
    float height;
    float density;
    float friction;
    float stiffness;
    HaylenPhysics2DSimulation2DFilter filter;
    HaylenVec2 linearVelocity;
} HaylenPhysics2DRagdolls2DOptions;

// The id of the type of `HaylenPhysics2DRagdolls2DOptions`, the hash of `haylen.physics2d.Ragdolls2D.Options`.
static const uint64_t HAYLEN_PHYSICS2D_RAGDOLLS2D_OPTIONS_TYPE = 0xF515A7FFBF951253ULL;

// A part of a ragdoll.
typedef struct HaylenPhysics2DRagdolls2DPartState {
    HaylenStruct header;
    HaylenHandle body;
    HaylenHandle joint;
} HaylenPhysics2DRagdolls2DPartState;

// The id of the type of `HaylenPhysics2DRagdolls2DPartState`, the hash of `haylen.physics2d.Ragdolls2D.PartState`.
static const uint64_t HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_STATE_TYPE = 0x5FBDA89D3F43FECFULL;

// A ragdoll of a world.
typedef struct HaylenPhysics2DRagdolls2DRagdollEntry {
    HaylenStruct header;
    HaylenHandle ragdoll;
} HaylenPhysics2DRagdolls2DRagdollEntry;

// The id of the type of `HaylenPhysics2DRagdolls2DRagdollEntry`, the hash of `haylen.physics2d.Ragdolls2D.RagdollEntry`.
static const uint64_t HAYLEN_PHYSICS2D_RAGDOLLS2D_RAGDOLL_ENTRY_TYPE = 0x941D14E626D1280AULL;

// A ragdoll with its world.
typedef struct HaylenPhysics2DRagdolls2DRagdollOfWorld {
    HaylenStruct header;
    HaylenHandle world;
    HaylenHandle ragdoll;
} HaylenPhysics2DRagdolls2DRagdollOfWorld;

// The id of the type of `HaylenPhysics2DRagdolls2DRagdollOfWorld`, the hash of `haylen.physics2d.Ragdolls2D.RagdollOfWorld`.
static const uint64_t HAYLEN_PHYSICS2D_RAGDOLLS2D_RAGDOLL_OF_WORLD_TYPE = 0xACC9036B979CF1A9ULL;

// The kind of a shape.
enum HaylenPhysics2DShapes2DShapeKind { HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_KIND_CIRCLE = 0, HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_KIND_BOX = 1, HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_KIND_CAPSULE = 2, HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_KIND_SEGMENT = 3, HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_KIND_POLYGON = 4, HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_KIND_CHAIN = 5, HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_KIND_COMPOUND = 6 };

// Whether the parts of a child of a compound are sensors.
enum HaylenPhysics2DShapes2DChildSensor { HAYLEN_PHYSICS2D_SHAPES2D_CHILD_SENSOR_INHERIT = 0, HAYLEN_PHYSICS2D_SHAPES2D_CHILD_SENSOR_SOLID = 1, HAYLEN_PHYSICS2D_SHAPES2D_CHILD_SENSOR_SENSOR = 2 };

// The geometry of a shape, of which its kind reads the fields that it has.
typedef struct HaylenPhysics2DShapes2DShape {
    HaylenStruct header;
    uint32_t kind;
    float radius;
    HaylenVec2 size;
    HaylenVec2 first;
    HaylenVec2 second;
    bool loop;
    bool ghosts;
    HaylenVec2 before;
    HaylenVec2 after;
    uint32_t points;
    uint32_t pieces;
    uint32_t children;
} HaylenPhysics2DShapes2DShape;

// The id of the type of `HaylenPhysics2DShapes2DShape`, the hash of `haylen.physics2d.Shapes2D.Shape`.
static const uint64_t HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_TYPE = 0x03E5BEC71ECD7912ULL;

// One point of a shape.
typedef struct HaylenPhysics2DShapes2DPoint {
    HaylenStruct header;
    HaylenVec2 value;
} HaylenPhysics2DShapes2DPoint;

// The id of the type of `HaylenPhysics2DShapes2DPoint`, the hash of `haylen.physics2d.Shapes2D.Point`.
static const uint64_t HAYLEN_PHYSICS2D_SHAPES2D_POINT_TYPE = 0x05577EBBE63A09DDULL;

// A child of a compound.
typedef struct HaylenPhysics2DShapes2DChild {
    HaylenStruct header;
    HaylenHandle shape;
    HaylenVec2 position;
    float rotation;
    HaylenPhysics2DSimulation2DMaterial material;
    bool ownMaterial;
    HaylenPhysics2DSimulation2DFilter filter;
    bool ownFilter;
    uint32_t sensor;
} HaylenPhysics2DShapes2DChild;

// The id of the type of `HaylenPhysics2DShapes2DChild`, the hash of `haylen.physics2d.Shapes2D.Child`.
static const uint64_t HAYLEN_PHYSICS2D_SHAPES2D_CHILD_TYPE = 0x47A977372483E9B1ULL;

// A new shape, of which its kind reads the fields that it has.
typedef struct HaylenPhysics2DShapes2DOptions {
    HaylenStruct header;
    uint32_t kind;
    float radius;
    HaylenVec2 size;
    HaylenVec2 first;
    HaylenVec2 second;
    const HaylenVec2* points;
    size_t pointsCount;
    bool loop;
    bool ghosts;
    HaylenVec2 before;
    HaylenVec2 after;
    const HaylenPhysics2DShapes2DChild* children;
    size_t childrenCount;
} HaylenPhysics2DShapes2DOptions;

// The id of the type of `HaylenPhysics2DShapes2DOptions`, the hash of `haylen.physics2d.Shapes2D.Options`.
static const uint64_t HAYLEN_PHYSICS2D_SHAPES2D_OPTIONS_TYPE = 0xCA0E1BF571B90FF9ULL;

// How an occlusion muffles the voices, whose every option counts as it is.
typedef struct HaylenPhysics2DSoundOcclusions2DOptions {
    HaylenStruct header;
    float direct;
    float reverb;
    float spread;
    float smoothing;
    uint32_t mask;
    bool sensors;
    const HaylenHandle* ignore;
    size_t ignoreCount;
} HaylenPhysics2DSoundOcclusions2DOptions;

// The id of the type of `HaylenPhysics2DSoundOcclusions2DOptions`, the hash of `haylen.physics2d.SoundOcclusions2D.Options`.
static const uint64_t HAYLEN_PHYSICS2D_SOUND_OCCLUSIONS2D_OPTIONS_TYPE = 0xA45E424DBE4D350CULL;

// Where a vehicle is seen from.
enum HaylenPhysics2DVehicles2DKind { HAYLEN_PHYSICS2D_VEHICLES2D_KIND_SIDE = 0, HAYLEN_PHYSICS2D_VEHICLES2D_KIND_TOP_DOWN = 1 };

// The axles that the engine turns.
enum HaylenPhysics2DVehicles2DDrive { HAYLEN_PHYSICS2D_VEHICLES2D_DRIVE_REAR = 0, HAYLEN_PHYSICS2D_VEHICLES2D_DRIVE_FRONT = 1, HAYLEN_PHYSICS2D_VEHICLES2D_DRIVE_ALL = 2 };

// A new vehicle seen from the side, whose every option counts as it is. The wheels are places in the space of the chassis.
typedef struct HaylenPhysics2DVehicles2DOptions {
    HaylenStruct header;
    HaylenVec2 position;
    HaylenVec2 chassisSize;
    float wheelRadius;
    HaylenVec2 rearWheel;
    HaylenVec2 frontWheel;
    float density;
    float wheelDensity;
    float wheelFriction;
    float suspensionFrequency;
    float suspensionDamping;
    float suspensionTravel;
    float acceleration;
    float topSpeed;
    float brakeAcceleration;
    bool hasCenterOfMass;
    HaylenVec2 centerOfMass;
    float airControl;
    float antiRoll;
    uint32_t drive;
    HaylenPhysics2DSimulation2DFilter filter;
    bool bullet;
} HaylenPhysics2DVehicles2DOptions;

// The id of the type of `HaylenPhysics2DVehicles2DOptions`, the hash of `haylen.physics2d.Vehicles2D.Options`.
static const uint64_t HAYLEN_PHYSICS2D_VEHICLES2D_OPTIONS_TYPE = 0x4F37BE53E4867F66ULL;

// A new vehicle seen from above, whose every option counts as it is. It faces its positive x axis.
typedef struct HaylenPhysics2DVehicles2DTopDownOptions {
    HaylenStruct header;
    HaylenVec2 position;
    float rotation;
    HaylenVec2 size;
    float density;
    float friction;
    float restitution;
    float frontAxle;
    float rearAxle;
    float acceleration;
    float reverseAcceleration;
    float topSpeed;
    float reverseSpeed;
    float brakeAcceleration;
    float grip;
    float handBrakeGrip;
    float maxSteerAngle;
    float steeringSpeed;
    float highSpeedLock;
    float rollingDrag;
    float angularDamping;
    uint32_t drive;
    HaylenPhysics2DSimulation2DFilter filter;
    bool bullet;
} HaylenPhysics2DVehicles2DTopDownOptions;

// The id of the type of `HaylenPhysics2DVehicles2DTopDownOptions`, the hash of `haylen.physics2d.Vehicles2D.TopDownOptions`.
static const uint64_t HAYLEN_PHYSICS2D_VEHICLES2D_TOP_DOWN_OPTIONS_TYPE = 0x069BD8D268E957ABULL;

// What the driver does, whose values outside their range are clamped. Each kind of vehicle reads its own fields and leaves the others.
typedef struct HaylenPhysics2DVehicles2DInput {
    HaylenStruct header;
    float forward;
    float right;
    float brake;
    bool handBrake;
} HaylenPhysics2DVehicles2DInput;

// The id of the type of `HaylenPhysics2DVehicles2DInput`, the hash of `haylen.physics2d.Vehicles2D.Input`.
static const uint64_t HAYLEN_PHYSICS2D_VEHICLES2D_INPUT_TYPE = 0x0F9751F1B43DEF2CULL;

// How a vehicle moves. Each kind of vehicle fills its own fields and leaves the others at 0 and `false`.
typedef struct HaylenPhysics2DVehicles2DState {
    HaylenStruct header;
    float speed;
    bool onGround;
    float steeringAngle;
    float slip;
    bool drifting;
} HaylenPhysics2DVehicles2DState;

// The id of the type of `HaylenPhysics2DVehicles2DState`, the hash of `haylen.physics2d.Vehicles2D.State`.
static const uint64_t HAYLEN_PHYSICS2D_VEHICLES2D_STATE_TYPE = 0x57B19665853F899DULL;

// The wheels of a vehicle seen from the side.
typedef struct HaylenPhysics2DVehicles2DWheels {
    HaylenStruct header;
    HaylenHandle rearWheel;
    HaylenHandle frontWheel;
    HaylenHandle rearJoint;
    HaylenHandle frontJoint;
} HaylenPhysics2DVehicles2DWheels;

// The id of the type of `HaylenPhysics2DVehicles2DWheels`, the hash of `haylen.physics2d.Vehicles2D.Wheels`.
static const uint64_t HAYLEN_PHYSICS2D_VEHICLES2D_WHEELS_TYPE = 0x5D386D9742F27DACULL;

// A vehicle of a world.
typedef struct HaylenPhysics2DVehicles2DVehicleEntry {
    HaylenStruct header;
    HaylenHandle vehicle;
    uint32_t kind;
} HaylenPhysics2DVehicles2DVehicleEntry;

// The id of the type of `HaylenPhysics2DVehicles2DVehicleEntry`, the hash of `haylen.physics2d.Vehicles2D.VehicleEntry`.
static const uint64_t HAYLEN_PHYSICS2D_VEHICLES2D_VEHICLE_ENTRY_TYPE = 0x8909CB32C2C1A78CULL;

// A vehicle with its world.
typedef struct HaylenPhysics2DVehicles2DVehicleOfWorld {
    HaylenStruct header;
    HaylenHandle world;
    HaylenHandle vehicle;
} HaylenPhysics2DVehicles2DVehicleOfWorld;

// The id of the type of `HaylenPhysics2DVehicles2DVehicleOfWorld`, the hash of `haylen.physics2d.Vehicles2D.VehicleOfWorld`.
static const uint64_t HAYLEN_PHYSICS2D_VEHICLES2D_VEHICLE_OF_WORLD_TYPE = 0x9919DB9FD51C941FULL;

// When a hook runs in a step.
enum HaylenPhysics2DWorlds2DStepPhase { HAYLEN_PHYSICS2D_WORLDS2D_STEP_PHASE_BEFORE = 0, HAYLEN_PHYSICS2D_WORLDS2D_STEP_PHASE_AFTER = 1 };

// What happened in a step.
enum HaylenPhysics2DWorlds2DEventKind { HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_CONTACT_BEGIN = 0, HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_CONTACT_PERSIST = 1, HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_CONTACT_END = 2, HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_HIT = 3, HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_SENSOR_BEGIN = 4, HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_SENSOR_END = 5, HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_BODY_WAKE = 6, HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_BODY_SLEEP = 7, HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_JOINT_BREAK = 8 };

// A world that lives.
typedef struct HaylenPhysics2DWorlds2DWorld {
    HaylenStruct header;
    HaylenHandle world;
    HaylenString backend;
} HaylenPhysics2DWorlds2DWorld;

// The id of the type of `HaylenPhysics2DWorlds2DWorld`, the hash of `haylen.physics2d.Worlds2D.World`.
static const uint64_t HAYLEN_PHYSICS2D_WORLDS2D_WORLD_TYPE = 0x4A45A21E57DA3028ULL;

// Where a ray or a moving shape met the surface of a body.
typedef struct HaylenPhysics2DWorlds2DHit {
    HaylenStruct header;
    bool found;
    HaylenHandle body;
    bool hasShape;
    uint32_t shape;
    HaylenVec2 point;
    HaylenVec2 normal;
    float distance;
    float fraction;
} HaylenPhysics2DWorlds2DHit;

// The id of the type of `HaylenPhysics2DWorlds2DHit`, the hash of `haylen.physics2d.Worlds2D.Hit`.
static const uint64_t HAYLEN_PHYSICS2D_WORLDS2D_HIT_TYPE = 0x228C9DF3BE18F4A1ULL;

// What two bodies, or a joint, did in a step.
typedef struct HaylenPhysics2DWorlds2DEvent {
    HaylenStruct header;
    uint32_t kind;
    HaylenHandle first;
    HaylenHandle second;
    bool hasFirstShape;
    uint32_t firstShape;
    bool hasSecondShape;
    uint32_t secondShape;
    HaylenVec2 normal;
    float speed;
    const HaylenPhysics2DContactFilter2DContactPoint* points;
    size_t pointsCount;
    HaylenHandle joint;
    HaylenPhysics2DSimulation2DLoad load;
} HaylenPhysics2DWorlds2DEvent;

// The id of the type of `HaylenPhysics2DWorlds2DEvent`, the hash of `haylen.physics2d.Worlds2D.Event`.
static const uint64_t HAYLEN_PHYSICS2D_WORLDS2D_EVENT_TYPE = 0xBAF860667A3B8EB4ULL;

// The events of one step of a world.
typedef struct HaylenPhysics2DWorlds2DStepEvents {
    HaylenStruct header;
    HaylenHandle world;
    const HaylenPhysics2DWorlds2DEvent* events;
    size_t eventsCount;
} HaylenPhysics2DWorlds2DStepEvents;

// The id of the type of `HaylenPhysics2DWorlds2DStepEvents`, the hash of `haylen.physics2d.Worlds2D.StepEvents`.
static const uint64_t HAYLEN_PHYSICS2D_WORLDS2D_STEP_EVENTS_TYPE = 0x164A2BA92144AE6BULL;

// Takes part in the contacts of a simulation on the threads of its step, many at once, as the contact listeners of a world do: it tells whether two bodies whose filters collide may touch and changes the material of a contact that begins or continues.
typedef struct HaylenPhysics2DContactFilter2DTable {
    // Tells whether two bodies may touch in this step.
    bool (*validate)(void* self, HaylenHandle first, HaylenHandle second);
    // Returns the material of a contact that begins or continues, which comes with its normal, approach speed and points, whose impulses are still zero.
    HaylenResult (*adjust)(void* self, const HaylenPhysics2DContactFilter2DContact* contact, const HaylenPhysics2DContactFilter2DContactMaterial* material, HaylenPhysics2DContactFilter2DContactMaterial* result, HaylenError* error);
} HaylenPhysics2DContactFilter2DTable;

// The motion of a character, which a simulation makes around the kinematic body that follows it. The character checks every value before it reaches the motion and calls it on the thread that steps the world, between steps and only while its body lives.
typedef struct HaylenPhysics2DCharacterMotion2DTable {
    // Moves the character by the delta, pushes the dynamic bodies it walks into and moves its body after it.
    void (*move)(void* self, HaylenVec2 delta, HaylenPhysics2DCharacterMotion2DState* result);
    // Teleports the character and its body and finds the ground under it.
    void (*setPosition)(void* self, HaylenVec2 value, HaylenPhysics2DCharacterMotion2DState* result);
    // Gives the character and its body another shape around the same place, keeping the ground and the surfaces of the last move. The part of the body above the step height stays the same part, so a state saved before the change restores after it. A shape that the character has already changes nothing.
    HaylenResult (*setShape)(void* self, HaylenHandle shape, uint32_t fit, bool* result, HaylenError* error);
    // Takes out of a velocity what walls, ceilings and ground stop.
    HaylenVec2 (*clip)(void* self, HaylenVec2 velocity);
    // Forgets the ground, as the character starts to drop through the platform it stands on.
    void (*leaveGround)(void* self);
    // Returns the ground under the feet.
    void (*getGround)(void* self, HaylenPhysics2DCharacterMotion2DGround* result);
    // Takes the slope and the floor distance.
    HaylenResult (*configure)(void* self, const HaylenPhysics2DCharacterMotion2DOptions* options, HaylenError* error);
    // Writes what the motion keeps between moves, such as the ground it stands on, into the sink.
    void (*saveState)(void* self, HaylenSink bytes);
    // Takes back what `saveState` wrote from the front of the bytes and returns how many it read, failing with `invalid` for bytes that end first.
    HaylenResult (*restoreState)(void* self, HaylenBytes state, uint64_t* result, HaylenError* error);
    // Mixes what the motion keeps between moves bit for bit into a 64-bit FNV-1a hash and returns it.
    uint64_t (*hashState)(void* self, uint64_t hash);
    // Ends the motion, which the character calls once.
    void (*release)(void* self);
} HaylenPhysics2DCharacterMotion2DTable;

// The simulation of one 2D world, which a backend makes, in the world units of the settings of the world. The world checks every value before it reaches the simulation and calls it on the thread that steps the world, so a simulation trusts its input and needs no lock of its own, except the casts of rays, `findBodies` and `castLine`, which the threads of a batch of rays and of the senses run side by side while nothing changes the simulation. A body, a joint and a part are handles that name them while they live and never name what comes after them. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
typedef struct HaylenPhysics2DSimulation2DTable {
    // Releases the bodies that drop through one-way platforms once their time ends, advances the world by the time in the sub-steps of its settings and destroys the joints whose load passed their break limits.
    void (*step)(void* self, float deltaSeconds);
    // Writes the events of a kind of the last step into the sink.
    void (*readEvents)(void* self, uint32_t kind, HaylenSink contacts);
    // Writes the joints that the last step broke into the sink.
    // The pointer is null unless the backend names the capability `joints`.
    void (*readJointBreaks)(void* self, HaylenSink breaks);
    // Writes the bodies that the last step moved into the sink.
    void (*readMoves)(void* self, HaylenSink moves);
    // Takes the filter that takes part in the contacts of the steps, or none, which the world changes only between steps.
    // The pointer is null unless the backend names the capability `contactFilter`.
    HaylenResult (*setContactFilter)(void* self, HaylenObject filter, HaylenError* error);
    // Takes the settings that may change while the world lives: the gravity, the sub-steps, continuous collision, sleep, the speed limit, the tuning of contacts and the thresholds of bounces and hits. A negative speed keeps the speed that the simulation runs with. Turning sleep off wakes every body, and the other changes wake none.
    HaylenResult (*configure)(void* self, const HaylenPhysics2DSimulation2DSettings* options, HaylenError* error);
    // Returns the settings that the simulation runs with, where each speed that the world left to the backend holds the value the backend chose.
    void (*getSettings)(void* self, HaylenPhysics2DSimulation2DSettings* result);
    // Wakes every body.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The world wakes each body that it holds."
    HaylenResult (*wakeAll)(void* self, HaylenError* error);
    // Returns what the world holds and how long its last step took.
    void (*getStats)(void* self, HaylenPhysics2DSimulation2DStats* result);
    // Returns the bodies that are awake.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The world takes the count from the statistics."
    HaylenResult (*getActiveBodyCount)(void* self, uint64_t* result, HaylenError* error);
    // Draws the shapes, joints and contacts in world units through a debug drawing.
    // The pointer is null unless the backend names the capability `debugDrawing`.
    HaylenResult (*debugDraw)(void* self, HaylenObject target, HaylenError* error);
    // Hashes the whole state of the simulation bit for bit, in the units the backend holds it in and in an order that the same steps always give: the transforms, velocities and sleep of every body, the time it still drops through one-way platforms and the loads of every joint, naming bodies and joints by ids that leave out the world, so two simulations built in the same order hash alike.
    // The pointer is null unless the backend names the capability `snapshots`.
    HaylenResult (*computeStateHash)(void* self, uint64_t* result, HaylenError* error);
    // Writes everything that the next step reads into the sink, in pieces that the caller appends in order: every body with its transform, velocities, sleep timer, island and every setting that the functions of bodies change, every part and contact with the impulses that warm the solver, every joint with its impulses and settings, the settings of the simulation and what it keeps of its own. The shapes of the bodies with their materials, filters, sensor flags and events stay out, since the world keeps them.
    // The pointer is null unless the backend names the capability `snapshots`.
    HaylenResult (*saveState)(void* self, HaylenSink bytes, HaylenError* error);
    // Takes back a state that `saveState` wrote in a simulation of the same layout, so the steps after it run as they ran after the save, bit for bit, and returns false for a state it cannot read to its end, after which the simulation may hold a part of it. The world first gives the bodies back the shapes, materials, filters, sensor flags and events that they had with that state, through `setBodyShape`. The target joints of the state come back with their ids, and those made since the save end.
    // The pointer is null unless the backend names the capability `snapshots`.
    HaylenResult (*restoreState)(void* self, HaylenBytes state, bool* result, HaylenError* error);
    // Hashes which bodies and joints the simulation holds, with its scale, so a state restores only into a simulation that holds the same. The target joints stay out, since grabbers make and drop them.
    // The pointer is null unless the backend names the capability `snapshots`.
    HaylenResult (*computeLayoutHash)(void* self, uint64_t* result, HaylenError* error);
    // Makes a body of options that the world checked, failing with `invalid` and a sentence that says what to change when the simulation cannot build a part of the shape at its scale, which leaves no body behind.
    HaylenResult (*addBody)(void* self, const HaylenPhysics2DSimulation2DBodyOptions* options, HaylenHandle* result, HaylenError* error);
    // Destroys a body with its joints.
    void (*removeBody)(void* self, HaylenHandle body);
    // Tells whether a body lives.
    bool (*isBodyValid)(void* self, HaylenHandle body);
    // Returns the place of a body below the count of bodies that the simulation ever held at once, which the world keeps data of each body at.
    uint64_t (*getBodySlot)(void* self, HaylenHandle body);
    // Returns how a body moves.
    uint32_t (*getBodyType)(void* self, HaylenHandle body);
    // Changes how a body moves.
    void (*setBodyType)(void* self, HaylenHandle body, uint32_t value);
    // Returns where a body stands.
    void (*getBodyTransform)(void* self, HaylenHandle body, HaylenPhysics2DSimulation2DBodyTransform* result);
    // Moves a body at once.
    HaylenResult (*setBodyTransform)(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyTransform* value, HaylenError* error);
    // Gives a body the velocities that bring it to the target in the time.
    HaylenResult (*moveBody)(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyTransform* target, float seconds, HaylenError* error);
    // Returns a vector of a body.
    HaylenVec2 (*getBodyVector)(void* self, HaylenHandle body, uint32_t which);
    // Sets the velocity of the center of mass of a body.
    void (*setBodyLinearVelocity)(void* self, HaylenHandle body, HaylenVec2 value);
    // Returns a number of a body.
    float (*getBodyValue)(void* self, HaylenHandle body, uint32_t which);
    // Sets a number of a body.
    void (*setBodyValue)(void* self, HaylenHandle body, uint32_t which, float value);
    // Tells whether a switch of a body is on.
    bool (*hasBodyFlag)(void* self, HaylenHandle body, uint32_t which);
    // Turns a switch of a body on.
    void (*enableBodyFlag)(void* self, HaylenHandle body, uint32_t which);
    // Turns a switch of a body off.
    void (*disableBodyFlag)(void* self, HaylenHandle body, uint32_t which);
    // Tells whether a body was made with fast rotation, which only `addBody` sets.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The world keeps the option that the body was made with."
    HaylenResult (*hasFastRotation)(void* self, HaylenHandle body, bool* result, HaylenError* error);
    // Returns the motions that a body never makes.
    // The pointer is null unless the backend names the capability `motionLocks`.
    void (*getMotionLocks)(void* self, HaylenHandle body, HaylenPhysics2DSimulation2DMotionLocks* result);
    // Sets the motions that a body never makes.
    // The pointer is null unless the backend names the capability `motionLocks`.
    HaylenResult (*setMotionLocks)(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DMotionLocks* value, HaylenError* error);
    // Returns the mass of a body.
    void (*getMassData)(void* self, HaylenHandle body, HaylenPhysics2DSimulation2DMassData* result);
    // Sets the mass of a body.
    // The pointer is null unless the backend names the capability `massSettings`.
    HaylenResult (*setMassData)(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DMassData* value, HaylenError* error);
    // Takes the mass, the center of mass and the inertia of a body from its parts again.
    // The pointer is null unless the backend names the capability `massSettings`.
    HaylenResult (*resetMass)(void* self, HaylenHandle body, HaylenError* error);
    // Returns the velocity of a point of a body.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The world works the velocity out from the velocities and the center of mass of the body."
    HaylenResult (*getVelocityAt)(void* self, HaylenHandle body, HaylenVec2 point, HaylenVec2* result, HaylenError* error);
    // Applies a force or an impulse to a body.
    HaylenResult (*pushBody)(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DPush* push, HaylenError* error);
    // Applies a torque or an angular impulse to a body.
    HaylenResult (*turnBody)(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DTurn* turn, HaylenError* error);
    // Lets a body pass through every one-way platform for the time and wakes it, and through a platform it is still inside after that until it leaves it.
    // The pointer is null unless the backend names the capability `oneWayPlatforms`.
    HaylenResult (*setDroppingThrough)(void* self, HaylenHandle body, float seconds, HaylenError* error);
    // Tells whether a body passes through one-way platforms now.
    // The pointer is null unless the backend names the capability `oneWayPlatforms`.
    bool (*isDroppingThrough)(void* self, HaylenHandle body);
    // Builds the parts of a new shape or sensor flag of a body again, which give the body the mass of their density and area, or gives the parts it has a new material, filter or events, failing with `invalid` as `addBody` does and leaving the body with the shape it had.
    HaylenResult (*setBodyShape)(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyShape* shape, HaylenError* error);
    // Takes the compound of a body without the children at the removed indices and with new children at its end, destroying and building only the parts of those, so the contacts of the other children go on, whose indices move down to where they stand in the compound. It fails with `invalid` as `addBody` does and then leaves the body with the shape it had.
    // The pointer is null unless the backend names the capability `mutableCompounds`.
    HaylenResult (*changeChildren)(void* self, HaylenHandle body, HaylenHandle compound, const uint32_t* removed, size_t removedCount, uint32_t added, HaylenError* error);
    // Writes the bodies inside the sensor parts of a body now into the sink, each once.
    // The pointer is null unless the backend names the capability `contacts`.
    HaylenResult (*collectOverlaps)(void* self, HaylenHandle body, HaylenSink bodies, HaylenError* error);
    // Returns the bounds of the parts of a body in the world.
    HaylenRect (*getBodyBounds)(void* self, HaylenHandle body);
    // Writes the contacts of the parts of a body that touch now into the sink, each read from the body, which comes first.
    // The pointer is null unless the backend names the capability `contacts`.
    HaylenResult (*readBodyContacts)(void* self, HaylenHandle body, HaylenSink contacts, HaylenError* error);
    // Tells whether a part of a body touches another body now.
    // The pointer is null unless the backend names the capability `contacts`.
    HaylenResult (*isTouching)(void* self, HaylenHandle body, bool* result, HaylenError* error);
    // Writes the outlines of the parts of a body in the world into the sink.
    // The pointer is null unless the backend names the capability `shapeParts`.
    HaylenResult (*readBodyOutlines)(void* self, HaylenHandle body, HaylenSink outlines, HaylenError* error);
    // Writes the parts of a body into the sink.
    // The pointer is null unless the backend names the capability `shapeParts`.
    HaylenResult (*readParts)(void* self, HaylenHandle body, uint32_t space, HaylenSink parts, HaylenError* error);
    // Writes the parts of every body whose bounds overlap the rectangle into the sink, sensors and every category included.
    // The pointer is null unless the backend names the capability `shapeParts`.
    HaylenResult (*overlapParts)(void* self, HaylenRect area, uint32_t space, HaylenSink parts, HaylenError* error);
    // Pushes a circle, capsule or polygon part with the air that passes it, by the size it shows that air, and turns the lift of the push across the wind.
    // The pointer is null unless the backend names the capability `shapeParts`.
    HaylenResult (*applyWind)(void* self, HaylenHandle part, const HaylenPhysics2DSimulation2DWind* wind, HaylenError* error);
    // Returns the point of the solid parts of a body closest to a point.
    // The pointer is null unless the backend names the capability `shapeParts`.
    HaylenResult (*getClosestPoint)(void* self, HaylenHandle body, HaylenVec2 point, HaylenPhysics2DSimulation2DClosestPoint* result, HaylenError* error);
    // Tells whether a convex polygon of at most 8 corners is wide enough to make a part of a body at the scale of the world.
    // The pointer is null unless the backend names the capability `shapeParts`.
    HaylenResult (*isSolidPolygon)(void* self, const HaylenVec2* points, size_t pointsCount, bool* result, HaylenError* error);
    // Turns a point in the space of a body into the world.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The world works the point out from the transform of the body."
    HaylenResult (*toWorldPoint)(void* self, HaylenHandle body, HaylenVec2 local, HaylenVec2* result, HaylenError* error);
    // Turns a point in the world into the space of a body.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The world works the point out from the transform of the body."
    HaylenResult (*toLocalPoint)(void* self, HaylenHandle body, HaylenVec2 point, HaylenVec2* result, HaylenError* error);
    // Turns a vector in the space of a body into the world.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The world works the vector out from the rotation of the body."
    HaylenResult (*toWorldVector)(void* self, HaylenHandle body, HaylenVec2 local, HaylenVec2* result, HaylenError* error);
    // Makes a joint of options that the world checked, failing with `invalid` and a sentence that says what to change for a joint that the simulation cannot hold at its scale.
    // The pointer is null unless the backend names the capability `joints`.
    HaylenResult (*addJoint)(void* self, const HaylenPhysics2DSimulation2DJointOptions* options, HaylenHandle* result, HaylenError* error);
    // Destroys a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*removeJoint)(void* self, HaylenHandle joint);
    // Tells whether a joint lives.
    // The pointer is null unless the backend names the capability `joints`.
    bool (*isJointValid)(void* self, HaylenHandle joint);
    // Returns what a joint keeps.
    // The pointer is null unless the backend names the capability `joints`.
    uint32_t (*getJointType)(void* self, HaylenHandle joint);
    // Returns the bodies of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getJointBodies)(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DJointBodies* result);
    // Tells whether a joint holds its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    bool (*isJointEnabled)(void* self, HaylenHandle joint);
    // Lets a joint hold its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    void (*enableJoint)(void* self, HaylenHandle joint);
    // Lets a joint free its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    void (*disableJoint)(void* self, HaylenHandle joint);
    // Writes the joints of a body into the sink.
    // The pointer is null unless the backend names the capability `joints`.
    void (*collectBodyJoints)(void* self, HaylenHandle body, HaylenSink joints);
    // Returns a number of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    float (*getJointValue)(void* self, HaylenHandle joint, uint32_t which);
    // Sets a number of a joint and wakes its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    void (*setJointValue)(void* self, HaylenHandle joint, uint32_t which, float value);
    // Returns a point or a vector of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    HaylenVec2 (*getJointVector)(void* self, HaylenHandle joint, uint32_t which);
    // Sets a point or a vector of a joint and wakes its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    void (*setJointVector)(void* self, HaylenHandle joint, uint32_t which, HaylenVec2 value);
    // Returns the load that a joint holds.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getJointLoad)(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DLoad* result);
    // Returns the spring of the constraint of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getConstraintSpring)(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DSpring* result);
    // Sets the spring of the constraint of a joint and wakes its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    HaylenResult (*setConstraintSpring)(void* self, HaylenHandle joint, const HaylenPhysics2DSimulation2DSpring* value, HaylenError* error);
    // Returns the spring of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getJointSpring)(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DSpring* result);
    // Sets the spring of a joint and wakes its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    HaylenResult (*setJointSpring)(void* self, HaylenHandle joint, const HaylenPhysics2DSimulation2DSpring* value, HaylenError* error);
    // Returns the motor of a joint.
    // The pointer is null unless the backend names the capability `joints`.
    void (*getJointMotor)(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DMotor* result);
    // Sets the motor of a joint and wakes its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    HaylenResult (*setJointMotor)(void* self, HaylenHandle joint, const HaylenPhysics2DSimulation2DMotor* value, HaylenError* error);
    // Sets the limits of a joint, turns them on and wakes its bodies.
    // The pointer is null unless the backend names the capability `joints`.
    void (*setJointLimits)(void* self, HaylenHandle joint, float lower, float upper);
    // Makes the motion of a character around its kinematic body of options that the character checked.
    // The pointer is null unless the backend names the capability `characters`.
    HaylenResult (*createCharacter)(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DCharacterOptions* options, HaylenObject* result, HaylenError* error);
    // Returns the closest hit of a ray, or any hit, where a ray never hits a part it starts inside.
    // The pointer is null unless the backend names the capability `rayQueries`.
    HaylenResult (*castRay)(void* self, const HaylenPhysics2DSimulation2DRay* ray, uint32_t collect, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DSimulation2DHit* result, HaylenError* error);
    // Writes every hit of a ray into the sink in no order.
    // The pointer is null unless the backend names the capability `rayQueries`.
    HaylenResult (*castRayAll)(void* self, const HaylenPhysics2DSimulation2DRay* ray, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Returns the closest hit of a shape that moves, or any hit, where a shape hits what it overlaps where it starts at the distance 0 with a zero normal.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*castShape)(void* self, const HaylenPhysics2DSimulation2DShapeCast* cast, uint32_t collect, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DSimulation2DHit* result, HaylenError* error);
    // Writes every hit of a shape that moves into the sink in no order.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*castShapeAll)(void* self, const HaylenPhysics2DSimulation2DShapeCast* cast, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Writes the bodies that a shape overlaps where it stands into the sink, each once, in the order of their first part that the query found.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*overlapShape)(void* self, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* transform, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies with a part that holds the point into the sink, each once.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*queryPoint)(void* self, HaylenVec2 point, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies with a part that overlaps the circle into the sink, each once.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*queryCircle)(void* self, const HaylenPhysics2DSimulation2DCircle* circle, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies with a part whose bounds overlap the rectangle into the sink, each once.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*queryRect)(void* self, HaylenRect area, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies with a part within the radius of the point into the sink, each once and nearest first, where bodies that hold the point come first.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*pick)(void* self, HaylenVec2 point, float radius, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes each body other than the searching one that has a part whose category shares a bit with the mask and whose bounds reach within the reach of the center into the sink.
    // The pointer is null unless the backend names the capability `shapeQueries`.
    HaylenResult (*findBodies)(void* self, const HaylenPhysics2DSimulation2DSearch* search, HaylenSink found, HaylenError* error);
    // Returns the body of the first part on a line whose category shares a bit with the mask, other than the parts of the bodies that the line skips, or 0.
    // The pointer is null unless the backend names the capability `rayQueries`.
    HaylenResult (*castLine)(void* self, const HaylenPhysics2DSimulation2DLine* line, HaylenHandle* result, HaylenError* error);
    // Returns the category of the first part of a body, or 0 for a body without parts.
    uint32_t (*getBodyCategory)(void* self, HaylenHandle body);
    // Ends the simulation with its bodies, joints and parts, which the world calls once.
    void (*release)(void* self);
} HaylenPhysics2DSimulation2DTable;

// A physics engine that simulates 2D worlds, such as the built-in `box2d` or the solver of a plugin, which `Backends2D` holds by name.
typedef struct HaylenPhysics2DBackend2DTable {
    // Returns the name that the app chooses the backend by, which stays the same while the backend lives.
    HaylenString (*getName)(void* self);
    // Returns what the simulations of the backend offer besides the bodies, which stays the same while the backend lives.
    // The pointer may be null. The backend simulates the bodies alone.
    void (*getCapabilities)(void* self, HaylenPhysics2DPhysicsCapabilities2D* result);
    // Makes the simulation of a new world with settings that the world checked, which steps on the jobs of the engine with the threads of the settings, or on the thread that steps it alone with one thread.
    HaylenResult (*createSimulation)(void* self, const HaylenPhysics2DSimulation2DSettings* options, HaylenObject* result, HaylenError* error);
} HaylenPhysics2DBackend2DTable;

// Runs at a phase of every step of a world, such as a plugin that pushes the bodies of a world before it advances. The hook may call every function of `Worlds2D`, `Bodies2D`, `Joints2D`, `Characters2D`, `Vehicles2D` and `Ragdolls2D` on the world: it casts rays, moves and pushes bodies, drives joints and vehicles and changes the gravity. Hooks run in the order in which they were added, so the same steps reach the same state on every device.
typedef struct HaylenPhysics2DStepHook2DTable {
    // Runs at the phase of the step.
    HaylenResult (*run)(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error);
} HaylenPhysics2DStepHook2DTable;

// A part of a plugin that acts on a world in its steps and keeps a state of its own besides the bodies and joints of the world, which the world joins to its saved state, its layout and its state hash, so a restore brings the helper back with the bodies and the steps after it run as they ran after the save.
typedef struct HaylenPhysics2DWorldHelper2DTable {
    // Writes the state of the helper into the sink.
    void (*saveState)(void* self, HaylenSink bytes);
    // Takes back what `saveState` wrote from the front of the bytes and returns how many it read, failing with `invalid` for bytes that end first.
    HaylenResult (*restoreState)(void* self, HaylenBytes state, uint64_t* result, HaylenError* error);
    // Mixes what a state needs to match before it restores, such as the kind of the helper, into a 64-bit FNV-1a hash and returns it.
    uint64_t (*hashLayout)(void* self, uint64_t hash);
    // Mixes the state bit for bit into a 64-bit FNV-1a hash and returns it.
    uint64_t (*hashState)(void* self, uint64_t hash);
} HaylenPhysics2DWorldHelper2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DBackends2DTable`.
static const char HAYLEN_PHYSICS2D_BACKENDS2D_SERVICE[] = "haylen.physics2d.Backends2D";

// The backends that simulate the 2D worlds of an app, by name, with the built-in `box2d` among them. The key `physics2d.backend` of `haylen.json` chooses the backend of new worlds, which is the first one added without it, and a backend that leaves destroys the worlds that it simulates.
typedef struct HaylenPhysics2DBackends2DTable {
    // Adds a backend under the owner, failing with `invalid` for a name that another backend holds.
    HaylenResult (*add)(void* self, HaylenObject backend, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a backend and destroys the worlds that it simulates.
    HaylenResult (*remove)(void* self, HaylenHandle backend, HaylenError* error);
    // Returns the backend of a name, such as the built-in `box2d` that a backend of a plugin wraps, which stays valid while the backend is added.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenPhysics2DBackends2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DBodies2DTable`.
static const char HAYLEN_PHYSICS2D_BODIES2D_SERVICE[] = "haylen.physics2d.Bodies2D";

// The bodies of the 2D worlds, such as the body that a component `body2d` of a node built, which plugins read, move and push. A body is known by its world and its handle, as the hits and the events of `Worlds2D` name it, and a body that was destroyed fails with `stale`. The type, the shape, the material and the filter of the body of a node are properties of its component, which `haylen.nodes.Trees` sets.
typedef struct HaylenPhysics2DBodies2DTable {
    // Returns the body that the component `body2d` of a node built. The component builds its body at the next frame after it was added, so a node that is new has none yet.
    HaylenResult (*findOfNode)(void* self, uint64_t tree, uint64_t node, HaylenPhysics2DBodies2DBodyOfNode* result, HaylenError* error);
    // Returns the node whose component `body2d` built a body, such as the body that a ray hit.
    HaylenResult (*findNode)(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics2DBodies2DNodeOfBody* result, HaylenError* error);
    // Returns where a body stands.
    HaylenResult (*getTransform)(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics2DSimulation2DBodyTransform* result, HaylenError* error);
    // Places a body at once, which suits spawning and respawning. Bodies that push and carry others move with `moveTo`.
    HaylenResult (*setTransform)(void* self, HaylenHandle world, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyTransform* transform, HaylenError* error);
    // Gives a body the velocity that brings it to a transform after a time, normally one step, so a kinematic platform pushes and carries what touches it.
    HaylenResult (*moveTo)(void* self, HaylenHandle world, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyTransform* transform, float seconds, HaylenError* error);
    // Returns the velocity of the center of mass of a body.
    HaylenResult (*getLinearVelocity)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2* result, HaylenError* error);
    // Changes the velocity of the center of mass of a body.
    HaylenResult (*setLinearVelocity)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2 velocity, HaylenError* error);
    // Returns how fast a body turns.
    HaylenResult (*getAngularVelocity)(void* self, HaylenHandle world, HaylenHandle body, float* result, HaylenError* error);
    // Changes how fast a body turns.
    HaylenResult (*setAngularVelocity)(void* self, HaylenHandle world, HaylenHandle body, float velocity, HaylenError* error);
    // Returns the velocity of a point of the world that moves with a body, which includes its turn.
    HaylenResult (*getVelocityAt)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2 point, HaylenVec2* result, HaylenError* error);
    // Returns the mass of a body, which is zero for a body that no push moves.
    HaylenResult (*getMass)(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics2DBodies2DMass* result, HaylenError* error);
    // Pushes a dynamic body for the time of the next step, so a push that lasts applies its force before every step.
    HaylenResult (*applyForce)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2 force, const HaylenPhysics2DBodies2DPushOptions* options, HaylenError* error);
    // Changes the velocity of a dynamic body at once by an impulse divided by its mass, such as a jump or a blast.
    HaylenResult (*applyImpulse)(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2 impulse, const HaylenPhysics2DBodies2DPushOptions* options, HaylenError* error);
    // Turns a dynamic body for the time of the next step.
    HaylenResult (*applyTorque)(void* self, HaylenHandle world, HaylenHandle body, float torque, const HaylenPhysics2DBodies2DPushOptions* options, HaylenError* error);
    // Changes the turn of a dynamic body at once.
    HaylenResult (*applyAngularImpulse)(void* self, HaylenHandle world, HaylenHandle body, float impulse, HaylenError* error);
    // Tells whether a body moves or may move in the next step, while a body that came to rest sleeps until something wakes it.
    HaylenResult (*isAwake)(void* self, HaylenHandle world, HaylenHandle body, bool* result, HaylenError* error);
    // Wakes a body, so the next step moves it.
    HaylenResult (*wake)(void* self, HaylenHandle world, HaylenHandle body, HaylenError* error);
    // Puts a body to sleep, which stops it until something wakes it, such as a push or a body that touches it.
    HaylenResult (*sleep)(void* self, HaylenHandle world, HaylenHandle body, HaylenError* error);
    // Returns a body as an object of the registered type `Body2D`, whose every property `haylen.core.Types` reads and writes and which reaches a script as a [`Body2D`](../lua-api/physics2d.md#body2d). The object is valid until the next call of this function. A script receives the body once it holds its world, which `physics2d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenHandle body, HaylenInstance* result, HaylenError* error);
    // Returns the body that a script or another plugin hands over as an object of the registered type `Body2D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenPhysics2DBodies2DBodyOfNode* result, HaylenError* error);
} HaylenPhysics2DBodies2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DCharacters2DTable`.
static const char HAYLEN_PHYSICS2D_CHARACTERS2D_SERVICE[] = "haylen.physics2d.Characters2D";

// The characters of the 2D worlds, of two kinds, which plugins make and move, whoever made them: a plugin, a script or C++. A character that walks is an upright capsule or a circle that moves by the displacements that a plugin asks for and slides along what it hits. It stands still on slopes it can climb, steps onto ledges, rides the bodies it stands on, pushes dynamic bodies and passes one-way platforms from their closed side. A kinematic body follows it, so rays, sensors and other bodies meet it. A rigid character is a dynamic body that keeps upright, which the solver moves and pushes as any other body. A character that a plugin made goes when the plugin releases it, when its owner ends or when its world ends, and the handle of a character that is gone fails with `stale`. A function that the kind of a character lacks fails with `invalid`. The state of both kinds joins the saved states and the state hash of their world.
typedef struct HaylenPhysics2DCharacters2DTable {
    // Returns the options that a character of a script has by default, whose filter meets every category, without a shape, which a plugin changes before `create`.
    void (*getDefaultOptions)(void* self, HaylenPhysics2DSimulation2DCharacterOptions* result);
    // Returns the options that a rigid character of a script has by default, without a shape, which a plugin changes before `createRigid`.
    void (*getDefaultRigidOptions)(void* self, HaylenPhysics2DCharacters2DRigidOptions* result);
    // Makes a character in a world. Every option counts as it is, so a plugin takes them from `getDefaultOptions` and changes what it needs. The errors of the values are those of the characters of scripts.
    HaylenResult (*create)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DSimulation2DCharacterOptions* options, HaylenHandle* result, HaylenError* error);
    // Makes a rigid character in a world. The errors of the values are those of the rigid characters of scripts.
    HaylenResult (*createRigid)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DCharacters2DRigidOptions* options, HaylenHandle* result, HaylenError* error);
    // Takes a character and its body out of the world, also one that a script made.
    HaylenResult (*release)(void* self, HaylenHandle character, HaylenError* error);
    // Writes every character of a world into the sink, whoever made it, in the order they were made. A character has one handle for as long as it lives.
    HaylenResult (*listCharacters)(void* self, HaylenHandle world, HaylenSink characters, HaylenError* error);
    // Returns the character that a body moves with, such as the body that a ray hit.
    HaylenResult (*findOfBody)(void* self, HaylenHandle world, HaylenHandle body, HaylenHandle* result, HaylenError* error);
    // Tells whether a character is a rigid one, which the steps of its world move.
    HaylenResult (*isRigid)(void* self, HaylenHandle character, bool* result, HaylenError* error);
    // Moves a character that walks by a displacement, sliding along what it hits, normally once in each step with its velocity times the length of the step, gravity included. The ground carries the character by the way that it goes in the coming step, so both arrive together once the world stepped.
    HaylenResult (*move)(void* self, HaylenHandle character, HaylenVec2 delta, HaylenVec2* result, HaylenError* error);
    // Takes out of a velocity what pushes into the ground, the walls and the ceilings of the last move, which stops a fall on landing and a jump at a ceiling.
    HaylenResult (*clip)(void* self, HaylenHandle character, HaylenVec2 velocity, HaylenVec2* result, HaylenError* error);
    // Lets a character fall through every one-way platform for a time, and through a platform that it is still inside after that until it leaves it.
    HaylenResult (*dropThrough)(void* self, HaylenHandle character, float seconds, HaylenError* error);
    // Returns the velocity of a rigid character, which gravity and the bodies that it met changed.
    HaylenResult (*getVelocity)(void* self, HaylenHandle character, HaylenVec2* result, HaylenError* error);
    // Changes the velocity of a rigid character, such as from the stick of a gamepad in each step or for a jump.
    HaylenResult (*setVelocity)(void* self, HaylenHandle character, HaylenVec2 velocity, HaylenError* error);
    // Places a character and its body at once.
    HaylenResult (*setPosition)(void* self, HaylenHandle character, HaylenVec2 position, HaylenError* error);
    // Returns where a character that walks stands and what it touches since its last move. The place of a rigid character is that of its body.
    HaylenResult (*getState)(void* self, HaylenHandle character, HaylenPhysics2DCharacterMotion2DState* result, HaylenError* error);
    // Returns the ground under the feet of a character, whose velocity a jump from a moving platform keeps. A rigid character stands on what the last step left it on.
    HaylenResult (*getGround)(void* self, HaylenHandle character, HaylenPhysics2DCharacterMotion2DGround* result, HaylenError* error);
    // Gives a character another shape unless it would overlap what stands around it, such as standing up under a low ceiling. Its place, its velocity and its mass stay. A character that walks takes a circle or an upright capsule.
    HaylenResult (*switchShape)(void* self, HaylenHandle character, HaylenHandle shape, bool* result, HaylenError* error);
    // Returns the body of a character: the kinematic body that follows one that walks, which the queries that look around the character ignore, or the dynamic body that a rigid character is.
    HaylenResult (*getBody)(void* self, HaylenHandle character, HaylenHandle* result, HaylenError* error);
    // Changes the steepest slope that a character walks up and how far below its feet it sticks to the floor.
    HaylenResult (*configure)(void* self, HaylenHandle character, const HaylenPhysics2DCharacterMotion2DOptions* options, HaylenError* error);
    // Changes the steepest slope of a rigid character, while its other settings are those of its body.
    HaylenResult (*configureRigid)(void* self, HaylenHandle character, const HaylenPhysics2DCharacters2DRigidSettings* options, HaylenError* error);
    // Returns a character as an object of the registered type `Character2D` or `RigidCharacter2D`, whose every property `haylen.core.Types` reads and writes and which reaches a script as a [`Character2D`](../lua-api/physics2d.md#character2d) or a [`RigidCharacter2D`](../lua-api/physics2d.md#rigidcharacter2d). The object is valid while the character lives. A script receives the character once it holds its world, which `physics2d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle character, HaylenInstance* result, HaylenError* error);
    // Returns the character that a script or another plugin hands over as an object of the registered type `Character2D` or `RigidCharacter2D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenHandle* result, HaylenError* error);
} HaylenPhysics2DCharacters2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DForceFields2DTable`.
static const char HAYLEN_PHYSICS2D_FORCE_FIELDS2D_SERVICE[] = "haylen.physics2d.ForceFields2D";

// The force fields that plugins add to the 2D worlds: areas that push the bodies inside them in every step, such as a magnet, wind or water, without a call for each body, with the regions that they leave out. A field that was removed, or whose owner or world ended, fails with `stale`.
typedef struct HaylenPhysics2DForceFields2DTable {
    // Returns the options that a field has by default in a script, which a plugin changes before `add`. They hold no area.
    void (*getDefaultOptions)(void* self, HaylenPhysics2DForceFields2DOptions* result);
    // Adds a field to a world. The errors of its values are those of the fields of scripts, such as an area without a size or an exclusion without one.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DForceFields2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Changes every option of a field, such as the regions that it leaves out while a door opens, and wakes the bodies that it reached and the ones that it reaches. An exclusion that the field held already leaves once its body was removed.
    HaylenResult (*configure)(void* self, HaylenHandle field, const HaylenPhysics2DForceFields2DOptions* options, HaylenError* error);
    // Returns where a field lies and how many bodies it acts on.
    HaylenResult (*getState)(void* self, HaylenHandle field, HaylenPhysics2DForceFields2DState* result, HaylenError* error);
    // Removes a field and wakes the bodies that rested in it.
    HaylenResult (*remove)(void* self, HaylenHandle field, HaylenError* error);
} HaylenPhysics2DForceFields2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DJoints2DTable`.
static const char HAYLEN_PHYSICS2D_JOINTS2D_SERVICE[] = "haylen.physics2d.Joints2D";

// The joints of the 2D worlds, which plugins add between bodies, such as those that the `body2d` components of nodes built, read and drive. A joint is known by its world and its handle, and one that was removed, that broke or whose body is gone fails with `stale`. A number, a vector or a motor that the type of the joint lacks fails with `invalid` and a sentence that names the types that have it.
typedef struct HaylenPhysics2DJoints2DTable {
    // Adds a joint between two bodies, or between a body and the world. The errors of its values are those of the joints of scripts, such as a lower limit above the upper one.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DJoints2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Removes a joint, also one that a script added, and wakes its bodies.
    HaylenResult (*remove)(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error);
    // Writes the joints of a body into the sink, whoever added them.
    HaylenResult (*listJoints)(void* self, HaylenHandle world, HaylenHandle body, HaylenSink joints, HaylenError* error);
    // Returns what a joint keeps.
    HaylenResult (*getType)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t* result, HaylenError* error);
    // Returns the bodies of a joint.
    HaylenResult (*getBodies)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DJointBodies* result, HaylenError* error);
    // Tells whether a joint holds its bodies.
    HaylenResult (*isEnabled)(void* self, HaylenHandle world, HaylenHandle joint, bool* result, HaylenError* error);
    // Lets a joint hold its bodies again.
    HaylenResult (*enable)(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error);
    // Lets a joint free its bodies until `enable`.
    HaylenResult (*disable)(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error);
    // Returns the force and the torque that a joint held its bodies with in the last step.
    HaylenResult (*getLoad)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DLoad* result, HaylenError* error);
    // Returns what breaks a joint.
    HaylenResult (*getBreakLimits)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DJoints2DBreakLimits* result, HaylenError* error);
    // Changes what breaks a joint.
    HaylenResult (*setBreakLimits)(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics2DJoints2DBreakLimits* limits, HaylenError* error);
    // Returns a number of a joint, such as the angle of a hinge. The break limits come from `getBreakLimits`.
    HaylenResult (*getValue)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, float* result, HaylenError* error);
    // Changes the rest length of a distance joint or the angular offset of a motor joint and wakes the bodies of the joint. The other numbers only read, and the break limits change through `setBreakLimits`.
    HaylenResult (*setValue)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, float value, HaylenError* error);
    // Returns a point or a vector of a joint, such as the two points that a rope is drawn between.
    HaylenResult (*getVector)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, HaylenVec2* result, HaylenError* error);
    // Changes the target of a target joint or the linear offset of a motor joint and wakes the bodies. The points only read.
    HaylenResult (*setVector)(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, HaylenVec2 value, HaylenError* error);
    // Changes both limits of a hinge, a slider, a wheel or a distance joint, turns them on and wakes the bodies.
    HaylenResult (*setLimits)(void* self, HaylenHandle world, HaylenHandle joint, float lower, float upper, HaylenError* error);
    // Returns the motor of a joint.
    HaylenResult (*getMotor)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DMotor* result, HaylenError* error);
    // Changes the motor of a joint and wakes its bodies, such as the wheels of a car that the player drives.
    HaylenResult (*setMotor)(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics2DSimulation2DMotor* motor, HaylenError* error);
    // Returns the spring of a joint.
    HaylenResult (*getSpring)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DSpring* result, HaylenError* error);
    // Changes the spring of a joint and wakes its bodies.
    HaylenResult (*setSpring)(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics2DSimulation2DSpring* spring, HaylenError* error);
    // Returns the spring that holds a joint together, which every type has.
    HaylenResult (*getConstraintSpring)(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DSpring* result, HaylenError* error);
    // Changes the spring that holds a joint together, where a softer one lets the joint give, and wakes its bodies.
    HaylenResult (*setConstraintSpring)(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics2DSimulation2DSpring* spring, HaylenError* error);
    // Returns a joint as an object of the registered type `Joint2D`, which `haylen.core.Types` reads and writes and which reaches a script as a [`Joint2D`](../lua-api/physics2d.md#joint2d). The object is valid until the next call of this function. A script receives the joint once it holds its world, which `physics2d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenHandle joint, HaylenInstance* result, HaylenError* error);
    // Returns the joint that a script or another plugin hands over as an object of the registered type `Joint2D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenPhysics2DJoints2DJointOfWorld* result, HaylenError* error);
} HaylenPhysics2DJoints2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DRagdolls2DTable`.
static const char HAYLEN_PHYSICS2D_RAGDOLLS2D_SERVICE[] = "haylen.physics2d.Ragdolls2D";

// The ragdolls of the 2D worlds, human figures seen from the side made of eleven capsules that hinges hold together, which plugins add and take apart, whoever made them: a plugin, a script or C++. A ragdoll is known by its world and the body of its root part, the chest, so it stays known while it loses an arm or a leg. Its bodies and its joints are those of `Bodies2D` and `Joints2D`. One that was removed or lost its chest fails with `stale`.
typedef struct HaylenPhysics2DRagdolls2DTable {
    // Returns the options that a ragdoll of a script has by default, which a plugin changes before `add`.
    void (*getDefaultOptions)(void* self, HaylenPhysics2DRagdolls2DOptions* result);
    // Adds a ragdoll to a world. The errors of its values are those of the ragdolls of scripts, such as a stiffness outside 0 to 1.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DRagdolls2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Takes the bodies and the joints of a ragdoll out of the world, also of one that a script added.
    HaylenResult (*remove)(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenError* error);
    // Writes every ragdoll of a world into the sink, whoever made it, in the order they were made.
    HaylenResult (*listRagdolls)(void* self, HaylenHandle world, HaylenSink ragdolls, HaylenError* error);
    // Returns the ragdoll that a body is a part of, such as the body of the arm that a ray hit.
    HaylenResult (*findOfBody)(void* self, HaylenHandle world, HaylenHandle body, HaylenHandle* result, HaylenError* error);
    // Returns a part of a ragdoll.
    HaylenResult (*getPart)(void* self, HaylenHandle world, HaylenHandle ragdoll, uint32_t part, HaylenPhysics2DRagdolls2DPartState* result, HaylenError* error);
    // Returns the mass of the parts of a ragdoll that live.
    HaylenResult (*getMass)(void* self, HaylenHandle world, HaylenHandle ragdoll, float* result, HaylenError* error);
    // Returns a ragdoll as an object of the registered type `Ragdoll2D`, whose every property `haylen.core.Types` reads and which reaches a script as a [`Ragdoll2D`](../lua-api/physics2d.md#ragdoll2d). The object is valid until the next call of this function. A script receives the ragdoll once it holds its world, which `physics2d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenHandle ragdoll, HaylenInstance* result, HaylenError* error);
    // Returns the ragdoll that a script or another plugin hands over as an object of the registered type `Ragdoll2D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenPhysics2DRagdolls2DRagdollOfWorld* result, HaylenError* error);
} HaylenPhysics2DRagdolls2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DShapes2DTable`.
static const char HAYLEN_PHYSICS2D_SHAPES2D_SERVICE[] = "haylen.physics2d.Shapes2D";

// The collision shapes of 2D physics as handles. Plugins make them for the shape casts and overlaps of `Worlds2D`, and a backend of a plugin reads the geometry of the shapes of bodies and queries. A shape never changes. The handle of a shape that a plugin made stays valid until `release`, and one that the engine hands a backend while a body or a query holds the shape.
typedef struct HaylenPhysics2DShapes2DTable {
    // Makes a shape. The errors of its values are those of the shapes of scripts, such as a polygon whose sides cross.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenPhysics2DShapes2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a shape that `create` made, which the compounds that hold it keep.
    HaylenResult (*release)(void* self, HaylenHandle shape, HaylenError* error);
    // Returns the geometry of a shape.
    HaylenResult (*getShape)(void* self, HaylenHandle shape, HaylenPhysics2DShapes2DShape* result, HaylenError* error);
    // Writes the points of a polygon or a chain into the sink.
    HaylenResult (*readPoints)(void* self, HaylenHandle shape, HaylenSink points, HaylenError* error);
    // Writes the corners of one convex piece of a polygon into the sink, at most 8 of them.
    HaylenResult (*readPiece)(void* self, HaylenHandle shape, uint32_t piece, HaylenSink points, HaylenError* error);
    // Returns a child of a compound.
    HaylenResult (*getChild)(void* self, HaylenHandle shape, uint32_t index, HaylenPhysics2DShapes2DChild* result, HaylenError* error);
} HaylenPhysics2DShapes2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DSoundOcclusions2DTable`.
static const char HAYLEN_PHYSICS2D_SOUND_OCCLUSIONS2D_SERVICE[] = "haylen.physics2d.SoundOcclusions2D";

// The occlusions of sounds that plugins add to the 2D worlds, which muffle the voices of the mixer that bodies hide from the listener, such as a sound behind a wall. After every step an occlusion casts five rays from the listener to each voice that it follows, and the share of them that hit a body sets the occlusion of the voice. An occlusion that was removed, or whose owner or world ended, fails with `stale`.
typedef struct HaylenPhysics2DSoundOcclusions2DTable {
    // Returns the options that an occlusion has by default in a script, which a plugin changes before `add`.
    void (*getDefaultOptions)(void* self, HaylenPhysics2DSoundOcclusions2DOptions* result);
    // Adds an occlusion to a world, which follows no voice yet. It fails with `unsupported` in an app without the plugin of audio.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DSoundOcclusions2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Changes every option of an occlusion.
    HaylenResult (*configure)(void* self, HaylenHandle occlusion, const HaylenPhysics2DSoundOcclusions2DOptions* options, HaylenError* error);
    // Follows a voice that plays in the plane of a 2D scene, until it ends. Following a voice twice does nothing.
    HaylenResult (*addVoice)(void* self, HaylenHandle occlusion, HaylenHandle voice, HaylenError* error);
    // Stops following a voice, which hears no obstacle again. A voice that the occlusion does not follow changes nothing.
    HaylenResult (*removeVoice)(void* self, HaylenHandle occlusion, HaylenHandle voice, HaylenError* error);
    // Returns the share of the rays to a voice that hit a body, smoothed, which is 0 for a voice that the occlusion does not follow.
    HaylenResult (*getBlocked)(void* self, HaylenHandle occlusion, HaylenHandle voice, float* result, HaylenError* error);
    // Removes an occlusion, whose voices hear no obstacle again.
    HaylenResult (*remove)(void* self, HaylenHandle occlusion, HaylenError* error);
} HaylenPhysics2DSoundOcclusions2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DVehicles2DTable`.
static const char HAYLEN_PHYSICS2D_VEHICLES2D_SERVICE[] = "haylen.physics2d.Vehicles2D";

// The vehicles of the 2D worlds, cars seen from the side on springs and cars seen from above on tires that grip and drift, which plugins add and drive, whoever made them: a plugin, a script or C++. A vehicle is known by its world and the body of its chassis, which `Bodies2D` moves. One that was removed, or that lost its chassis or a wheel, fails with `stale`. A function that the kind of a vehicle lacks fails with `invalid`.
typedef struct HaylenPhysics2DVehicles2DTable {
    // Returns the options that a vehicle seen from the side has by default in a script, which a plugin changes before `add`.
    void (*getDefaultOptions)(void* self, HaylenPhysics2DVehicles2DOptions* result);
    // Returns the options that a vehicle seen from above has by default in a script, which a plugin changes before `addTopDown`.
    void (*getDefaultTopDownOptions)(void* self, HaylenPhysics2DVehicles2DTopDownOptions* result);
    // Adds a vehicle seen from the side to a world. The errors of its values are those of the vehicles of scripts, such as a group that is not negative.
    HaylenResult (*add)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DVehicles2DOptions* options, HaylenHandle* result, HaylenError* error);
    // Adds a vehicle seen from above to a world, which has no gravity. The errors of its values are those of the vehicles of scripts, such as a front axle behind the rear one.
    HaylenResult (*addTopDown)(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DVehicles2DTopDownOptions* options, HaylenHandle* result, HaylenError* error);
    // Takes a vehicle and its bodies out of the world, also one that a script added.
    HaylenResult (*remove)(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenError* error);
    // Writes every vehicle of a world into the sink, whoever made it: those seen from the side first, and those of each kind in the order they were made.
    HaylenResult (*listVehicles)(void* self, HaylenHandle world, HaylenSink vehicles, HaylenError* error);
    // Tells where a vehicle is seen from.
    HaylenResult (*getKind)(void* self, HaylenHandle world, HaylenHandle vehicle, uint32_t* result, HaylenError* error);
    // Returns what the driver of a vehicle does, where the fields of the other kind of vehicle hold 0 and `false`.
    HaylenResult (*getInput)(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenPhysics2DVehicles2DInput* result, HaylenError* error);
    // Drives a vehicle until the next input. A value that is not finite fails with `invalid`.
    HaylenResult (*setInput)(void* self, HaylenHandle world, HaylenHandle vehicle, const HaylenPhysics2DVehicles2DInput* input, HaylenError* error);
    // Returns how a vehicle moves, such as for the sound of its engine or the smoke of its tires.
    HaylenResult (*getState)(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenPhysics2DVehicles2DState* result, HaylenError* error);
    // Returns the wheels of a vehicle seen from the side, such as to draw them. A vehicle seen from above has no wheels of its own and fails with `invalid`.
    HaylenResult (*getWheels)(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenPhysics2DVehicles2DWheels* result, HaylenError* error);
    // Returns a vehicle as an object of the registered type `Vehicle2D` or `TopDownVehicle2D`, whose every property `haylen.core.Types` reads and writes and which reaches a script as a [`Vehicle2D`](../lua-api/physics2d.md#vehicle2d) or a [`TopDownVehicle2D`](../lua-api/physics2d.md#topdownvehicle2d). The object is valid while the vehicle lives. A script receives the vehicle once it holds its world, which `physics2d.world` returns, and `nil` before that.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenHandle vehicle, HaylenInstance* result, HaylenError* error);
    // Returns the vehicle that a script or another plugin hands over as an object of the registered type `Vehicle2D` or `TopDownVehicle2D`.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenPhysics2DVehicles2DVehicleOfWorld* result, HaylenError* error);
} HaylenPhysics2DVehicles2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenPhysics2DWorlds2DTable`.
static const char HAYLEN_PHYSICS2D_WORLDS2D_SERVICE[] = "haylen.physics2d.Worlds2D";

// The 2D physics worlds that the plugin made for the worlds of nodes, as handles, with their gravity, the rays and shapes that ask what they hold, the events of their steps and the step hooks and helpers that plugins add to them. A step hook and a listener of `listen` run inside a step, where they may call every function of this service, of `Bodies2D`, of `Joints2D`, of `Characters2D`, of `Vehicles2D` and of `Ragdolls2D` on the world. While the backend itself advances the bodies, such as in a contact filter, those calls fail with `invalid`.
typedef struct HaylenPhysics2DWorlds2DTable {
    // Writes the worlds that live into the sink.
    void (*listWorlds)(void* self, HaylenSink worlds);
    // Returns the physics world of the world of nodes that holds a tree of 2D nodes, which the plugin makes with the settings of `physics2d` of `haylen.json` the first time something asks for it. The world ends with its world of nodes.
    HaylenResult (*getOfTree)(void* self, uint64_t tree, HaylenHandle* result, HaylenError* error);
    // Returns the gravity of a world.
    HaylenResult (*getGravity)(void* self, HaylenHandle world, HaylenVec2* result, HaylenError* error);
    // Changes the gravity of a world, which wakes its bodies.
    HaylenResult (*setGravity)(void* self, HaylenHandle world, HaylenVec2 gravity, HaylenError* error);
    // Moves a world by one step, with its step hooks and the listeners of its events. No world moves by itself, so whoever runs the simulation steps it, such as a network model that plays steps again after a restore. A world that the scripts of the app step moves by both.
    HaylenResult (*step)(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error);
    // Returns the closest hit of a ray.
    HaylenResult (*raycast)(void* self, HaylenHandle world, const HaylenPhysics2DSimulation2DRay* ray, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DWorlds2DHit* result, HaylenError* error);
    // Returns any hit of a ray, which stops at the first one that it finds and suits a line of sight.
    HaylenResult (*raycastAny)(void* self, HaylenHandle world, const HaylenPhysics2DSimulation2DRay* ray, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DWorlds2DHit* result, HaylenError* error);
    // Writes every hit of a ray into the sink, sorted from the start of the ray.
    HaylenResult (*raycastAll)(void* self, HaylenHandle world, const HaylenPhysics2DSimulation2DRay* ray, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Casts many rays in one call on the workers of the engine and writes the closest hit of each one, so thousands of rays cost a fraction of separate calls. The views hold floats of 32 bits, as the batches of rays of scripts do. It takes at most 1048576 rays.
    HaylenResult (*raycastBatch)(void* self, HaylenHandle world, varn_dataview* rays, const HaylenPhysics2DSimulation2DQueryFilter* filter, varn_dataview* hits, varn_dataview* bodies, HaylenError* error);
    // Returns the closest hit of a shape that moves from where it starts. A shape that overlaps a body where it starts hits it at the distance 0, and a shape that does not move hits nothing.
    HaylenResult (*castShape)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* start, HaylenVec2 motion, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DWorlds2DHit* result, HaylenError* error);
    // Returns any hit of a shape that moves, which stops at the first one that it finds.
    HaylenResult (*castShapeAny)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* start, HaylenVec2 motion, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DWorlds2DHit* result, HaylenError* error);
    // Writes every hit of a shape that moves into the sink, sorted from its start.
    HaylenResult (*castShapeAll)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* start, HaylenVec2 motion, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink hits, HaylenError* error);
    // Writes the bodies that a shape overlaps where it stands into the sink, each once.
    HaylenResult (*overlapShape)(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* transform, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies that hold a point into the sink, each once.
    HaylenResult (*queryPoint)(void* self, HaylenHandle world, HaylenVec2 point, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies that overlap a circle into the sink, each once.
    HaylenResult (*queryCircle)(void* self, HaylenHandle world, HaylenVec2 center, float radius, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies whose bounds overlap a rectangle into the sink, each once, which costs the least and may find a body whose shape stays outside.
    HaylenResult (*queryRect)(void* self, HaylenHandle world, HaylenRect area, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Writes the bodies within a radius of a point into the sink, each once and nearest first, which finds thin bodies under a finger.
    HaylenResult (*pick)(void* self, HaylenHandle world, HaylenVec2 point, float radius, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error);
    // Calls a function at the end of every step of a world that had events, with all of them in one list, until the owner ends or the world does. The bodies report the events that their switches ask for, such as `contactEvents` of `body2d`.
    HaylenResult (*listen)(void* self, HaylenHandle world, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Adds a hook that runs at a phase of every step of a world until it is removed, its owner ends or the world ends.
    HaylenResult (*addStepHook)(void* self, HaylenHandle world, uint32_t phase, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a hook.
    HaylenResult (*removeStepHook)(void* self, HaylenHandle hook, HaylenError* error);
    // Adds a helper whose state joins the saved states, the layout and the state hash of a world until it is removed, its owner ends or the world ends.
    HaylenResult (*addHelper)(void* self, HaylenHandle world, HaylenObject helper, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a helper.
    HaylenResult (*removeHelper)(void* self, HaylenHandle helper, HaylenError* error);
    // Makes the part that saves the state of a world, every body with its contacts, joints and helpers, exact to the bit, for `haylen.core.Snapshots` or a store of `haylen.core.SnapshotStores`. The part stays until its owner ends, so add it to the snapshots under the same owner.
    HaylenResult (*makeSnapshotPart)(void* self, HaylenHandle world, HaylenOwner owner, HaylenObject* result, HaylenError* error);
    // Adds a filter that takes part in the contacts of a world until it is removed, its owner ends or the world ends, such as the one of a wall that bodies pass from one side. The world asks its filters on the threads of its step, many at once and in the order they were added, after the rules of its groups. Two bodies touch only when every filter takes them, and each filter receives the material that the one before it left. The world asks again whenever the bodies of a contact move against each other, and a contact between bodies that rest against each other keeps the answer and the material it had. A filter calls nothing of the physics and answers by the bodies of the contact and by data of its own that stays the same during a step, so a step gives the same result however many threads run it and on every machine of a match.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The physics of the app take no contact filter of a plugin."
    HaylenResult (*addContactFilter)(void* self, HaylenHandle world, HaylenObject filter, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a contact filter, which the world never asks again. It fails with `invalid` while the bodies of the world move.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The physics of the app take no contact filter of a plugin."
    HaylenResult (*removeContactFilter)(void* self, HaylenHandle filter, HaylenError* error);
} HaylenPhysics2DWorlds2DTable;

#ifdef __cplusplus
}
#endif
