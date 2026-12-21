cmake_minimum_required(VERSION 3.28...4.4)

file(READ "${CMAKE_CURRENT_LIST_DIR}/VERSION" HAYLEN_VERSION)
string(STRIP "${HAYLEN_VERSION}" HAYLEN_VERSION)

project(haylen VERSION ${HAYLEN_VERSION} LANGUAGES C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# The engine and its dependencies use no C++ modules, so their sources compile without the module scan, which would preprocess each of them once more.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(HAYLEN_ENGINE_DIR "${CMAKE_CURRENT_LIST_DIR}" CACHE INTERNAL "Haylen engine source directory.")
set(HAYLEN_CMAKE_DIR "${CMAKE_CURRENT_LIST_DIR}/cmake" CACHE INTERNAL "Haylen CMake module directory.")

option(HAYLEN_BUILD_PLAYER "Build the haylen player, the executable of the desktops, the web and ports, and the headless player of the desktops." ${PROJECT_IS_TOP_LEVEL})
option(HAYLEN_BUILD_TESTS "Build the engine tests." ${PROJECT_IS_TOP_LEVEL})
option(HAYLEN_BUILD_BENCHMARKS "Build the engine benchmarks." ${PROJECT_IS_TOP_LEVEL})
option(HAYLEN_BUILD_TOOLS "Build the content tool haylen-content, which builds and publishes the protected releases of apps on desktop hosts." ${PROJECT_IS_TOP_LEVEL})
option(HAYLEN_BUILD_SDK "Merge the engine into the SDK that cmake --install --component haylen-sdk installs for find_package(haylen)." OFF)
option(HAYLEN_BUILD_FRAMEWORK "Merge the SDK into the static libraries of one slice of Haylen.xcframework and HaylenLua.xcframework. Apple platforms only." OFF)
option(HAYLEN_ENABLE_COVERAGE "Instrument the engine and its tests for code coverage." OFF)
option(HAYLEN_BUILD_FUZZERS "Build the fuzzer of the content formats with the tests, which needs a Clang that links libFuzzer." OFF)
set(HAYLEN_SANITIZERS "OFF" CACHE STRING "Sanitizers of builds for this machine without MSVC, a desktop or a port that builds with the compiler of this machine: OFF, ADDRESS for AddressSanitizer and UndefinedBehaviorSanitizer, or THREAD for ThreadSanitizer.")
set_property(CACHE HAYLEN_SANITIZERS PROPERTY STRINGS OFF ADDRESS THREAD)
set(HAYLEN_CPP_TEMPLATE "" CACHE FILEPATH "The source of a starter C++ app, which the tests build as the program haylen-cpp-template of the headless player with the settings of the engine, or empty for none.")
set(HAYLEN_SHADERC "" CACHE FILEPATH "Path to a build of the Haylen shader compiler haylen-shaderc, or empty for the pinned compiler that the build downloads or builds.")
if(DEFINED ENV{HAYLEN_DEBUG_INFO})
  set(haylen_debug_info "$ENV{HAYLEN_DEBUG_INFO}")
else()
  set(haylen_debug_info "FULL")
endif()
set(HAYLEN_DEBUG_INFO "${haylen_debug_info}" CACHE STRING "The debug information of the Debug and RelWithDebInfo configurations: FULL, or LINES for the file and line of each instruction alone. The variable HAYLEN_DEBUG_INFO of the environment names it for every build tree.")
set_property(CACHE HAYLEN_DEBUG_INFO PROPERTY STRINGS FULL LINES)
if(DEFINED ENV{HAYLEN_WARNINGS_AS_ERRORS})
  set(haylen_warnings_as_errors "$ENV{HAYLEN_WARNINGS_AS_ERRORS}")
else()
  set(haylen_warnings_as_errors OFF)
endif()
option(HAYLEN_WARNINGS_AS_ERRORS "Fail the build of the targets of the engine on any compiler warning. The variable HAYLEN_WARNINGS_AS_ERRORS of the environment names it for every build tree." ${haylen_warnings_as_errors})

# The file and line of each instruction are what stack traces, sanitizer reports and crash reports read, in objects about a third of the size of those that describe the code fully for a debugger. Continuous integration builds its Debug trees with them for its compiler caches, and every Release build keeps them, so the symbol files of a release app resolve the frames of the engine and its dependencies, while the binaries that ship are stripped. MSVC has no format with lines alone, so its Release objects carry the full debug information that the PDB of an app needs, and its Debug objects carry none with `LINES`.
if(NOT HAYLEN_DEBUG_INFO MATCHES "^(FULL|LINES)$")
  message(FATAL_ERROR "The option \"HAYLEN_DEBUG_INFO\" is \"FULL\" or \"LINES\", not \"${HAYLEN_DEBUG_INFO}\".")
endif()
if(HAYLEN_DEBUG_INFO STREQUAL "LINES")
  set(haylen_line_configurations "Debug,RelWithDebInfo,Release")
else()
  set(haylen_line_configurations "Release")
endif()
# MSVC writes the debug information into each object instead of one PDB that every compile of a target shares, so parallel compiles never wait for that file and compiler caches keep the objects.
if(MSVC AND HAYLEN_DEBUG_INFO STREQUAL "LINES")
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Release>:Embedded>")
elseif(MSVC)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo,Release>:Embedded>")
elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  add_compile_options("$<$<CONFIG:${haylen_line_configurations}>:-g1>")
else()
  add_compile_options("$<$<CONFIG:${haylen_line_configurations}>:-gline-tables-only>")
endif()

list(APPEND CMAKE_MODULE_PATH "${HAYLEN_CMAKE_DIR}")

include(cpm)
include(haylen-port)
include(haylen-platform)
include(haylen-gpu)
include(haylen-release)
include(haylen-warnings)
include(haylen-link-jobs)
include(haylen-coverage)
include(haylen-shaders)
include(haylen-app)
include(haylen-dependencies)

include(haylen-embed)

set(HAYLEN_ENGINE_SOURCES
  src/2d/animation/Animation.cpp
  src/2d/animation/Animation2DPlugin.cpp
  src/2d/animation/AtlasBuilder.cpp
  src/2d/animation/BatchAnimator2D.cpp
  src/2d/animation/Animator.cpp
  src/2d/animation/Chain.cpp
  src/2d/animation/Skeleton.cpp
  src/2d/animation/SkeletonAnimation.cpp
  src/2d/animation/SkeletonData.cpp
  src/2d/animation/SpriteAtlas.cpp
  src/2d/animation/StateGraph.cpp
  src/2d/animation/StateGraphPlayer.cpp
  src/2d/graphics/AnimatedBatch2D.cpp
  src/2d/graphics/AtlasRegion2D.cpp
  src/2d/graphics/Box2D.cpp
  src/2d/graphics/Filter2D.cpp
  src/2d/graphics/BoxInstance.cpp
  src/2d/graphics/Camera.cpp
  src/2d/graphics/CameraRig2D.cpp
  src/2d/graphics/DebugDraw2D.cpp
  src/2d/graphics/DrawItem.cpp
  src/2d/graphics/DrawablePool2D.cpp
  src/2d/graphics/FrameComponent2D.cpp
  src/2d/graphics/FrameSubmitter.cpp
  src/2d/graphics/GpuInstance.cpp
  src/2d/graphics/GradientRamps.cpp
  src/2d/graphics/Graphics2DPlugin.cpp
  src/2d/graphics/LightInstance.cpp
  src/2d/graphics/Material.cpp
  src/2d/graphics/MaterialResource.cpp
  src/2d/graphics/Mesh.cpp
  src/2d/graphics/NineSlice.cpp
  src/2d/graphics/NodeDrawer2D.cpp
  src/2d/graphics/NodeTextures2D.cpp
  src/2d/graphics/Parallax.cpp
  src/2d/graphics/PixelCanvas.cpp
  src/2d/graphics/MeshFringe.cpp
  src/2d/graphics/Path.cpp
  src/2d/graphics/PathTessellation.cpp
  src/2d/graphics/PolygonMesh.cpp
  src/2d/graphics/PostProcess.cpp
  src/2d/graphics/Renderer2D.cpp
  src/2d/graphics/RendererState.cpp
  src/2d/graphics/SceneTransition.cpp
  src/2d/graphics/ScreenCanvas2D.cpp
  src/2d/graphics/Shape.cpp
  src/2d/graphics/SkeletonRenderer2D.cpp
  src/2d/graphics/SpriteBatch.cpp
  src/2d/graphics/SpriteComponent2D.cpp
  src/2d/graphics/SpriteEffect.cpp
  src/2d/graphics/SpriteLayout.cpp
  src/2d/graphics/StaticBatchResource.cpp
  src/2d/graphics/StaticSpriteBatch.cpp
  src/2d/graphics/Stroke.cpp
  src/2d/graphics/StrokeBuilder.cpp
  src/2d/graphics/TextComponent2D.cpp
  src/2d/graphics/TextPainter.cpp
  src/2d/graphics/TileLayer.cpp
  src/2d/graphics/TileMapRenderer2D.cpp
  src/2d/graphics/VectorAtlas.cpp
  src/2d/lighting/LightFlicker.cpp
  src/2d/lighting/Light.cpp
  src/2d/lighting/Occluder.cpp
  src/2d/lighting/ShadowMap.cpp
  src/2d/navigation/ConstrainedTriangulation.cpp
  src/2d/navigation/Crowd.cpp
  src/2d/navigation/DijkstraMap.cpp
  src/2d/navigation/FlowField.cpp
  src/2d/navigation/Graph.cpp
  src/2d/navigation/GraphSearch.cpp
  src/2d/navigation/Grid.cpp
  src/2d/navigation/GridSearch.cpp
  src/2d/navigation/HierarchicalPathfinder.cpp
  src/2d/navigation/NavMesh.cpp
  src/2d/navigation/SteeringAgent.cpp
  src/2d/navigation/Wanderer.cpp
  src/2d/nodes/ListenerComponent2D.cpp
  src/2d/nodes/Node2D.cpp
  src/2d/nodes/NodeTree2D.cpp
  src/2d/nodes/Placement2D.cpp
  src/2d/particles/Effect.cpp
  src/2d/particles/Emitter.cpp
  src/2d/particles/ImageShape.cpp
  src/2d/particles/Particles2DPlugin.cpp
  src/2d/particles/ParticlesComponent2D.cpp
  src/2d/particles/Ribbon.cpp
  src/2d/particles/System.cpp
  src/2d/particles/Trail.cpp
  src/2d/physics/Body2D.cpp
  src/2d/physics/BodyOccluders2D.cpp
  src/2d/physics/BodyParts2D.cpp
  src/2d/physics/Box2DConverter.cpp
  src/2d/physics/Character2D.cpp
  src/2d/physics/CollisionShape2D.cpp
  src/2d/physics/Explosion2D.cpp
  src/2d/physics/Fluid2D.cpp
  src/2d/physics/ForceField2D.cpp
  src/2d/physics/Fracture2D.cpp
  src/2d/physics/Grabber2D.cpp
  src/2d/physics/Hearing2D.cpp
  src/2d/physics/Joint2D.cpp
  src/2d/physics/Material2D.cpp
  src/2d/physics/PathPredictor2D.cpp
  src/2d/physics/Physics2DPlugin.cpp
  src/2d/physics/PhysicsDebugDraw2D.cpp
  src/2d/physics/QueryValidator2D.cpp
  src/2d/physics/Ragdoll2D.cpp
  src/2d/physics/RayBatch2D.cpp
  src/2d/physics/RayDebugDraw2D.cpp
  src/2d/physics/Rope2D.cpp
  src/2d/physics/SenseQueries2D.cpp
  src/2d/physics/Senses2D.cpp
  src/2d/physics/Sight2D.cpp
  src/2d/physics/StepTasks2D.cpp
  src/2d/physics/Terrain2D.cpp
  src/2d/physics/TileCollision2D.cpp
  src/2d/physics/TileLayerCollision2D.cpp
  src/2d/physics/TopDownVehicle2D.cpp
  src/2d/physics/Vehicle2D.cpp
  src/2d/physics/World2D.cpp
  src/2d/physics/WorldQueries2D.cpp
  src/2d/procedural/Autotile.cpp
  src/2d/procedural/CellularAutomaton.cpp
  src/2d/procedural/DrunkardWalk.cpp
  src/2d/procedural/Dungeon.cpp
  src/2d/procedural/Maze.cpp
  src/2d/procedural/Placement.cpp
  src/2d/procedural/Region.cpp
  src/2d/procedural/Scatter.cpp
  src/2d/procedural/WaveFunctionCollapse.cpp
  src/2d/spatial/AabbTree.cpp
  src/2d/spatial/Bresenham.cpp
  src/2d/spatial/CellGrid.cpp
  src/2d/spatial/ConnectedComponents.cpp
  src/2d/spatial/EntryBounds.cpp
  src/2d/spatial/FloodFill.cpp
  src/2d/spatial/GridRay.cpp
  src/2d/spatial/HashGrid.cpp
  src/2d/spatial/KdTree.cpp
  src/2d/spatial/OverlapWorld.cpp
  src/2d/spatial/QuadTree.cpp
  src/2d/spatial/UnionFind.cpp
  src/2d/spatial/VisibilityPolygon.cpp
  src/2d/tiled/AutoMapper.cpp
  src/2d/tiled/Layer.cpp
  src/2d/tiled/Map2D.cpp
  src/2d/tiled/MapParser.cpp
  src/2d/tiled/MapQuery.cpp
  src/2d/tiled/MapWriter.cpp
  src/2d/tiled/Object.cpp
  src/2d/tiled/ObjectFactories.cpp
  src/2d/tiled/Properties.cpp
  src/2d/tiled/PropertyTypes.cpp
  src/2d/tiled/TiledPlugin.cpp
  src/2d/tiled/Tileset.cpp
  src/2d/tiled/WangSet.cpp
  src/2d/tiled/World.cpp
  src/3d/animation/Animator3D.cpp
  src/3d/animation/AnimatorComponent3D.cpp
  src/3d/animation/BoneAttachmentComponent3D.cpp
  src/3d/animation/Clip3D.cpp
  src/3d/animation/ClipPlayer3D.cpp
  src/3d/animation/GltfAccessors3D.cpp
  src/3d/animation/GltfClip3DReader.cpp
  src/3d/animation/GltfNodeNames3D.cpp
  src/3d/animation/MorphTargets3D.cpp
  src/3d/animation/Pose3D.cpp
  src/3d/animation/PoseBatch3D.cpp
  src/3d/animation/PoseSampler3D.cpp
  src/3d/animation/ScriptNodes3D.cpp
  src/3d/animation/Skeleton3D.cpp
  src/3d/animation/Skin3D.cpp
  src/3d/animation/SkinWeights3D.cpp
  src/3d/animation/Skinning3D.cpp
  src/3d/animation/Track3D.cpp
  src/3d/gltf/AccessorReader.cpp
  src/3d/gltf/AccessorView.cpp
  src/3d/gltf/DataValidator.cpp
  src/3d/gltf/Diagnostics.cpp
  src/3d/gltf/Document.cpp
  src/3d/gltf/DocumentParser.cpp
  src/3d/gltf/Extensions.cpp
  src/3d/gltf/FormatNames.cpp
  src/3d/gltf/GlbContainer.cpp
  src/3d/gltf/LinkValidator.cpp
  src/3d/gltf/Mesh.cpp
  src/3d/gltf/Node.cpp
  src/3d/gltf/Reader.cpp
  src/3d/gltf/UriResolver.cpp
  src/3d/graphics/AmbientOcclusion3D.cpp
  src/3d/graphics/Anchor3D.cpp
  src/3d/graphics/AnchorProbes3D.cpp
  src/3d/graphics/Bloom3D.cpp
  src/3d/graphics/Camera3D.cpp
  src/3d/graphics/CameraEffect3D.cpp
  src/3d/graphics/CameraControl3D.cpp
  src/3d/graphics/CameraShake3D.cpp
  src/3d/graphics/CameraTransition3D.cpp
  src/3d/graphics/ContactShadows3D.cpp
  src/3d/graphics/DebugDraw3D.cpp
  src/3d/graphics/DebugLines3D.cpp
  src/3d/graphics/Deformations3D.cpp
  src/3d/graphics/DepthOfField3D.cpp
  src/3d/graphics/Denoiser3D.cpp
  src/3d/graphics/Features3D.cpp
  src/3d/graphics/FlyControl3D.cpp
  src/3d/graphics/FollowControl3D.cpp
  src/3d/graphics/Fxaa3D.cpp
  src/3d/graphics/Gizmo3D.cpp
  src/3d/graphics/Lens3D.cpp
  src/3d/graphics/Impostor3D.cpp
  src/3d/graphics/LensFlares3D.cpp
  src/3d/graphics/LightClusters3D.cpp
  src/3d/graphics/LightShafts3D.cpp
  src/3d/graphics/Material3D.cpp
  src/3d/graphics/Mesh3D.cpp
  src/3d/graphics/MeshComponent3D.cpp
  src/3d/graphics/MeshData3D.cpp
  src/3d/graphics/MeshDeformation3D.cpp
  src/3d/graphics/MeshTools3D.cpp
  src/3d/graphics/MotionBlur3D.cpp
  src/3d/graphics/OcclusionVolume3D.cpp
  src/3d/graphics/OrbitControl3D.cpp
  src/3d/graphics/Outline3D.cpp
  src/3d/graphics/PanoramaCapture3D.cpp
  src/3d/graphics/PlanarCamera3D.cpp
  src/3d/graphics/PostMaterial3D.cpp
  src/3d/graphics/Primitives3D.cpp
  src/3d/graphics/RadialBlur3D.cpp
  src/3d/graphics/RailControl3D.cpp
  src/3d/graphics/Renderer3D.cpp
  src/3d/graphics/RenderWorld3D.cpp
  src/3d/graphics/SceneTransition3D.cpp
  src/3d/graphics/ScreenGlobalIllumination3D.cpp
  src/3d/graphics/ScreenPass3D.cpp
  src/3d/graphics/ScreenReflections3D.cpp
  src/3d/graphics/ScreenTrace3D.cpp
  src/3d/graphics/Shaders3D.cpp
  src/3d/graphics/ShadowAtlas3D.cpp
  src/3d/graphics/ShadowCache3D.cpp
  src/3d/graphics/ShadowPlanner3D.cpp
  src/3d/graphics/Smaa3D.cpp
  src/3d/graphics/SurfaceMask3D.cpp
  src/3d/graphics/TangentSpace3D.cpp
  src/3d/graphics/TemporalAntialiasing3D.cpp
  src/3d/graphics/TilePlace3D.cpp
  src/3d/graphics/ViewGizmo3D.cpp
  src/3d/graphics/ViewLight3D.cpp
  src/3d/graphics/WaterExclusions3D.cpp
  src/3d/graphics/WaterWaves3D.cpp
  src/3d/graphics/Wind3D.cpp
  src/3d/navigation/AreaFilter.cpp
  src/3d/navigation/BuildSettings.cpp
  src/3d/navigation/Crowd.cpp
  src/3d/navigation/CrowdState.cpp
  src/3d/navigation/LayerCodec.cpp
  src/3d/navigation/NavMesh.cpp
  src/3d/navigation/NavMeshFile.cpp
  src/3d/navigation/NavMeshState.cpp
  src/3d/navigation/NavVolume3D.cpp
  src/3d/navigation/NavVolumeState3D.cpp
  src/3d/navigation/NavigationDrawing3D.cpp
  src/3d/navigation/PolygonValidator.cpp
  src/3d/navigation/QueryFilter.cpp
  src/3d/navigation/RandomPoints.cpp
  src/3d/navigation/SourceGeometry.cpp
  src/3d/navigation/TileAssembler.cpp
  src/3d/navigation/TileBaker.cpp
  src/3d/navigation/TileGrid.cpp
  src/3d/navigation/TileIndex.cpp
  src/3d/navigation/VolumeBaker3D.cpp
  src/3d/navigation/VolumeSearch3D.cpp
  src/3d/nodes/Node3D.cpp
  src/3d/nodes/NodeTree3D.cpp
  src/3d/particles/Emitter3D.cpp
  src/3d/particles/Trail3D.cpp
  src/3d/physics/Backend.cpp
  src/3d/physics/BackendRegistry.cpp
  src/3d/physics/Boat3D.cpp
  src/3d/physics/Body.cpp
  src/3d/physics/BodyComponent3D.cpp
  src/3d/physics/CastBodies3D.cpp
  src/3d/physics/Chain3D.cpp
  src/3d/physics/Character3D.cpp
  src/3d/physics/CharacterChecks3D.cpp
  src/3d/physics/CharacterGround3D.cpp
  src/3d/physics/CollisionCategories.cpp
  src/3d/physics/CollisionShape3D.cpp
  src/3d/physics/ComponentValues3D.cpp
  src/3d/physics/ContactListener3D.cpp
  src/3d/physics/Explosion3D.cpp
  src/3d/physics/ForceField3D.cpp
  src/3d/physics/Fracture3D.cpp
  src/3d/physics/GltfGeometry3D.cpp
  src/3d/physics/GltfPhysics3D.cpp
  src/3d/physics/GltfPhysicsBuilder3D.cpp
  src/3d/physics/GltfPhysicsParser3D.cpp
  src/3d/physics/Grabber3D.cpp
  src/3d/physics/Hearing3D.cpp
  src/3d/physics/Joint.cpp
  src/3d/physics/JointValidator.cpp
  src/3d/physics/PortableState3D.cpp
  src/3d/physics/PortableStateError3D.cpp
  src/3d/physics/QueryJobs3D.cpp
  src/3d/physics/QueryValidator3D.cpp
  src/3d/physics/Ragdoll3D.cpp
  src/3d/physics/RayBatch3D.cpp
  src/3d/physics/Raycast3D.cpp
  src/3d/physics/RigidCharacter3D.cpp
  src/3d/physics/Senses3D.cpp
  src/3d/physics/ShapeCast3D.cpp
  src/3d/physics/Sight3D.cpp
  src/3d/physics/SoftBody3D.cpp
  src/3d/physics/SoftBodyShape3D.cpp
  src/3d/physics/TrackedVehicle3D.cpp
  src/3d/physics/TreeWorlds3D.cpp
  src/3d/physics/Vehicle3D.cpp
  src/3d/physics/VehicleComponent3D.cpp
  src/3d/physics/VehicleGearbox3D.cpp
  src/3d/physics/VehicleHelper3D.cpp
  src/3d/physics/VehicleWheelComponent3D.cpp
  src/3d/physics/WheeledVehicle3D.cpp
  src/3d/physics/World.cpp
  src/3d/physics/WorldSettings.cpp
  src/3d/physics/WorldSlots.cpp
  src/3d/physics/jolt/Backend.cpp
  src/3d/physics/jolt/BodyEvents3D.cpp
  src/3d/physics/jolt/CollisionShape3D.cpp
  src/3d/physics/jolt/ContactFilter.cpp
  src/3d/physics/jolt/ContactRecorder3D.cpp
  src/3d/physics/jolt/DebugRenderer3D.cpp
  src/3d/physics/jolt/DynamicCharacter3D.cpp
  src/3d/physics/jolt/GroundReader3D.cpp
  src/3d/physics/jolt/IgnoredBodies3D.cpp
  src/3d/physics/jolt/InnerBodies3D.cpp
  src/3d/physics/jolt/Joints.cpp
  src/3d/physics/jolt/Layers.cpp
  src/3d/physics/jolt/Library.cpp
  src/3d/physics/jolt/Materials.cpp
  src/3d/physics/jolt/Queries3D.cpp
  src/3d/physics/jolt/QueryFilter.cpp
  src/3d/physics/jolt/RayListCollector3D.cpp
  src/3d/physics/jolt/ShapeBuilder.cpp
  src/3d/physics/jolt/ShapeCastListCollector3D.cpp
  src/3d/physics/jolt/ShapeListCollector3D.cpp
  src/3d/physics/jolt/Simulation.cpp
  src/3d/physics/jolt/SoftBodies3D.cpp
  src/3d/physics/jolt/SoftBodyShape3D.cpp
  src/3d/physics/jolt/StartVelocities3D.cpp
  src/3d/physics/jolt/StateHasher.cpp
  src/3d/physics/jolt/StateReader3D.cpp
  src/3d/physics/jolt/StateWriter3D.cpp
  src/3d/physics/jolt/StepAllocator.cpp
  src/3d/physics/jolt/StepJobs.cpp
  src/3d/physics/jolt/TrackedConstraint3D.cpp
  src/3d/physics/jolt/VehicleConstraintBuilder3D.cpp
  src/3d/physics/jolt/VirtualCharacter3D.cpp
  src/3d/physics/jolt/WheeledConstraint3D.cpp
  src/3d/spatial/AabbTree.cpp
  src/3d/spatial/Bvh.cpp
  src/3d/spatial/BvhNodes.cpp
  src/3d/spatial/EntryBounds.cpp
  src/3d/spatial/GridRay.cpp
  src/3d/spatial/HashGrid.cpp
  src/3d/spatial/KdTree.cpp
  src/3d/spatial/MeshBvh.cpp
  src/3d/spatial/Octree.cpp
  src/3d/terrain/Terrain3D.cpp
  src/3d/terrain/TerrainLod3D.cpp
  src/3d/terrain/TerrainScatter3D.cpp
  src/3d/terrain/TerrainSurface3D.cpp
  src/3d/terrain/TerrainTiles3D.cpp
  src/ai/BehaviorTree.cpp
  src/ai/InfluenceMap.cpp
  src/ai/Perception.cpp
  src/ai/ResponseCurve.cpp
  src/ai/StateMachine.cpp
  src/ai/UtilitySelector.cpp
  src/assets/GroupManifest.cpp
  src/assets/LoadError.cpp
  src/assets/Manager.cpp
  src/audio/AudioPlugin.cpp
  src/audio/BufferSource.cpp
  src/audio/Decoders.cpp
  src/audio/Delay.cpp
  src/audio/Device.cpp
  src/audio/Effect.cpp
  src/audio/EffectChain.cpp
  src/audio/EffectNode.cpp
  src/audio/Emitter.cpp
  src/audio/Filter.cpp
  src/audio/Freeverb.cpp
  src/audio/HostedOutput.cpp
  src/audio/Limiter.cpp
  src/audio/MiniaudioDecoder.cpp
  src/audio/MiniaudioStream.cpp
  src/audio/OutputSettings.cpp
  src/audio/Mixer.cpp
  src/audio/MixerState.cpp
  src/audio/OggPageIndex.cpp
  src/audio/PanSpatializer.cpp
  src/audio/ReaderSource.cpp
  src/audio/Reverb.cpp
  src/audio/Session.cpp
  src/audio/Sound.cpp
  src/audio/SoundData.cpp
  src/audio/Spatialization.cpp
  src/audio/Spatializer.cpp
  src/audio/StreamSource.cpp
  src/audio/Tap.cpp
  src/audio/TapSet.cpp
  src/audio/VorbisDecoder.cpp
  src/audio/VorbisStream.cpp
  src/content/Bootstrap.cpp
  src/content/Compatibility.cpp
  src/content/CompositeKeyProvider.cpp
  src/content/ContentManager.cpp
  src/content/ContentPlugin.cpp
  src/content/ContractKeyProvider.cpp
  src/content/crypto/Aead.cpp
  src/content/crypto/ContentKey.cpp
  src/content/crypto/Digest.cpp
  src/content/crypto/Hasher.cpp
  src/content/crypto/KeyRing.cpp
  src/content/crypto/VerifyingKey.cpp
  src/content/EmbeddedKeyProvider.cpp
  src/content/KeyProvider.cpp
  src/content/KeyProvidersService.cpp
  src/content/Error.cpp
  src/content/FolderStoreFiles.cpp
  src/content/format/BinaryReader.cpp
  src/content/format/BinaryWriter.cpp
  src/content/format/Catalog.cpp
  src/content/format/ChannelDescriptor.cpp
  src/content/format/ChunkRecord.cpp
  src/content/format/Compression.cpp
  src/content/format/Manifest.cpp
  src/content/format/PartialRecord.cpp
  src/content/format/ShardHeader.cpp
  src/content/format/ShardIndex.cpp
  src/content/format/ShardReference.cpp
  src/content/format/StoreEntry.cpp
  src/content/format/StoreState.cpp
  src/content/HpakFileReader.cpp
  src/content/BundledPackage.cpp
  src/content/Downloader.cpp
  src/content/HpakPackage.cpp
  src/content/HttpTransport.cpp
  src/content/HttpTransportPlugin.cpp
  src/content/LocalStore.cpp
  src/content/ProcessKeyProviders.cpp
  src/content/PublicationLayout.cpp
  src/content/RangePlanner.cpp
  src/content/ReleasePackage.cpp
  src/content/ShardIndexFile.cpp
  src/content/ShardReader.cpp
  src/content/ShardSet.cpp
  src/content/StoreFiles.cpp
  src/content/UpdateScreen.cpp
  src/content/Updater.cpp
  src/conversation/Conversation.cpp
  src/conversation/ConversationPlugin.cpp
  src/conversation/ConversationState.cpp
  src/conversation/ConversationsService.cpp
  src/conversation/Expression.cpp
  src/core/AppConfig.cpp
  src/core/AppIdentifier.cpp
  src/core/AppError.cpp
  src/core/Base64.cpp
  src/core/Application.cpp
  src/core/ByteReader.cpp
  src/core/ByteWriter.cpp
  src/core/ConnectionScope.cpp
  src/core/ContractChain.cpp
  src/core/EasingRegistry.cpp
  src/core/Engine.cpp
  src/core/EngineHolds.cpp
  src/core/ErrorScreen.cpp
  src/core/EventBus.cpp
  src/core/FloatBuffer.cpp
  src/core/FrameClock.cpp
  src/core/FrameQueue.cpp
  src/core/Frames.cpp
  src/core/JobSystem.cpp
  src/core/JsonBytes.cpp
  src/core/JsonNumber.cpp
  src/core/JsonReader.cpp
  src/core/JsonValidator.cpp
  src/core/Kernel.cpp
  src/core/kernel/EventsService.cpp
  src/core/kernel/FrameRunner.cpp
  src/core/kernel/FramesService.cpp
  src/core/kernel/JobsService.cpp
  src/core/kernel/LifetimesService.cpp
  src/core/kernel/LogService.cpp
  src/core/kernel/MemoryService.cpp
  src/core/kernel/PluginScope.cpp
  src/core/kernel/PluginsService.cpp
  src/core/kernel/ProcessService.cpp
  src/core/kernel/ProfilerService.cpp
  src/core/kernel/ServiceRegistry.cpp
  src/core/kernel/StageRunner.cpp
  src/core/kernel/StartHoldsService.cpp
  src/core/kernel/TypesService.cpp
  src/core/Lifetime.cpp
  src/core/LifetimeSource.cpp
  src/core/LoadingView.cpp
  src/core/Log.cpp
  src/core/MessagePack.cpp
  src/core/MessagePackReader.cpp
  src/core/MessagePackWriter.cpp
  src/core/Names.cpp
  src/core/Plugin.cpp
  src/core/PluginDefinition.cpp
  src/core/PluginSet.cpp
  src/core/PropertyTrack.cpp
  src/core/PropertyTween.cpp
  src/core/ReadyQueue.cpp
  src/core/Scene.cpp
  src/core/SceneLoad.cpp
  src/core/SceneManager.cpp
  src/core/ScheduledTask.cpp
  src/core/SerialQueue.cpp
  src/core/StartHolds.cpp
  src/core/TaskHandle.cpp
  src/core/TaskStore.cpp
  src/core/Timeline.cpp
  src/core/TimerScheduler.cpp
  src/core/Tween.cpp
  src/core/TweenManager.cpp
  src/core/TweenMotion.cpp
  src/core/TweenProperty.cpp
  src/core/VariantMath.cpp
  src/core/TypeDescriptor.cpp
  src/core/TypeRegistry.cpp
  src/core/Utf8.cpp
  src/core/Variant.cpp
  src/core/VariantJson.cpp
  src/debug/ConnectionHandles.cpp
  src/debug/Console.cpp
  src/debug/ConsoleCommandsService.cpp
  src/debug/ConsoleService.cpp
  src/debug/ContractDebugWindow.cpp
  src/debug/Counters.cpp
  src/debug/DebugPlugin.cpp
  src/debug/DebugWindowFrame.cpp
  src/debug/DebugWindowsService.cpp
  src/debug/DrawingsService.cpp
  src/debug/GuiCommands.cpp
  src/debug/Inspector.cpp
  src/debug/InspectorService.cpp
  src/debug/InspectorWindow.cpp
  src/debug/Monitor.cpp
  src/debug/MonitorsService.cpp
  src/debug/ObjectCounter.cpp
  src/debug/Picking.cpp
  src/debug/Profiler.cpp
  src/debug/SelectionOverlay.cpp
  src/debug/SelectionSurface.cpp
  src/debug/Stats.cpp
  src/debug/StatsDisplay.cpp
  src/debug/StatsWindow.cpp
  src/debug/TraceRecorder.cpp
  src/debug/TraceSpan.cpp
  src/debug/TypeInspector.cpp
  src/gpu/SurfaceTurn.cpp
  src/graphics/Buffer.cpp
  src/graphics/BufferResource.cpp
  src/graphics/CaptureRequest.cpp
  src/graphics/ColorLut.cpp
  src/graphics/Device.cpp
  src/graphics/DeviceState.cpp
  src/graphics/ExternalTexture.cpp
  src/graphics/ExternalTextures.cpp
  src/graphics/FrameComposer.cpp
  src/graphics/Gizmo.cpp
  src/graphics/GizmoDrag.cpp
  src/graphics/GizmoPointHandle.cpp
  src/graphics/GizmoView.cpp
  src/graphics/GpuObject.cpp
  src/graphics/Gradient.cpp
  src/graphics/GraphicsPlugin.cpp
  src/graphics/ImageFilters.cpp
  src/graphics/ImagePalette.cpp
  src/graphics/ImagePlaceholder.cpp
  src/graphics/Image.cpp
  src/graphics/PixelMemory.cpp
  src/graphics/Readbacks.cpp
  src/graphics/RenderTarget.cpp
  src/graphics/RenderTargetResource.cpp
  src/graphics/ResourceGraveyard.cpp
  src/graphics/SamplerCache.cpp
  src/graphics/ScreenCanvas.cpp
  src/graphics/Shader.cpp
  src/graphics/ShaderPackageError.cpp
  src/graphics/ShaderPackage.cpp
  src/graphics/ShaderResource.cpp
  src/graphics/ShaderValues.cpp
  src/graphics/SvgDocument.cpp
  src/graphics/Texture.cpp
  src/graphics/TextureAssetOptions.cpp
  src/graphics/TextureImage.cpp
  src/graphics/TextureResource.cpp
  src/graphics/TextureUploads.cpp
  src/graphics/VectorImage.cpp
  src/graphics/VectorImageResource.cpp
  src/graphics/Video.cpp
  src/graphics/VideoPlugin.cpp
  src/graphics/TransformHandle.cpp
  src/graphics/Viewport.cpp
  src/input/ActionMap.cpp
  src/input/ActionMaps.cpp
  src/input/AppTextField.cpp
  src/input/ControlPath.cpp
  src/input/Filters.cpp
  src/input/GestureRecognizer.cpp
  src/input/GlyphSets.cpp
  src/input/Input.cpp
  src/input/InputPlayback.cpp
  src/input/InputRecording.cpp
  src/input/DevicesService.cpp
  src/input/FiltersService.cpp
  src/input/GamepadMotion.cpp
  src/input/GlyphSetsService.cpp
  src/input/InputPlugin.cpp
  src/input/RecognizersService.cpp
  src/input/UsersService.cpp
  src/input/PointerEmulation.cpp
  src/input/Recognizers.cpp
  src/input/Users.cpp
  src/input/VirtualInput.cpp
  src/io/CompositePackage.cpp
  src/io/ContractPackage.cpp
  src/io/ContractPackageReader.cpp
  src/io/DirectoryPackage.cpp
  src/io/FileReader.cpp
  src/io/FileSystemsService.cpp
  src/io/LentPackageReader.cpp
  src/io/MemoryPackage.cpp
  src/io/MemoryReader.cpp
  src/io/MountedPackage.cpp
  src/io/MountsService.cpp
  src/io/OverlayPackage.cpp
  src/io/Package.cpp
  src/io/PackageReader.cpp
  src/io/PackageWatcher.cpp
  src/io/Path.cpp
  src/io/ZipArchive.cpp
  src/io/ZipPackage.cpp
  src/io/ZipReader.cpp
  src/localization/Calendar.cpp
  src/localization/Catalog.cpp
  src/localization/CatalogSourcesService.cpp
  src/localization/CatalogsService.cpp
  src/localization/DateFormat.cpp
  src/localization/LanguageFile.cpp
  src/localization/LanguageTag.cpp
  src/localization/ListFormat.cpp
  src/localization/LocalizationPlugin.cpp
  src/localization/LocaleData.cpp
  src/localization/NumberFormat.cpp
  src/localization/PluralRules.cpp
  src/math/Box3D.cpp
  src/math/Color.cpp
  src/math/CurvePath3D.cpp
  src/math/ColorSpace.cpp
  src/math/DualQuat.cpp
  src/math/Cylindrical.cpp
  src/math/Delaunay2D.cpp
  src/math/Easing.cpp
  src/math/EasingCurve.cpp
  src/math/Frustum3D.cpp
  src/math/Geometry2D.cpp
  src/math/Geometry3D.cpp
  src/math/GerstnerWaves3D.cpp
  src/math/HalfFloat.cpp
  src/math/HampelFilter.cpp
  src/math/KalmanFilter.cpp
  src/math/LowPassFilter.cpp
  src/math/MarchingSquares.cpp
  src/math/Math.cpp
  src/math/Mat3.cpp
  src/math/Mat4.cpp
  src/math/MatrixBatch.cpp
  src/math/MedianFilter.cpp
  src/math/MovingAverage.cpp
  src/math/Noise2D.cpp
  src/math/Noise3D.cpp
  src/math/NurbsBasis.cpp
  src/math/NurbsSurface.cpp
  src/math/NurbsVolume.cpp
  src/math/Panorama3D.cpp
  src/math/ParallelTransport.cpp
  src/math/ParametricCurve3D.cpp
  src/math/Obb3D.cpp
  src/math/Photometry.cpp
  src/math/PoissonDisk2D.cpp
  src/math/PoissonDisk3D.cpp
  src/math/Polygon2D.cpp
  src/math/PolygonSampler2D.cpp
  src/math/Quat.cpp
  src/math/Random.cpp
  src/math/Ray3D.cpp
  src/math/Raycast2D.cpp
  src/math/ShuffleBag.cpp
  src/math/SignalFilterHelper.cpp
  src/math/Spherical.cpp
  src/math/SphericalHarmonics.cpp
  src/math/Spline2D.cpp
  src/math/Spline3D.cpp
  src/math/Spring.cpp
  src/math/Transform2D.cpp
  src/math/Transform3D.cpp
  src/math/Triangle3D.cpp
  src/math/Triangulator.cpp
  src/math/Voronoi2D.cpp
  src/math/WeightedChoice.cpp
  src/net/ContractWebSocket.cpp
  src/net/FailureHint.cpp
  src/net/HttpClient.cpp
  src/net/LocalNetwork.cpp
  src/net/LocalPeer.cpp
  src/net/MessageFraming.cpp
  src/net/NativeWebSocket.cpp
  src/net/NetPlugin.cpp
  src/net/Peer.cpp
  src/net/PeerEvents.cpp
  src/net/Socket.cpp
  src/net/SocketLink.cpp
  src/net/UdpConnection.cpp
  src/net/UdpProtocol.cpp
  src/net/UdpSession.cpp
  src/net/UdpSessionPeer.cpp
  src/net/UdpSocket.cpp
  src/net/WebRtcPeer.cpp
  src/net/WebRtcSession.cpp
  src/net/WebTransportPeer.cpp
  src/net/WebTransportSession.cpp
  src/net/WebSocket.cpp
  src/net/WebSocketPeer.cpp
  src/net/WebSocketProtocol.cpp
  src/net/WebSocketServer.cpp
  src/net/WebSocketServerPeer.cpp
  src/net/WebSocketTransport.cpp
  src/net/quic/QuicVarint.cpp
  src/net/quic/WebTransportWire.cpp
  src/nodes/Component.cpp
  src/nodes/ComponentPool.cpp
  src/nodes/ComponentStore.cpp
  src/nodes/ComponentType.cpp
  src/nodes/ComponentTypes.cpp
  src/nodes/DescriptionReader.cpp
  src/nodes/Node.cpp
  src/nodes/NodeSerializer.cpp
  src/nodes/NodeTree.cpp
  src/nodes/NodesPlugin.cpp
  src/nodes/Prefab.cpp
  src/nodes/PropertyJson.cpp
  src/platform/Accessibility.cpp
  src/platform/AccessibilityElements.cpp
  src/platform/AccessibilityText.cpp
  src/platform/SystemService.cpp
  src/platform/AccessibilityRelay.cpp
  src/platform/AppPlugin.cpp
  src/platform/AudioStream.cpp
  src/platform/Battery.cpp
  src/platform/Bridge.cpp
  src/platform/BoundaryGuard.cpp
  src/platform/BridgeRelay.cpp
  src/platform/ContractAnswers.cpp
  src/platform/ContractBuffers.cpp
  src/platform/ContractClipboard.cpp
  src/platform/ContractDesktop.cpp
  src/platform/ContractDisplays.cpp
  src/platform/ContractGamepads.cpp
  src/platform/ContractOutputs.cpp
  src/platform/ContractWindow.cpp
  src/platform/ContractScreen.cpp
  src/platform/ContractTextInput.cpp
  src/platform/BackgroundHoldsService.cpp
  src/platform/ClipboardService.cpp
  src/platform/DesktopService.cpp
  src/platform/DeviceScreenService.cpp
  src/platform/GamepadsService.cpp
  src/platform/OutputsService.cpp
  src/platform/TextInput.cpp
  src/platform/TextInputService.cpp
  src/platform/ConsoleRelay.cpp
  src/platform/DevelopmentConnection.cpp
  src/platform/DevelopmentSession.cpp
  src/platform/KeptEvents.cpp
  src/platform/native/NativeApi.cpp
  src/platform/native/NativeCallback.cpp
  src/platform/native/NativeLibraries.cpp
  src/platform/native/NativeSignature.cpp
  src/platform/NativeViews.cpp
  src/platform/ReturnHold.cpp
  src/platform/ReturnHoldPlugin.cpp
  src/platform/PlatformPlugin.cpp
  src/platform/PluginManifest.cpp
  src/platform/PluginScenes.cpp
  src/platform/PluginStreams.cpp
  src/platform/Fold.cpp
  src/platform/FoldSimulation.cpp
  src/platform/FullscreenTarget.cpp
  src/platform/SafeAreaSimulation.cpp
  src/platform/ScreenRelay.cpp
  src/platform/Screens.cpp
  src/platform/LaunchOptions.cpp
  src/platform/LinkRelay.cpp
  src/platform/SdkShaders.cpp
  src/platform/System.cpp
  src/platform/SystemInfo.cpp
  src/platform/SystemAnswer.cpp
  src/platform/SystemColors.cpp
  src/platform/SystemDisplaysService.cpp
  src/platform/SystemStateService.cpp
  src/platform/TextCurve.cpp
  src/platform/VideoDecoderService.cpp
  src/platform/VideoDecodersService.cpp
  src/platform/NativeCallsService.cpp
  src/platform/NativeRepliesService.cpp
  src/platform/SafeAreaService.cpp
  src/platform/ScreensService.cpp
  src/platform/VideoStream.cpp
  src/platform/Display.cpp
  src/platform/Displays.cpp
  src/platform/ProvidedDisplays.cpp
  src/platform/DisplaysService.cpp
  src/platform/EnginePlatform.cpp
  src/platform/HotReloadPlugin.cpp
  src/platform/Outputs.cpp
  src/platform/Window.cpp
  src/platform/WindowPlacement.cpp
  src/3d/animation/Animation3DPlugin.cpp
  src/plugins/BuiltInPlugins.cpp
  src/3d/gltf/GltfPlugin.cpp
  src/3d/graphics/Graphics3DPlugin.cpp
  src/3d/navigation/Navigation3DPlugin.cpp
  src/3d/physics/Physics3DPlugin.cpp
  src/scenes/PluginScene.cpp
  src/scenes/SceneTypesService.cpp
  src/scenes/ScenesPlugin.cpp
  src/scenes/ScenesService.cpp
  src/storage/Preferences.cpp
  src/storage/JsonSettingsSection.cpp
  src/storage/PreferencesService.cpp
  src/storage/ResumeState.cpp
  src/storage/ResumeStoreService.cpp
  src/storage/SaveSlots.cpp
  src/storage/SettingsSectionsService.cpp
  src/storage/StoragePlugin.cpp
  src/storage/StoredJson.cpp
  src/storage/UserStorage.cpp
  src/text/BidiParagraph.cpp
  src/text/BitmapFont.cpp
  src/text/Buffer.cpp
  src/text/CaseFolding.cpp
  src/text/ChangeSet.cpp
  src/text/ColorGlyphImage.cpp
  src/text/DistanceField.cpp
  src/text/Document.cpp
  src/text/Effect.cpp
  src/text/Font.cpp
  src/text/FontAssetOptions.cpp
  src/text/FontFamily.cpp
  src/text/FontFile.cpp
  src/text/FontLibrary.cpp
  src/text/Gradient.cpp
  src/text/HighlightRules.cpp
  src/text/History.cpp
  src/text/KeyframeEffect.cpp
  src/text/LayoutBuilder.cpp
  src/text/LayoutCache.cpp
  src/text/LineHeights.cpp
  src/text/MarkupParser.cpp
  src/text/PhraseBreaker.cpp
  src/text/RangeSet.cpp
  src/text/RichText.cpp
  src/text/RichTextRegistry.cpp
  src/text/RuleHighlighter.cpp
  src/text/Search.cpp
  src/text/Segmenter.cpp
  src/text/Selection.cpp
  src/text/Style.cpp
  src/text/SystemFonts.cpp
  src/text/TextFit.cpp
  src/text/TextPlugin.cpp
  src/text/TrueTypeFont.cpp
  src/timers/TimersPlugin.cpp
  src/timers/TimersService.cpp
  src/tweens/EasingsService.cpp
  src/tweens/TweensPlugin.cpp
  src/tweens/TweensService.cpp
  src/ui/accessibility/AccessibilityTree.cpp
  src/ui/AlertScreen.cpp
  src/ui/Anchor.cpp
  src/ui/AnchoredLayout.cpp
  src/ui/Backend.cpp
  src/ui/Component.cpp
  src/ui/ComponentRegistry.cpp
  src/ui/components/BuiltInComponents.cpp
  src/ui/components/buttons/Button.cpp
  src/ui/components/buttons/ButtonBase.cpp
  src/ui/components/buttons/Chip.cpp
  src/ui/components/buttons/ImageButton.cpp
  src/ui/components/buttons/MenuButton.cpp
  src/ui/components/ChoiceItem.cpp
  src/ui/components/charts/Chart.cpp
  src/ui/components/DragAndDrop.cpp
  src/ui/components/choices/Checkbox.cpp
  src/ui/components/choices/Combo.cpp
  src/ui/components/choices/RadioGroup.cpp
  src/ui/components/choices/SegmentedControl.cpp
  src/ui/components/choices/Toggle.cpp
  src/ui/components/collections/CellTemplate.cpp
  src/ui/components/collections/CellTypes.cpp
  src/ui/components/collections/CollectionTree.cpp
  src/ui/components/collections/DataGrid.cpp
  src/ui/components/collections/GridCollection.cpp
  src/ui/components/collections/GridColumns.cpp
  src/ui/components/collections/GridLayout.cpp
  src/ui/components/collections/LinearLayout.cpp
  src/ui/components/collections/List.cpp
  src/ui/components/collections/ListRow.cpp
  src/ui/components/collections/SizeCache.cpp
  src/ui/components/collections/SlotGrid.cpp
  src/ui/components/collections/Table.cpp
  src/ui/components/collections/Tree.cpp
  src/ui/components/collections/TreeTable.cpp
  src/ui/components/containers/Accordion.cpp
  src/ui/components/containers/Carousel.cpp
  src/ui/components/containers/Divider.cpp
  src/ui/components/containers/FormField.cpp
  src/ui/components/containers/Grid.cpp
  src/ui/components/containers/Linear.cpp
  src/ui/components/containers/SafeArea.cpp
  src/ui/components/containers/Scroll.cpp
  src/ui/components/containers/Spacer.cpp
  src/ui/components/containers/Splitter.cpp
  src/ui/components/containers/Stack.cpp
  src/ui/components/containers/Surfaced.cpp
  src/ui/components/containers/Tabs.cpp
  src/ui/components/indicators/Avatar.cpp
  src/ui/components/indicators/Badge.cpp
  src/ui/components/indicators/BusyIndicator.cpp
  src/ui/components/indicators/CircularProgress.cpp
  src/ui/components/indicators/Icon.cpp
  src/ui/components/indicators/Image.cpp
  src/ui/components/indicators/Progress.cpp
  src/ui/components/indicators/StatusIndicator.cpp
  src/ui/components/inputs/ColorField.cpp
  src/ui/components/inputs/DatePicker.cpp
  src/ui/components/inputs/FilterField.cpp
  src/ui/components/inputs/Form.cpp
  src/ui/components/inputs/KeyCapture.cpp
  src/ui/components/inputs/NumberField.cpp
  src/ui/components/inputs/PlayArea.cpp
  src/ui/components/inputs/RangeSlider.cpp
  src/ui/components/inputs/SecretField.cpp
  src/ui/components/inputs/Slider.cpp
  src/ui/components/inputs/Stepper.cpp
  src/ui/components/inputs/TextArea.cpp
  src/ui/components/inputs/TextEntry.cpp
  src/ui/components/inputs/TextField.cpp
  src/ui/components/inputs/TimePicker.cpp
  src/ui/components/overlays/ContextMenu.cpp
  src/ui/components/overlays/Dialog.cpp
  src/ui/components/overlays/Window.cpp
  src/ui/components/PopupField.cpp
  src/ui/components/PopupList.cpp
  src/ui/components/settings/SettingsActions.cpp
  src/ui/components/settings/SettingsForm.cpp
  src/ui/components/settings/SettingsRow.cpp
  src/ui/components/text/Alert.cpp
  src/ui/components/text/EmptyState.cpp
  src/ui/components/text/Label.cpp
  src/ui/components/text/PageHeader.cpp
  src/ui/components/text/RichText.cpp
  src/ui/components/text/SectionTitle.cpp
  src/ui/components/tools/CommandPalette.cpp
  src/ui/components/tools/Inspector.cpp
  src/ui/components/tools/Timeline.cpp
  src/ui/components/touch/PointerTracker.cpp
  src/ui/components/touch/TouchButton.cpp
  src/ui/components/touch/TouchStick.cpp
  src/ui/ClampedScroll.cpp
  src/ui/Collection.cpp
  src/ui/CollectionCell.cpp
  src/ui/CollectionDiff.cpp
  src/ui/CollectionIds.cpp
  src/ui/CollectionItems.cpp
  src/ui/CollectionSource.cpp
  src/ui/Context.cpp
  src/ui/DisplayList.cpp
  src/ui/DragSession.cpp
  src/ui/editing/EditableText.cpp
  src/ui/editing/TextEditMenuView.cpp
  src/ui/editing/TextEditing.cpp
  src/ui/editing/TextFieldLayout.cpp
  src/ui/editing/TextHandles.cpp
  src/ui/editing/TextHandlesView.cpp
  src/ui/editing/TextSession.cpp
  src/ui/editing/TextValue.cpp
  src/ui/editing/TextView.cpp
  src/ui/editing/TextWindow.cpp
  src/ui/EventQueue.cpp
  src/ui/FocusNavigator.cpp
  src/ui/FocusSearch.cpp
  src/ui/IconColor.cpp
  src/ui/Gui.cpp
  src/ui/GuiHandover.cpp
  src/ui/GuiHost.cpp
  src/ui/GuisService.cpp
  src/ui/ImageLibrary.cpp
  src/ui/input/GestureArena.cpp
  src/ui/input/InputRouter.cpp
  src/ui/input/KeyState.cpp
  src/ui/input/PointerFrame.cpp
  src/ui/input/PointerQueue.cpp
  src/ui/input/PointerState.cpp
  src/ui/ItemStack.cpp
  src/ui/KindDescriptor.cpp
  src/ui/layers/DebugLayer.cpp
  src/ui/layers/GuiLayer.cpp
  src/ui/layers/Layer.cpp
  src/ui/layers/LayerStack.cpp
  src/ui/layout/Constraints.cpp
  src/ui/layout/DirectionalInsets.cpp
  src/ui/layout/LayoutCache.cpp
  src/ui/layout/LayoutContext.cpp
  src/ui/paint/DrawList.cpp
  src/ui/paint/DrawListPlayer.cpp
  src/ui/paint/Painter.cpp
  src/ui/paint/Panes.cpp
  src/ui/Message.cpp
  src/ui/MessageStack.cpp
  src/ui/MessageView.cpp
  src/ui/MountLink.cpp
  src/ui/Navigation.cpp
  src/ui/NavigationInput.cpp
  src/ui/NavigationLink.cpp
  src/ui/NavigationService.cpp
  src/ui/NavigationSplit.cpp
  src/ui/NavigationStack.cpp
  src/ui/NavigationTabs.cpp
  src/ui/NavigationTransition.cpp
  src/ui/NodeKey.cpp
  src/ui/NodeStateStore.cpp
  src/ui/NodeTable.cpp
  src/ui/OverlayCollector.cpp
  src/ui/Popup.cpp
  src/ui/PopupPlacement.cpp
  src/ui/Presentation.cpp
  src/ui/PresentationView.cpp
  src/ui/PropertyReader.cpp
  src/ui/PropertyWriter.cpp
  src/ui/Router.cpp
  src/ui/Scaling.cpp
  src/ui/Screen.cpp
  src/ui/ScrollArbiter.cpp
  src/ui/ScrollFade.cpp
  src/ui/ScrollFinger.cpp
  src/ui/ScrollStretch.cpp
  src/ui/Scrollbar.cpp
  src/ui/Scroller.cpp
  src/ui/SoundLibrary.cpp
  src/ui/Style.cpp
  src/ui/motion/Interpolation.cpp
  src/ui/motion/MotionSet.cpp
  src/ui/motion/Transition.cpp
  src/ui/style/BoxStyle.cpp
  src/ui/style/ComponentStyle.cpp
  src/ui/style/Effects.cpp
  src/ui/style/PartStyle.cpp
  src/ui/style/ResolvedStyle.cpp
  src/ui/style/StyleBlock.cpp
  src/ui/style/StyleCache.cpp
  src/ui/style/StyleKey.cpp
  src/ui/style/StyleReader.cpp
  src/ui/style/StyleResolver.cpp
  src/ui/style/StyleWriter.cpp
  src/ui/style/TextStyle.cpp
  src/ui/Surfaces.cpp
  src/ui/Theme.cpp
  src/ui/ThemesService.cpp
  src/ui/tools/BuiltInEditors.cpp
  src/ui/tools/EditorValue.cpp
  src/ui/tools/FuzzyMatch.cpp
  src/ui/tools/GuiInspector.cpp
  src/ui/tools/PropertyEditors.cpp
  src/ui/tools/UndoStack.cpp
  src/ui/Typography.cpp
  src/ui/Ui.cpp
  src/ui/UiPlugin.cpp
  src/ui/Widgets.cpp
  src/viewport/ViewportPlugin.cpp
  src/viewport/ViewportService.cpp
)

# The folder of the executable comes from the system interface of the build, and a system without one tells none.
if(HAYLEN_SYSTEM_API MATCHES "^(posix|windows)$")
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/${HAYLEN_SYSTEM_API}/ExecutableFolder.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/unavailable/ExecutableFolder.cpp)
endif()

