// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `b78fc74900bf2562361c033a9e07d06103dc810b235b4ce7deecd412ecde772f`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The particles of 3D, which the built-in plugin `haylen.particles3d` provides, with the modules that plugins add by name: each one changes the particles of the emitters that name it in every update, such as a wind, a vortex or a swarm that the options of an emitter cannot express.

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

#ifdef __cplusplus
}
#endif
