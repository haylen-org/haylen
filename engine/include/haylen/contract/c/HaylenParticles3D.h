// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `b4b859b9b8d6840d19db503b492394ad0d6391a77bda310871e382a443c58161`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenProcedural3D.h"

#ifdef __cplusplus
extern "C" {
#endif

// The particles of 3D, which the built-in plugin `haylen.particles3d` provides, with the modules that plugins add by name: each one changes the particles of the emitters that name it in every update, such as a wind, a vortex or a swarm that the options of an emitter cannot express, and the emitters of the nodes, which plugins give effects and steer.

// Where what a plugin simulates moves. The GPU moves many more points, and the CPU keeps their places in its memory, where `readPositions` reads them.
enum HaylenParticles3DSimulationMode3D { HAYLEN_PARTICLES3D_SIMULATION_MODE3D_GPU = 0, HAYLEN_PARTICLES3D_SIMULATION_MODE3D_CPU = 1 };

// The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in meters in the world, or relative to the emitter for an emitter in local space.
typedef struct HaylenParticles3DModule3DStep {
    HaylenStruct header;
    float deltaSeconds;
    uint32_t count;
    HaylenVec3 center;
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
} HaylenParticles3DModule3DStep;

// The id of the type of `HaylenParticles3DModule3DStep`, the hash of `haylen.particles3d.Module3D.Step`.
static const uint64_t HAYLEN_PARTICLES3D_MODULE3D_STEP_TYPE = 0x52ADEAE65C223A95ULL;

// An option that a module takes, which an emitter gives by its name.
typedef struct HaylenParticles3DModule3DOption {
    HaylenStruct header;
    HaylenString name;
    HaylenVec4 value;
    uint32_t size;
} HaylenParticles3DModule3DOption;

// The id of the type of `HaylenParticles3DModule3DOption`, the hash of `haylen.particles3d.Module3D.Option`.
static const uint64_t HAYLEN_PARTICLES3D_MODULE3D_OPTION_TYPE = 0x7642AB5F645D0FF2ULL;

// How `create` makes a cloth. The numbers of a common cloth come from `getDefaults`.
typedef struct HaylenParticles3DCloths3DOptions {
    HaylenStruct header;
    HaylenHandle mesh;
    const uint32_t* pinned;
    size_t pinnedCount;
    bool hasPinnedBox;
    HaylenBox3D pinnedBox;
    HaylenVec3 position;
    HaylenQuat rotation;
    uint32_t simulation;
    uint32_t substeps;
    uint32_t iterations;
    float stiffness;
    float foldStiffness;
    bool selfCollision;
    float damping;
    float drag;
    HaylenVec3 gravity;
    HaylenVec3 wind;
    float gusts;
    float gustLength;
    float thickness;
    float friction;
    bool hasBox;
    HaylenBox3D box;
    bool motion;
} HaylenParticles3DCloths3DOptions;

// The id of the type of `HaylenParticles3DCloths3DOptions`, the hash of `haylen.particles3d.Cloths3D.Options`.
static const uint64_t HAYLEN_PARTICLES3D_CLOTHS3D_OPTIONS_TYPE = 0x5C15B3C9ABFD97E6ULL;

// A ball that a cloth lies on, or a capsule, such as an arm. A plugin that covers a body of 3D physics reads its place and its speed from `haylen.physics3d.Bodies3D`.
typedef struct HaylenParticles3DCloths3DObstacle {
    HaylenStruct header;
    HaylenVec3 position;
    bool isCapsule;
    HaylenVec3 tip;
    float radius;
    HaylenVec3 velocity;
} HaylenParticles3DCloths3DObstacle;

// The id of the type of `HaylenParticles3DCloths3DObstacle`, the hash of `haylen.particles3d.Cloths3D.Obstacle`.
static const uint64_t HAYLEN_PARTICLES3D_CLOTHS3D_OBSTACLE_TYPE = 0xA483D6F7596C2609ULL;

// What a cloth is now.
typedef struct HaylenParticles3DCloths3DDescription {
    HaylenStruct header;
    uint32_t vertexCount;
    uint32_t pointCount;
    HaylenVec3 position;
    HaylenQuat rotation;
    bool held;
    HaylenVec3 gravity;
    HaylenVec3 wind;
    float gusts;
    uint32_t simulation;
} HaylenParticles3DCloths3DDescription;

// The id of the type of `HaylenParticles3DCloths3DDescription`, the hash of `haylen.particles3d.Cloths3D.Description`.
static const uint64_t HAYLEN_PARTICLES3D_CLOTHS3D_DESCRIPTION_TYPE = 0xEEECD99878B976B2ULL;

// How the particles of a liquid push each other.
enum HaylenParticles3DFluids3DMethod { HAYLEN_PARTICLES3D_FLUIDS3D_METHOD_SPH = 0, HAYLEN_PARTICLES3D_FLUIDS3D_METHOD_MPM = 1 };

// How `create` makes a liquid. The numbers of water come from `getDefaults`.
typedef struct HaylenParticles3DFluids3DOptions {
    HaylenStruct header;
    HaylenBox3D box;
    float radius;
    uint32_t method;
    uint32_t simulation;
    uint32_t iterations;
    float viscosity;
    float friction;
    float restitution;
    HaylenVec3 gravity;
    float maxSpeed;
    uint32_t maxParticles;
    uint32_t maxTriangles;
} HaylenParticles3DFluids3DOptions;

// The id of the type of `HaylenParticles3DFluids3DOptions`, the hash of `haylen.particles3d.Fluids3D.Options`.
static const uint64_t HAYLEN_PARTICLES3D_FLUIDS3D_OPTIONS_TYPE = 0x01F08954F02E9302ULL;

// A ball that a liquid flows around. A plugin that puts a body of 3D physics in the liquid reads its place and its speed from `haylen.physics3d.Bodies3D`.
typedef struct HaylenParticles3DFluids3DObstacle {
    HaylenStruct header;
    HaylenVec3 position;
    float radius;
    HaylenVec3 velocity;
} HaylenParticles3DFluids3DObstacle;

// The id of the type of `HaylenParticles3DFluids3DObstacle`, the hash of `haylen.particles3d.Fluids3D.Obstacle`.
static const uint64_t HAYLEN_PARTICLES3D_FLUIDS3D_OBSTACLE_TYPE = 0xAEE4B559421EA29DULL;

// What a liquid is now.
typedef struct HaylenParticles3DFluids3DDescription {
    HaylenStruct header;
    uint32_t count;
    uint32_t maxParticles;
    float radius;
    uint32_t method;
    HaylenVec3 gravity;
    float viscosity;
    uint32_t simulation;
} HaylenParticles3DFluids3DDescription;

// The id of the type of `HaylenParticles3DFluids3DDescription`, the hash of `haylen.particles3d.Fluids3D.Description`.
static const uint64_t HAYLEN_PARTICLES3D_FLUIDS3D_DESCRIPTION_TYPE = 0x7ADDA83FBA522316ULL;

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
typedef struct HaylenParticles3DModule3DTable {
    // Changes the particles of an emitter for one update.
    // The pointer may be null. A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "The module runs on the GPU alone."
    HaylenResult (*update)(void* self, const HaylenParticles3DModule3DStep* step, HaylenError* error);
    // Returns the shader package that holds the compute program of the module, which an emitter that simulates on the GPU runs over its particles in each update in the place of `update`, as `docs/3d/particles.md` describes, and which includes `haylen/3d/particlekernel3d.glsl`. A module without one runs on the CPU alone, and an emitter that simulates on the GPU refuses it.
    // The pointer may be null. The module runs on the CPU alone, and an emitter that simulates on the GPU refuses it.
    HaylenBytes (*getKernel)(void* self);
    // Returns the name of the compute program of the module in the shader package that `getKernel` returns.
    // The pointer may be null. The module has no compute program.
    HaylenString (*getKernelProgram)(void* self);
    // Hands the options that the module takes to the sink, at most 16, always the same in the same order. An emitter gives them by their names in its `modules`, and the engine refuses a name that the module lacks and a value with another count of numbers. The step carries them in this order, and the compute program of `getKernel` reads them in it through the block `particles3d_options` of the library that it includes.
    // The pointer may be null. The module takes no options, and an emitter that gives it one is refused.
    void (*listOptions)(void* self, HaylenSink options);
} HaylenParticles3DModule3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenParticles3DModules3DTable`.
static const char HAYLEN_PARTICLES3D_MODULES3D_SERVICE[] = "haylen.particles3d.Modules3D";

// The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects.
typedef struct HaylenParticles3DModules3DTable {
    // Adds a module under a name until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenString name, HaylenObject module, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a module, and an emitter that still names it fails at its next update with a sentence that names the module.
    HaylenResult (*remove)(void* self, HaylenHandle module, HaylenError* error);
    // Finds a module by its name.
    HaylenResult (*find)(void* self, HaylenString name, HaylenObject* result, HaylenError* error);
} HaylenParticles3DModules3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenParticles3DCloths3DTable`.
static const char HAYLEN_PARTICLES3D_CLOTHS3D_SERVICE[] = "haylen.particles3d.Cloths3D";

// The cloths of plugins, such as flags, curtains, capes and tablecloths: meshes whose vertices hold each other, which the wind and the gravity move, which hang from their pinned vertices and which lie on moving balls and capsules, a solid and the walls of a box. A cloth is for the eyes alone and pushes nothing, while a cloth that pushes bodies is a soft body of `haylen.physics3d`. A plugin makes one from a mesh, updates it once in each frame, such as in a hook of `haylen.stage.update`, and places its mesh in a render world. Every place is in meters in the space of the mesh, so an instance at the origin shows the cloth where it stands in the world. When another GPU device replaces a lost one, a cloth that moved there starts again from the shape of its mesh.
typedef struct HaylenParticles3DCloths3DTable {
    // Returns the options of a cloth without a mesh and pinned vertices that moves on the GPU in still air, which a plugin changes before it makes one.
    void (*getDefaults)(void* self, HaylenParticles3DCloths3DOptions* result);
    // Makes a cloth, whose mesh shows it at rest until the first update.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenParticles3DCloths3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns what a cloth is now.
    HaylenResult (*describe)(void* self, HaylenHandle cloth, HaylenParticles3DCloths3DDescription* result, HaylenError* error);
    // Moves a cloth and gives its mesh the new shape, once in each frame before the frame renders. The cloth moves in steps of 1/60 of a second, at most four in one update, and waits while its compute programs compile.
    HaylenResult (*update)(void* self, HaylenHandle cloth, float deltaSeconds, HaylenError* error);
    // Moves the pinned vertices, such as a cape with the shoulders that wear it, and the next update draws the cloth after them. A plugin calls `restart` after a jump to a far place.
    HaylenResult (*setPose)(void* self, HaylenHandle cloth, HaylenVec3 position, HaylenQuat rotation, HaylenError* error);
    // Lets go of the pinned vertices, so the cloth falls until `restart` pins them again. It fails with `invalid` for a cloth without a box, which would fall forever.
    HaylenResult (*releasePins)(void* self, HaylenHandle cloth, HaylenError* error);
    // Puts a cloth back in the shape of its mesh at its pose, at rest and pinned, in the next update.
    HaylenResult (*restart)(void* self, HaylenHandle cloth, HaylenError* error);
    // Places the balls and the capsules that a cloth lies on from the next update on, in the place of those before. They stand where they are until another call.
    HaylenResult (*setObstacles)(void* self, HaylenHandle cloth, const HaylenParticles3DCloths3DObstacle* obstacles, size_t obstaclesCount, HaylenError* error);
    // Gives a cloth a solid of any form to lie on, such as a table or the back of an animal, in the place of the one before. A point that lies deeper in the solid than the `band` of the field stays there.
    HaylenResult (*setCollisionField)(void* self, HaylenHandle cloth, const HaylenProcedural3DGenerators3DField* field, HaylenVec3 position, HaylenError* error);
    // Takes the solid away.
    HaylenResult (*clearCollisionField)(void* self, HaylenHandle cloth, HaylenError* error);
    // Changes the acceleration of a cloth.
    HaylenResult (*setGravity)(void* self, HaylenHandle cloth, HaylenVec3 gravity, HaylenError* error);
    // Changes the wind that blows on a cloth.
    HaylenResult (*setWind)(void* self, HaylenHandle cloth, HaylenVec3 wind, HaylenError* error);
    // Changes how much the gusts of the wind sway a cloth.
    HaylenResult (*setGusts)(void* self, HaylenHandle cloth, float gusts, HaylenError* error);
    // Returns a handle of the mesh of a cloth, which `RenderWorlds3D.addMesh` draws with any material and which shows each update by itself.
    HaylenResult (*getMesh)(void* self, HaylenHandle cloth, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Writes where every vertex stands as the mesh shows it, in the order of the mesh, in one call. It fails with `unsupported` for a cloth that moves on the GPU, whose vertices the CPU never reads, so make the cloth with the simulation `cpu`.
    HaylenResult (*readPositions)(void* self, HaylenHandle cloth, varn_dataview* positions, uint32_t* result, HaylenError* error);
    // Returns a cloth as an object of the registered type `Cloth3D`, which reaches a script as a cloth of `haylen.particles3d`. The object is valid while the handle is, and a script keeps the cloth itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle cloth, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a cloth that a script or another plugin hands over as an object of the registered type `Cloth3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the cloth takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a cloth go. Its mesh stays as it is for whatever still draws it.
    HaylenResult (*release)(void* self, HaylenHandle cloth, HaylenError* error);
} HaylenParticles3DCloths3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenParticles3DFluids3DTable`.
static const char HAYLEN_PARTICLES3D_FLUIDS3D_SERVICE[] = "haylen.particles3d.Fluids3D";

// The liquids of plugins, such as water, lava and mud: particles that push each other in a box and flow around its walls, a solid and moving balls, under one surface that is a mesh. A liquid is for the eyes alone and pushes nothing. A plugin makes one, fills a part of its box, updates it once in each frame, such as in a hook of `haylen.stage.update`, and places its mesh in a render world with any material. Every place is in meters in the space of the mesh, so an instance of the mesh places, turns and scales the liquid in the world. When another GPU device replaces a lost one, a liquid that moved there goes on empty.
typedef struct HaylenParticles3DFluids3DTable {
    // Returns the options of water in a box of two by one by two meters that stands on the origin and moves on the GPU, which a plugin changes before it makes a liquid.
    void (*getDefaults)(void* self, HaylenParticles3DFluids3DOptions* result);
    // Makes a liquid without particles.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenParticles3DFluids3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns what a liquid is now.
    HaylenResult (*describe)(void* self, HaylenHandle fluid, HaylenParticles3DFluids3DDescription* result, HaylenError* error);
    // Moves a liquid and gives its mesh the new surface, once in each frame before the frame renders. The liquid moves in steps of 1/60 of a second, at most four in one update, and waits while its compute programs compile.
    HaylenResult (*update)(void* self, HaylenHandle fluid, float deltaSeconds, HaylenError* error);
    // Adds one particle, such as those of a tap in each frame. The box takes in a position outside of it.
    HaylenResult (*spawn)(void* self, HaylenHandle fluid, HaylenVec3 position, HaylenVec3 velocity, bool* result, HaylenError* error);
    // Fills the part of an area that lies inside the box with particles two radii apart. A plugin fills where no particle is yet, since particles that start inside others burst apart.
    HaylenResult (*fill)(void* self, HaylenHandle fluid, HaylenBox3D area, HaylenVec3 velocity, uint32_t* result, HaylenError* error);
    // Takes every particle away.
    HaylenResult (*clear)(void* self, HaylenHandle fluid, HaylenError* error);
    // Places the balls that a liquid flows around from the next update on, in the place of those before. They stand where they are until another call.
    HaylenResult (*setObstacles)(void* self, HaylenHandle fluid, const HaylenParticles3DFluids3DObstacle* obstacles, size_t obstaclesCount, HaylenError* error);
    // Gives a fluid a solid of any form to flow around, such as the inside of a bowl, in the place of the one before. A particle that lies deeper in the solid than the `band` of the field stays there.
    HaylenResult (*setCollisionField)(void* self, HaylenHandle fluid, const HaylenProcedural3DGenerators3DField* field, HaylenVec3 position, HaylenError* error);
    // Takes the solid away.
    HaylenResult (*clearCollisionField)(void* self, HaylenHandle fluid, HaylenError* error);
    // Changes the acceleration of a fluid.
    HaylenResult (*setGravity)(void* self, HaylenHandle fluid, HaylenVec3 gravity, HaylenError* error);
    // Changes how thick a liquid is, such as lava that cools.
    HaylenResult (*setViscosity)(void* self, HaylenHandle fluid, float viscosity, HaylenError* error);
    // Returns a handle of the mesh of the surface, which `RenderWorlds3D.addMesh` draws with any material and which shows each update by itself. Its colors are white and it has no texture coordinates.
    HaylenResult (*getMesh)(void* self, HaylenHandle fluid, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Writes where every particle stands in the surface of the last update, in one call. The order of the particles changes from one update to the next. It fails with `unsupported` for a fluid that moves on the GPU, whose particles the CPU never reads, so make the fluid with the simulation `cpu`.
    HaylenResult (*readPositions)(void* self, HaylenHandle fluid, varn_dataview* positions, uint32_t* result, HaylenError* error);
    // Returns a fluid as an object of the registered type `Fluid3D`, which reaches a script as a fluid of `haylen.particles3d`. The object is valid while the handle is, and a script keeps the fluid itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle fluid, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a fluid that a script or another plugin hands over as an object of the registered type `Fluid3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the fluid takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a fluid go. Its mesh stays as it is for whatever still draws it.
    HaylenResult (*release)(void* self, HaylenHandle fluid, HaylenError* error);
} HaylenParticles3DFluids3DTable;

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
