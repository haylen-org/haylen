#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "haylen/contract/HaylenContract.h"

#ifdef __cplusplus
extern "C" {
#endif

// The qualified name of the service that the gaits of C provide.
static const char TEST_GAITS_SERVICE[] = "test.Gaits";

// What the puppet that the plugin animates by itself shows: whether the last clip that a state played is `stand` with the seconds of its fade, the weights of the clips `walk` and `run` of its blend tree, and the weight of the bone `arms` in the mask of `run`.
typedef struct TestGaitsPuppet {
    bool stands;
    float fadeSeconds;
    float walk;
    float run;
    float arms;
} TestGaitsPuppet;

// The gaits of C: calls that play the one state graph of the plugin on the animator of a 2D node, on that of a 3D node and on a sprite animator over an atlas whose frames a 2D node shows, whose states `stand` and `walk` play the clips of those names, a call that plays a graph of its own on a puppet that the plugin animates by itself, whose state `go` blends the clips `walk` and `run` by the speed, a call that plays a timeline on the nodes under a root, which moves the node `Lamp` one meter up in a second and cuts from the camera `Wide` to the camera `Close` after half of it, a call that sets the parameter `speed` of every character, which walks above 0.5, a call that sends each one back to the state `stand` along the transitions, a call that fires the trigger `halt` of each one, how many changes of state the plugin heard, how many steps of the sprite animator, the camera of the last cut that it heard, and what the puppet shows. A hook of the stage before the updates moves the players, the timeline and the sprite animator.
typedef struct TestGaitsTable {
    HaylenResult (*playOn2D)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*playOn3D)(void* self, uint64_t tree, uint64_t node, HaylenError* error);
    HaylenResult (*playOnSprite)(void* self, uint64_t tree, uint64_t node, HaylenHandle atlas, HaylenError* error);
    HaylenResult (*playOnPuppet)(void* self, HaylenError* error);
    HaylenResult (*playScene)(void* self, uint64_t tree, uint64_t root, HaylenError* error);
    HaylenResult (*setSpeed)(void* self, double speed, HaylenError* error);
    HaylenResult (*rest)(void* self, HaylenError* error);
    HaylenResult (*halt)(void* self, HaylenError* error);
    uint32_t (*countChanges)(void* self);
    uint32_t (*countSteps)(void* self);
    uint64_t (*getCamera)(void* self);
    void (*getPuppet)(void* self, TestGaitsPuppet* puppet);
} TestGaitsTable;

// The entry of the plugin `c-gaits`, a plugin of the engine written in C11 that plays a state graph on the characters of both dimensions and a timeline on a stage through the contract alone.
HAYLEN_PLUGIN_EXPORT HaylenResult haylen_plugin_c_gaits(const HaylenKernel* kernel, HaylenPluginDefinition* definition);

#ifdef __cplusplus
}
#endif
