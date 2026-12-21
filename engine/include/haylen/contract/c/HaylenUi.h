// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `53987c44e5ad274a1a9836ef3780078138ade3a2f3c1d773ecfe9809d1756775`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContractVersion.h"

#ifdef __cplusplus
extern "C" {
#endif

// The interface of the engine, which the built-in plugin `haylen.ui` provides: the GUIs that the app mounts from trees of nodes, the themes that draw them and the navigation between the screens of the app.

// Where a GUI lays out its root: inside the safe area, over the whole visible screen, or inside the area of a node of another GUI, such as the middle between the bars of an app.
enum HaylenUiPlacement { HAYLEN_UI_PLACEMENT_SAFE = 0, HAYLEN_UI_PLACEMENT_SCREEN = 1, HAYLEN_UI_PLACEMENT_REGION = 2 };

// How a GUI mounts.
typedef struct HaylenUiGuisMount {
    HaylenStruct header;
    uint32_t placement;
    int32_t layer;
    HaylenOwner owner;
} HaylenUiGuisMount;

// The id of the type of `HaylenUiGuisMount`, the hash of `haylen.ui.Guis.Mount`.
static const uint64_t HAYLEN_UI_GUIS_MOUNT_TYPE = 0x98498CD1C9103F5DULL;

// How a change of theme reaches the screen.
typedef struct HaylenUiThemesChange {
    HaylenStruct header;
    float seconds;
} HaylenUiThemesChange;

// The id of the type of `HaylenUiThemesChange`, the hash of `haylen.ui.Themes.Change`.
static const uint64_t HAYLEN_UI_THEMES_CHANGE_TYPE = 0x8565ADC308768722ULL;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiGuisTable`.
static const char HAYLEN_UI_GUIS_SERVICE[] = "haylen.ui.Guis";

// The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player.
typedef struct HaylenUiGuisTable {
    // Builds a GUI from a tree of nodes and mounts it. The tree is a map with the `kind` of its root, its properties and its `children`, as the GUI files of the UI hold it.
    HaylenResult (*mount)(void* self, HaylenVariant tree, const HaylenUiGuisMount* options, HaylenHandle* result, HaylenError* error);
    // Unmounts a GUI, whose handle then goes stale. A GUI whose collections bind cells refuses to unmount.
    HaylenResult (*unmount)(void* self, HaylenHandle gui, HaylenError* error);
    // Sets properties of a node of a GUI by the id of the node, which the GUI applies before it next lays out.
    HaylenResult (*set)(void* self, HaylenHandle gui, HaylenString node, HaylenVariant properties, HaylenError* error);
    // Returns the box of a node in design units, as the last layout placed it.
    HaylenResult (*getBounds)(void* self, HaylenHandle gui, HaylenString node, HaylenRect* result, HaylenError* error);
    // Counts the mounted GUIs, those that the app mounts in any language and those of the screens of the navigation.
    uint32_t (*getCount)(void* self);
} HaylenUiGuisTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiThemesTable`.
static const char HAYLEN_UI_THEMES_SERVICE[] = "haylen.ui.Themes";

// The themes that the GUIs draw with, among which the app picks the theme on screen by name.
typedef struct HaylenUiThemesTable {
    // Puts the theme of a name on screen, as the default dark and light themes or a theme that the app added.
    HaylenResult (*setActive)(void* self, HaylenString name, const HaylenUiThemesChange* options, HaylenError* error);
    // Returns the name of the theme that the app chose.
    HaylenString (*getActive)(void* self);
    // Tells whether a change between two themes still moves.
    bool (*isMoving)(void* self);
} HaylenUiThemesTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenUiNavigationTable`.
static const char HAYLEN_UI_NAVIGATION_SERVICE[] = "haylen.ui.Navigation";

// The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
typedef struct HaylenUiNavigationTable {
    // Tells whether a back of the system would act inside the app, such as popping a stack or dismissing a presentation, instead of leaving it.
    HaylenResult (*canGoBack)(void* self, bool* result, HaylenError* error);
    // Goes back through the layers from the top, as the back of the system does. A failure of the `back` hook of a screen fails the call.
    HaylenResult (*goBack)(void* self, bool* result, HaylenError* error);
    // Shows a toast, a snackbar or a banner above every GUI, from a map of the properties of the message, such as `text` and `style`.
    HaylenResult (*showMessage)(void* self, HaylenVariant properties, HaylenError* error);
} HaylenUiNavigationTable;

#ifdef __cplusplus
}
#endif
