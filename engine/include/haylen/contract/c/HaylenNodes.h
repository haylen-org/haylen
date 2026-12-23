// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `69381b6441e9d95042187e4dc085faefdcb427e6f884607927adbddf196b6b9e`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The nodes of the engine, which the built-in plugin `haylen.nodes` provides: the one registry of the component types that the nodes of both dimensions hold, where the built-in types and the types of plugins register alike and where saved scenes and scripts find them by name. A type of a plugin receives the nodes of its components as objects of the registered type of the nodes of their dimension, `Node2D` with its transform in 2D and `Node3D` in 3D, whose properties `haylen.core.Types` reads and writes.

// The phases of the frame that the nodes plugin runs the components in.
enum HaylenNodesPhase { HAYLEN_NODES_PHASE_FIXED_UPDATE = 0, HAYLEN_NODES_PHASE_UPDATE = 1, HAYLEN_NODES_PHASE_LATE_UPDATE = 2, HAYLEN_NODES_PHASE_AFTER_TRANSFORMS = 3 };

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

// What a component type holds and when it runs.
typedef struct HaylenNodesComponentTypesDescription {
    HaylenStruct header;
    uint32_t type;
    const uint32_t* dimensions;
    size_t dimensionsCount;
    const uint32_t* phases;
    size_t phasesCount;
    HaylenString group;
} HaylenNodesComponentTypesDescription;

// The id of the type of `HaylenNodesComponentTypesDescription`, the hash of `haylen.nodes.ComponentTypes.Description`.
static const uint64_t HAYLEN_NODES_COMPONENT_TYPES_DESCRIPTION_TYPE = 0xBE34EE0C696B53F7ULL;

// A component type that a plugin adds, such as a spinner or a health bar, whose components each hold an object of the registered type of its values, which the type makes and destroys and whose properties the engine reads and writes through the accessors of that type. The object of the type stays usable until it destroyed the last component it made, which a tree outside a world keeps until the tree goes.
typedef struct HaylenNodesComponentTypeTable {
    // Makes the values of a new component with the default values of the type, which the engine then writes the options of the component into.
    HaylenResult (*create)(void* self, const HaylenNodesComponentTypeComponent* options, HaylenInstance* result, HaylenError* error);
    // Destroys the values of a component that left its node.
    void (*destroy)(void* self, HaylenInstance component);
    // Runs the components of one tree in a phase that the type names, once for every tree, so a type never runs once for each node. The call changes no component of the tree, while it moves the nodes through their properties.
    HaylenResult (*run)(void* self, uint32_t phase, const HaylenNodesComponentTypeBatch* batch, HaylenError* error);
    // Tells whether a component whose node is on moves by itself, such as an animator that plays, so an app that redraws on change keeps drawing while it moves.
    bool (*isAnimating)(void* self, const HaylenInstance* components, size_t componentsCount);
} HaylenNodesComponentTypeTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenNodesComponentTypesTable`.
static const char HAYLEN_NODES_COMPONENT_TYPES_SERVICE[] = "haylen.nodes.ComponentTypes";

// The component types that plugins add to the nodes of both dimensions, which apps add to nodes, saved scenes name and scripts find by name like the built-in types, such as `{"spinner": {"speed": 2}}` in the components of a node.
typedef struct HaylenNodesComponentTypesTable {
    // Adds a component type under an owner whose end removes it, which takes its components out of the trees of every world.
    HaylenResult (*add)(void* self, HaylenString name, const HaylenNodesComponentTypesDescription* description, HaylenObject component, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a component type, which takes its components out of the trees of every world.
    HaylenResult (*remove)(void* self, HaylenHandle component, HaylenError* error);
} HaylenNodesComponentTypesTable;

#ifdef __cplusplus
}
#endif