# Native libraries load at run time through the dynamic linker of the system where the platform allows `dynamicLibraries`, and only the libraries linked into the app load elsewhere.
if("dynamicLibraries" IN_LIST HAYLEN_CAPABILITIES AND HAYLEN_SYSTEM_API MATCHES "^(posix|windows|web)$")
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/${HAYLEN_SYSTEM_API}/LibraryLoader.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/native/unavailable/LibraryLoader.cpp)
endif()

# A WebSocket server listens through the HTTP server of Varn, which its driver `POCO` builds on every platform that accepts connections, while a page of a browser and a port without that driver open no server.
if(VARN_HTTP_SERVER_DRIVER STREQUAL "POCO")
  list(APPEND HAYLEN_ENGINE_SOURCES src/net/poco/WebSocketListener.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/net/unavailable/WebSocketListener.cpp)
endif()

# Native callbacks are the closures of libffi, which Varn builds with its driver `LIBFFI`, and which a port writes into memory only where it allows `executableMemory`, while the platforms of the engine without that capability take the closures that libffi makes from trampolines it ships. A platform without them makes no callback.
if(VARN_FFI_DRIVER STREQUAL "LIBFFI" AND (NOT HAYLEN_PORT_PLATFORM OR "executableMemory" IN_LIST HAYLEN_CAPABILITIES))
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/native/libffi/NativeCallback.cpp)
  set(HAYLEN_NATIVE_CALLBACKS_LIBFFI ON)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/native/unavailable/NativeCallback.cpp)
