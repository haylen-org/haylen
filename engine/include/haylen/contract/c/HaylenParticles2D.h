// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `8cb9752cc9767943c66eb526f2adc7b2f3cf4f702c1c4dce3f329416ea91b93e`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The particles of 2D, which the built-in plugin `haylen.particles2d` provides, with the modules that plugins add by name: each one changes the particles of the emitters that name it in every update, such as a wind, a vortex or a swarm that the options of an emitter cannot express.

// The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in the units of the world, or relative to the emitter for an emitter in local space.
typedef struct HaylenParticles2DModuleStep {
    HaylenStruct header;
    float deltaSeconds;
    uint32_t count;
    HaylenVec2 center;
    varn_dataview* positions;
    varn_dataview* velocities;
    varn_dataview* ages;
    varn_dataview* lifetimes;
} HaylenParticles2DModuleStep;

// The id of the type of `HaylenParticles2DModuleStep`, the hash of `haylen.particles2d.Module.Step`.
static const uint64_t HAYLEN_PARTICLES2D_MODULE_STEP_TYPE = 0xF061FF72B4C2146DULL;

// A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire. An emitter that simulates on the CPU calls `update`, and one that simulates on the GPU runs the compute program of `getKernel`.
typedef struct HaylenParticles2DModuleTable {
    // Changes the particles of an emitter for one update.
    HaylenResult (*update)(void* self, const HaylenParticles2DModuleStep* step, HaylenError* error);
    // Returns the shader package that holds the compute program of the module, which an emitter that simulates on the GPU runs over its particles in each update in the place of `update`, as `docs/2d/particles.md` describes, and which includes `haylen/particles2d.glsl`. A module without one runs on the CPU alone, and an emitter that simulates on the GPU refuses it.
    HaylenBytes (*getKernel)(void* self);
    // Returns the name of the compute program of the module in the shader package that `getKernel` returns.
    HaylenString (*getKernelProgram)(void* self);
} HaylenParticles2DModuleTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenParticles2DModulesTable`.
static const char HAYLEN_PARTICLES2D_MODULES_SERVICE[] = "haylen.particles2d.Modules";

// The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles` files of their effects.
typedef struct HaylenParticles2DModulesTable {
    // Adds a module under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a module, and an emitter that still names it fails at its next update with a sentence that names the module.
    HaylenResult (*remove)(void* self, HaylenHandle module, HaylenError* error);
    // Finds a module by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenParticles2DModulesTable;

#ifdef __cplusplus
}
#endif
