// The command "haylen engine contract" generates this file from `engine/contract/lighting3d.json`, and the digest of the rest of the file is `45cc3dc076138182b797ec2a9adef6d7be0023847e8fec68de7e606888653404`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The baked light of 3D, which the built-in plugin `haylen.graphics3d` provides: the light of the probes of a grid and the profiles of lights, which plugins of every language make from their own bakes and measurements. The environments, the fog, the grids and the time of day themselves are components of nodes, which `haylen.nodes.Trees` adds, and the lights belong to nodes and to `haylen.graphics3d.RenderWorlds3D`.

// The probes that `create` makes.
typedef struct HaylenLighting3DLightProbes3DOptions {
    HaylenStruct header;
    uint32_t countX;
    uint32_t countY;
    uint32_t countZ;
    varn_dataview* harmonics;
    varn_dataview* weights;
} HaylenLighting3DLightProbes3DOptions;

// The id of the type of `HaylenLighting3DLightProbes3DOptions`, the hash of `haylen.lighting3d.LightProbes3D.Options`.
static const uint64_t HAYLEN_LIGHTING3D_LIGHT_PROBES3D_OPTIONS_TYPE = 0xE68D3615C62C56DBULL;

// The profile that `create` makes.
typedef struct HaylenLighting3DLightProfiles3DOptions {
    HaylenStruct header;
    float peakIntensity;
    varn_dataview* samples;
} HaylenLighting3DLightProfiles3DOptions;

// The id of the type of `HaylenLighting3DLightProfiles3DOptions`, the hash of `haylen.lighting3d.LightProfiles3D.Options`.
static const uint64_t HAYLEN_LIGHTING3D_LIGHT_PROFILES3D_OPTIONS_TYPE = 0x15B7D0F3F80775F2ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenLighting3DLightProbes3DTable`.
static const char HAYLEN_LIGHTING3D_LIGHT_PROBES3D_SERVICE[] = "haylen.lighting3d.LightProbes3D";

// The light that a tool or a plugin baked for the probes of a grid, kept until it is released or its owner ends. A `lightProbeGrid3d` component gives it in place of captures of the world, along its own axes.
typedef struct HaylenLighting3DLightProbes3DTable {
    // Makes the probes of a grid of light that is already baked.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenLighting3DLightProbes3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Gives the `lightProbeGrid3d` component of a node the probes in place of captures of the world, or captures again for 0. The component keeps its box, its blend distance and its other properties. A saved node leaves the probes out.
    HaylenResult (*setOfComponent)(void* self, HaylenHandle probes, uint64_t tree, uint64_t node, HaylenError* error);
    // Returns a handle of the baked probes of the `lightProbeGrid3d` component of a node. It fails with `notFound` for a component without baked probes.
    HaylenResult (*getOfComponent)(void* self, uint64_t tree, uint64_t node, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the probes as an object of the registered type `LightProbes3D`, which reaches a script as an object of `haylen.lighting3d`. The object is valid while the handle is, and a script keeps the probes itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle probes, HaylenInstance* result, HaylenError* error);
    // Returns a handle of the probes that a script or another plugin hands over as an object of the registered type `LightProbes3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the probes takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets the probes go. The components that give their light keep it.
    HaylenResult (*release)(void* self, HaylenHandle probes, HaylenError* error);
} HaylenLighting3DLightProbes3DTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenLighting3DLightProfiles3DTable`.
static const char HAYLEN_LIGHTING3D_LIGHT_PROFILES3D_SERVICE[] = "haylen.lighting3d.LightProfiles3D";

// The distributions of the light of real luminaires, kept until they are released or their owners end, which the point lights of `haylen.graphics3d.RenderWorlds3D` shine by.
typedef struct HaylenLighting3DLightProfiles3DTable {
    // Makes a profile of its shares, such as those of a measurement in a format of its own.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenLighting3DLightProfiles3DOptions* options, HaylenHandle* result, HaylenError* error);
    // Reads the text of an IES file of LM-63, as the asset type `lightProfile3d` does.
    HaylenResult (*read)(void* self, HaylenOwner owner, HaylenString text, HaylenString name, HaylenHandle* result, HaylenError* error);
    // Returns a profile as an object of the registered type `LightProfile3D`, which reaches a script as an object of `haylen.lighting3d`. The object is valid while the handle is, and a script keeps the profile itself for as long as it needs it.
    HaylenResult (*getInstance)(void* self, HaylenHandle profile, HaylenInstance* result, HaylenError* error);
    // Returns a handle of a profile that a script or another plugin hands over as an object of the registered type `LightProfile3D`, which both sides then share. The object of a script is valid only during the call that hands it over, so a plugin that keeps the profile takes its handle here.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Lets a profile go. The lights that shine by it keep it.
    HaylenResult (*release)(void* self, HaylenHandle profile, HaylenError* error);
} HaylenLighting3DLightProfiles3DTable;

#ifdef __cplusplus
}
#endif
