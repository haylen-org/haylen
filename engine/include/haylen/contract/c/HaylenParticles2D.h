// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `82f1dfd77817c968f000395e4dfe0a275b316b6ef3e9baae3d8161713dbd910c`.
#pragma once

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The particles of 2D, which the built-in plugin `haylen.particles2d` provides, with the modules that plugins add by name: each one changes the particles of the emitters that name it in every update, such as a wind, a vortex or a swarm that the options of an emitter cannot express, and the emitters of the nodes, which plugins give effects and steer.

// The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in the units of the world, or relative to the emitter for an emitter in local space.
typedef struct HaylenParticles2DModule2DStep {
    HaylenStruct header;
    float deltaSeconds;
    uint32_t count;
    HaylenVec2 center;
    varn_dataview* positions;
    varn_dataview* velocities;
    varn_dataview* ages;
    varn_dataview* lifetimes;
    uint64_t emitter;
    const HaylenVec4* options;
    size_t optionsCount;
    varn_dataview* rotations;
    varn_dataview* spins;
    varn_dataview* startSizes;
    varn_dataview* endSizes;
    varn_dataview* tints;
} HaylenParticles2DModule2DStep;

// The id of the type of `HaylenParticles2DModule2DStep`, the hash of `haylen.particles2d.Module2D.Step`.
static const uint64_t HAYLEN_PARTICLES2D_MODULE2D_STEP_TYPE = 0xE09550A7C56AC7E3ULL;

// An option that a module takes, which an emitter gives by its name.
typedef struct HaylenParticles2DModule2DOption {
    HaylenStruct header;
    HaylenString name;
    HaylenVec4 value;
    uint32_t size;
} HaylenParticles2DModule2DOption;

// The id of the type of `HaylenParticles2DModule2DOption`, the hash of `haylen.particles2d.Module2D.Option`.
static const uint64_t HAYLEN_PARTICLES2D_MODULE2D_OPTION_TYPE = 0xA2A6CCD51EF72408ULL;

// What the emitters of a component do.
typedef struct HaylenParticles2DEmitters2DFacts {
    HaylenStruct header;
    uint32_t emitters;
    uint32_t count;
    bool emitting;
    bool alive;
} HaylenParticles2DEmitters2DFacts;

// The id of the type of `HaylenParticles2DEmitters2DFacts`, the hash of `haylen.particles2d.Emitters2D.Facts`.
static const uint64_t HAYLEN_PARTICLES2D_EMITTERS2D_FACTS_TYPE = 0x50C87AC903EB19A3ULL;

// A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire. An emitter that simulates on the CPU calls `update`, and one that simulates on the GPU runs the compute program of `getKernel`.
typedef struct HaylenParticles2DModule2DTable {
    // Changes the particles of an emitter for one update.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The module runs on the GPU alone."
    HaylenResult (*update)(void* self, const HaylenParticles2DModule2DStep* step, HaylenError* error);
    // Returns the shader package that holds the compute program of the module, which an emitter that simulates on the GPU runs over its particles in each update in the place of `update`, as `docs/2d/particles.md` describes, and which includes `haylen/particles2d.glsl`. A module without one runs on the CPU alone, and an emitter that simulates on the GPU refuses it.
    // The pointer may be null. The module runs on the CPU alone, and an emitter that simulates on the GPU refuses it.
    HaylenBytes (*getKernel)(void* self);
    // Returns the name of the compute program of the module in the shader package that `getKernel` returns.
    // The pointer may be null. The module has no compute program.
    HaylenString (*getKernelProgram)(void* self);
    // Hands the options that the module takes to the sink, at most 16, always the same in the same order. An emitter gives them by their names in its `modules`, and the engine refuses a name that the module lacks and a value with another count of numbers. The step carries them in this order, and the compute program of `getKernel` reads them in it through the block `particles2d_options` of the library that it includes.
    // The pointer may be null. The module takes no options, and an emitter that gives it one is refused.
    void (*listOptions)(void* self, HaylenSink options);
} HaylenParticles2DModule2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenParticles2DModules2DTable`.
static const char HAYLEN_PARTICLES2D_MODULES2D_SERVICE[] = "haylen.particles2d.Modules2D";

// The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles2d` files of their effects.
typedef struct HaylenParticles2DModules2DTable {
    // Adds a module under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a module, and an emitter that still names it fails at its next update with a sentence that names the module.
    HaylenResult (*remove)(void* self, HaylenHandle module, HaylenError* error);
    // Finds a module by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenParticles2DModules2DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenParticles2DEmitters2DTable`.
static const char HAYLEN_PARTICLES2D_EMITTERS2D_SERVICE[] = "haylen.particles2d.Emitters2D";

// The particles of the 2D nodes, the `particles2d` components that plugins add, change and remove through `haylen.nodes.Trees`. This service plays an effect in a component and steers the emitters that play there, such as a burst of sparks at each hit. An effect is the value of an asset of the type `particles2d`: `haylen.assets.Assets.load` loads it from a `.particles2d` file, and `Assets.decode` makes it from the text of one that the plugin wrote itself. A node without the component fails with `notFound`, and so does a component that plays nothing yet and an emitter that its effect lacks.
typedef struct HaylenParticles2DEmitters2DTable {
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
    HaylenResult (*getFacts)(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenParticles2DEmitters2DFacts* result, HaylenError* error);
} HaylenParticles2DEmitters2DTable;

#ifdef __cplusplus
}
#endif
