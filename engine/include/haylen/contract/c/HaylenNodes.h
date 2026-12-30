// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `5892abcc10bced637c49c99cd29614e9c6a27a90cec67deed156d9d32dc4bced`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"

#ifdef __cplusplus
extern "C" {
#endif

// The nodes of the engine, which the built-in plugin `haylen.nodes` provides: the trees of nodes with the worlds that hold them and the one registry of the component types that the nodes of both dimensions hold, where the built-in types and the types of plugins register alike and where saved scenes and scripts find them by name. A type of a plugin receives the nodes of its components as objects of the registered type of the nodes of their dimension, `Node2D` with its transform in 2D and `Node3D` in 3D, whose properties `haylen.core.Types` reads and writes.

// The phases of the frame that the nodes plugin runs the components in.
enum HaylenNodesPhase { HAYLEN_NODES_PHASE_FIXED_UPDATE = 0, HAYLEN_NODES_PHASE_UPDATE = 1, HAYLEN_NODES_PHASE_LATE_UPDATE = 2, HAYLEN_NODES_PHASE_AFTER_TRANSFORMS = 3 };

// What a listener of one node hears.
enum HaylenNodesNodeEvent { HAYLEN_NODES_NODE_EVENT_DESTROYED = 0, HAYLEN_NODES_NODE_EVENT_PARENT_CHANGED = 1, HAYLEN_NODES_NODE_EVENT_CHILD_ADDED = 2, HAYLEN_NODES_NODE_EVENT_CHILD_REMOVED = 3, HAYLEN_NODES_NODE_EVENT_ENABLED_CHANGED = 4 };

// How a build of a prefab over frames ended.
enum HaylenNodesBuildOutcome { HAYLEN_NODES_BUILD_OUTCOME_COMPLETED = 0, HAYLEN_NODES_BUILD_OUTCOME_CANCELLED = 1, HAYLEN_NODES_BUILD_OUTCOME_FAILED = 2 };

// What the engine tells of a component that a type makes.
typedef struct HaylenNodesComponentTypeComponent {
    HaylenStruct header;
    HaylenString name;
} HaylenNodesComponentTypeComponent;

// The id of the type of `HaylenNodesComponentTypeComponent`, the hash of `haylen.nodes.ComponentType.Component`.
static const uint64_t HAYLEN_NODES_COMPONENT_TYPE_COMPONENT_TYPE = 0xC0C1F98D079C0477ULL;

// The components of one tree that a phase runs, those whose nodes are on in the hierarchy, in the order of the components of the type in the tree.
typedef struct HaylenNodesComponentTypeBatch {
    HaylenStruct header;
    float seconds;
    const HaylenInstance* components;
    size_t componentsCount;
    const HaylenInstance* nodes;
    size_t nodesCount;
} HaylenNodesComponentTypeBatch;

// The id of the type of `HaylenNodesComponentTypeBatch`, the hash of `haylen.nodes.ComponentType.Batch`.
static const uint64_t HAYLEN_NODES_COMPONENT_TYPE_BATCH_TYPE = 0xB926BEE695016800ULL;

// What the nodes come from.
typedef struct HaylenNodesPrefabKindSource {
    HaylenStruct header;
    HaylenString path;
    HaylenVariant options;
    HaylenInstance asset;
} HaylenNodesPrefabKindSource;

// The id of the type of `HaylenNodesPrefabKindSource`, the hash of `haylen.nodes.PrefabKind.Source`.
static const uint64_t HAYLEN_NODES_PREFAB_KIND_SOURCE_TYPE = 0x660EF5837B42A802ULL;

// Where the nodes go.
typedef struct HaylenNodesPrefabKindTarget {
    HaylenStruct header;
    uint64_t tree;
    uint64_t parent;
} HaylenNodesPrefabKindTarget;

// The id of the type of `HaylenNodesPrefabKindTarget`, the hash of `haylen.nodes.PrefabKind.Target`.
static const uint64_t HAYLEN_NODES_PREFAB_KIND_TARGET_TYPE = 0x8390066A431252DAULL;

// What a component type holds and when it runs.
typedef struct HaylenNodesComponentTypesDescription {
    HaylenStruct header;
    uint32_t type;
    const uint32_t* dimensions;
    size_t dimensionsCount;
    const uint32_t* phases;
    size_t phasesCount;
    HaylenString group;
    const HaylenString* events;
    size_t eventsCount;
} HaylenNodesComponentTypesDescription;

// The id of the type of `HaylenNodesComponentTypesDescription`, the hash of `haylen.nodes.ComponentTypes.Description`.
static const uint64_t HAYLEN_NODES_COMPONENT_TYPES_DESCRIPTION_TYPE = 0xBE34EE0C696B53F7ULL;

// An event that the components of a type tell.
typedef struct HaylenNodesComponentTypesEvent {
    HaylenStruct header;
    HaylenString name;
} HaylenNodesComponentTypesEvent;

// The id of the type of `HaylenNodesComponentTypesEvent`, the hash of `haylen.nodes.ComponentTypes.Event`.
static const uint64_t HAYLEN_NODES_COMPONENT_TYPES_EVENT_TYPE = 0xDFF8730921608CF1ULL;

// A component type that nodes take now.
typedef struct HaylenNodesComponentTypesTypeEntry {
    HaylenStruct header;
    HaylenString name;
    uint32_t type;
    const uint32_t* dimensions;
    size_t dimensionsCount;
    HaylenString group;
} HaylenNodesComponentTypesTypeEntry;

// The id of the type of `HaylenNodesComponentTypesTypeEntry`, the hash of `haylen.nodes.ComponentTypes.TypeEntry`.
static const uint64_t HAYLEN_NODES_COMPONENT_TYPES_TYPE_ENTRY_TYPE = 0x5FDB0AE2D6BAEF05ULL;

// The origin of a tree of 3D nodes moved. The nodes, the physics world, the render world, the sounds of the nodes and the listener stand at their new positions already, so a listener moves the positions that it keeps itself, such as the camera of a view, an emitter or a target, by taking the offset away from them.
typedef struct HaylenNodesOrigins3DOriginShifted {
    HaylenStruct header;
    uint64_t tree;
    uint32_t world;
    HaylenDVec3 origin;
    HaylenDVec3 offset;
    bool restored;
} HaylenNodesOrigins3DOriginShifted;

// The id of the type of `HaylenNodesOrigins3DOriginShifted`, the hash of `haylen.nodes.Origins3D.OriginShifted`.
static const uint64_t HAYLEN_NODES_ORIGINS3D_ORIGIN_SHIFTED_TYPE = 0xECB444BBDB3EB2E8ULL;

// The name of the type of `HaylenNodesOrigins3DOriginShifted` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_NODES_ORIGINS3D_ORIGIN_SHIFTED_NAME[] = "OriginShifted";

// One node of a list.
typedef struct HaylenNodesTreesEntry {
    HaylenStruct header;
    uint64_t node;
} HaylenNodesTreesEntry;

// The id of the type of `HaylenNodesTreesEntry`, the hash of `haylen.nodes.Trees.Entry`.
static const uint64_t HAYLEN_NODES_TREES_ENTRY_TYPE = 0xBB384B7E9AC6940EULL;

// One tag of a node.
typedef struct HaylenNodesTreesTag {
    HaylenStruct header;
    HaylenString name;
} HaylenNodesTreesTag;

// The id of the type of `HaylenNodesTreesTag`, the hash of `haylen.nodes.Trees.Tag`.
static const uint64_t HAYLEN_NODES_TREES_TAG_TYPE = 0x6A56C451E318E466ULL;

// One component of a node.
typedef struct HaylenNodesTreesComponent {
    HaylenStruct header;
    HaylenString type;
} HaylenNodesTreesComponent;

// The id of the type of `HaylenNodesTreesComponent`, the hash of `haylen.nodes.Trees.Component`.
static const uint64_t HAYLEN_NODES_TREES_COMPONENT_TYPE = 0x9F14DFD7A9CC19A5ULL;

// Where a node goes.
typedef struct HaylenNodesTreesParentOptions {
    HaylenStruct header;
    uint64_t parent;
    bool keepWorld;
} HaylenNodesTreesParentOptions;

// The id of the type of `HaylenNodesTreesParentOptions`, the hash of `haylen.nodes.Trees.ParentOptions`.
static const uint64_t HAYLEN_NODES_TREES_PARENT_OPTIONS_TYPE = 0x14D3F293ECA19AB8ULL;

// What a listener of a node hears.
typedef struct HaylenNodesTreesHeard {
    HaylenStruct header;
    uint64_t tree;
    uint64_t node;
    uint32_t event;
    uint64_t subject;
} HaylenNodesTreesHeard;

// The id of the type of `HaylenNodesTreesHeard`, the hash of `haylen.nodes.Trees.Heard`.
static const uint64_t HAYLEN_NODES_TREES_HEARD_TYPE = 0x62968677C6358972ULL;

// What a listener of a component hears.
typedef struct HaylenNodesTreesTold {
    HaylenStruct header;
    uint64_t tree;
    uint64_t node;
    HaylenString type;
    HaylenString event;
    HaylenVariant value;
} HaylenNodesTreesTold;

// The id of the type of `HaylenNodesTreesTold`, the hash of `haylen.nodes.Trees.Told`.
static const uint64_t HAYLEN_NODES_TREES_TOLD_TYPE = 0xDC7CE924EDD1C093ULL;

// How a world starts.
typedef struct HaylenNodesWorldsOptions {
    HaylenStruct header;
    bool paused;
} HaylenNodesWorldsOptions;

// The id of the type of `HaylenNodesWorldsOptions`, the hash of `haylen.nodes.Worlds.Options`.
static const uint64_t HAYLEN_NODES_WORLDS_OPTIONS_TYPE = 0x85D6CCFD520CA936ULL;

// A node that an instance changes and its prefab does not hold, such as one that an update of the app took away after a player saved the instance.
typedef struct HaylenNodesPrefabsMissing {
    HaylenStruct header;
    HaylenString prefab;
    HaylenString instance;
    HaylenString path;
    HaylenVariant changes;
} HaylenNodesPrefabsMissing;

// The id of the type of `HaylenNodesPrefabsMissing`, the hash of `haylen.nodes.Prefabs.Missing`.
static const uint64_t HAYLEN_NODES_PREFABS_MISSING_TYPE = 0x5F034164691D03A4ULL;

// What to build and where.
typedef struct HaylenNodesPrefabsInstance {
    HaylenStruct header;
    HaylenString path;
    uint64_t parent;
    HaylenVariant overrides;
    HaylenCallback missing;
} HaylenNodesPrefabsInstance;

// The id of the type of `HaylenNodesPrefabsInstance`, the hash of `haylen.nodes.Prefabs.Instance`.
static const uint64_t HAYLEN_NODES_PREFABS_INSTANCE_TYPE = 0x2640024702F59E1FULL;

// How a build over frames ended.
typedef struct HaylenNodesPrefabsBuilt {
    HaylenStruct header;
    HaylenHandle build;
    uint32_t outcome;
    uint64_t root;
    HaylenString message;
} HaylenNodesPrefabsBuilt;

// The id of the type of `HaylenNodesPrefabsBuilt`, the hash of `haylen.nodes.Prefabs.Built`.
static const uint64_t HAYLEN_NODES_PREFABS_BUILT_TYPE = 0x11CF4EEF0F029B84ULL;

// A component type that a plugin adds, such as a spinner or a health bar, whose components each hold an object of the registered type of its values, which the type makes and destroys and whose properties the engine reads and writes through the accessors of that type. The object of the type stays usable until it destroyed the last component it made, which a tree outside a world keeps until the tree goes.
typedef struct HaylenNodesComponentTypeTable {
    // Makes the values of a new component with the default values of the type, which the engine then writes the options of the component into. The setters of the type may add, change and remove other components of the tree meanwhile, those of the same type among them. When this call takes away the type or the node, or gives the node a component of the type, the new component joins no node and its values end with `destroy`.
    HaylenResult (*create)(void* self, const HaylenNodesComponentTypeComponent* options, HaylenInstance* result, HaylenError* error);
    // Destroys the values of a component that left its node. The tree finished the removal by then, so the call may add, remove and change nodes and components, the parent of the node and components of the same type among them.
    // The pointer may be null. A call then does nothing.
    void (*destroy)(void* self, HaylenInstance component);
    // Runs the components of one tree in a phase that the type names, once for every tree, so a type never runs once for each node. The call changes no component of the tree, while it moves the nodes through their properties.
    HaylenResult (*run)(void* self, uint32_t phase, const HaylenNodesComponentTypeBatch* batch, HaylenError* error);
    // Tells whether a component whose node is on moves by itself, such as an animator that plays, so an app that redraws on change keeps drawing while it moves.
    // The pointer may be null. An app that redraws on change draws the component again only when something else asks for a frame.
    bool (*isAnimating)(void* self, const HaylenInstance* components, size_t componentsCount);
} HaylenNodesComponentTypeTable;

// A kind of prefab that a plugin adds for an asset type, such as the levels of an editor of its own, which builds nodes from an asset of the type. The engine builds the nodes of an asset once in a world of its own to learn them, so an instance saves only what it changed, and then once for each instance, so the kind makes the same nodes in the same order every time.
typedef struct HaylenNodesPrefabKindTable {
    // Checks the `prefabOptions` of an instance before its asset loads, and fails with `invalid` for a key or a value that the kind does not take.
    HaylenResult (*check)(void* self, HaylenVariant options, HaylenError* error);
    // Returns the dimension of the nodes that an asset builds.
    HaylenResult (*getDimension)(void* self, const HaylenNodesPrefabKindSource* source, uint32_t* result, HaylenError* error);
    // Builds the nodes of an asset and returns the key of their root, the one node that the call adds under the parent, with every other node that it makes below it. The nodes that a failed call made under the parent go.
    HaylenResult (*build)(void* self, const HaylenNodesPrefabKindSource* source, const HaylenNodesPrefabKindTarget* target, uint64_t* result, HaylenError* error);
} HaylenNodesPrefabKindTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNodesComponentTypesTable`.
static const char HAYLEN_NODES_COMPONENT_TYPES_SERVICE[] = "haylen.nodes.ComponentTypes";

// The component types that plugins add to the nodes of both dimensions, which apps add to nodes, saved scenes name and scripts find by name like the built-in types, such as `{"spinner": {"speed": 2}}` in the components of a node.
typedef struct HaylenNodesComponentTypesTable {
    // Adds a component type under an owner whose end removes it, which takes its components out of the trees of every world.
    HaylenResult (*add)(void* self, HaylenString name, const HaylenNodesComponentTypesDescription* description, HaylenObject component, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a component type, which takes its components out of the trees of every world.
    HaylenResult (*remove)(void* self, HaylenHandle component, HaylenError* error);
    // Tells the listeners of a component of a type that a plugin added an event that the type names, those of `haylen.nodes.Trees` and those of scripts alike. While the type runs its components in a phase, the listeners hear it once every tree ran them, since a listener may change the trees, and at any other time they hear it before the call returns.
    HaylenResult (*emit)(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenString event, HaylenVariant value, HaylenError* error);
    // Writes the events that the components of a type tell into the sink, of the types of the engine, of plugins and of scripts alike. The type `behavior3d` writes none, since each graph names its own.
    HaylenResult (*getEvents)(void* self, HaylenString type, HaylenSink events, HaylenError* error);
    // Writes every component type into the sink in the order they were added, those of the engine, of plugins and of scripts alike, such as an editor does to offer them. The registered type of each one names its options, which `haylen.core.Types` describes.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The service lists no component types."
    HaylenResult (*listTypes)(void* self, HaylenSink types, HaylenError* error);
} HaylenNodesComponentTypesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNodesOrigins3DTable`.
static const char HAYLEN_NODES_ORIGINS3D_SERVICE[] = "haylen.nodes.Origins3D";

// The origins of the trees of 3D nodes of the worlds of the engine: the point of the world in 64 bits that the zero of each tree stands for, which moves near the camera of a world of many kilometers together with the nodes, the bodies, the meshes and the sounds, so nothing shakes far from zero. A tree is named by its key, the property `tree` of the registered type `Node3D`.
typedef struct HaylenNodesOrigins3DTable {
    // Reads the origin of a tree. A position of the tree added to it is a place in the world, which no move of the origin changes.
    HaylenResult (*getOrigin)(void* self, uint64_t tree, HaylenDVec3* result, HaylenError* error);
    // Moves the origin of a tree by an offset, so every position in the tree is smaller by it while everything keeps its place in the world, and publishes `OriginShifted`. It fails with `failed` while the components of the tree run, inside a step of its physics world and from a listener of the event.
    HaylenResult (*shift)(void* self, uint64_t tree, HaylenDVec3 offset, HaylenError* error);
    // Keeps the origin of a tree near one of its nodes from now on: at the start of a fixed step in which the node is farther from the origin than the distance, the origin moves to it by whole steps on each axis. The origin stays while the node is gone.
    HaylenResult (*follow)(void* self, uint64_t tree, uint64_t node, float distance, float step, HaylenError* error);
    // Leaves the origin of a tree where it is from now on.
    HaylenResult (*unfollow)(void* self, uint64_t tree, HaylenError* error);
} HaylenNodesOrigins3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNodesTreesTable`.
static const char HAYLEN_NODES_TREES_SERVICE[] = "haylen.nodes.Trees";

// The trees of nodes of the worlds of the engine, whose nodes a plugin makes, finds, moves and destroys as an app does. A tree is named by its key, which `getTree` of `haylen.scenes.Scenes` and of `haylen.nodes.Worlds` answers and which the property `tree` of the registered types `Node2D` and `Node3D` holds, and a node by its key in the tree, the property `key` of those types, where 0 names no node. A key never names another node, so the key of a node that is gone fails with `stale` and one that the tree never gave with `notFound`. What a node is, such as its name, its position and whether it is on, are the properties of its registered type, which `haylen.core.Types` reads and writes on the object of `getNode`.
typedef struct HaylenNodesTreesTable {
    // Adds a node with the default state of its dimension after the children of its parent and returns its key. The properties of its registered type, its tags and its components give it the rest.
    HaylenResult (*add)(void* self, uint64_t tree, uint64_t parent, HaylenString name, uint64_t* result, HaylenError* error);
    // Builds the nodes of a description with their components, the format of a `.prefab` file, after the children of a parent, and returns the key of its root. The tree stays as it was when the description fails.
    HaylenResult (*load)(void* self, uint64_t tree, uint64_t parent, HaylenVariant description, uint64_t* result, HaylenError* error);
    // Describes a node and its descendants with their components, the map that `load` builds again.
    HaylenResult (*save)(void* self, uint64_t tree, uint64_t node, HaylenVariant* result, HaylenError* error);
    // Copies a node and its descendants with their components, without their listeners, after the children of a parent, and returns the key of the copy.
    HaylenResult (*clone)(void* self, uint64_t tree, uint64_t node, uint64_t parent, uint64_t* result, HaylenError* error);
    // Moves a node with its descendants after the children of another parent. It fails with `invalid` under itself or one of its descendants, and the tree stays as it was.
    HaylenResult (*setParent)(void* self, uint64_t tree, uint64_t node, const HaylenNodesTreesParentOptions* options, HaylenError* error);
    // Destroys a node and its descendants, deepest first.
    HaylenResult (*destroy)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    // Destroys every node of a tree.
    HaylenResult (*clear)(void* self, uint64_t tree, HaylenError* error);
    // Finds a node by a path of names from the root of the tree or from a node, separated by slashes, such as `tank/turret`.
    HaylenResult (*find)(void* self, uint64_t tree, uint64_t from, HaylenString path, uint64_t* result, HaylenError* error);
    // Returns the parent of a node.
    HaylenResult (*getParent)(void* self, uint64_t tree, uint64_t node, uint64_t* result, HaylenError* error);
    // Writes the children of a node into the sink, in their order.
    HaylenResult (*getChildren)(void* self, uint64_t tree, uint64_t node, HaylenSink children, HaylenError* error);
    // Returns how many nodes a tree holds.
    HaylenResult (*getSize)(void* self, uint64_t tree, uint64_t* result, HaylenError* error);
    // Adds a tag to a node, or changes nothing for a tag that it has.
    HaylenResult (*addTag)(void* self, uint64_t tree, uint64_t node, HaylenString tag, HaylenError* error);
    // Removes a tag from a node, or changes nothing for a tag that it lacks.
    HaylenResult (*removeTag)(void* self, uint64_t tree, uint64_t node, HaylenString tag, HaylenError* error);
    // Writes the tags of a node into the sink.
    HaylenResult (*getTags)(void* self, uint64_t tree, uint64_t node, HaylenSink tags, HaylenError* error);
    // Writes every node of a tree with a tag into the sink, in no particular order.
    HaylenResult (*findTagged)(void* self, uint64_t tree, HaylenString tag, HaylenSink nodes, HaylenError* error);
    // Returns a node as an object of the registered type `Node2D` or `Node3D`, whose properties `haylen.core.Types` reads and writes and which reaches a script as the node itself. The object stays valid until the next call of the function.
    HaylenResult (*getNode)(void* self, uint64_t tree, uint64_t node, HaylenInstance* result, HaylenError* error);
    // Moves many nodes in one call, which allocates nothing once it held as many. The floats of each node are its place under its parent, `x`, `y` and the rotation in 2D and the position and the quaternion, seven floats, in 3D. It fails before it moves any node.
    HaylenResult (*writeTransforms)(void* self, uint64_t tree, const uint64_t* nodes, size_t nodesCount, varn_dataview* values, HaylenError* error);
    // Reads where many nodes stand in the world, with their parents, in one call, which allocates nothing once it held as many. The floats of each node are those of `writeTransforms`.
    HaylenResult (*readWorldTransforms)(void* self, uint64_t tree, const uint64_t* nodes, size_t nodesCount, varn_dataview* values, HaylenError* error);
    // Brings the places in the world of the nodes that changed up to date at once, which each frame does on its own after the scenes updated late, so what reads them in the same frame, such as an update of a scene, finds where the nodes stand now.
    HaylenResult (*update)(void* self, uint64_t tree, HaylenError* error);
    // Draws a node where it stands from now on, instead of on its way there between two fixed steps, for a node that jumped to a new place.
    HaylenResult (*resetInterpolation)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    // Adds a component to a node. It fails with `notFound` for a type that the engine lacks and with `invalid` for a node that holds a component of the type or of its group, a type of the other dimension and an option that the type refuses.
    HaylenResult (*addComponent)(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenVariant options, HaylenError* error);
    // Removes a component from a node, or changes nothing for a node without one of the type.
    HaylenResult (*removeComponent)(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenError* error);
    // Writes the components of a node into the sink.
    HaylenResult (*getComponents)(void* self, uint64_t tree, uint64_t node, HaylenSink components, HaylenError* error);
    // Reads a property of a component of a node, by the names of the registered type of its values. It fails with `invalid` for a node without the component.
    HaylenResult (*getComponentProperty)(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenString property, HaylenVariant* result, HaylenError* error);
    // Writes a property of a component of a node, as a script does. It fails with `invalid` for a node without the component and a value that the property refuses, and the component stays as it was.
    HaylenResult (*setComponentProperty)(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenString property, HaylenVariant value, HaylenError* error);
    // Sets how the components of a tree run while the game is paused.
    HaylenResult (*setProcessMode)(void* self, uint64_t tree, uint32_t mode, HaylenError* error);
    // Returns how the components of a tree run while the game is paused.
    HaylenResult (*getProcessMode)(void* self, uint64_t tree, uint32_t* result, HaylenError* error);
    // Calls a listener on every event of a kind of a node, until the node is gone or the owner ends.
    HaylenResult (*listen)(void* self, uint64_t tree, uint64_t node, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Calls a listener on every event of a name of a component of a node, whatever its type is, until the component leaves the node or the owner ends. The events of a type are those that `getEvents` of `haylen.nodes.ComponentTypes` writes, and those of a `behavior3d` component the ids of the events of its graph.
    HaylenResult (*listenComponent)(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenString event, HaylenCallback heard, HaylenOwner owner, HaylenError* error);
    // Makes the part that saves a tree, its nodes with their names, tags, data and local state and the properties of their components that a file saves, for `haylen.core.Snapshots` or a store of `haylen.core.SnapshotStores`. The part stays until its owner ends, so add it to the snapshots under the same owner.
    HaylenResult (*makeSnapshotPart)(void* self, uint64_t tree, HaylenOwner owner, HaylenObject* result, HaylenError* error);
} HaylenNodesTreesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNodesWorldsTable`.
static const char HAYLEN_NODES_WORLDS_SERVICE[] = "haylen.nodes.Worlds";

// The worlds that plugins make beside those of the scenes, each with a tree of 2D nodes and one of 3D nodes, such as the world of a view that shows a scene of its own. The world of a scene answers its trees through `getTree` of `haylen.scenes.Scenes`.
typedef struct HaylenNodesWorldsTable {
    // Makes a world without nodes, which ends with everything it holds once it is released or its owner ends.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenNodesWorldsOptions* options, HaylenHandle* result, HaylenError* error);
    // Lets go of a world. A world that `create` made ends with its nodes and its parts, where a failure of a listener of its nodes becomes an error of the engine, and one of `fromInstance` lives on where it came from.
    HaylenResult (*release)(void* self, HaylenHandle world, HaylenError* error);
    // Returns the key of the tree of a dimension of a world, which the world makes the first time it is asked for.
    HaylenResult (*getTree)(void* self, HaylenHandle world, uint32_t dimension, uint64_t* result, HaylenError* error);
    // Stops the components of the trees of a world that `create` made until `resume`. It fails with `invalid` for one of `fromInstance`, whose owner pauses it, such as a scene that another one covers.
    HaylenResult (*pause)(void* self, HaylenHandle world, HaylenError* error);
    // Runs the components of the trees of a paused world that `create` made again. It fails with `invalid` for one of `fromInstance`.
    HaylenResult (*resume)(void* self, HaylenHandle world, HaylenError* error);
    // Returns whether a world is paused.
    HaylenResult (*isPaused)(void* self, HaylenHandle world, bool* result, HaylenError* error);
    // Returns a world as an object of the registered type `World`, which reaches a script as the world itself.
    HaylenResult (*getInstance)(void* self, HaylenHandle world, HaylenInstance* result, HaylenError* error);
    // Takes a world that a script or another plugin hands over as an object of the registered type `World`, and shares it.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
} HaylenNodesWorldsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNodesPrefabsTable`.
static const char HAYLEN_NODES_PREFABS_SERVICE[] = "haylen.nodes.Prefabs";

// Builds the nodes of assets, such as `.prefab` files, models and the assets that `haylen.nodes.PrefabKinds` builds nodes from, in the trees that `haylen.nodes.Trees` names, at once or over frames. An instance saves only what it changed of its asset.
typedef struct HaylenNodesPrefabsTable {
    // Builds an asset at once and returns the key of its root. It loads what the asset needs during the call and fails with `failed` for a file that does not load, and the tree stays as it was when it fails.
    HaylenResult (*instantiate)(void* self, uint64_t tree, const HaylenNodesPrefabsInstance* instance, uint64_t* result, HaylenError* error);
    // Builds an asset over frames, so a large one never holds a frame up: what it needs loads in the background, and its nodes join the tree a few in each frame under a root that stays off until the last of them stands. The callback hears once how the build ended, also when `cancel`, the end of the owner or the end of the world gives it up, which takes its nodes away.
    HaylenResult (*instantiateAsync)(void* self, uint64_t tree, const HaylenNodesPrefabsInstance* instance, HaylenOwner owner, HaylenCallback built, HaylenHandle* result, HaylenError* error);
    // Gives a build up. Its callback hears `cancelled` before the call returns, and its nodes go in the next frame.
    HaylenResult (*cancel)(void* self, HaylenHandle build, HaylenError* error);
} HaylenNodesPrefabsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNodesPrefabKindsTable`.
static const char HAYLEN_NODES_PREFAB_KINDS_SERVICE[] = "haylen.nodes.PrefabKinds";

// The kinds of assets that the key `prefab` of a description of nodes names, besides the `.prefab` files and the models of the engine. An asset of a kind goes wherever a prefab goes: in `haylen.nodes.Prefabs`, in saved scenes, inside other prefabs and in `tree:load` of scripts.
typedef struct HaylenNodesPrefabKindsTable {
    // Adds the kind of an asset type under an owner whose end removes it. The kind of a type added last answers, and the nodes that stand stay as they are when it leaves.
    HaylenResult (*add)(void* self, HaylenString assetType, HaylenObject kind, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a kind, after which nothing calls its object. The nodes that stand stay, and a build over frames that still needs the kind fails.
    HaylenResult (*remove)(void* self, HaylenHandle kind, HaylenError* error);
} HaylenNodesPrefabKindsTable;

#ifdef __cplusplus
}
#endif