endif()

# The files of the content store and the local time reach the C library of the system of the build, which the browser gives the interfaces of POSIX for, and the builds of Windows convert the UTF-16 text of its APIs.
if(HAYLEN_SYSTEM_API STREQUAL "windows")
  list(APPEND HAYLEN_ENGINE_SOURCES src/content/windows/StoreFile.cpp src/core/windows/WideText.cpp src/localization/windows/LocalTime.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/content/posix/StoreFile.cpp src/localization/posix/LocalTime.cpp)
endif()

# The browser build plays audio through the page.
if(EMSCRIPTEN)
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/web/BrowserAudioOutput.cpp)
endif()

set(HAYLEN_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/include")
configure_file("${CMAKE_CURRENT_LIST_DIR}/include/haylen/core/Version.hpp.in" "${HAYLEN_GENERATED_INCLUDE_DIR}/haylen/core/Version.hpp" @ONLY)

# The contract of ports answers what the platform of the build allows from the capabilities and the threads that `haylen-platform.cmake` decided.
foreach(capability IN ITEMS DYNAMIC_LIBRARIES:dynamicLibraries EXECUTABLE_MEMORY:executableMemory PROCESSES:processes)
  string(REPLACE ":" ";" capability "${capability}")
  list(GET capability 0 capability_variable)
  list(GET capability 1 capability_name)
  if(capability_name IN_LIST HAYLEN_CAPABILITIES)
    set(HAYLEN_ALLOWS_${capability_variable} true)
  else()
    set(HAYLEN_ALLOWS_${capability_variable} false)
  endif()
endforeach()
if(HAYLEN_THREADS)
  set(HAYLEN_HAS_THREADS true)
else()
  set(HAYLEN_HAS_THREADS false)
endif()
configure_file("${CMAKE_CURRENT_LIST_DIR}/src/port/Contract.cpp.in" "${CMAKE_CURRENT_BINARY_DIR}/generated/src/port/Contract.cpp" @ONLY)
list(APPEND HAYLEN_ENGINE_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/generated/src/port/Contract.cpp")

add_library(haylen-engine STATIC ${HAYLEN_ENGINE_SOURCES})
add_library(haylen::engine ALIAS haylen-engine)

# Public headers use C++20, so projects that link the engine compile with it too.
target_compile_features(haylen-engine PUBLIC cxx_std_20)
# Apps live in folders of their own, so the exception and `longjmp` support and the SIMD instructions of the browser build travel with the engine target instead of the engine folder.
if(EMSCRIPTEN)
  target_compile_options(haylen-engine INTERFACE -fwasm-exceptions -sSUPPORT_LONGJMP=wasm -msimd128)
  target_link_options(haylen-engine INTERFACE -fwasm-exceptions -sSUPPORT_LONGJMP=wasm)
endif()
# App code compiles with the x64 instructions of the engine too, so the inline functions it shares with the engine keep one code.
if(HAYLEN_X64_INSTRUCTIONS)
  target_compile_options(haylen-engine INTERFACE ${HAYLEN_X64_INSTRUCTIONS})
endif()
# App code compiles without fused operations too, so the inline functions of the math it shares with the engine keep the rounding of the engine.
if(HAYLEN_FLOAT_OPTIONS)
  target_compile_options(haylen-engine INTERFACE ${HAYLEN_FLOAT_OPTIONS})
endif()
target_include_directories(haylen-engine
  PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include" "${HAYLEN_GENERATED_INCLUDE_DIR}"
  PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src"
)

target_link_libraries(haylen-engine
  PUBLIC nlohmann_json::nlohmann_json varn-runtime
  PRIVATE box2d::box2d Jolt Clipper2 haylen-recast haylen-mikktspace haylen-meshoptimizer haylen-xatlas msdfgen::msdfgen-core haylen-harfbuzz haylen-sheenbidi haylen-unibreak haylen-miniaudio haylen-stb haylen-nanosvg haylen-fast-float haylen-monocypher libzip::zip ZLIB::ZLIB libzstd_static webpdecoder
)

# The native callbacks of the engine are closures of the libffi that Varn builds.
if(HAYLEN_NATIVE_CALLBACKS_LIBFFI)
  target_link_libraries(haylen-engine PRIVATE varn-ffi-vendor)
endif()

# Native libraries load through the dynamic linker, which Linux keeps in its own library.
target_link_libraries(haylen-engine PRIVATE ${CMAKE_DL_LIBS})

# Apple platforms reach Foundation through Objective-C.
if(APPLE)
  target_link_libraries(haylen-engine PRIVATE "-framework Foundation")
endif()

# The shader packages of 2D, in the folder `2d`, and the filters of the composition of the frame, which every renderer shares, are embedded in the engine, since every app draws through them, and every source declares the variants it compiles with.
set(shader_dir "${CMAKE_CURRENT_LIST_DIR}/shaders")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/sprite.glsl" SYMBOL getSpriteShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/text.glsl" SYMBOL getTextShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/mesh.glsl" SYMBOL getMeshShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/shape.glsl" SYMBOL getShapeShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/box.glsl" SYMBOL getBoxShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/blend.glsl" SYMBOL getBlendShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/backdrop.glsl" SYMBOL getBackdropShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/glass.glsl" SYMBOL getGlassShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/metaball.glsl" SYMBOL getMetaballShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/recolor.glsl" SYMBOL getRecolorShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/composite.glsl" SYMBOL getCompositeShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/filter.glsl" SYMBOL getFilterShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/effect.glsl" SYMBOL getEffectShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/light.glsl" SYMBOL getLightShader)

# The shader packages of 3D are files that the SDK installs, of which every app carries the variants that the features of 3D it declares need.
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/mesh3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/weighted3d.glsl")
foreach(surface terrain3d water3d foliage3d impostor3d particle3d trail3d)
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/${surface}.glsl")
endforeach()
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/shadowtiles3d.glsl")
foreach(curve agx aces reinhard cineon neutral none)
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/tone/${curve}.glsl" FILE "tone3d-${curve}")
endforeach()
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/exposure3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/resolve3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/occlusion3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/denoise3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/contact3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/reflection3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/history3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/sky3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/taa3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/fxaa3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/smaa3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/scale3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/mask3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/present3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/flare3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/anchor3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/outline3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/debug3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/shafts3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/bloom3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/camera3d.glsl")
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/transition3d.glsl")
get_target_property(haylen_shader_files haylen-engine HAYLEN_SHADER_FILES)
haylen_keep_shader_packages("${HAYLEN_SHADERS_DIR}" ${haylen_shader_files})
add_custom_target(haylen-shaders ALL DEPENDS ${haylen_shader_files})
add_dependencies(haylen-engine haylen-shaders)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/fonts/roboto-medium.ttf" getDefaultFont)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/fonts/space-mono-regular.ttf" getMonospaceFont)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/ltc-ggx.bin" getLtcTable)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/highlight/lua.json" getLuaHighlightRules)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/highlight/json.json" getJsonHighlightRules)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/highlight/shader.json" getShaderHighlightRules)
haylen_embed_file(haylen-engine "${budoux_SOURCE_DIR}/budoux/models/th.json" getThaiPhraseModel)

