// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `7944d2093fc9cdbc08e94cb1cc4b7796148b28136c9de4995f4c7f98ccf83390`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"

#ifdef __cplusplus
extern "C" {
#endif

// The 2D navigation of the engine, which the built-in plugin `haylen.navigation2d` provides: the backends that bake the navigation meshes of an app from geometry and read their files, which plugins add and the app chooses by name, the part of each mesh that answers its queries, carves its obstacles and rebuilds its tiles, the part of each crowd that moves its agents over a mesh, and the meshes, the crowds and the agents of the app that plugins reach.

// How an agent crosses a link.
enum HaylenNavigation2DLinkKind2D { HAYLEN_NAVIGATION2D_LINK_KIND2D_JUMP = 0, HAYLEN_NAVIGATION2D_LINK_KIND2D_LADDER = 1, HAYLEN_NAVIGATION2D_LINK_KIND2D_TELEPORT = 2 };

// The cost of walking each of the 64 areas of a mesh and the areas that a search never enters.
typedef struct HaylenNavigation2DAreaCosts2D {
    HaylenStruct header;
    const float* costs;
    size_t costsCount;
    uint64_t excludedAreas;
} HaylenNavigation2DAreaCosts2D;

// The id of the type of `HaylenNavigation2DAreaCosts2D`, the hash of `haylen.navigation2d.AreaCosts2D`.
static const uint64_t HAYLEN_NAVIGATION2D_AREA_COSTS2D_TYPE = 0x67A858BCB979C3BBULL;

// A link between two points of a mesh that an agent crosses by its kind, such as a jump over a river.
typedef struct HaylenNavigation2DLink2D {
    HaylenStruct header;
    HaylenVec2 start;
    HaylenVec2 end;
    float radius;
    bool bidirectional;
    uint32_t kind;
    HaylenString area;
} HaylenNavigation2DLink2D;

// The id of the type of `HaylenNavigation2DLink2D`, the hash of `haylen.navigation2d.Link2D`.
static const uint64_t HAYLEN_NAVIGATION2D_LINK2D_TYPE = 0x1B5167B5A7EAE3A6ULL;

// The geometry that a mesh bakes from, which the engine checked: polygons with the area that each paints, in the order they paint, and the links.
typedef struct HaylenNavigation2DNavGeometry2D {
    HaylenStruct header;
    const HaylenString* areas;
    size_t areasCount;
    const float* points;
    size_t pointsCount;
    const uint32_t* polygons;
    size_t polygonsCount;
    const uint32_t* polygonAreas;
    size_t polygonAreasCount;
    const HaylenNavigation2DLink2D* links;
    size_t linksCount;
} HaylenNavigation2DNavGeometry2D;

// The id of the type of `HaylenNavigation2DNavGeometry2D`, the hash of `haylen.navigation2d.NavGeometry2D`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_GEOMETRY2D_TYPE = 0x798354829D7B1FE7ULL;

// How a mesh bakes, which the engine checked, in the units of the world.
typedef struct HaylenNavigation2DBakeSettings2D {
    HaylenStruct header;
    float tileSize;
    uint32_t maxObstacles;
    bool hasBounds;
    HaylenRect bounds;
} HaylenNavigation2DBakeSettings2D;

// The id of the type of `HaylenNavigation2DBakeSettings2D`, the hash of `haylen.navigation2d.BakeSettings2D`.
static const uint64_t HAYLEN_NAVIGATION2D_BAKE_SETTINGS2D_TYPE = 0x656096A9947B4056ULL;

// What a backend of 2D navigation offers besides the bake of its meshes, the nearest point and the paths, which every backend has. An app that asks for a capability that its backend does not name gets the error `unsupported`.
typedef struct HaylenNavigation2DNavigationCapabilities2D {
    HaylenStruct header;
    bool files;
    bool walls;
    bool randomPoints;
    bool obstacles;
    bool links;
    bool rebuilds;
    bool triangles;
    bool crowds;
    bool debugDrawing;
} HaylenNavigation2DNavigationCapabilities2D;

// The id of the type of `HaylenNavigation2DNavigationCapabilities2D`, the hash of `haylen.navigation2d.NavigationCapabilities2D`.
static const uint64_t HAYLEN_NAVIGATION2D_NAVIGATION_CAPABILITIES2D_TYPE = 0xE3DCE90DAA01E95AULL;

// What an agent of a crowd does.
enum HaylenNavigation2DCrowd2DAgentState { HAYLEN_NAVIGATION2D_CROWD2D_AGENT_STATE_WALKING = 0, HAYLEN_NAVIGATION2D_CROWD2D_AGENT_STATE_ON_LINK = 1, HAYLEN_NAVIGATION2D_CROWD2D_AGENT_STATE_INVALID = 2 };

// How carefully an agent picks a velocity that avoids the others.
enum HaylenNavigation2DCrowd2DAvoidance { HAYLEN_NAVIGATION2D_CROWD2D_AVOIDANCE_NONE = 0, HAYLEN_NAVIGATION2D_CROWD2D_AVOIDANCE_LOW = 1, HAYLEN_NAVIGATION2D_CROWD2D_AVOIDANCE_MEDIUM = 2, HAYLEN_NAVIGATION2D_CROWD2D_AVOIDANCE_HIGH = 3 };

// How an agent crosses a link.
enum HaylenNavigation2DCrowd2DLinkTraversal { HAYLEN_NAVIGATION2D_CROWD2D_LINK_TRAVERSAL_AUTOMATIC = 0, HAYLEN_NAVIGATION2D_CROWD2D_LINK_TRAVERSAL_MANUAL = 1 };

// The size of a crowd, which the engine checked.
typedef struct HaylenNavigation2DCrowd2DOptions {
    HaylenStruct header;
    uint32_t maxAgents;
    float maxAgentRadius;
    uint32_t pathBudget;
} HaylenNavigation2DCrowd2DOptions;

// The id of the type of `HaylenNavigation2DCrowd2DOptions`, the hash of `haylen.navigation2d.Crowd2D.Options`.
static const uint64_t HAYLEN_NAVIGATION2D_CROWD2D_OPTIONS_TYPE = 0xC1F9E12F3F864D97ULL;

// An agent that the engine checked, in the units of the world and seconds.
typedef struct HaylenNavigation2DCrowd2DAgent {
    HaylenStruct header;
    HaylenVec2 position;
    float radius;
    float maxSpeed;
    float maxAcceleration;
    float collisionRange;
    float pathOptimizationRange;
    float separationWeight;
    uint32_t avoidance;
    bool anticipateTurns;
    bool optimizeVisibility;
    bool optimizeTopology;
    bool separation;
    uint32_t filter;
    uint32_t linkTraversal;
    float climbSpeed;
} HaylenNavigation2DCrowd2DAgent;

// The id of the type of `HaylenNavigation2DCrowd2DAgent`, the hash of `haylen.navigation2d.Crowd2D.Agent`.
static const uint64_t HAYLEN_NAVIGATION2D_CROWD2D_AGENT_TYPE = 0xD6A278BF95EDD550ULL;

// Where an agent is and what it does.
typedef struct HaylenNavigation2DCrowd2DAgentFacts {
    HaylenStruct header;
    HaylenVec2 position;
    HaylenVec2 velocity;
    uint32_t state;
    bool partial;
    bool hasTarget;
    HaylenVec2 target;
} HaylenNavigation2DCrowd2DAgentFacts;

// The id of the type of `HaylenNavigation2DCrowd2DAgentFacts`, the hash of `haylen.navigation2d.Crowd2D.AgentFacts`.
static const uint64_t HAYLEN_NAVIGATION2D_CROWD2D_AGENT_FACTS_TYPE = 0x5A021E21D2BC05E7ULL;

// An agent with its position and velocity.
typedef struct HaylenNavigation2DCrowd2DAgentMotion {
    HaylenStruct header;
    uint32_t agent;
    HaylenVec2 position;
    HaylenVec2 velocity;
} HaylenNavigation2DCrowd2DAgentMotion;

// The id of the type of `HaylenNavigation2DCrowd2DAgentMotion`, the hash of `haylen.navigation2d.Crowd2D.AgentMotion`.
static const uint64_t HAYLEN_NAVIGATION2D_CROWD2D_AGENT_MOTION_TYPE = 0x812DB8CE990C5232ULL;

// An agent that reached a link in the last step.
typedef struct HaylenNavigation2DCrowd2DLinkEntry {
    HaylenStruct header;
    uint32_t agent;
    uint32_t link;
    uint32_t kind;
    HaylenVec2 start;
    HaylenVec2 end;
} HaylenNavigation2DCrowd2DLinkEntry;

// The id of the type of `HaylenNavigation2DCrowd2DLinkEntry`, the hash of `haylen.navigation2d.Crowd2D.LinkEntry`.
static const uint64_t HAYLEN_NAVIGATION2D_CROWD2D_LINK_ENTRY_TYPE = 0x5B445237FEFE8301ULL;

// How a path reaches its goal.
enum HaylenNavigation2DNavMesh2DPathStatus { HAYLEN_NAVIGATION2D_NAV_MESH2D_PATH_STATUS_COMPLETE = 0, HAYLEN_NAVIGATION2D_NAV_MESH2D_PATH_STATUS_PARTIAL = 1, HAYLEN_NAVIGATION2D_NAV_MESH2D_PATH_STATUS_OUTSIDE = 2 };

// The shape of an obstacle.
enum HaylenNavigation2DNavMesh2DObstacleShape { HAYLEN_NAVIGATION2D_NAV_MESH2D_OBSTACLE_SHAPE_CIRCLE = 0, HAYLEN_NAVIGATION2D_NAV_MESH2D_OBSTACLE_SHAPE_BOX = 1, HAYLEN_NAVIGATION2D_NAV_MESH2D_OBSTACLE_SHAPE_POLYGON = 2 };

// How a query searches the mesh, which the engine checked.
typedef struct HaylenNavigation2DNavMesh2DQuery {
    HaylenStruct header;
    HaylenNavigation2DAreaCosts2D filter;
    HaylenVec2 searchExtents;
    uint32_t maxNodes;
    uint32_t maxPolygons;
    uint32_t maxPoints;
    float radius;
} HaylenNavigation2DNavMesh2DQuery;

// The id of the type of `HaylenNavigation2DNavMesh2DQuery`, the hash of `haylen.navigation2d.NavMesh2D.Query`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_QUERY_TYPE = 0x9557D58B21AAEE08ULL;

// A point on the mesh, or no point.
typedef struct HaylenNavigation2DNavMesh2DLocation {
    HaylenStruct header;
    bool found;
    HaylenVec2 position;
    uint64_t polygon;
    uint32_t area;
} HaylenNavigation2DNavMesh2DLocation;

// The id of the type of `HaylenNavigation2DNavMesh2DLocation`, the hash of `haylen.navigation2d.NavMesh2D.Location`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_LOCATION_TYPE = 0x386C1301B29873ABULL;

// A point of a path.
typedef struct HaylenNavigation2DNavMesh2DPathPoint {
    HaylenStruct header;
    HaylenVec2 position;
    uint32_t link;
} HaylenNavigation2DNavMesh2DPathPoint;

// The id of the type of `HaylenNavigation2DNavMesh2DPathPoint`, the hash of `haylen.navigation2d.NavMesh2D.PathPoint`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_PATH_POINT_TYPE = 0xBB34DA3524CB7313ULL;

// How a path reaches its goal.
typedef struct HaylenNavigation2DNavMesh2DPathFacts {
    HaylenStruct header;
    uint32_t status;
    float length;
} HaylenNavigation2DNavMesh2DPathFacts;

// The id of the type of `HaylenNavigation2DNavMesh2DPathFacts`, the hash of `haylen.navigation2d.NavMesh2D.PathFacts`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_PATH_FACTS_TYPE = 0x2B378E55B021D302ULL;

// Where a ray along the mesh stopped, or no hit when it reached its end.
typedef struct HaylenNavigation2DNavMesh2DHit {
    HaylenStruct header;
    bool hit;
    HaylenVec2 point;
    HaylenVec2 normal;
    float distance;
    float fraction;
    uint64_t polygon;
} HaylenNavigation2DNavMesh2DHit;

// The id of the type of `HaylenNavigation2DNavMesh2DHit`, the hash of `haylen.navigation2d.NavMesh2D.Hit`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_HIT_TYPE = 0xDF8D122251DCE171ULL;

// The closest wall within a radius of a point, or no wall.
typedef struct HaylenNavigation2DNavMesh2DWallHit {
    HaylenStruct header;
    bool found;
    float distance;
    HaylenVec2 position;
    HaylenVec2 normal;
} HaylenNavigation2DNavMesh2DWallHit;

// The id of the type of `HaylenNavigation2DNavMesh2DWallHit`, the hash of `haylen.navigation2d.NavMesh2D.WallHit`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_WALL_HIT_TYPE = 0x3322CC83BFFCD77DULL;

// An obstacle that carves the mesh, which the engine checked, in the units of the world and radians.
typedef struct HaylenNavigation2DNavMesh2DObstacle {
    HaylenStruct header;
    uint32_t shape;
    HaylenVec2 position;
    float radius;
    HaylenVec2 halfExtents;
    float rotation;
    const float* points;
    size_t pointsCount;
} HaylenNavigation2DNavMesh2DObstacle;

// The id of the type of `HaylenNavigation2DNavMesh2DObstacle`, the hash of `haylen.navigation2d.NavMesh2D.Obstacle`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_OBSTACLE_TYPE = 0x70A4DB4AECE8CE8DULL;

// An obstacle, or no obstacle.
typedef struct HaylenNavigation2DNavMesh2DFoundObstacle {
    HaylenStruct header;
    bool found;
    HaylenNavigation2DNavMesh2DObstacle obstacle;
} HaylenNavigation2DNavMesh2DFoundObstacle;

// The id of the type of `HaylenNavigation2DNavMesh2DFoundObstacle`, the hash of `haylen.navigation2d.NavMesh2D.FoundObstacle`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_FOUND_OBSTACLE_TYPE = 0xF83CAF169957E8D1ULL;

// A link, or no link.
typedef struct HaylenNavigation2DNavMesh2DFoundLink {
    HaylenStruct header;
    bool found;
    HaylenNavigation2DLink2D link;
} HaylenNavigation2DNavMesh2DFoundLink;

// The id of the type of `HaylenNavigation2DNavMesh2DFoundLink`, the hash of `haylen.navigation2d.NavMesh2D.FoundLink`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_FOUND_LINK_TYPE = 0xE5E665D762AC33B0ULL;

// How much the mesh holds now.
typedef struct HaylenNavigation2DNavMesh2DCounts {
    HaylenStruct header;
    uint32_t polygons;
    uint32_t obstacles;
    uint32_t links;
    uint32_t pendingTiles;
    bool upToDate;
} HaylenNavigation2DNavMesh2DCounts;

// The id of the type of `HaylenNavigation2DNavMesh2DCounts`, the hash of `haylen.navigation2d.NavMesh2D.Counts`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_COUNTS_TYPE = 0x9A6CE4C10023D000ULL;

// What a mesh keeps from its bake on.
typedef struct HaylenNavigation2DNavMesh2DFacts {
    HaylenStruct header;
    HaylenNavigation2DBakeSettings2D settings;
    HaylenRect bounds;
    uint32_t tiles;
} HaylenNavigation2DNavMesh2DFacts;

// The id of the type of `HaylenNavigation2DNavMesh2DFacts`, the hash of `haylen.navigation2d.NavMesh2D.Facts`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_FACTS_TYPE = 0xDB9DCEFD6F6FEB4BULL;

// The name of an area.
typedef struct HaylenNavigation2DNavMesh2DArea {
    HaylenStruct header;
    HaylenString name;
} HaylenNavigation2DNavMesh2DArea;

// The id of the type of `HaylenNavigation2DNavMesh2DArea`, the hash of `haylen.navigation2d.NavMesh2D.Area`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_AREA_TYPE = 0xA3E19F9976F9603DULL;

// A piece of the bytes of a file.
typedef struct HaylenNavigation2DNavMesh2DPiece {
    HaylenStruct header;
    HaylenBytes data;
} HaylenNavigation2DNavMesh2DPiece;

// The id of the type of `HaylenNavigation2DNavMesh2DPiece`, the hash of `haylen.navigation2d.NavMesh2D.Piece`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_PIECE_TYPE = 0x38F03224D251820EULL;

// A triangle of a mesh.
typedef struct HaylenNavigation2DNavMesh2DTriangle {
    HaylenStruct header;
    HaylenVec2 a;
    HaylenVec2 b;
    HaylenVec2 c;
    uint32_t area;
} HaylenNavigation2DNavMesh2DTriangle;

// The id of the type of `HaylenNavigation2DNavMesh2DTriangle`, the hash of `haylen.navigation2d.NavMesh2D.Triangle`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_TRIANGLE_TYPE = 0x5534EFD07D2FD778ULL;

// How the rebuilds of a mesh ended.
typedef struct HaylenNavigation2DNavMesh2DSettled {
    HaylenStruct header;
    HaylenString code;
    HaylenString message;
} HaylenNavigation2DNavMesh2DSettled;

// The id of the type of `HaylenNavigation2DNavMesh2DSettled`, the hash of `haylen.navigation2d.NavMesh2D.Settled`.
static const uint64_t HAYLEN_NAVIGATION2D_NAV_MESH2D_SETTLED_TYPE = 0x8B32350650616085ULL;

// What an agent does.
typedef struct HaylenNavigation2DAgents2DFacts {
    HaylenStruct header;
    uint32_t state;
    bool hasTarget;
    HaylenVec2 target;
    HaylenVec2 velocity;
    bool partial;
    bool joined;
    uint32_t agent;
} HaylenNavigation2DAgents2DFacts;

// The id of the type of `HaylenNavigation2DAgents2DFacts`, the hash of `haylen.navigation2d.Agents2D.Facts`.
static const uint64_t HAYLEN_NAVIGATION2D_AGENTS2D_FACTS_TYPE = 0x73ECE8AF350AFAB1ULL;

// The part of a crowd that the backend of its mesh holds, which moves the agents of the crowd over the mesh. The engine checks every value before it reaches the crowd and calls it on the frame thread, only with agents that the crowd holds and filters that it added, and the crowd keeps what it needs of its mesh alive. A crowd of the engine that a plugin calls checks every value as the crowds of scripts do and fails with `invalid` for one out of its range. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
typedef struct HaylenNavigation2DCrowd2DTable {
    // Adds a filter after the default filter 0 and returns its index.
    HaylenResult (*addFilter)(void* self, const HaylenNavigation2DAreaCosts2D* filter, uint32_t* result, HaylenError* error);
    // Replaces a filter.
    HaylenResult (*setFilter)(void* self, uint32_t index, const HaylenNavigation2DAreaCosts2D* filter, HaylenError* error);
    // Adds an agent at the point of the mesh closest to its position to a crowd that has room for it, or leaves it `invalid` when the mesh is not near.
    HaylenResult (*addAgent)(void* self, const HaylenNavigation2DCrowd2DAgent* agent, uint32_t* result, HaylenError* error);
    // Gives an agent new values where it is. It keeps its position, its velocity, its target and its path, and the position of the values is not read.
    HaylenResult (*setAgent)(void* self, uint32_t agent, const HaylenNavigation2DCrowd2DAgent* values, HaylenError* error);
    // Removes an agent and returns whether the crowd held it.
    HaylenResult (*removeAgent)(void* self, uint32_t agent, bool* result, HaylenError* error);
    // Returns whether the crowd holds an agent.
    bool (*hasAgent)(void* self, uint32_t agent);
    // Writes every agent with its position and velocity into the sink, in an order that changes only when an agent is added or removed.
    void (*readAgents)(void* self, HaylenSink agents);
    // Sends an agent to the point of the mesh near a target and returns whether a triangle is near it.
    HaylenResult (*setTarget)(void* self, uint32_t agent, HaylenVec2 target, bool* result, HaylenError* error);
    // Moves an agent at a velocity instead of toward its target.
    HaylenResult (*setVelocity)(void* self, uint32_t agent, HaylenVec2 velocity, HaylenError* error);
    // Stops an agent.
    HaylenResult (*clearTarget)(void* self, uint32_t agent, HaylenError* error);
    // Moves an agent to the point of the mesh closest to a position at once and returns whether a triangle is near it. An agent that gets there over the mesh within its `pathOptimizationRange` keeps its velocity and its path, and any other one starts from rest and plans its target again from there.
    HaylenResult (*setPosition)(void* self, uint32_t agent, HaylenVec2 position, bool* result, HaylenError* error);
    // Lets an agent that waits at the start of a link go on from its end and returns whether it waited there.
    // The pointer is null unless the backend names the capability `links`.
    HaylenResult (*completeLink)(void* self, uint32_t agent, bool* result, HaylenError* error);
    // Moves every agent over a step of time, through the jobs of `haylen.core.Jobs` where the crowd spreads its work.
    HaylenResult (*step)(void* self, float deltaSeconds, HaylenError* error);
    // Returns where an agent is and what it does.
    HaylenResult (*getAgent)(void* self, uint32_t agent, HaylenNavigation2DCrowd2DAgentFacts* result, HaylenError* error);
    // Writes the agents that reached a link in the last step into the sink.
    // The pointer is null unless the backend names the capability `links`.
    void (*readLinkEntries)(void* self, HaylenSink entries);
    // Draws the agents, their paths and their targets through a debug drawing.
    // The pointer is null unless the backend names the capability `debugDrawing`.
    HaylenResult (*drawDebug)(void* self, HaylenObject target, HaylenError* error);
    // Lets go of the crowd, which its holder calls once.
    void (*release)(void* self);
} HaylenNavigation2DCrowd2DTable;

// The part of a navigation mesh that its backend holds: its triangles, links and obstacles, the queries over them and the rebuilds of its tiles. The engine checks every value before it reaches the mesh and calls it on the frame thread, except `encode`, `getFacts` and `readAreas`, which may run on any thread while nothing changes the mesh, and `release`. A mesh of the engine that a plugin calls checks every value as the meshes of scripts do and fails with `invalid` for one out of its range. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
typedef struct HaylenNavigation2DNavMesh2DTable {
    // Writes the file of the mesh into the sink, in one piece or more, which `decode` of the backend reads.
    // The pointer is null unless the backend names the capability `files`.
    HaylenResult (*encode)(void* self, HaylenSink pieces, HaylenError* error);
    // Returns what the mesh keeps from its bake on.
    void (*getFacts)(void* self, HaylenNavigation2DNavMesh2DFacts* result);
    // Writes the names of the areas of the mesh into the sink from area 1 on.
    void (*readAreas)(void* self, HaylenSink areas);
    // Returns how much the mesh holds now.
    void (*getCounts)(void* self, HaylenNavigation2DNavMesh2DCounts* result);
    // Returns the point of the mesh closest to a point within the search extents.
    HaylenResult (*findNearest)(void* self, HaylenVec2 point, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DLocation* result, HaylenError* error);
    // Writes the straight path from the start to the goal that keeps the radius of the query from every wall into the sink, turning only at corners, and returns how it reaches the goal.
    HaylenResult (*findPath)(void* self, HaylenVec2 start, HaylenVec2 goal, const HaylenNavigation2DNavMesh2DQuery* query, HaylenSink points, HaylenNavigation2DNavMesh2DPathFacts* result, HaylenError* error);
    // Casts a ray through the triangles from the start toward the end, which hits at the start when the start is not within the search extents.
    // The pointer is null unless the backend names the capability `walls`.
    HaylenResult (*raycast)(void* self, HaylenVec2 start, HaylenVec2 end, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DHit* result, HaylenError* error);
    // Moves from the start toward the end across the triangles, sliding along the walls that it meets, and returns where it stopped, or no point when the start is off the mesh.
    // The pointer is null unless the backend names the capability `walls`.
    HaylenResult (*moveAlongSurface)(void* self, HaylenVec2 start, HaylenVec2 end, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DLocation* result, HaylenError* error);
    // Returns the closest wall within a radius of a point.
    // The pointer is null unless the backend names the capability `walls`.
    HaylenResult (*findDistanceToWall)(void* self, HaylenVec2 point, float radius, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DWallHit* result, HaylenError* error);
    // Returns a point of the mesh where every part of its area is as likely as any other, or no point for a mesh without triangles that the filter passes.
    // The pointer is null unless the backend names the capability `randomPoints`.
    HaylenResult (*findRandomPoint)(void* self, uint64_t seed, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DLocation* result, HaylenError* error);
    // Returns a point within a radius of a center that the center reaches, where every part of its area is as likely as any other.
    // The pointer is null unless the backend names the capability `randomPoints`.
    HaylenResult (*findRandomPointAround)(void* self, HaylenVec2 center, float radius, uint64_t seed, const HaylenNavigation2DNavMesh2DQuery* query, HaylenNavigation2DNavMesh2DLocation* result, HaylenError* error);
    // Adds an obstacle to a mesh that has room for it within the `maxObstacles` of its settings and returns its id, while its tiles rebuild in the next `update`.
    // The pointer is null unless the backend names the capability `obstacles`.
    HaylenResult (*addObstacle)(void* self, const HaylenNavigation2DNavMesh2DObstacle* obstacle, uint32_t* result, HaylenError* error);
    // Moves or changes an obstacle that the mesh holds.
    // The pointer is null unless the backend names the capability `obstacles`.
    HaylenResult (*setObstacle)(void* self, uint32_t id, const HaylenNavigation2DNavMesh2DObstacle* obstacle, HaylenError* error);
    // Removes an obstacle and returns whether the mesh held it.
    // The pointer is null unless the backend names the capability `obstacles`.
    HaylenResult (*removeObstacle)(void* self, uint32_t id, bool* result, HaylenError* error);
    // Returns an obstacle.
    // The pointer is null unless the backend names the capability `obstacles`.
    HaylenResult (*getObstacle)(void* self, uint32_t id, HaylenNavigation2DNavMesh2DFoundObstacle* result, HaylenError* error);
    // Adds a link and returns its id, while the links of the geometry of the bake take the ids from 1 on in their order.
    // The pointer is null unless the backend names the capability `links`.
    HaylenResult (*addLink)(void* self, const HaylenNavigation2DLink2D* link, uint32_t* result, HaylenError* error);
    // Removes a link and returns whether the mesh held it.
    // The pointer is null unless the backend names the capability `links`.
    HaylenResult (*removeLink)(void* self, uint32_t id, bool* result, HaylenError* error);
    // Returns a link.
    // The pointer is null unless the backend names the capability `links`.
    HaylenResult (*getLink)(void* self, uint32_t id, HaylenNavigation2DNavMesh2DFoundLink* result, HaylenError* error);
    // Marks the tiles that an area of new geometry reaches, which rebuild in the next `update`.
    // The pointer is null unless the backend names the capability `rebuilds`.
    HaylenResult (*rebuild)(void* self, const HaylenNavigation2DNavGeometry2D* geometry, HaylenRect area, HaylenError* error);
    // Starts the rebuilds of the marked tiles, through the jobs of `haylen.core.Jobs` where the mesh spreads its work, and places the tiles that finished.
    // The pointer is null unless the backend names the capability `obstacles` or `links` or `rebuilds`.
    HaylenResult (*update)(void* self, HaylenError* error);
    // Calls back on the frame thread once no tile waits to rebuild, at once when none waits, or once a rebuild failed.
    // The pointer is null unless the backend names the capability `obstacles` or `links` or `rebuilds`.
    void (*whenUpToDate)(void* self, HaylenCallback done);
    // Writes the triangles of the mesh into the sink, such as to draw the mesh.
    // The pointer is null unless the backend names the capability `triangles`.
    HaylenResult (*readTriangles)(void* self, HaylenSink triangles, HaylenError* error);
    // Draws the triangles, links and obstacles through a debug drawing.
    // The pointer is null unless the backend names the capability `debugDrawing`.
    HaylenResult (*drawDebug)(void* self, HaylenObject target, HaylenError* error);
    // Makes the part of a crowd that walks the mesh.
    // The pointer is null unless the backend names the capability `crowds`.
    HaylenResult (*createCrowd)(void* self, const HaylenNavigation2DCrowd2DOptions* options, HaylenObject* result, HaylenError* error);
    // Lets go of the mesh, which its holder calls once, while the crowds of the mesh may stay. The engine calls it on the worker that made the mesh for one that it refuses and for one that is ready as the app stops, and a holder that still waits for `whenUpToDate` calls it on the frame thread.
    void (*release)(void* self);
} HaylenNavigation2DNavMesh2DTable;

// A backend of 2D navigation by name, such as the built-in `delaunay`, which bakes the navigation meshes of an app from geometry, reads the files that its meshes wrote, and makes the part of each mesh that answers its queries and moves its crowds. The engine checks every value before it reaches the backend. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
typedef struct HaylenNavigation2DBackend2DTable {
    // Returns the name that apps choose the backend by, such as `delaunay`.
    HaylenString (*getName)(void* self);
    // Returns what the meshes of the backend offer besides the nearest point and the paths, which stays the same while the backend lives.
    // The pointer may be null. The backend bakes meshes that answer the nearest point and the paths alone.
    void (*getCapabilities)(void* self, HaylenNavigation2DNavigationCapabilities2D* result);
    // Bakes a mesh from geometry that holds polygons, on the calling thread, which is a worker of the task pool or the frame thread, failing with `invalid` for geometry that the backend cannot bake.
    HaylenResult (*bake)(void* self, const HaylenNavigation2DNavGeometry2D* geometry, const HaylenNavigation2DBakeSettings2D* settings, HaylenObject* result, HaylenError* error);
    // Reads the bytes of a file that `encode` of a mesh of this backend wrote, failing with `invalid` and a sentence that names the file for bytes that are damaged or that another backend or version wrote.
    // The pointer is null unless the backend names the capability `files`.
    HaylenResult (*decode)(void* self, HaylenBytes bytes, HaylenString file, HaylenObject* result, HaylenError* error);
} HaylenNavigation2DBackend2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNavigation2DBackends2DTable`.
static const char HAYLEN_NAVIGATION2D_BACKENDS2D_SERVICE[] = "haylen.navigation2d.Backends2D";

// The backends that bake the 2D navigation meshes of an app, by name, with the built-in `delaunay` among them. The key `navigation2d.backend` of `haylen.json` chooses the backend of new meshes, which is the first one added without it, and a mesh that a backend made stays usable after the backend leaves.
typedef struct HaylenNavigation2DBackends2DTable {
    // Adds a backend under the owner, failing with `invalid` for a name that another backend holds.
    HaylenResult (*add)(void* self, HaylenObject backend, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a backend.
    HaylenResult (*remove)(void* self, HaylenHandle backend, HaylenError* error);
    // Returns the backend of a name, such as the built-in `delaunay` that a backend of a plugin wraps, which stays valid while the backend is added.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenNavigation2DBackends2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNavigation2DNavMeshes2DTable`.
static const char HAYLEN_NAVIGATION2D_NAV_MESHES2D_SERVICE[] = "haylen.navigation2d.NavMeshes2D";

// The 2D navigation meshes and crowds that the app holds, which a plugin asks for paths, carves with obstacles and sends agents over. A mesh of a `.navmesh2d` file is the asset type `navMesh2d`, which `haylen.assets.Assets` loads. A world of nodes holds meshes by their names, each with the crowd of its agents. The engine rebuilds the tiles that changed at the start of every frame and steps the crowds of the worlds, so a plugin calls neither `update` on a mesh nor `step` on the crowd of a world.
typedef struct HaylenNavigation2DNavMeshes2DTable {
    // Shares the mesh that a world of nodes holds under a name.
    HaylenResult (*find)(void* self, uint64_t tree, HaylenString name, HaylenObject* result, HaylenError* error);
    // Shares the crowd in which the agents of a world walk the mesh of a name, to which a plugin adds agents of its own that keep clear of the agents of the nodes. The crowd belongs to that mesh and stays behind once the app gives the world another mesh under the name.
    HaylenResult (*findCrowd)(void* self, uint64_t tree, HaylenString name, HaylenObject* result, HaylenError* error);
    // Shares a mesh that somebody hands over as an object of the registered type `NavMesh2D`, such as the value of an asset that `haylen.assets.Assets.getValue` returns or an argument that a script passes. The mesh stays until its holder releases it, whatever the app does with its own reference.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenObject* result, HaylenError* error);
    // Shares a crowd that somebody hands over as an object of the registered type `Crowd2D`, such as an argument that a script passes. The crowd stays until its holder releases it.
    HaylenResult (*crowdFromInstance)(void* self, HaylenInstance instance, HaylenObject* result, HaylenError* error);
    // Returns a mesh of the engine as an object of the registered type `NavMesh2D`, which an event, a result of a method or a value of a module hands to scripts, where it is the `NavMesh2D` of `haylen.navigation2d`. It is a mesh that this service, `haylen.assets.Assets` or a backend of the engine gave, such as one that the plugin baked, and the engine rebuilds its tiles from then on. The object is valid while the holder shares the mesh, and scripts keep the mesh itself. A mesh that a backend of a plugin made fails with `unsupported`, since `fromBackend` makes one of the engine of it first.
    HaylenResult (*getInstance)(void* self, HaylenObject mesh, HaylenInstance* result, HaylenError* error);
    // Returns a crowd of a mesh of the engine as an object of the registered type `Crowd2D`, which reaches scripts as the `Crowd2D` of `haylen.navigation2d`. The object is valid while the holder shares the crowd, and scripts keep the crowd itself. A crowd that a mesh of a backend of a plugin made fails with `unsupported`, since the crowds that `createCrowd` of the mesh of `fromBackend` makes are crowds of the engine.
    HaylenResult (*getCrowdInstance)(void* self, HaylenObject crowd, HaylenInstance* result, HaylenError* error);
    // Makes a mesh of the engine of one that a backend of a plugin made itself, as the engine does with every mesh of the backend that the app chose, so the app, its scripts and the other plugins use it like any mesh. A mesh of the engine comes back as it is. It fails with `invalid` without a mesh and for one whose functions do not match the capabilities.
    HaylenResult (*fromBackend)(void* self, HaylenObject mesh, const HaylenNavigation2DNavigationCapabilities2D* capabilities, HaylenObject* result, HaylenError* error);
    // Gives the world of a tree a mesh that its agents walk and its obstacles carve, with a new crowd for the agents, in place of the mesh that the name had. The world shares the mesh, so the holder still releases its own object, and `findCrowd` returns the crowd. It fails with `invalid` for options out of their range and with `unsupported` for a mesh that a backend of a plugin made, which `fromBackend` takes first.
    HaylenResult (*setMesh)(void* self, uint64_t tree, HaylenString name, HaylenObject mesh, const HaylenNavigation2DCrowd2DOptions* options, HaylenError* error);
} HaylenNavigation2DNavMeshes2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNavigation2DAgents2DTable`.
static const char HAYLEN_NAVIGATION2D_AGENTS2D_SERVICE[] = "haylen.navigation2d.Agents2D";

// The agents of the 2D nodes, the `agent2d` components that plugins add, change and remove through `haylen.nodes.Trees`, whose size, speed and mesh are properties of the component. This service sends them on their way and tells what they do. An agent is named by its tree and its node, and every place is a place of that tree. A node without an agent fails with `notFound`.
typedef struct HaylenNavigation2DAgents2DTable {
    // Sends the agent to a point, which snaps to the mesh near it. An agent that has not joined a mesh yet keeps the point and goes once it joins.
    HaylenResult (*walkTo)(void* self, uint64_t tree, uint64_t node, HaylenVec2 point, bool* result, HaylenError* error);
    // Moves the agent at a velocity along the mesh instead of toward a point, such as by the stick of a player, until the next `walkTo` or `stop`.
    HaylenResult (*steer)(void* self, uint64_t tree, uint64_t node, HaylenVec2 velocity, HaylenError* error);
    // Ends the walk or the steering, and the agent slows down where it is.
    HaylenResult (*stop)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    // Lets an agent that waits at the start of a link with `manual` traversal go on from its end.
    HaylenResult (*completeLink)(void* self, uint64_t tree, uint64_t node, bool* result, HaylenError* error);
    // Returns what the agent does now.
    HaylenResult (*getFacts)(void* self, uint64_t tree, uint64_t node, HaylenNavigation2DAgents2DFacts* result, HaylenError* error);
    // Sets the areas that the agent walks and what they cost it, such as a guard that stays off the grass. The way of the agent follows the new costs from the next step on.
    HaylenResult (*setFilter)(void* self, uint64_t tree, uint64_t node, const HaylenNavigation2DAreaCosts2D* filter, HaylenError* error);
    // Returns the areas that the agent walks and what they cost it.
    HaylenResult (*getFilter)(void* self, uint64_t tree, uint64_t node, HaylenNavigation2DAreaCosts2D* result, HaylenError* error);
} HaylenNavigation2DAgents2DTable;

#ifdef __cplusplus
}
#endif
