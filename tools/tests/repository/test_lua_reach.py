import re
from types import MappingProxyType

from tests.support.engine_sources import EngineSources


class LuaReachTest:
    """Every public header of the engine reaches Lua through the includes of the Lua layer, besides the headers that this test names with the reason, so a capability of C++ that no binding exports shows here, while the classes of content keys never reach Lua."""

    INCLUDE = re.compile(r'^\s*#\s*include\s+"(haylen/[^"]+)"', re.MULTILINE)
    PUBLIC = "engine/include/"
    GENERATED = re.compile(r"^// The command \"haylen engine contract\" generates this file from ")
    KEYS = (
        "haylen/content/Bootstrap.hpp",
        "haylen/content/CompositeKeyProvider.hpp",
        "haylen/content/EmbeddedKeyProvider.hpp",
        "haylen/content/KeyProvider.hpp",
        "haylen/content/KeyProviderClient.hpp",
        "haylen/content/KeyProviderProvider.hpp",
        "haylen/content/KeyProvidersClient.hpp",
        "haylen/content/KeyProvidersProvider.hpp",
    )
    FOLDERS = MappingProxyType(
        {
            "haylen/contract/": "The boundary header and the C headers of the contract are the face of plugins in C, and Lua reaches each service through the binding of its context.",
            "haylen/graphics/StreamedResource.hpp": "A C++ plugin streams the levels of a thing of its own through it, and Lua reads and bounds what streams with `graphics.streaming` and `graphics.setStreaming`.",
            "haylen/native/": "The native parts of plugins open the libraries of their system with it, and Lua reaches what they do through the bridge.",
            "haylen/platform/apple/": "The Objective-C headers serve the native parts of plugins on Apple platforms, which Lua calls through the bridge.",
            "haylen/port/": "The API of ports serves the runtimes of private platforms, which run before and around every Lua state.",
        }
    )
    HEADERS = MappingProxyType(
        {
            "haylen/2d/graphics/DrawablePool2D.hpp": "A C++ plugin adds a kind of drawable to the 2D node drawer with it, and Lua draws through the components of its nodes.",
            "haylen/2d/graphics/LitPool2D.hpp": "A C++ plugin adds a light or an occluder of its own to the 2D node drawer with it, and Lua lights through the components of its nodes.",
            "haylen/2d/graphics/ViewedPool2D.hpp": "A C++ plugin follows where the nodes of a tree show on the screen with it, and Lua hears the pointers there through the component `pointer2d`.",
            "haylen/2d/nodes/ShapePool2D.hpp": "A C++ plugin gives the nodes of 2D shapes of its own with it, and Lua names them by the shape `body` of the component `pointer2d`.",
            "haylen/nodes/PointerView.hpp": "The renderer of a C++ plugin casts the pointers of the screen through its views with it, and Lua hears them through the components `pointer2d` and `pointer3d`.",
            "haylen/nodes/ScreenPointers.hpp": "The renderer of a C++ plugin adds its views to the pointers of the screen with it, and Lua hears them through the components `pointer2d` and `pointer3d`.",
            "haylen/2d/graphics/SceneTransition2D.hpp": "The 2D renderer offers its transitions to the scene manager by name, which Lua names in the options of a change of scene.",
            "haylen/2d/navigation/CrowdBackend2D.hpp": "A backend of 2D navigation implements it for the crowds of its meshes, and Lua moves those crowds through `Crowd2D`, which calls it.",
            "haylen/2d/navigation/NavMeshBackend2D.hpp": "A backend of 2D navigation implements it for the meshes it builds, and Lua walks those meshes through `NavMesh2D`, which calls it.",
            "haylen/2d/navigation/delaunay/Delaunay2DPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua builds and walks its meshes with the backend `delaunay` through `haylen.navigation2d`.",
            "haylen/2d/nodes/NodePlacement2D.hpp": "The 2D node drawer splits the transforms of nodes with it, and Lua reads the transforms of the nodes.",
            "haylen/2d/nodes/NodeKeys2D.hpp": "The services of the contract find the trees that a call names by their keys with it, and Lua holds a tree itself.",
            "haylen/physics/StateBytes.hpp": "The simulations and the helpers of a world write their saved state through it, and Lua saves and restores the world as a subject of the snapshots.",
            "haylen/2d/physics/box2d/Box2DPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua names its backend `box2d` in the options of a world.",
            "haylen/2d/tiled/MapWriter2D.hpp": "A map writes its Tiled JSON through it, which Lua asks the map for.",
            "haylen/2d/tiled/ObjectFactories2D.hpp": "C++ apps spawn the objects of a map by their class, and Lua reads the objects of a map as tables.",
            "haylen/3d/animation/BoneChain3D.hpp": "The kinds `ccd`, `fabrik`, `jacobian`, `spline` and `springBones` read their chains with it, which Lua names by their `root` and `tip` in the description of `animator:addModifier`.",
            "haylen/3d/animation/CcdIk3D.hpp": "Lua makes the skeleton modifier of the kind `ccd` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/ChainLimits3D.hpp": "The kinds `ccd` and `jacobian` read the limits of the joints of their chains with it, which Lua gives as tables in the description of `animator:addModifier`.",
            "haylen/3d/animation/ConvertTransform3D.hpp": "Lua makes the skeleton modifier of the kind `convertTransform` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/CopyTransform3D.hpp": "Lua makes the skeleton modifier of the kind `copyTransform` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/FabrikIk3D.hpp": "Lua makes the skeleton modifier of the kind `fabrik` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/FootPlacement3D.hpp": "Lua makes the skeleton modifier of the kind `footPlacement` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/GltfNodeNames3D.hpp": "The model asset and the readers of clips name the nodes of a glTF file through it, and Lua reads those names on the nodes and on the tracks of the clips that a model makes.",
            "haylen/3d/animation/JacobianIk3D.hpp": "Lua makes the skeleton modifier of the kind `jacobian` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/JointLimit3D.hpp": "The kinds `ccd`, `jacobian` and `limitRotation` read the limits of their joints with it, which Lua gives as tables in the description of `animator:addModifier`.",
            "haylen/3d/animation/LimitAngularVelocity3D.hpp": "Lua makes the skeleton modifier of the kind `limitAngularVelocity` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/LimitRotation3D.hpp": "Lua makes the skeleton modifier of the kind `limitRotation` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/LookAt3D.hpp": "Lua makes the skeleton modifier of the kind `lookAt` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/SplineIk3D.hpp": "Lua makes the skeleton modifier of the kind `spline` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/SpringBones3D.hpp": "Lua makes the skeleton modifier of the kind `springBones` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/TrackedBody3D.hpp": "Lua makes the skeleton modifier of the kind `trackedBody` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/SkeletonValues3D.hpp": "The services of the contract convert the bones of a skeleton with it, which Lua reads as tables.",
            "haylen/3d/animation/TrackedFace3D.hpp": "Lua makes the skeleton modifier of the kind `trackedFace` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/TrackedHand3D.hpp": "Lua makes the skeleton modifier of the kind `trackedHand` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/TwistDistribution3D.hpp": "Lua makes the skeleton modifier of the kind `twistDistribution` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/animation/TwoBoneIk3D.hpp": "Lua makes the skeleton modifier of the kind `twoBone` from the description of `animator:addModifier`, which names its settings.",
            "haylen/3d/gltf/DracoEncoder3D.hpp": "A C++ plugin may provide an encoder of its own through it, and Lua writes compressed models with the option `compress` of the export.",
            "haylen/3d/gltf/Draco3DPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua asks for its compression with the value `draco` of the option `compress`.",
            "haylen/3d/graphics/ViewCells3D.hpp": "A renderer of a C++ plugin draws the cells of an image of its own with it, and Lua draws models into cells through `graphics3d.newModelAtlas`.",
            "haylen/3d/nodes/NodeKeys3D.hpp": "The services of the contract find the trees that a call names by their keys with it, and Lua holds a tree itself.",
            "haylen/3d/nodes/NodePlacer3D.hpp": "The component types of C++ place their nodes with it, and Lua sets the transforms of its nodes.",
            "haylen/3d/navigation/CrowdBackend3D.hpp": "A backend of 3D navigation implements it for the crowds of its meshes, and Lua moves those crowds through `Crowd3D`, which calls it.",
            "haylen/3d/navigation/NavMeshBackend3D.hpp": "A backend of 3D navigation implements it for the meshes it bakes, and Lua walks those meshes through `NavMesh3D`, which calls it.",
            "haylen/3d/navigation/recast/Recast3DPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua bakes and walks its meshes with the backend `recast` through `haylen.navigation3d`.",
            "haylen/3d/physics/jolt/Jolt3DPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua names its backend `jolt` in the options of a world.",
            "haylen/3d/physics/PortableStateError3D.hpp": "A state that a 3D world refuses reaches Lua as the sentence of its error.",
            "haylen/3d/procedural/Procedural3DPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua makes its content with `haylen.procedural3d`.",
            "haylen/3d/procedural/manifold/Manifold3DPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua combines meshes with `procedural3d.combine`.",
            "haylen/animation/AnimationPlugin.hpp": "Lua names the tracks and the blend nodes that the plugin keeps in the clips of its skeletons and on its animators.",
            "haylen/audio/AudioPlugin.hpp": "Lua reaches the audio through the mixer and the decoders that the plugin provides.",
            "haylen/audio/MiniaudioPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua plays the WAV, FLAC and MP3 sounds that its decoder reads with `haylen.audio`.",
            "haylen/audio/PanSpatializer.hpp": "It is the spatializer that the mixer starts with, which Lua tunes through the settings of the mixer.",
            "haylen/audio/OpusPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua plays the Ogg Opus sounds that its decoder reads with `haylen.audio`.",
            "haylen/audio/VorbisPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua plays the Ogg Vorbis sounds that its decoder reads with `haylen.audio`.",
            "haylen/content/BundledPackage.hpp": "A platform opens the package that ships with an app before any Lua runs.",
            "haylen/content/StoreFiles.hpp": "A platform gives the content store its files before any Lua runs.",
            "haylen/core/Applications.hpp": "A language runtime is a plugin of the process that adds the kind of its apps before any app runs, and a Lua app is of the kind of the program itself.",
            "haylen/core/Base64.hpp": "Lua finds the same functions in the module `crypto` of Varn.",
            "haylen/core/ContractCapabilities.hpp": "The generated clients and the engine compare the functions of a backend with its capabilities, which scripts read as tables.",
            "haylen/core/ContractEnums.hpp": "The services of the contract check the enums of a call with it, which Lua names as strings.",
            "haylen/core/ContractFailure.hpp": "The services of the contract carry the code and the sentence of a failure in their answers with it, which Lua receives as a failure.",
            "haylen/core/ContractViews.hpp": "The services of the contract read the memory of a data view with it, which Lua holds as a data view itself.",
            "haylen/core/Crypto.hpp": "Lua finds the same functions in the module `crypto` of Varn.",
            "haylen/core/DateTime.hpp": "Lua finds the same functions in the module `datetime` of Varn.",
            "haylen/core/EngineHolds.hpp": "The runtime of a platform keeps the engine of the process running with it, before and after the app that runs Lua.",
            "haylen/core/HeldCallback.hpp": "The services of the contract keep the callbacks of plugins with it, and Lua keeps its functions in its bindings.",
            "haylen/core/Hex.hpp": "Lua finds the same functions in the module `crypto` of Varn.",
            "haylen/core/NamedRegistry.hpp": "The services of C++ keep the entries that plugins add by name with it, and Lua names those entries in the options of what uses them.",
            "haylen/core/ObjectPool.hpp": "Lua pools its own values with `collections.newPool`.",
            "haylen/core/OwnedEntries.hpp": "The services of C++ keep what plugins add under their owners with it, and Lua adds through those services.",
            "haylen/core/Owners.hpp": "The services of C++ turn the owners of the contract into lifetimes with it, and Lua names an owner as a table or an object.",
            "haylen/core/PluginCalls.hpp": "The registries of the engine and of plugins count through it the calls that workers run inside the object of another plugin, which scripts never make.",
            "haylen/core/SinkList.hpp": "The providers of the plugin contract hand their lists to a sink through it, which Lua reads as tables.",
            "haylen/core/StartHolds.hpp": "The holds of the start of an app end before its Lua runs.",
            "haylen/core/StateParts.hpp": "The services of C++ make the parts of the snapshots with it, and Lua adds its objects through `haylen.snapshots`.",
            "haylen/core/TweenManager.hpp": "Scripts play their tweens through the service `haylen.tweens.Tweens`, which the manager stands behind.",
            "haylen/core/Uuid.hpp": "Lua finds the same functions in the module `crypto` of Varn.",
            "haylen/core/VariantHash.hpp": "The parts of the snapshots mix their values into the hashes of steps with it, and Lua reads those hashes through `snapshots.hash`.",
            "haylen/core/Xml.hpp": "Lua finds the same functions in the module `xml` of Varn.",
            "haylen/debug/TraceSpan.hpp": "Threads of C++ record their spans with it, and Lua records its scopes with `debug.beginScope` and `debug.endScope`.",
            "haylen/gpu/ContractError.hpp": "Only a bug of the engine or of a port breaks the contract of a GPU device, which Lua never calls.",
            "haylen/gpu/DeviceRequests.hpp": "The player asks the requesters of the GPU device before any Lua runs.",
            "haylen/gpu/Devices.hpp": "The player picks the GPU device from it before any Lua runs.",
            "haylen/gpu/GlContext.hpp": "The platform hands its OpenGL context to the GPU devices of OpenGL.",
            "haylen/gpu/SurfaceTurn.hpp": "The GPU devices turn the passes of a turned swapchain with it.",
            "haylen/gpu/WindowTransactions.hpp": "The platform hands the GPU devices the transactions of its window with it.",
            "haylen/graphics/ColorLut.hpp": "Lua loads a color table as the asset type `colorLut`.",
            "haylen/graphics/ComponentTextures.hpp": "The component types of the engine and of C++ plugins load the textures that they name with it, and Lua names a texture by its path in the component.",
            "haylen/graphics/ContractTextures.hpp": "The services of the contract find the textures and targets of their handles with it, and Lua holds a texture or a target itself.",
            "haylen/graphics/DeviceCalls.hpp": "The services of the contract answer what the device refuses as results of their calls with it, and a script hears the sentence of the device itself.",
            "haylen/graphics/ExternalTextures.hpp": "Lua draws an external texture through the texture of a video or a stream.",
            "haylen/graphics/FrameTarget.hpp": "The renderers of C++ add the passes of their entries to the frame with it, and Lua draws into the same destinations through its canvases and views.",
            "haylen/graphics/ShaderPipeline.hpp": "A renderer of C++ compiles the program of a pass of its own in the background with it, and the passes that Lua names compile that way by themselves.",
            "haylen/graphics/ShaderPackageError.hpp": "A shader package that the engine refuses reaches Lua as the sentence of its error.",
            "haylen/graphics/VideoValues.hpp": "C++ code fills the options of a video of the contract with it, and Lua leaves an option out for its default.",
            "haylen/graphics/TextureResource.hpp": "Renderers bind the GPU objects of a texture, and Lua holds the texture.",
            "haylen/input/ControlPath.hpp": "Lua names a control of a layout of devices as a string.",
            "haylen/input/PlayerInput.hpp": "The player hands the engine its input through it before any listener of Lua hears an event.",
            "haylen/io/MemoryPackage.hpp": "Editors and tests make packages in memory from C++ and JavaScript, which play the app that runs Lua.",
            "haylen/io/ZipFile.hpp": "Lua finds the same functions in the module `zip` of Varn.",
            "haylen/localization/Calendar.hpp": "The date pickers count the days of the Gregorian calendar with it, which Lua counts with `os.time` and `os.date`.",
            "haylen/localization/FormatterRules.hpp": "The providers of the formatter check their arguments with it, and Lua reaches the formatter through `haylen.localization`.",
            "haylen/localization/PluralRules.hpp": "The catalogs pick the plural forms of the CLDR with it, and Lua reaches them through `localization.pluralCategory`, which asks the catalogs.",
            "haylen/math/AngleLimit.hpp": "The checks of C++ compare the angles of options with it, and Lua hears the sentence of a refused angle.",
            "haylen/math/Morph2D.hpp": "The 2D renderer matches the corners of the two ends of a morph with it, which Lua makes with `graphics2d.newMorph`.",
            "haylen/navigation/ApproachSpeed.hpp": "The crowds of a backend of navigation slow their agents down with it at the end of their paths, which Lua moves through `Crowd2D` and `Crowd3D`.",
            "haylen/net/WebRtcPlugin.hpp": "The program of an app adds the plugin before any Lua runs, and Lua connects players through it with `haylen.net.newWebRtcSession`.",
            "haylen/nodes/NodeKeys.hpp": "The services of the contract find the nodes and the trees that a call names by their keys with it, and Lua holds a node itself.",
            "haylen/platform/BoundaryGuard.hpp": "The entries that code of another language calls run their C++ through it, which scripts never write, and the guard of every binding turns its failures into Lua errors.",
            "haylen/platform/InputClock.hpp": "The platforms stamp the inputs with it, whose times the UI reads for the speed of a finger.",
            "haylen/platform/PixelDensityCap.hpp": "The platform caps the drawable of the window with it, which Lua asks for with `window.maxPixelDensity`.",
            "haylen/platform/SystemFont.hpp": "The runtime of a platform hands the faces of the system to the font library, which Lua reaches by its families.",
            "haylen/platform/WindowStyle.hpp": "The platform turns the options of the window into its decorations, which Lua sets through the functions of `haylen.window`.",
            "haylen/platform/native/AppNativeLibraries.hpp": "The executable of an app adds the native libraries it links before any Lua runs.",
            "haylen/storage/ResumeState.hpp": "Lua keeps its resume state with `storage.setResumeState`.",
            "haylen/storage/SharedStorageError.hpp": "Lua hears the failure as the table `{code, message, data}` of `storage.shared`.",
            "haylen/text/FontAssetOptions.hpp": "Lua passes the options of a font asset as a table.",
            "haylen/text/TrueTypeFont.hpp": "Lua holds a font as its asset.",
            "haylen/ui/AnchoredLayout.hpp": "The GUIs lay themselves out with it, and Lua places a GUI with its anchor.",
            "haylen/ui/CollectionItems.hpp": "It holds the items of a collection in C++, and Lua gives a collection its items through a source of its own.",
            "haylen/ui/LanguageProvider.hpp": "The language providers of C++ answer the code editors with it, and Lua adds a table of methods that the registry `haylen.ui.LanguageProviders` of the plugin contract takes.",
            "haylen/ui/Scrollbar.hpp": "The areas that scroll draw their bars with it, which Lua asks for with the property `scrollbar`.",
            "haylen/ui/input/InputContext.hpp": "The component kinds of C++ hear the pointer with it.",
            "haylen/ui/layout/LayoutContext.hpp": "The component kinds of C++ measure and arrange with it.",
            "haylen/ui/motion/Interpolation.hpp": "The components move between their styles with it, which Lua names in the transitions of a style.",
        }
    )

    @staticmethod
    def public_headers(sources: dict[str, str]) -> dict[str, str]:
        return {name.removeprefix(LuaReachTest.PUBLIC): text for name, text in sources.items() if name.startswith(LuaReachTest.PUBLIC)}

    @staticmethod
    def reached(sources: dict[str, str]) -> set[str]:
        headers = LuaReachTest.public_headers(sources)
        pending = []
        for name, text in sources.items():
            if name.startswith("engine/lua/") and "/tests/" not in name:
                pending.extend(LuaReachTest.INCLUDE.findall(text))

        reached = set()
        while pending:
            header = pending.pop()
            if header in reached or header not in headers:
                continue

            reached.add(header)
            pending.extend(LuaReachTest.INCLUDE.findall(headers[header]))
        return reached

    @staticmethod
    def is_excepted(header: str, text: str) -> bool:
        if LuaReachTest.GENERATED.match(text) or header in LuaReachTest.KEYS or header in LuaReachTest.HEADERS:
            return True
        return header.startswith(tuple(LuaReachTest.FOLDERS))

    def test_every_public_header_reaches_lua_or_names_its_reason(self):
        sources = EngineSources.read()
        reached = LuaReachTest.reached(sources)
        missing = sorted(header for header, text in LuaReachTest.public_headers(sources).items() if header not in reached and not LuaReachTest.is_excepted(header, text))
        assert missing == [], (
            f"No binding of the Lua layer includes these public headers. Export what they hold to Lua, or name the header in the list of this test with the reason it stays out of Lua: {missing}."
        )

    def test_no_class_of_content_keys_reaches_lua(self):
        reached = LuaReachTest.reached(EngineSources.read())
        keys = sorted(header for header in LuaReachTest.KEYS if header in reached)
        assert keys == [], f"The Lua layer reaches these headers of content keys, and keys never reach Lua: {keys}."