haylen_enable_warnings(haylen-engine)
haylen_enable_coverage(haylen-engine)

haylen_add_gpu_library()

# Every program that links the engine on Linux links with lld, the linker of Linux builds, which reads the intermediate code of a Release SDK, also in a project that adds the engine or finds its SDK.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(haylen-engine INTERFACE -fuse-ld=lld)
endif()

# MSVC links the intermediate code of a Release build only when the link asks for it, so every program that links the engine asks, whatever its own configuration, which a Debug app that links the prebuilt SDK has.
if(HAYLEN_LINK_TIME_OPTIMIZATION AND CMAKE_BUILD_TYPE STREQUAL "Release")
  if(MSVC)
    target_link_options(haylen-engine INTERFACE /LTCG /INCREMENTAL:NO)
  elseif(ANDROID AND ANDROID_PLATFORM_LEVEL LESS 29)
    # Android before API 29 keeps thread-local variables in emulated storage, which the compile uses, so the code that the link generates from the intermediate code uses it too.
    target_link_options(haylen-engine INTERFACE "LINKER:-plugin-opt=-emulated-tls")
  endif()
endif()

# The writing side of the content format, which builds, seals and signs releases on the machines that make them with the modules that a module compiler of the scripts compiles: the content tool, the tests and the benchmarks link it, while apps link only the reading side of the engine, so it builds only for them.
add_library(haylen-content-writer STATIC EXCLUDE_FROM_ALL
  src/content/ContentBuilder.cpp
  src/content/crypto/SigningKey.cpp
  src/content/format/CatalogWriter.cpp
  src/content/format/ChannelWriter.cpp
  src/content/format/Chunker.cpp
  src/content/format/Compressor.cpp
  src/content/format/ManifestWriter.cpp
  src/content/format/RecordSealer.cpp
  src/content/RecordCache.cpp
  src/content/ReleaseBuilder.cpp
  src/content/ShardWriter.cpp
  src/graphics/ShaderPackageWriter.cpp
)
target_include_directories(haylen-content-writer PUBLIC "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(haylen-content-writer PUBLIC haylen-engine PRIVATE haylen-monocypher libzstd_static)
haylen_enable_warnings(haylen-content-writer)
haylen_enable_coverage(haylen-content-writer)

# Portable pieces of the runtime, which the tests link without an app entry point: the process, the player with its service window and launch stack, which every runtime plays apps through, the headless runtime of the tests included, and the services of the platform. The readers of the platform folders compile everywhere, so every host tests them.
add_library(haylen-platform STATIC
  src/platform/EmbeddingService.cpp
  src/platform/EventQueueService.cpp
  src/platform/LaunchStack.cpp
  src/platform/ServiceWindow.cpp
  src/platform/Player.cpp
  src/platform/Process.cpp
  src/platform/NativeWindow.cpp
  src/platform/native/NativeEntries.cpp
  src/platform/native/PluginLibraries.cpp
  src/platform/SystemFontReader.cpp
  src/platform/SystemFontsService.cpp
  src/platform/AccessibilityService.cpp
  src/platform/UserDataService.cpp
  src/platform/GamepadSlots.cpp
  src/platform/GamepadVendors.cpp
  src/platform/FrameCallbackGate.cpp
  src/platform/FrameRateGate.cpp
  src/platform/FrameTimer.cpp
  src/platform/GraphicsApiOrder.cpp
  src/platform/GraphicsStartup.cpp
  src/platform/KeyboardTranslator.cpp
  src/platform/PixelDensityCap.cpp
  src/platform/ProcessorCheck.cpp
  src/platform/RuntimePlugin.cpp
  src/platform/SharedTextInput.cpp
  src/platform/android/AndroidAccessibility.cpp
  src/platform/android/AndroidBatteryStatus.cpp
  src/platform/android/AndroidThermalStatus.cpp
  src/platform/android/AndroidDeviceInfo.cpp
  src/platform/android/AndroidFramePacer.cpp
  src/platform/android/AndroidGamepadStates.cpp
  src/platform/android/AndroidGlesVersion.cpp
  src/platform/android/AndroidHandledMessages.cpp
  src/platform/android/AndroidKeyClaims.cpp
  src/platform/android/AndroidYuvImage.cpp
  src/platform/linux/LinuxBatteryReader.cpp
  src/platform/linux/LinuxLanguagesReader.cpp
  src/platform/linux/LinuxSystemReader.cpp
  src/platform/linux/LinuxTextOffsets.cpp
  src/platform/linux/LinuxTimeZoneReader.cpp
  src/platform/linux/LinuxVisualColor.cpp
  src/platform/linux/WaylandInputRegion.cpp
  src/platform/MemoryWarning.cpp
  src/platform/ReportedState.cpp
  src/platform/SupportedOrientations.cpp
  src/platform/SurfaceCheck.cpp
  src/platform/Touches.cpp
  src/platform/windows/WindowsPowerStatus.cpp
  src/platform/worker/Events.cpp
  src/platform/worker/Gamepads.cpp
  src/platform/worker/Keys.cpp
)
add_library(haylen::platform ALIAS haylen-platform)
# Apps see only the public API, so the private headers stay private to the engine libraries.
# The handlers of native crashes are the signals of POSIX and the unhandled exceptions of Windows, while a browser catches no native crash for a page, so its runtime provides no crash reports.
if(HAYLEN_SYSTEM_API MATCHES "^(posix|windows)$")
  target_sources(haylen-platform PRIVATE src/platform/CrashGuard.cpp src/platform/CrashReportsService.cpp)
endif()
if(HAYLEN_SYSTEM_API STREQUAL "posix")
  target_sources(haylen-platform PRIVATE src/platform/posix/CrashHandlers.cpp src/platform/posix/PosixCrashHandlers.cpp)
elseif(HAYLEN_SYSTEM_API STREQUAL "windows")
  target_sources(haylen-platform PRIVATE src/platform/windows/CrashHandlers.cpp src/platform/windows/WindowsCrashHandlers.cpp)
endif()
target_include_directories(haylen-platform PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(haylen-platform PUBLIC haylen-engine haylen-gpu)
haylen_enable_warnings(haylen-platform)
haylen_enable_coverage(haylen-platform)

# The runtime turns the engine into an app: the services of the platform and the platform layer that opens the window, runs the frames, reads the input and holds the entry point, which play apps through the player of `haylen-platform`, while the GPU devices of `haylen-gpu` draw the frames. It is an object library so entry points always reach the final binary.
set(HAYLEN_RUNTIME_SOURCES)
# A port brings the platform layer and the services of its platform, which reach the engine through the public API of `haylen/port`.
if(HAYLEN_PORT_PLATFORM)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/port/CheckingDevice.cpp src/port/Process.cpp ${HAYLEN_PORT_RUNTIME_SOURCES})
elseif(APPLE)
  set(HAYLEN_APPLE_SOURCES
    src/platform/apple/AppleAccessibility.mm
    src/platform/apple/AppleAccessibilitySettings.mm
    src/platform/apple/AppleBackgroundAudio.mm
    src/platform/apple/AppleBackgroundTime.mm
    src/platform/apple/AppleBattery.mm
    src/platform/apple/AppleBridge.mm
    src/platform/apple/AppleDesktop.mm
    src/platform/apple/AppleDisplayFrames.mm
    src/platform/apple/AppleDisplays.mm
    src/platform/apple/AppleCutouts.mm
    src/platform/apple/AppleFold.mm
    src/platform/apple/AppleFonts.mm
    src/platform/apple/AppleOutputs.mm
    src/platform/apple/AppleLanguages.mm
    src/platform/apple/AppleMemory.mm
    src/platform/apple/AppleMain.cpp
    src/platform/apple/AppleNetwork.mm
    src/platform/apple/AppleNotifications.mm
    src/platform/apple/AppleOrientation.mm
    src/platform/apple/ApplePluginList.cpp
    src/platform/apple/ApplePlugins.mm
    src/platform/apple/ApplePointer.mm
    src/platform/apple/ApplePowerSaving.mm
    src/platform/apple/AppleThermalState.mm
    src/platform/apple/ApplePresenter.mm
    src/platform/apple/AppleScroll.mm
    src/platform/apple/AppleScenes.mm
    src/platform/apple/AppleScreens.mm
    src/platform/apple/AppleServices.mm
    src/platform/apple/AppleSplash.mm
    src/platform/apple/AppleStatusBar.mm
    src/platform/apple/AppleStrings.mm
    src/platform/apple/AppleSystemGestures.mm
    src/platform/apple/AppleSystem.mm
    src/platform/apple/AppleTextInput.mm
    src/platform/apple/AppleTheme.mm
    src/platform/apple/AppleTimeZone.mm
    src/platform/apple/AppleTurnScreen.mm
    src/platform/apple/AppleVideoDecoder.mm
    src/platform/apple/AppleWindowSize.mm
    src/platform/apple/CatalystWindow.mm
    src/platform/apple/HaylenAccessibilityElement.mm
    src/platform/apple/HaylenAccessibilityView.mm
    src/platform/apple/HaylenAudioStream.mm
    src/platform/apple/HaylenBridge.mm
    src/platform/apple/HaylenDisplay.mm
    src/platform/apple/HaylenDisplaySceneDelegate.mm
    src/platform/apple/HaylenDisplayView.mm
    src/platform/apple/HaylenEngineHold.mm
    src/platform/apple/HaylenFieldEditor.mm
    src/platform/apple/HaylenFormFields.mm
    src/platform/apple/HaylenOverlay.mm
    src/platform/apple/HaylenOverlayItem.mm
    src/platform/apple/HaylenOutputView.mm
    src/platform/apple/HaylenOverlayLayer.mm
    src/platform/apple/HaylenPlacement.mm
    src/platform/apple/HaylenPluginContext.mm
    src/platform/apple/HaylenRequirement.mm
    src/platform/apple/HaylenRequirements.mm
    src/platform/apple/HaylenScreen.mm
    src/platform/apple/HaylenScreenController.mm
    src/platform/apple/HaylenScreenSceneDelegate.mm
    src/platform/apple/HaylenScrollGesture.mm
    src/platform/apple/HaylenTextEditor.mm
    src/platform/apple/HaylenTextField.mm
    src/platform/apple/HaylenTextView.mm
    src/platform/apple/HaylenVideoLoader.mm
    src/platform/apple/HaylenThemeView.mm
    src/platform/apple/HaylenVideoStream.mm
  )
  # Apple TV has no pasteboard, so its apps keep the clipboard of SDL inside the app.
  if(NOT HAYLEN_PLATFORM STREQUAL "tvos")
    list(APPEND HAYLEN_APPLE_SOURCES src/platform/apple/ApplePasteboard.mm)
  endif()
  # UIKit apps read their controllers through GameController, while SDL reads the controllers of macOS.
  if(NOT HAYLEN_PLATFORM STREQUAL "macos")
    list(APPEND HAYLEN_APPLE_SOURCES src/platform/apple/AppleGamepads.mm src/platform/apple/AppleRemote.mm)
  endif()
  list(APPEND HAYLEN_RUNTIME_SOURCES ${HAYLEN_APPLE_SOURCES})
  set_source_files_properties(${HAYLEN_APPLE_SOURCES} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
elseif(WIN32)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/windows/WindowsAccessibility.cpp src/platform/windows/WindowsAccessibilityElement.cpp src/platform/windows/WindowsAccessibilityRoot.cpp src/platform/windows/WindowsAccessibilitySettings.cpp src/platform/windows/WindowsAccessibilityTextRange.cpp src/platform/windows/WindowsAccessibilityTree.cpp src/platform/windows/WindowsBattery.cpp src/platform/windows/WindowsDesktop.cpp src/platform/windows/WindowsFonts.cpp src/platform/windows/WindowsFontText.cpp src/platform/windows/WindowsLanguages.cpp src/platform/windows/WindowsLinks.cpp src/platform/windows/WindowsMain.cpp src/platform/windows/WindowsMemory.cpp src/platform/windows/WindowsMessages.cpp src/platform/windows/WindowsNetwork.cpp src/platform/windows/WindowsPowerSaving.cpp src/platform/windows/WindowsServices.cpp src/platform/windows/WindowsSettings.cpp src/platform/windows/WindowsSystem.cpp src/platform/windows/WindowsTheme.cpp src/platform/windows/WindowsTimeZone.cpp src/platform/windows/WindowsPackageStream.cpp src/platform/windows/WindowsVideoDecoder.cpp)
elseif(ANDROID)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/android/AndroidAccessibilityTree.cpp src/platform/android/AndroidActivity.cpp src/platform/android/AndroidAssetPackage.cpp src/platform/android/AndroidAssetReader.cpp src/platform/android/AndroidBackgroundAudio.cpp src/platform/android/AndroidBackgroundTime.cpp src/platform/android/AndroidBridge.cpp src/platform/android/AndroidClipboard.cpp src/platform/android/AndroidContext.cpp src/platform/android/AndroidDisplays.cpp src/platform/android/AndroidEglContext.cpp src/platform/android/AndroidFonts.cpp src/platform/android/AndroidGamepads.cpp src/platform/android/AndroidGraphics.cpp src/platform/android/AndroidInputEvents.cpp src/platform/android/AndroidJni.cpp src/platform/android/AndroidJniExports.cpp src/platform/android/AndroidKeys.cpp src/platform/android/AndroidMessageQueue.cpp src/platform/android/AndroidMouseWheel.cpp src/platform/android/AndroidNetwork.cpp src/platform/android/AndroidOutputs.cpp src/platform/android/AndroidPluginDisplays.cpp src/platform/android/AndroidPlugins.cpp src/platform/android/AndroidPointer.cpp src/platform/android/AndroidRuntime.cpp src/platform/android/AndroidScreens.cpp src/platform/android/AndroidServices.cpp src/platform/android/AndroidStreams.cpp src/platform/android/AndroidSystem.cpp src/platform/android/AndroidTextInput.cpp src/platform/android/AndroidTurnScreen.cpp src/platform/android/AndroidVideoDecoder.cpp src/platform/android/AndroidWindow.cpp src/platform/android/AndroidWindowService.cpp)
  # The video decoder references the functions of Android 9 that it needs weakly, so the runtime links `mediandk` and runs on older versions, which decode no video.
  set_source_files_properties(src/platform/android/AndroidVideoDecoder.cpp PROPERTIES COMPILE_DEFINITIONS "__ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__")
