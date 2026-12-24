// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `9a06e7d21dd65f84d8aeeac9f069c2aadcbef2ab72e5b5d7bd75698167c37066`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The particles of 3D, which the built-in plugin `haylen.particles3d` provides, with the modules that plugins add by name: each one changes the particles of the emitters that name it in every update, such as a wind, a vortex or a swarm that the options of an emitter cannot express, and the emitters of the nodes, which plugins give effects and steer.

// The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in meters in the world, or relative to the emitter for an emitter in local space.
typedef struct HaylenParticles3DModuleStep {
    HaylenStruct header;
    float deltaSeconds;
    uint32_t count;
    HaylenVec3 center;
    varn_dataview* positions;
    varn_dataview* velocities;
    varn_dataview* ages;
    varn_dataview* lifetimes;
} HaylenParticles3DModuleStep;

// The id of the type of `HaylenParticles3DModuleStep`, the hash of `haylen.particles3d.Module.Step`.
static const uint64_t HAYLEN_PARTICLES3D_MODULE_STEP_TYPE = 0x600F8A38AAA0037CULL;

// What the emitters of a component do.
typedef struct HaylenParticles3DEmitters3DFacts {
    HaylenStruct header;
    uint32_t emitters;
    uint32_t count;
    bool emitting;
    bool alive;
} HaylenParticles3DEmitters3DFacts;

// The id of the type of `HaylenParticles3DEmitters3DFacts`, the hash of `haylen.particles3d.Emitters3D.Facts`.
static const uint64_t HAYLEN_PARTICLES3D_EMITTERS3D_FACTS_TYPE = 0xDA058504C76A71A5ULL;

// A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire. An emitter that simulates on the CPU calls `update`, and one that simulates on the GPU runs the compute program of `getKernel`.
typedef struct HaylenParticles3DModuleTable {
    // Changes the particles of an emitter for one update.
    HaylenResult (*update)(void* self, const HaylenParticles3DModuleStep* step, HaylenError* error);
    // Returns the shader package that holds the compute program of the module, which an emitter that simulates on the GPU runs over its particles in each update in the place of `update`, as `docs/3d/particles.md` describes, and which includes `haylen/3d/particlekernel3d.glsl`. A module without one runs on the CPU alone, and an emitter that simulates on the GPU refuses it.
    HaylenBytes (*getKernel)(void* self);
    // Returns the name of the compute program of the module in the shader package that `getKernel` returns.
    HaylenString (*getKernelProgram)(void* self);
} HaylenParticles3DModuleTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenParticles3DModulesTable`.
static const char HAYLEN_PARTICLES3D_MODULES_SERVICE[] = "haylen.particles3d.Modules";

// The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects.
typedef struct HaylenParticles3DModulesTable {
    // Adds a module under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a module, and an emitter that still names it fails at its next update with a sentence that names the module.
    HaylenResult (*remove)(void* self, HaylenHandle module, HaylenError* error);
    // Finds a module by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenParticles3DModulesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenParticles3DEmitters3DTable`.
static const char HAYLEN_PARTICLES3D_EMITTERS3D_SERVICE[] = "haylen.particles3d.Emitters3D";

// The particles of the 3D nodes, the `particles3d` components that plugins add, change and remove through `haylen.nodes.Trees`. This service plays an effect in a component and steers the emitters that play there, such as a burst of sparks at each hit. An effect is the value of an asset of the type `particles3d`: `haylen.assets.Assets.load` loads it from a `.particles3d` file, and `Assets.decode` makes it from the text of one that the plugin wrote itself. A node without the component fails with `notFound`, and so does a component that plays nothing yet and an emitter that its effect lacks.
typedef struct HaylenParticles3DEmitters3DTable {
    // Plays an effect in the component from its start, in the place of what it played. The component keeps the effect for as long as it plays, and saving the nodes leaves it out, unlike the path in its property `effect`.
    HaylenResult (*setEffect)(void* self, uint64_t tree, uint64_t node, HaylenInstance effect, HaylenError* error);
    // Spawns particles at once at the place of the node as it stands now, besides those that the emitter spawns by itself. An emitter holds at most its `maxParticles`.
    HaylenResult (*burst)(void* self, uint64_t tree, uint64_t node, HaylenString emitter, uint32_t count, HaylenError* error);
    // Lets the emitters spawn particles by themselves again, from where their cycle stopped, or from the start of the cycle once it ended.
    HaylenResult (*start)(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error);
    // Stops the emitters from spawning particles by themselves. The particles that live go on until their lives end, and `burst` still spawns some.
    HaylenResult (*stop)(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error);
    // Removes the particles and plays the emitters from their start again.
    HaylenResult (*restart)(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error);
    // Removes the particles, while the emitters go on.
    HaylenResult (*clear)(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error);
    // Returns what the emitters do now. A component that plays nothing yet answers with no emitters.
    HaylenResult (*getFacts)(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenParticles3DEmitters3DFacts* result, HaylenError* error);
} HaylenParticles3DEmitters3DTable;

#ifdef __cplusplus
}
#endif
