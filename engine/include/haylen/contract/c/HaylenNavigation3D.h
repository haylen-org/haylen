// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `bd816fecbc26edeb0b7a242b6fdf48248555545de9e64b4bb4772df15ab89368`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/contract/c/HaylenDebug.h"

#ifdef __cplusplus
extern "C" {
#endif

// The 3D navigation of the engine, which the built-in plugin `haylen.navigation3d` provides: the backends that bake the navigation meshes of an app from geometry and read their files, which plugins add and the app chooses by name, the part of each mesh that answers its queries, carves its obstacles and rebuilds its tiles, and the part of each crowd that moves its agents over a mesh.

// How an agent crosses a link.
enum HaylenNavigation3DLinkKind3D { HAYLEN_NAVIGATION3D_LINK_KIND3D_JUMP = 0, HAYLEN_NAVIGATION3D_LINK_KIND3D_LADDER = 1, HAYLEN_NAVIGATION3D_LINK_KIND3D_TELEPORT = 2 };

// How a bake splits the walkable cells of a tile into regions.
enum HaylenNavigation3DPartition3D { HAYLEN_NAVIGATION3D_PARTITION3D_WATERSHED = 0, HAYLEN_NAVIGATION3D_PARTITION3D_MONOTONE = 1, HAYLEN_NAVIGATION3D_PARTITION3D_LAYERS = 2 };

// The cost of walking each of the 64 areas of a mesh and the areas that a search never enters.
typedef struct HaylenNavigation3DAreaCosts3D {
    HaylenStruct header;
    const float* costs;
    size_t costsCount;
    uint64_t excludedAreas;
} HaylenNavigation3DAreaCosts3D;

// The id of the type of `HaylenNavigation3DAreaCosts3D`, the hash of `haylen.navigation3d.AreaCosts3D`.
static const uint64_t HAYLEN_NAVIGATION3D_AREA_COSTS3D_TYPE = 0x2FA047C9AB760F43ULL;

// A link between two points of a mesh that an agent crosses by its kind, such as a jump over a gap.
typedef struct HaylenNavigation3DLink3D {
    HaylenStruct header;
    HaylenVec3 start;
    HaylenVec3 end;
    float radius;
    bool bidirectional;
    uint32_t kind;
    HaylenString area;
} HaylenNavigation3DLink3D;

// The id of the type of `HaylenNavigation3DLink3D`, the hash of `haylen.navigation3d.Link3D`.
static const uint64_t HAYLEN_NAVIGATION3D_LINK3D_TYPE = 0xAEDCB1751FD04D78ULL;

// A volume of the geometry of a bake that marks the walkable cells inside it with an area.
typedef struct HaylenNavigation3DVolume3D {
    HaylenStruct header;
    const float* outline;
    size_t outlineCount;
    float bottom;
    float top;
    uint32_t area;
} HaylenNavigation3DVolume3D;

// The id of the type of `HaylenNavigation3DVolume3D`, the hash of `haylen.navigation3d.Volume3D`.
static const uint64_t HAYLEN_NAVIGATION3D_VOLUME3D_TYPE = 0x5B89CDA9FC7AF19AULL;

// The geometry that a mesh bakes from, which the engine checked: triangles with the area of each, the volumes that mark areas and the links.
typedef struct HaylenNavigation3DGeometry3D {
    HaylenStruct header;
    const HaylenString* areas;
    size_t areasCount;
    const float* vertices;
    size_t verticesCount;
    const uint32_t* triangles;
    size_t trianglesCount;
    const uint32_t* triangleAreas;
    size_t triangleAreasCount;
    const HaylenNavigation3DVolume3D* volumes;
    size_t volumesCount;
    const HaylenNavigation3DLink3D* links;
    size_t linksCount;
} HaylenNavigation3DGeometry3D;

// The id of the type of `HaylenNavigation3DGeometry3D`, the hash of `haylen.navigation3d.Geometry3D`.
static const uint64_t HAYLEN_NAVIGATION3D_GEOMETRY3D_TYPE = 0xF660654B17328AD4ULL;

// How a mesh bakes, which the engine checked, in meters and radians.
typedef struct HaylenNavigation3DBakeSettings3D {
    HaylenStruct header;
    float cellSize;
    float cellHeight;
    float agentHeight;
    float agentRadius;
    float agentMaxClimb;
    float agentMaxSlope;
    float regionMinArea;
    float regionMergeArea;
    float edgeMaxLength;
    float edgeMaxError;
    uint32_t polygonMaxVertices;
    float detailSampleDistance;
    float detailSampleMaxError;
    uint32_t partition;
    float tileSize;
    bool filterLowObstacles;
    bool filterLedges;
    bool filterLowCeilings;
    bool obstacles;
    uint32_t maxObstacles;
    bool hasBounds;
    HaylenBox3D bounds;
} HaylenNavigation3DBakeSettings3D;

// The id of the type of `HaylenNavigation3DBakeSettings3D`, the hash of `haylen.navigation3d.BakeSettings3D`.
static const uint64_t HAYLEN_NAVIGATION3D_BAKE_SETTINGS3D_TYPE = 0x641BD3D88B6AABDCULL;

// What an agent of a crowd does.
enum HaylenNavigation3DCrowd3DAgentState { HAYLEN_NAVIGATION3D_CROWD3D_AGENT_STATE_WALKING = 0, HAYLEN_NAVIGATION3D_CROWD3D_AGENT_STATE_ON_LINK = 1, HAYLEN_NAVIGATION3D_CROWD3D_AGENT_STATE_INVALID = 2 };

// How carefully an agent picks a velocity that avoids the others.
enum HaylenNavigation3DCrowd3DAvoidance { HAYLEN_NAVIGATION3D_CROWD3D_AVOIDANCE_NONE = 0, HAYLEN_NAVIGATION3D_CROWD3D_AVOIDANCE_LOW = 1, HAYLEN_NAVIGATION3D_CROWD3D_AVOIDANCE_MEDIUM = 2, HAYLEN_NAVIGATION3D_CROWD3D_AVOIDANCE_HIGH = 3 };

// How an agent crosses a link.
enum HaylenNavigation3DCrowd3DLinkTraversal { HAYLEN_NAVIGATION3D_CROWD3D_LINK_TRAVERSAL_AUTOMATIC = 0, HAYLEN_NAVIGATION3D_CROWD3D_LINK_TRAVERSAL_MANUAL = 1 };

// The size of a crowd, which the engine checked.
typedef struct HaylenNavigation3DCrowd3DOptions {
    HaylenStruct header;
    uint32_t maxAgents;
    float maxAgentRadius;
    uint32_t pathBudget;
} HaylenNavigation3DCrowd3DOptions;

// The id of the type of `HaylenNavigation3DCrowd3DOptions`, the hash of `haylen.navigation3d.Crowd3D.Options`.
static const uint64_t HAYLEN_NAVIGATION3D_CROWD3D_OPTIONS_TYPE = 0xD89D687701090A0FULL;

// An agent that the engine checked, in meters and seconds.
typedef struct HaylenNavigation3DCrowd3DAgent {
    HaylenStruct header;
    HaylenVec3 position;
    float radius;
    float height;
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
    float jumpHeight;
    float climbSpeed;
} HaylenNavigation3DCrowd3DAgent;

// The id of the type of `HaylenNavigation3DCrowd3DAgent`, the hash of `haylen.navigation3d.Crowd3D.Agent`.
static const uint64_t HAYLEN_NAVIGATION3D_CROWD3D_AGENT_TYPE = 0x18A99C46C5FD0F18ULL;

// Where an agent is and what it does.
typedef struct HaylenNavigation3DCrowd3DAgentFacts {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenVec3 velocity;
    uint32_t state;
    bool partial;
    bool hasTarget;
    HaylenVec3 target;
} HaylenNavigation3DCrowd3DAgentFacts;

// The id of the type of `HaylenNavigation3DCrowd3DAgentFacts`, the hash of `haylen.navigation3d.Crowd3D.AgentFacts`.
static const uint64_t HAYLEN_NAVIGATION3D_CROWD3D_AGENT_FACTS_TYPE = 0x0497A571BC8FB7DFULL;

// An agent with its position and velocity.
typedef struct HaylenNavigation3DCrowd3DAgentMotion {
    HaylenStruct header;
    uint32_t agent;
    HaylenVec3 position;
    HaylenVec3 velocity;
} HaylenNavigation3DCrowd3DAgentMotion;

// The id of the type of `HaylenNavigation3DCrowd3DAgentMotion`, the hash of `haylen.navigation3d.Crowd3D.AgentMotion`.
static const uint64_t HAYLEN_NAVIGATION3D_CROWD3D_AGENT_MOTION_TYPE = 0xDDD391475E42C24AULL;

// An agent that reached a link in the last step.
typedef struct HaylenNavigation3DCrowd3DLinkEntry {
    HaylenStruct header;
    uint32_t agent;
    uint32_t link;
    uint32_t kind;
    HaylenVec3 start;
    HaylenVec3 end;
} HaylenNavigation3DCrowd3DLinkEntry;

// The id of the type of `HaylenNavigation3DCrowd3DLinkEntry`, the hash of `haylen.navigation3d.Crowd3D.LinkEntry`.
static const uint64_t HAYLEN_NAVIGATION3D_CROWD3D_LINK_ENTRY_TYPE = 0x6493E6C28BA0B1D9ULL;

// How a path reaches its goal.
enum HaylenNavigation3DNavMesh3DPathStatus { HAYLEN_NAVIGATION3D_NAV_MESH3D_PATH_STATUS_COMPLETE = 0, HAYLEN_NAVIGATION3D_NAV_MESH3D_PATH_STATUS_PARTIAL = 1, HAYLEN_NAVIGATION3D_NAV_MESH3D_PATH_STATUS_OUTSIDE = 2 };

// The shape of an obstacle.
enum HaylenNavigation3DNavMesh3DObstacleShape { HAYLEN_NAVIGATION3D_NAV_MESH3D_OBSTACLE_SHAPE_CYLINDER = 0, HAYLEN_NAVIGATION3D_NAV_MESH3D_OBSTACLE_SHAPE_BOX = 1 };

// How a query searches the mesh, which the engine checked.
typedef struct HaylenNavigation3DNavMesh3DQuery {
    HaylenStruct header;
    HaylenNavigation3DAreaCosts3D filter;
    HaylenVec3 searchExtents;
    uint32_t maxNodes;
    uint32_t maxPolygons;
    uint32_t maxPoints;
} HaylenNavigation3DNavMesh3DQuery;

// The id of the type of `HaylenNavigation3DNavMesh3DQuery`, the hash of `haylen.navigation3d.NavMesh3D.Query`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_QUERY_TYPE = 0x20F55FE2316C307CULL;

// A point on the mesh, or no point.
typedef struct HaylenNavigation3DNavMesh3DLocation {
    HaylenStruct header;
    bool found;
    HaylenVec3 position;
    uint64_t polygon;
    uint32_t area;
} HaylenNavigation3DNavMesh3DLocation;

// The id of the type of `HaylenNavigation3DNavMesh3DLocation`, the hash of `haylen.navigation3d.NavMesh3D.Location`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_LOCATION_TYPE = 0x645985FA77EB300FULL;

// A point of a path.
typedef struct HaylenNavigation3DNavMesh3DPathPoint {
    HaylenStruct header;
    HaylenVec3 position;
    uint32_t link;
} HaylenNavigation3DNavMesh3DPathPoint;

// The id of the type of `HaylenNavigation3DNavMesh3DPathPoint`, the hash of `haylen.navigation3d.NavMesh3D.PathPoint`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_PATH_POINT_TYPE = 0xE59A52E047BE9E47ULL;

// How a path reaches its goal.
typedef struct HaylenNavigation3DNavMesh3DPathFacts {
    HaylenStruct header;
    uint32_t status;
    float length;
} HaylenNavigation3DNavMesh3DPathFacts;

// The id of the type of `HaylenNavigation3DNavMesh3DPathFacts`, the hash of `haylen.navigation3d.NavMesh3D.PathFacts`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_PATH_FACTS_TYPE = 0x8EFFB675E8C5962EULL;

// Where a ray along the surface stopped, or no hit when it reached its end.
typedef struct HaylenNavigation3DNavMesh3DHit {
    HaylenStruct header;
    bool hit;
    HaylenVec3 point;
    HaylenVec3 normal;
    float distance;
    float fraction;
    uint64_t polygon;
} HaylenNavigation3DNavMesh3DHit;

// The id of the type of `HaylenNavigation3DNavMesh3DHit`, the hash of `haylen.navigation3d.NavMesh3D.Hit`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_HIT_TYPE = 0xFB45F82E7271C0DDULL;

// The closest wall within a radius of a point, or no wall.
typedef struct HaylenNavigation3DNavMesh3DWallHit {
    HaylenStruct header;
    bool found;
    float distance;
    HaylenVec3 position;
    HaylenVec3 normal;
} HaylenNavigation3DNavMesh3DWallHit;

// The id of the type of `HaylenNavigation3DNavMesh3DWallHit`, the hash of `haylen.navigation3d.NavMesh3D.WallHit`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_WALL_HIT_TYPE = 0x3A4F07CDA698BAF1ULL;

// An obstacle that carves the mesh, which the engine checked, in meters and radians.
typedef struct HaylenNavigation3DNavMesh3DObstacle {
    HaylenStruct header;
    uint32_t shape;
    HaylenVec3 position;
    float radius;
    float height;
    HaylenVec3 halfExtents;
    float yaw;
} HaylenNavigation3DNavMesh3DObstacle;

// The id of the type of `HaylenNavigation3DNavMesh3DObstacle`, the hash of `haylen.navigation3d.NavMesh3D.Obstacle`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_OBSTACLE_TYPE = 0x9A86D843D39A2929ULL;

// An obstacle, or no obstacle.
typedef struct HaylenNavigation3DNavMesh3DFoundObstacle {
    HaylenStruct header;
    bool found;
    HaylenNavigation3DNavMesh3DObstacle obstacle;
} HaylenNavigation3DNavMesh3DFoundObstacle;

// The id of the type of `HaylenNavigation3DNavMesh3DFoundObstacle`, the hash of `haylen.navigation3d.NavMesh3D.FoundObstacle`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_FOUND_OBSTACLE_TYPE = 0xAC374657E1EAF36DULL;

// A link, or no link.
typedef struct HaylenNavigation3DNavMesh3DFoundLink {
    HaylenStruct header;
    bool found;
    HaylenNavigation3DLink3D link;
} HaylenNavigation3DNavMesh3DFoundLink;

// The id of the type of `HaylenNavigation3DNavMesh3DFoundLink`, the hash of `haylen.navigation3d.NavMesh3D.FoundLink`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_FOUND_LINK_TYPE = 0x29F50135E1965EBCULL;

// How much the mesh holds now.
typedef struct HaylenNavigation3DNavMesh3DCounts {
    HaylenStruct header;
    uint32_t polygons;
    uint32_t obstacles;
    uint32_t links;
    uint32_t pendingTiles;
    bool upToDate;
} HaylenNavigation3DNavMesh3DCounts;

// The id of the type of `HaylenNavigation3DNavMesh3DCounts`, the hash of `haylen.navigation3d.NavMesh3D.Counts`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_COUNTS_TYPE = 0x348049529C06B7CCULL;

// What a mesh keeps from its bake on.
typedef struct HaylenNavigation3DNavMesh3DFacts {
    HaylenStruct header;
    HaylenNavigation3DBakeSettings3D settings;
    HaylenBox3D bounds;
    uint32_t tiles;
} HaylenNavigation3DNavMesh3DFacts;

// The id of the type of `HaylenNavigation3DNavMesh3DFacts`, the hash of `haylen.navigation3d.NavMesh3D.Facts`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_FACTS_TYPE = 0x44EAC80CAC7D42BFULL;

// The name of an area.
typedef struct HaylenNavigation3DNavMesh3DArea {
    HaylenStruct header;
    HaylenString name;
} HaylenNavigation3DNavMesh3DArea;

// The id of the type of `HaylenNavigation3DNavMesh3DArea`, the hash of `haylen.navigation3d.NavMesh3D.Area`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_AREA_TYPE = 0x73AC82396E282291ULL;

// A piece of the bytes of a file.
typedef struct HaylenNavigation3DNavMesh3DPiece {
    HaylenStruct header;
    HaylenBytes data;
} HaylenNavigation3DNavMesh3DPiece;

// The id of the type of `HaylenNavigation3DNavMesh3DPiece`, the hash of `haylen.navigation3d.NavMesh3D.Piece`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_PIECE_TYPE = 0x139DFC0C760CC8B2ULL;

// A triangle of the surface of a mesh.
typedef struct HaylenNavigation3DNavMesh3DTriangle {
    HaylenStruct header;
    HaylenVec3 a;
    HaylenVec3 b;
    HaylenVec3 c;
    uint32_t area;
} HaylenNavigation3DNavMesh3DTriangle;

// The id of the type of `HaylenNavigation3DNavMesh3DTriangle`, the hash of `haylen.navigation3d.NavMesh3D.Triangle`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_TRIANGLE_TYPE = 0x742AAE84ADEB89BCULL;

// How the rebuilds of a mesh ended.
typedef struct HaylenNavigation3DNavMesh3DSettled {
    HaylenStruct header;
    HaylenString failure;
} HaylenNavigation3DNavMesh3DSettled;

// The id of the type of `HaylenNavigation3DNavMesh3DSettled`, the hash of `haylen.navigation3d.NavMesh3D.Settled`.
static const uint64_t HAYLEN_NAVIGATION3D_NAV_MESH3D_SETTLED_TYPE = 0x47FC4FDA4FA05519ULL;

// The part of a crowd that the backend of its mesh holds, which moves the agents of the crowd over the mesh. The engine checks every value before it reaches the crowd and calls it on the frame thread, only with agents that the crowd holds and filters that it added, and the crowd keeps what it needs of its mesh alive. A crowd of the engine that a plugin calls checks every value as the crowds of scripts do and fails with `invalid` for one out of its range.
typedef struct HaylenNavigation3DCrowd3DTable {
    // Adds a filter after the default filter 0 and returns its index.
    HaylenResult (*addFilter)(void* self, const HaylenNavigation3DAreaCosts3D* filter, uint32_t* result, HaylenError* error);
    // Replaces a filter.
    HaylenResult (*setFilter)(void* self, uint32_t index, const HaylenNavigation3DAreaCosts3D* filter, HaylenError* error);
    // Adds an agent at the point of the mesh closest to its position to a crowd that has room for it.
    HaylenResult (*addAgent)(void* self, const HaylenNavigation3DCrowd3DAgent* agent, uint32_t* result, HaylenError* error);
    // Gives an agent new values where it is. It keeps its position, its velocity, its target and its path, and the position of the values is not read.
    HaylenResult (*setAgent)(void* self, uint32_t agent, const HaylenNavigation3DCrowd3DAgent* values, HaylenError* error);
    // Removes an agent and returns whether the crowd held it.
    HaylenResult (*removeAgent)(void* self, uint32_t agent, bool* result, HaylenError* error);
    // Returns whether the crowd holds an agent.
    bool (*hasAgent)(void* self, uint32_t agent);
    // Writes every agent with its position and velocity into the sink, in an order that changes only when an agent is added or removed.
    void (*readAgents)(void* self, HaylenSink agents);
    // Sends an agent to the point of the mesh near a target and returns whether a polygon is near it.
    HaylenResult (*setTarget)(void* self, uint32_t agent, HaylenVec3 target, bool* result, HaylenError* error);
    // Moves an agent at a velocity instead of toward its target.
    HaylenResult (*setVelocity)(void* self, uint32_t agent, HaylenVec3 velocity, HaylenError* error);
    // Stops an agent.
    HaylenResult (*clearTarget)(void* self, uint32_t agent, HaylenError* error);
    // Moves an agent to the point of the mesh closest to a position at once and returns whether a polygon is near it. An agent that gets there over the mesh within its `pathOptimizationRange` keeps its velocity and its path, and any other one starts from rest and plans its target again from there.
    HaylenResult (*setPosition)(void* self, uint32_t agent, HaylenVec3 position, bool* result, HaylenError* error);
    // Lets an agent that waits at the start of a link go on from its end and returns whether it waited there.
    HaylenResult (*completeLink)(void* self, uint32_t agent, bool* result, HaylenError* error);
    // Moves every agent over a step of time, through the jobs of `haylen.core.Jobs` where the crowd spreads its work.
    HaylenResult (*step)(void* self, float deltaSeconds, HaylenError* error);
    // Returns where an agent is and what it does.
    HaylenResult (*getAgent)(void* self, uint32_t agent, HaylenNavigation3DCrowd3DAgentFacts* result, HaylenError* error);
    // Writes the agents that reached a link in the last step into the sink.
    void (*readLinkEntries)(void* self, HaylenSink entries);
    // Draws the agents, their paths and their targets through a debug drawing.
    void (*drawDebug)(void* self, HaylenObject target);
    // Lets go of the crowd, which its holder calls once.
    void (*release)(void* self);
} HaylenNavigation3DCrowd3DTable;

// The part of a navigation mesh that its backend holds: its polygons, links and obstacles, the queries over them and the rebuilds of its tiles. The engine checks every value before it reaches the mesh and calls it on the frame thread, except `encode`, `getFacts` and `readAreas`, which may run on any thread while nothing changes the mesh. A mesh of the engine that a plugin calls checks every value as the meshes of scripts do and fails with `invalid` for one out of its range.
typedef struct HaylenNavigation3DNavMesh3DTable {
    // Writes the file of the mesh into the sink, in one piece or more, which `decode` of the backend reads.
    HaylenResult (*encode)(void* self, HaylenSink pieces, HaylenError* error);
    // Returns what the mesh keeps from its bake on.
    void (*getFacts)(void* self, HaylenNavigation3DNavMesh3DFacts* result);
    // Writes the names of the areas of the mesh into the sink from area 1 on.
    void (*readAreas)(void* self, HaylenSink areas);
    // Returns how much the mesh holds now.
    void (*getCounts)(void* self, HaylenNavigation3DNavMesh3DCounts* result);
    // Returns the point of the mesh closest to a point within the search extents.
    HaylenResult (*findNearest)(void* self, HaylenVec3 point, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DLocation* result, HaylenError* error);
    // Writes the straight path from the start to the goal into the sink, turning only at corners, and returns how it reaches the goal.
    HaylenResult (*findPath)(void* self, HaylenVec3 start, HaylenVec3 goal, const HaylenNavigation3DNavMesh3DQuery* query, HaylenSink points, HaylenNavigation3DNavMesh3DPathFacts* result, HaylenError* error);
    // Casts a ray along the surface from the start toward the end seen from above, which hits at the start when the start is not within the search extents.
    HaylenResult (*raycast)(void* self, HaylenVec3 start, HaylenVec3 end, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DHit* result, HaylenError* error);
    // Moves from the start toward the end along the surface, sliding along the walls that it meets, and returns where it stopped, or no point when the start is off the mesh.
    HaylenResult (*moveAlongSurface)(void* self, HaylenVec3 start, HaylenVec3 end, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DLocation* result, HaylenError* error);
    // Returns the closest wall within a radius of a point.
    HaylenResult (*findDistanceToWall)(void* self, HaylenVec3 point, float radius, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DWallHit* result, HaylenError* error);
    // Returns a point of the mesh where every square meter is as likely as any other, or no point for a mesh without polygons that the filter passes.
    HaylenResult (*findRandomPoint)(void* self, uint64_t seed, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DLocation* result, HaylenError* error);
    // Returns a point within a radius of a center that the center reaches, where every square meter is as likely as any other.
    HaylenResult (*findRandomPointAround)(void* self, HaylenVec3 center, float radius, uint64_t seed, const HaylenNavigation3DNavMesh3DQuery* query, HaylenNavigation3DNavMesh3DLocation* result, HaylenError* error);
    // Adds an obstacle to a mesh baked with `obstacles` that has room for it and returns its id, while its tiles rebuild in the next `update`.
    HaylenResult (*addObstacle)(void* self, const HaylenNavigation3DNavMesh3DObstacle* obstacle, uint32_t* result, HaylenError* error);
    // Moves or changes an obstacle that the mesh holds.
    HaylenResult (*setObstacle)(void* self, uint32_t id, const HaylenNavigation3DNavMesh3DObstacle* obstacle, HaylenError* error);
    // Removes an obstacle and returns whether the mesh held it.
    HaylenResult (*removeObstacle)(void* self, uint32_t id, bool* result, HaylenError* error);
    // Returns an obstacle.
    HaylenResult (*getObstacle)(void* self, uint32_t id, HaylenNavigation3DNavMesh3DFoundObstacle* result, HaylenError* error);
    // Adds a link and returns its id, while the links of the geometry of the bake take the ids from 1 on in their order.
    HaylenResult (*addLink)(void* self, const HaylenNavigation3DLink3D* link, uint32_t* result, HaylenError* error);
    // Removes a link and returns whether the mesh held it.
    HaylenResult (*removeLink)(void* self, uint32_t id, bool* result, HaylenError* error);
    // Returns a link.
    HaylenResult (*getLink)(void* self, uint32_t id, HaylenNavigation3DNavMesh3DFoundLink* result, HaylenError* error);
    // Marks the tiles that an area of new geometry reaches, which rebuild in the next `update`.
    HaylenResult (*rebuild)(void* self, const HaylenNavigation3DGeometry3D* geometry, HaylenBox3D area, HaylenError* error);
    // Starts the rebuilds of the marked tiles, through the jobs of `haylen.core.Jobs` where the mesh spreads its work, and places the tiles that finished.
    HaylenResult (*update)(void* self, HaylenError* error);
    // Calls back on the frame thread once no tile waits to rebuild, at once when none waits, or once a rebuild failed.
    void (*whenUpToDate)(void* self, HaylenCallback done);
    // Writes the triangles of the surface of the mesh into the sink, such as to draw the mesh.
    void (*readTriangles)(void* self, HaylenSink triangles);
    // Draws the polygons, links and obstacles through a debug drawing.
    void (*drawDebug)(void* self, HaylenObject target);
    // Makes the part of a crowd that walks the mesh.
    HaylenResult (*createCrowd)(void* self, const HaylenNavigation3DCrowd3DOptions* options, HaylenObject* result, HaylenError* error);
    // Lets go of the mesh, which its holder calls once, while the crowds of the mesh may stay.
    void (*release)(void* self);
} HaylenNavigation3DNavMesh3DTable;

// A backend of 3D navigation by name, such as the built-in `recast`, which bakes the navigation meshes of an app from geometry, reads the files that its meshes wrote, and makes the part of each mesh that answers its queries and moves its crowds. The engine checks every value before it reaches the backend.
typedef struct HaylenNavigation3DBackend3DTable {
    // Returns the name that apps choose the backend by, such as `recast`.
    HaylenString (*getName)(void* self);
    // Bakes a mesh from geometry that holds triangles, on the calling thread, which is a worker of the task pool or the frame thread, failing with `invalid` for geometry that the backend cannot bake.
    HaylenResult (*bake)(void* self, const HaylenNavigation3DGeometry3D* geometry, const HaylenNavigation3DBakeSettings3D* settings, HaylenObject* result, HaylenError* error);
    // Reads the bytes of a file that `encode` of a mesh of this backend wrote, failing with `invalid` and a sentence that names the file for bytes that are damaged or that another backend or version wrote.
    HaylenResult (*decode)(void* self, HaylenBytes bytes, HaylenString file, HaylenObject* result, HaylenError* error);
} HaylenNavigation3DBackend3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNavigation3DBackends3DTable`.
static const char HAYLEN_NAVIGATION3D_BACKENDS3D_SERVICE[] = "haylen.navigation3d.Backends3D";

// The backends that bake the 3D navigation meshes of an app, by name, with the built-in `recast` among them. The key `navigation3d.backend` of `haylen.json` chooses the backend of new meshes, which is the first one added without it, and a mesh that a backend made stays usable after the backend leaves.
typedef struct HaylenNavigation3DBackends3DTable {
    // Adds a backend under the owner, failing with `invalid` for a name that another backend holds.
    HaylenResult (*add)(void* self, HaylenObject backend, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a backend.
    HaylenResult (*remove)(void* self, HaylenHandle backend, HaylenError* error);
    // Returns the backend of a name, such as the built-in `recast` that a backend of a plugin wraps, which stays valid while the backend is added.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenNavigation3DBackends3DTable;

#ifdef __cplusplus
}
#endif