elseif(EMSCRIPTEN)
  # The web runs on the page through the platform layer of SDL, or in a dedicated worker through the worker layer, which `platform::WebMain` picks as the page asks.
  list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/web/BrowserPeerConnections.cpp src/platform/web/BrowserWebSockets.cpp src/platform/web/BrowserWebTransports.cpp src/platform/web/WebAccessibilitySettings.cpp src/platform/web/WebBattery.cpp src/platform/web/WebBridge.cpp src/platform/web/WebDisplays.cpp src/platform/web/WebEditor.cpp src/platform/web/WebExports.cpp src/platform/web/WebGlContextLoss.cpp src/platform/web/WebLanguages.cpp src/platform/web/WebMain.cpp src/platform/web/WebNetwork.cpp src/platform/web/WebOutputs.cpp src/platform/web/WebPage.cpp src/platform/web/WebServices.cpp src/platform/web/WebStoreFiles.cpp src/platform/web/WebStreams.cpp src/platform/web/WebSystemObserver.cpp src/platform/web/WebTextInput.cpp src/platform/web/WebTheme.cpp src/platform/web/WebTimeZone.cpp src/platform/web/WebVideoDecoder.cpp src/platform/worker/GlContext.cpp src/platform/worker/Runtime.cpp src/platform/worker/Window.cpp src/platform/worker/WindowService.cpp)
else()
  list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/linux/LinuxAccessibility.cpp src/platform/linux/LinuxAccessibilitySettings.cpp src/platform/linux/LinuxBattery.cpp src/platform/linux/X11Desktop.cpp src/platform/linux/LinuxFonts.cpp src/platform/linux/LinuxGlib.cpp src/platform/linux/LinuxLanguages.cpp src/platform/linux/LinuxLinks.cpp src/platform/linux/LinuxMain.cpp src/platform/linux/LinuxMemory.cpp src/platform/linux/LinuxNetwork.cpp src/platform/linux/LinuxPowerSaving.cpp src/platform/linux/LinuxServices.cpp src/platform/linux/LinuxSessionBus.cpp src/platform/linux/LinuxSignal.cpp src/platform/linux/LinuxSystem.cpp src/platform/linux/LinuxTheme.cpp src/platform/linux/LinuxTimeZone.cpp src/platform/linux/LinuxToldElements.cpp)
endif()

# Every platform but Android runs apps through the platform layer of SDL, which the web replaces with the worker layer in a dedicated worker. The application delegate of macOS is the runtime's own, so SDL leaves the menus, the quit requests and the events of plugins to it, the scene delegate of UIKit derives from the one of SDL, which runs the app in its scene, and the view controller of the window answers UIKit with the status bar of the app.
if(NOT ANDROID AND NOT HAYLEN_PORT_PLATFORM)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/sdl/Events.cpp src/platform/sdl/FullscreenRequest.cpp src/platform/sdl/GlContext.cpp src/platform/sdl/Hints.cpp src/platform/sdl/Keys.cpp src/platform/sdl/OutputPlacement.cpp src/platform/sdl/OutputWindows.cpp src/platform/sdl/PostedEvents.cpp src/platform/sdl/Runtime.cpp src/platform/sdl/Window.cpp src/platform/sdl/WindowService.cpp)
  # Windows and Linux type through the text events of SDL, while the other platforms edit text in a native field of their own.
  if(HAYLEN_PLATFORM MATCHES "^(windows|linux)$")
    list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/sdl/TextInput.cpp)
  endif()
  # Linux picks the desktop of X11 or of Wayland as SDL chose the window system, reads the displays of a Wayland session through SDL and paces the frames of its window by the frame callbacks of its surface, through the library of Wayland that SDL loads.
  if(HAYLEN_PLATFORM STREQUAL "linux")
    list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/sdl/linux/LinuxDesktop.cpp src/platform/sdl/linux/LinuxDisplays.cpp src/platform/sdl/linux/WaylandDesktop.cpp src/platform/sdl/linux/WaylandDisplays.cpp src/platform/sdl/linux/WaylandFramePacer.cpp)
  endif()
  # UIKit apps read their controllers through `platform::AppleGamepads`, and the other platforms through the gamepads of SDL.
  if(NOT HAYLEN_PLATFORM MATCHES "^(ios|tvos)$")
    list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/sdl/Gamepads.cpp)
  endif()
  # The desktops and Apple platforms keep the clipboard of SDL, while a page keeps the clipboard of the browser.
  if(NOT EMSCRIPTEN)
    list(APPEND HAYLEN_RUNTIME_SOURCES src/platform/sdl/Clipboard.cpp)
  endif()
  if(APPLE)
    set(HAYLEN_SDL_APPLE_SOURCES src/platform/sdl/apple/AppleApplication.mm src/platform/sdl/apple/AppleControllerInput.mm src/platform/sdl/apple/AppleFramePacer.mm src/platform/sdl/apple/HaylenAppDelegate.mm src/platform/sdl/apple/HaylenFramePacer.mm src/platform/sdl/apple/HaylenRootViewController.mm src/platform/sdl/apple/HaylenSceneDelegate.mm)
    list(APPEND HAYLEN_RUNTIME_SOURCES ${HAYLEN_SDL_APPLE_SOURCES})
    set_source_files_properties(${HAYLEN_SDL_APPLE_SOURCES} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  endif()
endif()

add_library(haylen-runtime OBJECT ${HAYLEN_RUNTIME_SOURCES})
add_library(haylen::runtime ALIAS haylen-runtime)
target_include_directories(haylen-runtime PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(haylen-runtime PUBLIC haylen-platform haylen-gpu)
if(HAYLEN_PORT_PLATFORM)
  target_link_libraries(haylen-runtime PRIVATE ${HAYLEN_PORT_RUNTIME_LIBRARIES})
elseif(NOT ANDROID)
  target_link_libraries(haylen-runtime PRIVATE SDL3::SDL3-static)
endif()
# The web host gives the mixer the audio output of the page, a backend of miniaudio.
if(EMSCRIPTEN)
  target_link_libraries(haylen-runtime PRIVATE haylen-miniaudio)
endif()
# The Android host is GameActivity, whose static library holds the native side of the activity, its context of OpenGL ES comes from EGL, and its video decoder resamples the sound of codecs whose rate differs from their track with miniaudio.
if(ANDROID)
  target_link_libraries(haylen-runtime PRIVATE haylen-game-activity haylen-miniaudio EGL android log)
endif()
haylen_enable_warnings(haylen-runtime)
if(NOT HAYLEN_PORT_PLATFORM)
  haylen_link_runtime_platform(haylen-runtime PUBLIC)
endif()

add_subdirectory(lua)

# A port installs the SDK of its platform only when its `haylen_port` says that it builds one.
if(HAYLEN_BUILD_SDK AND HAYLEN_PORT_PLATFORM AND NOT HAYLEN_PORT_SDK)
  message(FATAL_ERROR "The port of \"${HAYLEN_PORT_DIR}\" builds no SDK, since its \"haylen_port\" does not pass \"SDK ON\", so \"HAYLEN_BUILD_SDK\" stays off.")
elseif(HAYLEN_BUILD_SDK)
  include(haylen-install)
endif()

# The headless runtime plays apps through the player on a device without a screen, whose window draws through the null GPU device, which checks every call of the engine against the contract of the device and draws nothing, and the GPU tests of the platforms that build them alone run the engine on it with a real device.
if(HAYLEN_DESKTOP OR (HAYLEN_GPU_TESTS_ALONE AND HAYLEN_BUILD_TESTS))
  add_library(haylen-headless-runtime OBJECT
    src/platform/headless/HeadlessDevice.cpp
    src/platform/headless/HeadlessWindowService.cpp
  )
  add_library(haylen::headless ALIAS haylen-headless-runtime)
  target_include_directories(haylen-headless-runtime PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-headless-runtime PUBLIC haylen-platform)
  haylen_enable_warnings(haylen-headless-runtime)
endif()

# The player runs any package: a folder or zip from the command line on desktop, or what the page loads through Module.haylen on the web. Every Android app links its own library, `haylen-app`, through `haylen_add_app`.
if(HAYLEN_BUILD_PLAYER AND (HAYLEN_DESKTOP OR EMSCRIPTEN OR HAYLEN_PORT_PLATFORM))
  # The players of the SDK link no plugin and no native library of an app and load the libraries of the plugins that "--plugins" names.
  add_executable(haylen src/core/AppPlugins.cpp src/platform/native/AppNativeLibraries.cpp)
  target_link_libraries(haylen PRIVATE haylen::runtime haylen::player)
  # The desktop player sits in `bin` next to the headless player, as in the SDK, so both find the shader packages of 3D in `share` next to it, while the web player keeps its page and its files in a folder of their own. The generator expression keeps multi-config generators such as Xcode and Visual Studio from adding a folder per configuration.
  if(EMSCRIPTEN)
    set_target_properties(haylen PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/haylen/$<0:>")
  else()
    set_target_properties(haylen PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  endif()
  # The runtime of a port holds the entry point of its platform, while the Apple player starts from a main function of its own.
  if(APPLE AND NOT HAYLEN_PORT_PLATFORM)
    target_sources(haylen PRIVATE src/platform/apple/AppleProgram.cpp)
  elseif(WIN32 AND NOT HAYLEN_PORT_PLATFORM)
    set_target_properties(haylen PROPERTIES WIN32_EXECUTABLE ON)
    target_sources(haylen PRIVATE platform/windows/haylen.manifest src/gpu/windows/GpuPreferenceExports.cpp)
  elseif(EMSCRIPTEN)
    haylen_setup_web_page(haylen "")
  elseif(NOT HAYLEN_PORT_PLATFORM)
    # Linux apps keep their native libraries in lib next to the player, where the libraries also find the ones they depend on.
    set_target_properties(haylen PROPERTIES BUILD_RPATH "$ORIGIN;$ORIGIN/lib")
    target_link_options(haylen PRIVATE "LINKER:--enable-new-dtags")
  endif()
endif()

# The tree of every Android ABI writes the system libraries that the engine needs, which the engine port of the tooling copies into the SDK and checks the library of each app against.
if(ANDROID)
  set(libraries_json "[]")
  foreach(library IN LISTS HAYLEN_ANDROID_LIBRARIES)
    string(JSON length LENGTH "${libraries_json}")
    string(JSON libraries_json SET "${libraries_json}" ${length} "\"${library}\"")
  endforeach()
  file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/haylen-android.json" CONTENT "{\"libraries\": ${libraries_json}}\n" @ONLY)
endif()

# The headless player runs a package without a window, GPU or audio device on the headless platform that the engine tests play on, with the application that `core::Application::create` of the program makes, which suits automatic runs of apps in continuous integration. The `haylen-headless` program runs any package with the app of the Lua player, such as the test project, and a C++ app that adds the engine from its sources links the headless player next to its own sources. The player is a static library with the headless platform, whose `main` the link of a program takes from it, as the program defines none of its own.
if(HAYLEN_DESKTOP)
  add_library(haylen-headless-player STATIC src/platform/headless/HeadlessMain.cpp src/platform/headless/HeadlessPlayer.cpp)
  add_library(haylen::headless-player ALIAS haylen-headless-player)
  target_include_directories(haylen-headless-player PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-headless-player PUBLIC haylen::headless)
  haylen_enable_warnings(haylen-headless-player)
endif()
if(HAYLEN_BUILD_PLAYER AND HAYLEN_DESKTOP)
  add_executable(haylen-headless src/core/AppPlugins.cpp src/platform/native/AppNativeLibraries.cpp)
  target_link_libraries(haylen-headless PRIVATE haylen::headless-player haylen::player)
  set_target_properties(haylen-headless PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-headless)
endif()

# Each slice of the Apple SDK merges the engine, its dependencies and the runtime into the library of `Haylen.xcframework`, and the Lua layer with the Lua player into the library of `HaylenLua.xcframework`.
if(HAYLEN_BUILD_FRAMEWORK)
  include(haylen-framework)
endif()

# The sprite benchmark runs on the real GPU of the desktop, so it is an app like any other.
if(HAYLEN_BUILD_BENCHMARKS AND HAYLEN_DESKTOP)
  haylen_add_app(haylen-sprite-benchmark CPP
    SOURCES bench/SpriteBenchmark.cpp
    CONTENT "${CMAKE_CURRENT_LIST_DIR}/bench/sprite-benchmark"
  )

  # The benchmarks that run an engine play their app through the player of a process of their own on the headless device, as the headless player does.
  add_library(haylen-benchmark-app STATIC bench/support/BenchmarkApp.cpp)
  target_include_directories(haylen-benchmark-app PUBLIC "${CMAKE_CURRENT_LIST_DIR}/bench" "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-benchmark-app PUBLIC haylen::engine haylen-platform)
  haylen_enable_warnings(haylen-benchmark-app)

  # The benchmarks of the renderer take `--graphics-api` to draw their frames offscreen through a device of the build instead of the null GPU device of the headless platform, with the offscreen contexts of OpenGL that the GPU tests draw through.
  add_library(haylen-benchmark-gpu STATIC
    bench/support/BenchmarkGpu.cpp
    bench/support/OffscreenSwapchain.cpp
    tests/gpu/support/OffscreenSurface.cpp
    ${HAYLEN_GPU_OFFSCREEN_SOURCES}
  )
  target_include_directories(haylen-benchmark-gpu PUBLIC "${CMAKE_CURRENT_LIST_DIR}/bench" "${CMAKE_CURRENT_LIST_DIR}/src" "${CMAKE_CURRENT_LIST_DIR}/tests")
  target_link_libraries(haylen-benchmark-gpu PUBLIC haylen::engine haylen::gpu ${HAYLEN_GPU_OFFSCREEN_LIBRARIES})
  haylen_enable_warnings(haylen-benchmark-gpu)

  # The procedural benchmark times the heavy generation, geometry and destruction algorithms on the CPU, so it is a plain executable on the headless platform.
  add_executable(haylen-procedural-benchmark bench/ProceduralBenchmark.cpp)
  target_link_libraries(haylen-procedural-benchmark PRIVATE haylen::headless)
  set_target_properties(haylen-procedural-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-procedural-benchmark)

  # The model benchmark times each step of reading a large glTF file on the CPU, with the pass of the rules of its data on its own.
  add_executable(haylen-model-benchmark bench/ModelBenchmark.cpp)
  target_link_libraries(haylen-model-benchmark PRIVATE haylen::engine)
  set_target_properties(haylen-model-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-model-benchmark)

  # The 3D animation benchmark times clips, poses, crowds of characters and skinning on the CPU.
  add_executable(haylen-animation3d-benchmark bench/Animation3DBenchmark.cpp)
  target_link_libraries(haylen-animation3d-benchmark PRIVATE haylen::engine)
  set_target_properties(haylen-animation3d-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-animation3d-benchmark)

  # The terrain benchmark times the chunks of a large terrain, the meshes of its chunks, brushes, queries, rays and scattering on the CPU.
  add_executable(haylen-terrain-benchmark bench/TerrainBenchmark.cpp)
  target_link_libraries(haylen-terrain-benchmark PRIVATE haylen::engine)
  set_target_properties(haylen-terrain-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-terrain-benchmark)

  # The text benchmark times documents, undo history, highlighting, search and the line heights of views on the CPU.
  add_executable(haylen-text-benchmark bench/TextBenchmark.cpp)
  target_link_libraries(haylen-text-benchmark PRIVATE haylen::engine)
  set_target_properties(haylen-text-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-text-benchmark)

  # The network benchmark times the steps of sessions of players on the local network and counts their allocations, and times how long Lua takes to decode the state of a match on the headless platform.
  add_executable(haylen-net-benchmark bench/NetBenchmark.cpp)
  target_include_directories(haylen-net-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-net-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app)
  set_target_properties(haylen-net-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-net-benchmark)

  # The algorithm benchmark times path finding, crowds, spatial queries, ray casts and batch math on the CPU, so it is a plain executable too. The physics world links the debug drawing of the renderer, whose GPU calls the null GPU device of the headless platform satisfies.
  add_executable(haylen-algorithm-benchmark bench/AlgorithmBenchmark.cpp)
  target_link_libraries(haylen-algorithm-benchmark PRIVATE haylen::engine haylen::headless)
  set_target_properties(haylen-algorithm-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-algorithm-benchmark)

  # The physics benchmark times the steps, fluids, queries, transform sync, debug drawing and Lua events of physics worlds on the CPU, inside an engine on the headless platform.
  add_executable(haylen-physics-benchmark bench/PhysicsBenchmark.cpp)
  target_include_directories(haylen-physics-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-physics-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)
  set_target_properties(haylen-physics-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-physics-benchmark)

  # The UI benchmark flings collections of a hundred thousand items on the headless platform, which times what the frame thread spends on long lists and counts their binds and cells.
  add_executable(haylen-ui-benchmark bench/UiBenchmark.cpp)
  target_include_directories(haylen-ui-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-ui-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)
  set_target_properties(haylen-ui-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-ui-benchmark)

  # The render benchmark times whole frames of sprites, shapes, text, rich text and interface components on the headless platform, with the draw calls, uploads and allocations of each frame.
  add_executable(haylen-render-benchmark bench/RenderBenchmark.cpp)
  target_include_directories(haylen-render-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-render-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)
  set_target_properties(haylen-render-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-render-benchmark)

  # The particle benchmark times the simulation and the drawing of emitters on the CPU, inside an engine on the headless platform.
  add_executable(haylen-particle-benchmark bench/ParticleBenchmark.cpp)
  target_include_directories(haylen-particle-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-particle-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)
  set_target_properties(haylen-particle-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-particle-benchmark)

  # The node benchmark times the update and the draw of large node trees on the CPU, inside an engine on the headless platform.
  add_executable(haylen-node-benchmark bench/NodeBenchmark.cpp)
  target_include_directories(haylen-node-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-node-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)
  set_target_properties(haylen-node-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-node-benchmark)

  # The animation benchmark times animated batches and crowds animated from Lua on the CPU, inside an engine on the headless platform.
  add_executable(haylen-animation-benchmark bench/AnimationBenchmark.cpp)
  target_include_directories(haylen-animation-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-animation-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)
  set_target_properties(haylen-animation-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-animation-benchmark)

  # The Lua benchmark runs the sprite package in bench/lua-benchmark on the headless platform, which times what Lua costs to update and draw many sprites through tables and through float buffers.
  add_executable(haylen-lua-benchmark bench/LuaBenchmark.cpp)
  target_include_directories(haylen-lua-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-lua-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app)
  set_target_properties(haylen-lua-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-lua-benchmark)

  # The core benchmark times the frame loop, events, owners, timers, tweens, jobs and asset loading on the headless platform.
  add_executable(haylen-core-benchmark bench/CoreBenchmark.cpp)
  target_include_directories(haylen-core-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-core-benchmark PRIVATE haylen::lua haylen::headless haylen-benchmark-app)
  set_target_properties(haylen-core-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-core-benchmark)

  # The content benchmark times building, opening and reading a protected release, catalog lookups, the planning of update ranges and the local store, with the largest allocation of each.
  add_executable(haylen-content-benchmark bench/ContentBenchmark.cpp)
  target_include_directories(haylen-content-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src" "${CMAKE_CURRENT_LIST_DIR}/lua/src")
  target_link_libraries(haylen-content-benchmark PRIVATE haylen-content-writer haylen::lua haylen::headless)
  set_target_properties(haylen-content-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-content-benchmark)
endif()

if((HAYLEN_BUILD_TOOLS OR HAYLEN_BUILD_TESTS) AND HAYLEN_DESKTOP)
  add_subdirectory(tools/content)
endif()

if(HAYLEN_BUILD_TESTS AND HAYLEN_DESKTOP)
  enable_testing()
  add_subdirectory(tests)
  add_subdirectory(lua/tests)
elseif(HAYLEN_BUILD_TESTS AND HAYLEN_GPU_TESTS_ALONE)
  include("${CMAKE_CURRENT_LIST_DIR}/tests/gpu/gpu-tests.cmake")
  # The instrumented tests of the Android library `haylen` load the runtime with the Lua player from a library of their own, whose native methods and tree of accessibility they reach as the library of an app holds them.
  if(ANDROID)
    add_library(haylen-android-tests SHARED src/core/AppPlugins.cpp src/platform/native/AppNativeLibraries.cpp)
    target_link_libraries(haylen-android-tests PRIVATE haylen::runtime haylen::player)
    haylen_enable_warnings(haylen-android-tests)
  endif()
endif()
