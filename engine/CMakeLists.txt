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
option(HAYLEN_BUILD_TOOLS "Build the content tool haylen-content, which builds and publishes the protected releases of apps, and the model tool haylen-model, which prepares their models and textures, on desktop hosts." ${PROJECT_IS_TOP_LEVEL})
option(HAYLEN_BUILD_SDK "Merge the engine into the SDK that cmake --install --component haylen-sdk installs for find_package(haylen)." OFF)
option(HAYLEN_SDK_SHADERS "Build the shader packages of 3D with the SDK and install them with it." ON)
option(HAYLEN_BUILD_FRAMEWORK "Merge the SDK into the static libraries of one slice of Haylen.xcframework and HaylenLua.xcframework. Apple platforms only." OFF)
option(HAYLEN_ENABLE_COVERAGE "Instrument the engine and its tests for code coverage." OFF)
option(HAYLEN_BUILD_FUZZERS "Build the fuzzer of the content formats with the tests, which needs a Clang that links libFuzzer." OFF)
set(HAYLEN_SANITIZERS "OFF" CACHE STRING "Sanitizers of builds for this machine without MSVC, a desktop or a port that builds with the compiler of this machine: OFF, ADDRESS for AddressSanitizer and UndefinedBehaviorSanitizer, or THREAD for ThreadSanitizer.")
set_property(CACHE HAYLEN_SANITIZERS PROPERTY STRINGS OFF ADDRESS THREAD)
set(HAYLEN_CPP_TEMPLATE "" CACHE FILEPATH "The source of a starter C++ app, which the tests build as the program haylen-cpp-template of the headless player with the settings of the engine, or empty for none.")
set(HAYLEN_CPP_TEMPLATE_3D "" CACHE FILEPATH "The source of a starter C++ app that draws in 3D, which the tests build as the program haylen-cpp-template-3d the same way, or empty for none.")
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
include(haylen-licenses)
include(haylen-port)
include(haylen-platform)
include(haylen-metal)
include(haylen-gpu)
include(haylen-release)
include(haylen-warnings)
include(haylen-library-size)
include(haylen-link-jobs)
include(haylen-coverage)
include(haylen-shaders)
include(haylen-app)
include(haylen-dependencies)

include(haylen-embed)
include(haylen-plugins)

set(HAYLEN_ENGINE_SOURCES
  src/2d/animation/Animation2DPlugin.cpp
  src/2d/animation/Animator2D.cpp
  src/2d/animation/AnimatorComponent2D.cpp
  src/2d/animation/Animators2DService.cpp
  src/2d/animation/AtlasBuilder2D.cpp
  src/2d/animation/BatchAnimator2D.cpp
  src/2d/animation/BoneMask2D.cpp
  src/2d/animation/Chain2D.cpp
  src/2d/animation/Clip2D.cpp
  src/2d/animation/ClipPlayer2D.cpp
  src/2d/animation/ContractModifierPose2D.cpp
  src/2d/animation/ContractSkeleton2D.cpp
  src/2d/animation/ContractSkeletonModifier2D.cpp
  src/2d/animation/ModifierPose2D.cpp
  src/2d/animation/ModifierStack2D.cpp
  src/2d/animation/Pose2D.cpp
  src/2d/animation/Skeleton2D.cpp
  src/2d/animation/SkeletonModifier2D.cpp
  src/2d/animation/SkeletonModifiers2D.cpp
  src/2d/animation/Skeletons2DService.cpp
  src/2d/animation/SpriteAnimation2D.cpp
  src/2d/animation/SpriteAnimator2D.cpp
  src/2d/animation/SpriteAtlas2D.cpp
  src/2d/animation/SpriteAtlases2DService.cpp
  src/2d/graphics/AnimatedBatch2D.cpp
  src/2d/graphics/AnimatedBatches2DService.cpp
  src/2d/graphics/AtlasRegion2D.cpp
  src/2d/graphics/Box2D.cpp
  src/2d/graphics/BlurMap2D.cpp
  src/2d/graphics/BlurKernel2D.cpp
  src/2d/graphics/BlurPyramid2D.cpp
  src/2d/graphics/Filter2D.cpp
  src/2d/graphics/BoxInstance2D.cpp
  src/2d/graphics/Camera2D.cpp
  src/2d/graphics/CameraRig2D.cpp
  src/2d/graphics/Canvases2DService.cpp
  src/2d/graphics/ComponentDrawings2D.cpp
  src/2d/graphics/ContractOrder2D.cpp
  src/2d/graphics/ContractLights2D.cpp
  src/2d/graphics/DebugDraw2D.cpp
  src/2d/graphics/DistanceField2D.cpp
  src/2d/graphics/DrawItem2D.cpp
  src/2d/graphics/DrawList2D.cpp
  src/2d/graphics/DrawLists2DService.cpp
  src/2d/graphics/Drawables2DService.cpp
  src/2d/graphics/DrawingPool2D.cpp
  src/2d/graphics/PlacedList2D.cpp
  src/2d/graphics/DrawablePool2D.cpp
  src/2d/graphics/FrameComponent2D.cpp
  src/2d/graphics/FrameSubmitter2D.cpp
  src/2d/graphics/GpuInstance2D.cpp
  src/2d/graphics/GradientRamps2D.cpp
  src/2d/graphics/Graphics2DPlugin.cpp
  src/2d/graphics/GroupAtlas2D.cpp
  src/2d/graphics/LightBuffer2D.cpp
  src/2d/graphics/LightComponent2D.cpp
  src/2d/graphics/Lighting2DService.cpp
  src/2d/graphics/LightInstance2D.cpp
  src/2d/graphics/Material2D.cpp
  src/2d/graphics/MaterialResource2D.cpp
  src/2d/graphics/Mesh2D.cpp
  src/2d/graphics/MeshBuffer2D.cpp
  src/2d/graphics/NineSlice2D.cpp
  src/2d/graphics/NodeDrawer2D.cpp
  src/2d/graphics/NodeLights2D.cpp
  src/2d/graphics/NodePointers2D.cpp
  src/2d/graphics/OccluderComponent2D.cpp
  src/2d/graphics/Parallax2D.cpp
  src/2d/graphics/PixelCanvas2D.cpp
  src/2d/graphics/MeshFringe2D.cpp
  src/2d/graphics/Path2D.cpp
  src/2d/graphics/PathBounds2D.cpp
  src/2d/graphics/Paths2DService.cpp
  src/2d/graphics/OutlineFront2D.cpp
  src/2d/graphics/PathTessellation2D.cpp
  src/2d/graphics/Pointer2D.cpp
  src/2d/graphics/PointerComponent2D.cpp
  src/2d/graphics/PointerTarget2D.cpp
  src/2d/graphics/PolygonMesh2D.cpp
  src/2d/graphics/PolygonPainter2D.cpp
  src/2d/graphics/PolygonShape2D.cpp
  src/2d/graphics/Materials2DService.cpp
  src/2d/graphics/PolygonShapes2DService.cpp
  src/2d/graphics/PolygonTessellation2D.cpp
  src/2d/graphics/Renderer2D.cpp
  src/2d/graphics/RendererState2D.cpp
  src/2d/graphics/SceneTransition2D.cpp
  src/2d/graphics/ScreenCanvas2D.cpp
  src/2d/graphics/SkeletonComponent2D.cpp
  src/2d/graphics/SkeletonRenderer2D.cpp
  src/2d/graphics/SpriteAnimators2DService.cpp
  src/2d/graphics/SpriteBatch2D.cpp
  src/2d/graphics/SpriteBuffer2D.cpp
  src/2d/graphics/SpriteComponent2D.cpp
  src/2d/graphics/SpriteEffect2D.cpp
  src/2d/graphics/SpriteLayout2D.cpp
  src/2d/graphics/StaticBatchResource2D.cpp
  src/2d/graphics/StaticSpriteBatch2D.cpp
  src/2d/graphics/StrokeBuilder2D.cpp
  src/2d/graphics/TextComponent2D.cpp
  src/2d/graphics/TextPainter2D.cpp
  src/2d/graphics/TextPath2D.cpp
  src/2d/graphics/TileLayer2D.cpp
  src/2d/graphics/TileMapRenderer2D.cpp
  src/2d/graphics/TileMaps2DService.cpp
  src/2d/graphics/VectorAtlas2D.cpp
  src/2d/lighting/LightFlicker2D.cpp
  src/2d/lighting/Light2D.cpp
  src/2d/lighting/Occluder2D.cpp
  src/2d/lighting/ShadowMap2D.cpp
  src/2d/nodes/ListenerComponent2D.cpp
  src/2d/nodes/Node2D.cpp
  src/2d/nodes/NodeKeys2D.cpp
  src/2d/nodes/NodeObjects2D.cpp
  src/2d/nodes/NodeTree2D.cpp
  src/2d/nodes/NodePlacement2D.cpp
  src/2d/procedural/Autotile2D.cpp
  src/2d/procedural/CellularAutomaton2D.cpp
  src/2d/procedural/DrunkardWalk2D.cpp
  src/2d/procedural/Dungeon2D.cpp
  src/2d/procedural/Generators2DService.cpp
  src/2d/procedural/Maze2D.cpp
  src/2d/procedural/Placement2D.cpp
  src/2d/procedural/Procedural2DPlugin.cpp
  src/2d/procedural/Region2D.cpp
  src/2d/procedural/Scatter2D.cpp
  src/2d/procedural/WaveFunctionCollapse2D.cpp
  src/2d/spatial/AabbTree2D.cpp
  src/2d/spatial/Bresenham2D.cpp
  src/2d/spatial/CellGrid2D.cpp
  src/2d/spatial/ConnectedComponents2D.cpp
  src/2d/spatial/FloodFill2D.cpp
  src/2d/spatial/GridRay2D.cpp
  src/2d/spatial/HashGrid2D.cpp
  src/2d/spatial/Indexes2DService.cpp
  src/2d/spatial/KdTree2D.cpp
  src/2d/spatial/OverlapWorld2D.cpp
  src/2d/spatial/QuadTree2D.cpp
  src/2d/spatial/Spatial2DPlugin.cpp
  src/2d/spatial/UnionFind2D.cpp
  src/2d/spatial/VisibilityPolygon2D.cpp
  src/2d/tiled/AutoMapper2D.cpp
  src/2d/tiled/Layer2D.cpp
  src/2d/tiled/Map2D.cpp
  src/2d/tiled/MapParser2D.cpp
  src/2d/tiled/MapQuery2D.cpp
  src/2d/tiled/MapWriter2D.cpp
  src/2d/tiled/Maps2DService.cpp
  src/2d/tiled/ObjectFactories2D.cpp
  src/2d/tiled/Properties2D.cpp
  src/2d/tiled/PropertyTypes2D.cpp
  src/2d/tiled/Tiled2DPlugin.cpp
  src/2d/tiled/Tileset2D.cpp
  src/2d/tiled/WangSet2D.cpp
  src/2d/tiled/TiledWorld2D.cpp
  src/3d/lighting/Environment3D.cpp
  src/3d/lighting/Fog3D.cpp
  src/3d/lighting/FogVolume3D.cpp
  src/3d/lighting/IesReader3D.cpp
  src/3d/lighting/Light3D.cpp
  src/3d/lighting/LightHarmonics3D.cpp
  src/3d/lighting/LightProbeGrid3D.cpp
  src/3d/lighting/LightProbes3D.cpp
  src/3d/lighting/LightProfile3D.cpp
  src/3d/lighting/ReflectionProbe3D.cpp
  src/3d/lighting/TimeOfDay3D.cpp
  src/3d/nodes/BehaviorCall3D.cpp
  src/3d/nodes/BehaviorCompiler3D.cpp
  src/3d/nodes/BehaviorEvents3D.cpp
  src/3d/nodes/BehaviorFlows3D.cpp
  src/3d/nodes/BehaviorGraph3D.cpp
  src/3d/nodes/BehaviorMath3D.cpp
  src/3d/nodes/BehaviorObjects3D.cpp
  src/3d/nodes/BehaviorOperation3D.cpp
  src/3d/nodes/BehaviorOperations3D.cpp
  src/3d/nodes/BehaviorPlayer3D.cpp
  src/3d/nodes/BehaviorPointer3D.cpp
  src/3d/nodes/BehaviorReference3D.cpp
  src/3d/nodes/BehaviorSetup3D.cpp
  src/3d/nodes/BehaviorValue3D.cpp
  src/3d/nodes/BehaviorVectors3D.cpp
  src/3d/nodes/FollowComponent3D.cpp
  src/3d/nodes/ListenerComponent3D.cpp
  src/3d/nodes/MarkerComponent3D.cpp
  src/3d/nodes/Node3D.cpp
  src/3d/nodes/NodeKeys3D.cpp
  src/3d/nodes/NodeObjects3D.cpp
  src/3d/nodes/NodePlacer3D.cpp
  src/3d/nodes/NodeTree3D.cpp
  src/3d/nodes/Origins3DService.cpp
  src/3d/nodes/Path3D.cpp
  src/3d/nodes/PathComponent3D.cpp
  src/3d/nodes/PathCurve3D.cpp
  src/3d/nodes/PathFollower3D.cpp
  src/3d/nodes/PathFollowerComponent3D.cpp
  src/3d/nodes/WorldCells3D.cpp
  src/3d/nodes/SoundComponent3D.cpp
  src/3d/spatial/AabbTree3D.cpp
  src/3d/spatial/Bvh3D.cpp
  src/3d/spatial/BvhNodes3D.cpp
  src/3d/spatial/HashGrid3D.cpp
  src/3d/spatial/Indexes3DService.cpp
  src/3d/spatial/KdTree3D.cpp
  src/3d/spatial/MeshBvh3D.cpp
  src/3d/spatial/Octree3D.cpp
  src/3d/spatial/Spatial3DPlugin.cpp
  src/ai/AiPlugin.cpp
  src/ai/BehaviorTree.cpp
  src/ai/BehaviorTreesService.cpp
  src/ai/InfluenceMap.cpp
  src/ai/InfluenceMapsService.cpp
  src/ai/Perception.cpp
  src/ai/PerceptionClock.cpp
  src/ai/PerceptionsService.cpp
  src/ai/PluginBehavior.cpp
  src/ai/ResponseCurve.cpp
  src/ai/StateMachine.cpp
  src/ai/StateMachinesService.cpp
  src/ai/UtilitySelector.cpp
  src/ai/UtilitySelectorsService.cpp
  src/animation/AnimationPlugin.cpp
  src/animation/BlendTree.cpp
  src/animation/ContractStateGraphTarget.cpp
  src/animation/ContractStateGraphs.cpp
  src/animation/ModifierKinds.cpp
  src/animation/Playhead.cpp
  src/animation/StateGraph.cpp
  src/animation/StateGraphPlayer.cpp
  src/animation/StateGraphPlayersService.cpp
  src/animation/StateGraphsService.cpp
  src/assets/AssetIds.cpp
  src/assets/AssetsService.cpp
  src/assets/ContractAsset.cpp
  src/assets/ContractConverter.cpp
  src/assets/ContractRequest.cpp
  src/assets/ContractType.cpp
  src/assets/GroupManifest.cpp
  src/assets/LoadError.cpp
  src/assets/LoadListeners.cpp
  src/assets/Manager.cpp
  src/assets/TypesService.cpp
  src/audio/Analyzer.cpp
  src/audio/Audio.cpp
  src/audio/AudioPlugin.cpp
  src/audio/BinauralPanner.cpp
  src/audio/Bitcrusher.cpp
  src/audio/BufferSource.cpp
  src/audio/BusTap.cpp
  src/audio/Capture.cpp
  src/audio/ChannelLayout.cpp
  src/audio/ChannelMap.cpp
  src/audio/ChannelMatrix.cpp
  src/audio/Chorus.cpp
  src/audio/Compressor.cpp
  src/audio/ContractDecoder.cpp
  src/audio/ContractEffect.cpp
  src/audio/ContractSoundStream.cpp
  src/audio/ContractSpatializer.cpp
  src/audio/Decoders.cpp
  src/audio/DecodersService.cpp
  src/audio/Delay.cpp
  src/audio/DelayLine.cpp
  src/audio/Device.cpp
  src/audio/Distortion.cpp
  src/audio/Effect.cpp
  src/audio/EarlyReflections.cpp
  src/audio/EffectChain.cpp
  src/audio/EffectFactory.cpp
  src/audio/EffectNode.cpp
  src/audio/EffectObject.cpp
  src/audio/EffectRules.cpp
  src/audio/EffectsService.cpp
  src/audio/Emitter.cpp
  src/audio/Fader.cpp
  src/audio/Fft.cpp
  src/audio/FilterEffect.cpp
  src/audio/Flanger.cpp
  src/audio/Freeverb.cpp
  src/audio/Gain.cpp
  src/audio/HostedOutput.cpp
  src/audio/HrtfFile.cpp
  src/audio/HrtfSet.cpp
  src/audio/LentEffect.cpp
  src/audio/LentSound.cpp
  src/audio/LiveSourceStream.cpp
  src/audio/LiveStream.cpp
  src/audio/SoundObject.cpp
  src/audio/SoundsService.cpp
  src/audio/LentSoundStream.cpp
  src/audio/LentTap.cpp
  src/audio/Limiter.cpp
  src/audio/Mixer.cpp
  src/audio/OutputThread.cpp
  src/audio/OutputWatch.cpp
  src/audio/MixerService.cpp
  src/audio/MixerState.cpp
  src/audio/MixerValues.cpp
  src/audio/OggPage.cpp
  src/audio/OggPageIndex.cpp
  src/audio/PanSpatializer.cpp
  src/audio/PitchShift.cpp
  src/audio/ReaderSource.cpp
  src/audio/SampleRules.cpp
  src/audio/SamplesStream.cpp
  src/audio/Resampler.cpp
  src/audio/Reverb.cpp
  src/audio/SendSplitter.cpp
  src/audio/Session.cpp
  src/audio/SessionService.cpp
  src/audio/Sound.cpp
  src/audio/SoundData.cpp
  src/audio/SoundGraphNode.cpp
  src/audio/SoundGraphRenderer.cpp
  src/audio/SoundGraphSource.cpp
  src/audio/SoundGraphState.cpp
  src/audio/SoundGraphStream.cpp
  src/audio/SpeakerPanner.cpp
  src/audio/SphericalHead.cpp
  src/audio/Spatialization.cpp
  src/audio/Spatializer.cpp
  src/audio/StreamSource.cpp
  src/audio/Tap.cpp
  src/audio/TapSet.cpp
  src/audio/VoiceLevel.cpp
  src/audio/VoiceResampler.cpp
  src/audio/Waveform.cpp
  src/audio/Waveshaper.cpp
  src/content/Bootstrap.cpp
  src/content/Compatibility.cpp
  src/content/CompositeKeyProvider.cpp
  src/content/ContentManager.cpp
  src/content/ContentPlugin.cpp
  src/content/ContentRestorer.cpp
  src/content/ContractKeyProvider.cpp
  src/content/ContractPackSource.cpp
  src/content/ContractStoreFiles.cpp
  src/content/ContractTransport.cpp
  src/content/crypto/Aead.cpp
  src/content/crypto/ContentKey.cpp
  src/content/crypto/Digest.cpp
  src/content/crypto/Hasher.cpp
  src/content/crypto/KeyExchange.cpp
  src/content/crypto/KeyRing.cpp
  src/content/crypto/SecureMemory.cpp
  src/content/crypto/SigningKey.cpp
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
  src/content/DownloadsService.cpp
  src/content/HpakPackage.cpp
  src/content/HttpTransport.cpp
  src/content/HttpTransportPlugin.cpp
  src/content/LocalStore.cpp
  src/content/LostChunks.cpp
  src/content/PackSourcesService.cpp
  src/content/ProcessKeyProviders.cpp
  src/content/ProcessStores.cpp
  src/content/PublicationLayout.cpp
  src/content/RangePlanner.cpp
  src/content/ReleasePackage.cpp
  src/content/ShardIndexFile.cpp
  src/content/ShardReader.cpp
  src/content/ShardSet.cpp
  src/content/StoreFiles.cpp
  src/content/StoresService.cpp
  src/content/UpdateScreen.cpp
  src/content/UpdateScreensService.cpp
  src/content/UpdateTexts.cpp
  src/content/Updater.cpp
  src/conversation/Conversation.cpp
  src/conversation/ConversationPlugin.cpp
  src/conversation/ConversationState.cpp
  src/conversation/ConversationsService.cpp
  src/conversation/Expression.cpp
  src/conversation/Extensions.cpp
  src/conversation/FunctionsService.cpp
  src/conversation/StepTypesService.cpp
  src/core/AppConfig.cpp
  src/core/AppIdentifier.cpp
  src/core/AppError.cpp
  src/core/BackgroundTasks.cpp
  src/core/Base64.cpp
  src/core/BuiltInName.cpp
  src/core/Application.cpp
  src/core/Applications.cpp
  src/core/ByteReader.cpp
  src/core/ByteWriter.cpp
  src/core/ConnectionHandles.cpp
  src/core/ConnectionScope.cpp
  src/core/ContractViews.cpp
  src/core/Crypto.cpp
  src/core/DateTime.cpp
  src/core/EasingRegistry.cpp
  src/core/Engine.cpp
  src/core/EngineHolds.cpp
  src/core/EnvironmentText.cpp
  src/core/ErrorScreen.cpp
  src/core/ErrorScreensService.cpp
  src/core/EventBus.cpp
  src/core/ExceptionText.cpp
  src/core/Failure.cpp
  src/core/FailureList.cpp
  src/core/ContractViews.cpp
  src/core/FloatBuffer.cpp
  src/core/FrameClock.cpp
  src/core/FrameQueue.cpp
  src/core/Frames.cpp
  src/core/FrameThread.cpp
  src/core/HeldCallback.cpp
  src/core/Hex.cpp
  src/core/InterpolatorRegistry.cpp
  src/core/JobSystem.cpp
  src/core/JsonBytes.cpp
  src/core/JsonColor.cpp
  src/core/JsonNumber.cpp
  src/core/JsonReader.cpp
  src/core/JsonValidator.cpp
  src/core/Kernel.cpp
  src/core/kernel/AppConfigService.cpp
  src/core/kernel/AppService.cpp
  src/core/kernel/ApplicationsService.cpp
  src/core/kernel/BackgroundTasksService.cpp
  src/core/kernel/ContractApplication.cpp
  src/core/kernel/EventsService.cpp
  src/core/kernel/FrameRunner.cpp
  src/core/kernel/FramesService.cpp
  src/core/kernel/JobsService.cpp
  src/core/kernel/LifetimesService.cpp
  src/core/kernel/LogService.cpp
  src/core/kernel/MemoryService.cpp
  src/core/kernel/PluginParametersService.cpp
  src/core/kernel/PluginScope.cpp
  src/core/kernel/PluginsService.cpp
  src/core/kernel/ProcessService.cpp
  src/core/kernel/ProfilerService.cpp
  src/core/kernel/ServiceRegistry.cpp
  src/core/kernel/StageHooksService.cpp
  src/core/kernel/StageRunner.cpp
  src/core/kernel/SnapshotStoresService.cpp
  src/core/kernel/SnapshotsService.cpp
  src/core/kernel/StartHoldsService.cpp
  src/core/kernel/TypesService.cpp
  src/core/Lifetime.cpp
  src/core/LifetimeSource.cpp
  src/core/LoadingView.cpp
  src/core/Log.cpp
  src/core/MessagePack.cpp
  src/core/MessagePackReader.cpp
  src/core/MessagePackTimestamp.cpp
  src/core/MessagePackWriter.cpp
  src/core/MotionRegistry.cpp
  src/core/Names.cpp
  src/core/Owners.cpp
  src/core/ParentMode.cpp
  src/core/Plugin.cpp
  src/core/PluginCalls.cpp
  src/core/PluginDefinition.cpp
  src/core/PluginEntries.cpp
  src/core/PluginSet.cpp
  src/core/PropertyTrack.cpp
  src/core/PropertyTween.cpp
  src/core/ReadyQueue.cpp
  src/core/Scene.cpp
  src/core/SceneLoad.cpp
  src/core/SceneManager.cpp
  src/core/ScheduledTask.cpp
  src/core/SerialQueue.cpp
  src/core/SimilarName.cpp
  src/core/Snapshots.cpp
  src/core/StartHolds.cpp
  src/core/TaskHandle.cpp
  src/core/TaskStore.cpp
  src/core/Timeline.cpp
  src/core/TimerScheduler.cpp
  src/core/Tween.cpp
  src/core/TweenManager.cpp
  src/core/TweenMotion.cpp
  src/core/TweenProperty.cpp
  src/core/TweenScheduler.cpp
  src/core/VariantHash.cpp
  src/core/VariantMath.cpp
  src/core/TypeDescriptor.cpp
  src/core/TypeRegistry.cpp
  src/core/Uuid.cpp
  src/core/Utf8.cpp
  src/core/VariantJson.cpp
  src/core/Xml.cpp
  src/debug/AudioDrawing.cpp
  src/debug/ByteText.cpp
  src/debug/Console.cpp
  src/debug/ConsoleCommandsService.cpp
  src/debug/ConsoleService.cpp
  src/debug/ContractInspectorRoot.cpp
  src/debug/ContractWindow.cpp
  src/debug/Counters.cpp
  src/debug/DebugPlugin.cpp
  src/debug/WindowFrame.cpp
  src/debug/WindowsService.cpp
  src/debug/DrawingsService.cpp
  src/debug/FrameInspector.cpp
  src/debug/GuiCommands.cpp
  src/debug/Inspector.cpp
  src/debug/InspectorRootsService.cpp
  src/debug/InspectorService.cpp
  src/debug/InspectorWindow.cpp
  src/debug/Monitor.cpp
  src/debug/MonitorsService.cpp
  src/debug/ObjectAccount.cpp
  src/debug/ObjectCounter.cpp
  src/debug/Picking.cpp
  src/debug/Profiler.cpp
  src/debug/PropertyInspector.cpp
  src/debug/RuntimeCommands.cpp
  src/debug/SelectionOverlay.cpp
  src/debug/SelectionSurface.cpp
  src/debug/Stats.cpp
  src/debug/StatsDisplay.cpp
  src/debug/StatisticsService.cpp
  src/debug/StatsWindow.cpp
  src/debug/TexturesWindow.cpp
  src/debug/TraceRecorder.cpp
  src/debug/TraceSpan.cpp
  src/debug/TypeInspector.cpp
  src/gpu/BufferRules.cpp
  src/gpu/ContractDeviceRequester.cpp
  src/gpu/ContractError.cpp
  src/gpu/ContractGlContext.cpp
  src/gpu/ContractSurface.cpp
  src/gpu/ContractWindowTransactions.cpp
  src/gpu/DescriptionReader.cpp
  src/gpu/DescriptionWriter.cpp
  src/gpu/DeviceOwner.cpp
  src/gpu/DeviceRequests.cpp
  src/gpu/DeviceRequestsService.cpp
  src/gpu/EmbeddedDevice.cpp
  src/gpu/ImageRules.cpp
  src/gpu/LentCalls.cpp
  src/gpu/LentDevice.cpp
  src/gpu/LentGlContext.cpp
  src/gpu/LentPreparation.cpp
  src/gpu/LentQueue.cpp
  src/gpu/LentReadback.cpp
  src/gpu/LentWindowTransactions.cpp
  src/gpu/PlatformFrames.cpp
  src/gpu/ProgramSlots.cpp
  src/gpu/SurfaceTurn.cpp
  src/graphics/Buffer.cpp
  src/graphics/BufferResource.cpp
  src/graphics/CaptureRequest.cpp
  src/graphics/ComputeProgram.cpp
  src/graphics/ComputePrograms.cpp
  src/graphics/QueuedWork.cpp
  src/graphics/ParticleKernels.cpp
  src/graphics/ColorLut.cpp
  src/graphics/ContentCopy.cpp
  src/graphics/ColorVision.cpp
  src/graphics/ContractFrameSource.cpp
  src/graphics/Device.cpp
  src/graphics/DeviceObjects.cpp
  src/graphics/DeviceState.cpp
  src/graphics/ContractImageDecoder.cpp
  src/graphics/ContractTextures.cpp
  src/graphics/ContractVectorFormat.cpp
  src/graphics/ContractVectorPicture.cpp
  src/graphics/CurrentDevice.cpp
  src/graphics/DeviceService.cpp
  src/graphics/EngineImageDecoder.cpp
  src/graphics/ExrWriter.cpp
  src/graphics/ExternalTexture.cpp
  src/graphics/ExternalTextures.cpp
  src/graphics/FrameComposer.cpp
  src/graphics/FrameTarget.cpp
  src/graphics/FrameSourcesService.cpp
  src/graphics/PictureTurn.cpp
  src/graphics/PipelineQueues.cpp
  src/graphics/PipelineWaits.cpp
  src/graphics/Gizmo.cpp
  src/graphics/GizmoDrag.cpp
  src/graphics/GizmoPointHandle.cpp
  src/graphics/GizmoView.cpp
  src/graphics/GpuAlgorithms.cpp
  src/graphics/GpuObject.cpp
  src/graphics/Gradient.cpp
  src/graphics/GraphicsPlugin.cpp
  src/graphics/HdrImage.cpp
  src/graphics/ImageClears.cpp
  src/graphics/ImageDecoders.cpp
  src/graphics/ImageDecodersService.cpp
  src/graphics/ImageComparison.cpp
  src/graphics/ImageFilters.cpp
  src/graphics/ImagePalette.cpp
  src/graphics/ImagePlaceholder.cpp
  src/graphics/Image.cpp
  src/graphics/ImageWriteQueue.cpp
  src/graphics/ImageOutline.cpp
  src/graphics/KtxLevels.cpp
  src/graphics/KtxTexture.cpp
  src/graphics/KtxWriter.cpp
  src/graphics/BasisTexture.cpp
  src/graphics/ComponentTextures.cpp
  src/graphics/NativeInteropService.cpp
  src/graphics/OutputTapsService.cpp
  src/graphics/PresenterService.cpp
  src/graphics/RadianceImageDecoder.cpp
  src/graphics/PixelMemory.cpp
  src/graphics/Readbacks.cpp
  src/graphics/ReadbacksService.cpp
  src/graphics/RenderGraph.cpp
  src/graphics/RenderTarget.cpp
  src/graphics/RenderTargetResource.cpp
  src/graphics/RenderTargetsService.cpp
  src/graphics/ResourceGraveyard.cpp
  src/graphics/SamplerCache.cpp
  src/graphics/ScreenCanvas.cpp
  src/graphics/Shader.cpp
  src/graphics/ShaderPackageError.cpp
  src/graphics/ShaderPackage.cpp
  src/graphics/ShaderPipeline.cpp
  src/graphics/ShaderResource.cpp
  src/graphics/ShaderValues.cpp
  src/graphics/StreamFrames.cpp
  src/graphics/StreamedTexture.cpp
  src/graphics/Streaming.cpp
  src/graphics/SvgDocument.cpp
  src/graphics/SvgFormat.cpp
  src/graphics/Texture.cpp
  src/graphics/TextureAssetOptions.cpp
  src/graphics/TextureImage.cpp
  src/graphics/TextureResource.cpp
  src/graphics/TextureCompressor.cpp
  src/graphics/TextureReads.cpp
  src/graphics/TextureSimulation.cpp
  src/graphics/TextureStream.cpp
  src/graphics/TextureWriter.cpp
  src/graphics/TextureUploads.cpp
  src/graphics/TexturesService.cpp
  src/graphics/VectorFormats.cpp
  src/graphics/VectorFormatsService.cpp
  src/graphics/VectorImage.cpp
  src/graphics/VectorImageResource.cpp
  src/graphics/Video.cpp
  src/graphics/VideoDecodersService.cpp
  src/graphics/VideosService.cpp
  src/graphics/VideoValues.cpp
  src/graphics/VideoPlugin.cpp
  src/graphics/TransformHandle.cpp
  src/graphics/Viewport.cpp
  src/input/ActionMap.cpp
  src/input/ActionMaps.cpp
  src/input/ActionMapsService.cpp
  src/input/ActionSources.cpp
  src/input/ActionSourcesService.cpp
  src/input/AppTextField.cpp
  src/input/EditingKeys.cpp
  src/input/FieldEditor.cpp
  src/input/ControlPath.cpp
  src/input/Filters.cpp
  src/input/GestureRecognizer.cpp
  src/input/GesturesPlugin.cpp
  src/input/GlyphSets.cpp
  src/input/Gamepads.cpp
  src/input/Input.cpp
  src/input/Playback.cpp
  src/input/PlaybacksService.cpp
  src/input/Recording.cpp
  src/input/RecordingsService.cpp
  src/input/SettingsService.cpp
  src/input/TouchResampler.cpp
  src/input/DevicesService.cpp
  src/input/VirtualGamepadsService.cpp
  src/input/FiltersService.cpp
  src/input/GamepadMappings.cpp
  src/input/GamepadMappingsService.cpp
  src/input/GamepadMotion.cpp
  src/input/GlyphSetsService.cpp
  src/input/InputPlugin.cpp
  src/input/PinchMotion.cpp
  src/input/PressCounter.cpp
  src/input/RecognizersService.cpp
  src/input/TriggersService.cpp
  src/input/Triggers.cpp
  src/input/UsersService.cpp
  src/input/PointerEmulation.cpp
  src/input/Recognizers.cpp
  src/input/Users.cpp
  src/input/VirtualInput.cpp
  src/io/Address.cpp
  src/io/CompositePackage.cpp
  src/io/ContractPackage.cpp
  src/io/ContractPackageReader.cpp
  src/io/DirectoryPackage.cpp
  src/io/FileReader.cpp
  src/io/FileSystemsService.cpp
  src/io/FilesService.cpp
  src/io/FolderBounds.cpp
  src/io/FolderPackage.cpp
  src/io/LentPackageReader.cpp
  src/io/MemoryPackage.cpp
  src/io/MemoryReader.cpp
  src/io/MountedPackage.cpp
  src/io/MountsService.cpp
  src/io/OverlayPackage.cpp
  src/io/Package.cpp
  src/io/PackageReader.cpp
  src/io/PartialReader.cpp
  src/io/PackageWatcher.cpp
  src/io/Path.cpp
  src/io/RecordingPackage.cpp
  src/io/ZipArchive.cpp
  src/io/ZipFile.cpp
  src/io/ZipPackage.cpp
  src/io/ZipReader.cpp
  src/localization/Calendar.cpp
  src/localization/Catalog.cpp
  src/localization/CatalogSourcesService.cpp
  src/localization/CatalogsService.cpp
  src/localization/EngineText.cpp
  src/localization/FormatterRules.cpp
  src/localization/LanguageFile.cpp
  src/localization/LanguageTag.cpp
  src/localization/LocalizationPlugin.cpp
  src/localization/PluralRules.cpp
  src/localization/PluralRuleTable.cpp
  src/localization/PluralRulesService.cpp
  src/math/Box3D.cpp
  src/math/Color.cpp
  src/math/ColorCheck.cpp
  src/math/CurveFlattener.cpp
  src/math/CurvePath3D.cpp
  src/math/ColorSpace.cpp
  src/math/DVec3.cpp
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
  src/math/Morph2D.cpp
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
  src/math/RoundedPolygon2D.cpp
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
  src/math/WaveSpectrum3D.cpp
  src/math/WeightedChoice.cpp
  src/navigation/ProximityGrid.cpp
  src/net/BitReader.cpp
  src/net/BitWriter.cpp
  src/net/CertificateFiles.cpp
  src/net/CommandHistory.cpp
  src/net/ConnectToken.cpp
  src/net/ConnectTokensService.cpp
  src/net/ContractArguments.cpp
  src/net/ContractSocket.cpp
  src/net/ContractWebSocket.cpp
  src/net/DelayLine.cpp
  src/net/DirectExchange.cpp
  src/net/DirectPeer.cpp
  src/net/DirectSession.cpp
  src/net/Failure.cpp
  src/net/FailureHint.cpp
  src/net/HostLimits.cpp
  src/net/Http.cpp
  src/net/HttpFailures.cpp
  src/net/HttpInterceptorChain.cpp
  src/net/HttpInterceptorChainPlugin.cpp
  src/net/HttpService.cpp
  src/net/LobbiesService.cpp
  src/net/Lobby.cpp
  src/net/LobbyConnection.cpp
  src/net/LobbyMatchmaker.cpp
  src/net/LobbyOutbox.cpp
  src/net/LobbyPeer.cpp
  src/net/LobbyPlace.cpp
  src/net/LobbyProtocol.cpp
  src/net/LobbyServer.cpp
  src/net/LobbyTransport.cpp
  src/net/LocalNetwork.cpp
  src/net/LocalPeer.cpp
  src/net/MatchClock.cpp
  src/net/MatchRecorder.cpp
  src/net/MatchReplay.cpp
  src/net/MessageFraming.cpp
  src/net/NativeSocket.cpp
  src/net/NativeWebSocket.cpp
  src/net/NetPlugin.cpp
  src/net/NetworkAddress.cpp
  src/net/NetworkConditions.cpp
  src/net/NetworkEndpoint.cpp
  src/net/NetworkInspector.cpp
  src/net/NetworkToolsPlugin.cpp
  src/net/NetworkWindow.cpp
  src/net/Peer.cpp
  src/net/PeerBacklog.cpp
  src/net/PeerEvents.cpp
  src/net/PeerWatch.cpp
  src/net/RemoteFile.cpp
  src/net/RemoteFileSystem.cpp
  src/net/RemoteFiles.cpp
  src/net/RemoteFilesPlugin.cpp
  src/net/ReplayPeer.cpp
  src/net/SessionGreeting.cpp
  src/net/SessionPlayers.cpp
  src/net/SessionsService.cpp
  src/net/SharedPeers.cpp
  src/net/SignalledSession.cpp
  src/net/Socket.cpp
  src/net/SocketLink.cpp
  src/net/SocketTransport.cpp
  src/net/SocketFailure.cpp
  src/net/SocketsService.cpp
  src/net/StateArrivals.cpp
  src/net/StateField.cpp
  src/net/StateLayout.cpp
  src/net/StateLink.cpp
  src/net/StateObjects.cpp
  src/net/StateReplicator.cpp
  src/net/StateSchema.cpp
  src/net/StateTimeline.cpp
  src/net/StunMessage.cpp
  src/net/UdpBacklog.cpp
  src/net/UdpCipher.cpp
  src/net/UdpConnection.cpp
  src/net/UdpGate.cpp
  src/net/UdpHandshake.cpp
  src/net/UdpProtocol.cpp
  src/net/UdpSession.cpp
  src/net/UdpSessionPeer.cpp
  src/net/UdpSocket.cpp
  src/net/WatchedPeer.cpp
  src/net/WebRtcPeer.cpp
  src/net/WebRtcSession.cpp
  src/net/WebRtcSignal.cpp
  src/net/WebTransport.cpp
  src/net/WebTransportLink.cpp
  src/net/WebTransportPeer.cpp
  src/net/WebTransportServer.cpp
  src/net/WebTransportServerPeer.cpp
  src/net/WebTransportSession.cpp
  src/net/WebTransportStream.cpp
  src/net/WebSocket.cpp
  src/net/WebSocketPeer.cpp
  src/net/WebSocketProtocol.cpp
  src/net/WebSocketServer.cpp
  src/net/WebSocketServerPeer.cpp
  src/net/WebSocketTransport.cpp
  src/net/quic/Http3Wire.cpp
  src/net/quic/Qpack.cpp
  src/net/quic/QuicVarint.cpp
  src/net/quic/WebTransportWire.cpp
  src/nodes/Component.cpp
  src/nodes/ComponentEvents.cpp
  src/nodes/ComponentPool.cpp
  src/nodes/ComponentStore.cpp
  src/nodes/ComponentType.cpp
  src/nodes/ComponentTypes.cpp
  src/nodes/ComponentTypesService.cpp
  src/nodes/ContractComponentType.cpp
  src/nodes/ContractPrefabKind.cpp
  src/nodes/DescriptionReader.cpp
  src/nodes/Node.cpp
  src/nodes/NodeKeys.cpp
  src/nodes/NodeSerializer.cpp
  src/nodes/NodeTree.cpp
  src/nodes/NodesPlugin.cpp
  src/nodes/PointerClock.cpp
  src/nodes/PointerView.cpp
  src/nodes/PointersPlugin.cpp
  src/nodes/Prefab.cpp
  src/nodes/PrefabBuild.cpp
  src/nodes/PrefabContent.cpp
  src/nodes/PrefabKinds.cpp
  src/nodes/PrefabKindsService.cpp
  src/nodes/PrefabLoader.cpp
  src/nodes/PrefabResolver.cpp
  src/nodes/PrefabsService.cpp
  src/nodes/PropertyJson.cpp
  src/nodes/ScreenPointers.cpp
  src/nodes/TreesService.cpp
  src/nodes/World.cpp
  src/nodes/WorldsService.cpp
  src/particles/ModuleOption.cpp
  src/particles/ModuleOptions.cpp
  src/platform/Accessibility.cpp
  src/platform/AccessibilityElements.cpp
  src/platform/AccessibilityText.cpp
  src/platform/SystemService.cpp
  src/platform/SystemValue.cpp
  src/platform/AccessibilityRelay.cpp
  src/platform/plugins/NativePlugin.cpp
  src/platform/AppOutputsService.cpp
  src/platform/AppShaders.cpp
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
  src/platform/ContractEvents.cpp
  src/platform/ContractJson.cpp
  src/platform/ContractGamepads.cpp
  src/platform/ContractOutputs.cpp
  src/platform/ContractWindow.cpp
  src/platform/ContractScreen.cpp
  src/platform/ContractTextInput.cpp
  src/platform/BackgroundHoldsService.cpp
  src/platform/ClipboardService.cpp
  src/platform/DesktopService.cpp
  src/platform/MainThreadService.cpp
  src/platform/NativeHandlesService.cpp
  src/platform/DeviceScreenService.cpp
  src/platform/GamepadsService.cpp
  src/platform/OutputsService.cpp
  src/platform/TextInput.cpp
  src/platform/TextInputService.cpp
  src/platform/ConsoleRelay.cpp
  src/platform/DevelopmentConnection.cpp
  src/platform/DevelopmentSession.cpp
  src/platform/KeptEvents.cpp
  src/platform/LaunchStack.cpp
  src/platform/MemoryWarning.cpp
  src/platform/PixelDensityCap.cpp
  src/platform/native/NativeCallback.cpp
  src/platform/native/NativeLibraries.cpp
  src/platform/native/NativeSignature.cpp
  src/platform/NativeOverlays.cpp
  src/platform/ReturnHold.cpp
  src/platform/ReturnHoldPlugin.cpp
  src/platform/PlatformPlugin.cpp
  src/platform/PluginManifest.cpp
  src/platform/PluginScenes.cpp
  src/platform/PluginStreams.cpp
  src/platform/PushedFrames.cpp
  src/platform/Fold.cpp
  src/platform/FoldSimulation.cpp
  src/platform/FullscreenTarget.cpp
  src/platform/SafeAreaSimulation.cpp
  src/platform/ScreenRelay.cpp
  src/platform/Screens.cpp
  src/platform/FileDropRelay.cpp
  src/platform/FileUrl.cpp
  src/platform/LaunchOptions.cpp
  src/platform/LinkRelay.cpp
  src/platform/SdkShaders.cpp
  src/platform/NoticesFolder.cpp
  src/platform/LicenseReader.cpp
  src/platform/System.cpp
  src/platform/SystemInfo.cpp
  src/platform/SystemAnswer.cpp
  src/platform/SystemDisplaysService.cpp
  src/platform/SystemStateService.cpp
  src/platform/TextCurve.cpp
  src/platform/VideoReaderService.cpp
  src/platform/SystemVideoDecodersService.cpp
  src/platform/NativeCallsService.cpp
  src/platform/NativeEventForwarder.cpp
  src/platform/NativeEvents.cpp
  src/platform/NativeRepliesService.cpp
  src/platform/BridgeHandlersService.cpp
  src/platform/BridgeService.cpp
  src/platform/ScreenOpenersService.cpp
  src/platform/StreamsService.cpp
  src/platform/CoversService.cpp
  src/platform/DataViewsService.cpp
  src/platform/SafeAreaService.cpp
  src/platform/ScreensService.cpp
  src/platform/VideoStream.cpp
  src/platform/Display.cpp
  src/platform/Displays.cpp
  src/platform/ProvidedDisplays.cpp
  src/platform/DisplaysService.cpp
  src/platform/EmbeddedAudio.cpp
  src/platform/EmbeddedGamepads.cpp
  src/platform/EmbeddedHostPlugin.cpp
  src/platform/EmbeddedRecording.cpp
  src/platform/EmbeddedRuntime.cpp
  src/platform/EmbeddedRuntimesPlugin.cpp
  src/platform/EmbeddedAppsService.cpp
  src/platform/HostAppService.cpp
  src/platform/EmbeddedScope.cpp
  src/platform/EmbeddedTextInput.cpp
  src/platform/EmbeddedWindow.cpp
  src/platform/Touches.cpp
  src/platform/EnginePlatform.cpp
  src/platform/DebugChannelService.cpp
  src/platform/HotReloadPlugin.cpp
  src/platform/InputClock.cpp
  src/platform/ReloadHandlersService.cpp
  src/platform/Outputs.cpp
  src/platform/Window.cpp
  src/platform/WindowRequestsService.cpp
  src/platform/WindowPlacement.cpp
  src/plugins/BuiltInPlugins.cpp
  src/procedural/ScatterTypes.cpp
  src/procedural/TileRules.cpp
  src/procedural/TileSolver.cpp
  src/scenes/ContractLoadingView.cpp
  src/scenes/ContractTransition.cpp
  src/scenes/EffectsService.cpp
  src/scenes/LoadingViewObject.cpp
  src/scenes/PluginScene.cpp
  src/scenes/SceneObject.cpp
  src/scenes/SceneTypesService.cpp
  src/scenes/ScenesPlugin.cpp
  src/scenes/ScenesService.cpp
  src/scenes/TransitionObject.cpp
  src/scenes/ViewsService.cpp
  src/storage/AppGroup.cpp
  src/storage/CloudSaves.cpp
  src/storage/CloudSavesService.cpp
  src/storage/FileLocks.cpp
  src/storage/Preferences.cpp
  src/storage/JsonSettingsSection.cpp
  src/storage/FilesService.cpp
  src/storage/NotFoundError.cpp
  src/storage/PreferencesService.cpp
  src/storage/ResumeState.cpp
  src/storage/ResumeStoreService.cpp
  src/storage/SaveCopy.cpp
  src/storage/SaveSlots.cpp
  src/storage/SaveSlotsService.cpp
  src/storage/SettingsSectionsService.cpp
  src/storage/SharedStorageError.cpp
  src/storage/StorageFileReader.cpp
  src/storage/StorageFileSystem.cpp
  src/storage/StoragePlugin.cpp
  src/storage/StoredJson.cpp
  src/storage/UnavailableError.cpp
  src/storage/UserStorage.cpp
  src/storage/WriteError.cpp
  src/text/BidiParagraph.cpp
  src/text/BitmapFont.cpp
  src/text/Buffer.cpp
  src/text/CaseFolding.cpp
  src/text/ChangeSet.cpp
  src/text/CharacterSet.cpp
  src/text/ColorGlyphImage.cpp
  src/text/ColorRun.cpp
  src/text/ContractEffect.cpp
  src/text/ContractEffectParameters.cpp
  src/text/ContractFontFace.cpp
  src/text/ContractFontFormat.cpp
  src/text/ContractLanguageSegmenter.cpp
  src/text/ContractShaper.cpp
  src/text/CoverageField.cpp
  src/text/DistanceField.cpp
  src/text/Document.cpp
  src/text/Editing.cpp
  src/text/EditingWindow.cpp
  src/text/Effect.cpp
  src/text/EffectsService.cpp
  src/text/FaceGlyphImage.cpp
  src/text/Font.cpp
  src/text/FontFamiliesService.cpp
  src/text/FontAssetOptions.cpp
  src/text/FontFamily.cpp
  src/text/FontFamilyFile.cpp
  src/text/FontFile.cpp
  src/text/FontFormats.cpp
  src/text/FontFormatsService.cpp
  src/text/FontLibrary.cpp
  src/text/GlyphAtlas.cpp
  src/text/GlyphFields.cpp
  src/text/Gradient.cpp
  src/text/HighlightRules.cpp
  src/text/History.cpp
  src/text/IconsService.cpp
  src/text/KeyframeEffect.cpp
  src/text/LanguageSegmenters.cpp
  src/text/LanguageSegmentersService.cpp
  src/text/Layout.cpp
  src/text/LayoutBuilder.cpp
  src/text/LayoutCache.cpp
  src/text/HunkMapper.cpp
  src/text/LineDiff.cpp
  src/text/LineHeights.cpp
  src/text/MarkupParser.cpp
  src/text/OpenTypeFormat.cpp
  src/text/OutlineDistances.cpp
  src/text/Outlines.cpp
  src/text/Pattern.cpp
  src/text/PhraseBreaker.cpp
  src/text/PictureGlyphImage.cpp
  src/text/RangeSet.cpp
  src/text/RichText.cpp
  src/text/RichTextRegistry.cpp
  src/text/RuleHighlighter.cpp
  src/text/Search.cpp
  src/text/Segmenter.cpp
  src/text/Selection.cpp
  src/text/Shapers.cpp
  src/text/ShapersService.cpp
  src/text/SystemFonts.cpp
  src/text/Fit.cpp
  src/text/TextPlugin.cpp
  src/text/ThaiSegmenter.cpp
  src/text/TrueTypeFont.cpp
  src/timers/TimersPlugin.cpp
  src/timers/TimersService.cpp
  src/tweens/ContractMotion.cpp
  src/tweens/ContractTrack.cpp
  src/tweens/EasingsService.cpp
  src/tweens/InterpolatorsService.cpp
  src/tweens/MotionsService.cpp
  src/tweens/TweenObject.cpp
  src/tweens/TweensPlugin.cpp
  src/tweens/TweensService.cpp
  src/ui/accessibility/AccessibilityProviders.cpp
  src/ui/accessibility/AccessibilityTree.cpp
  src/ui/accessibility/DrawnElements.cpp
  src/ui/AccessibilityActions.cpp
  src/ui/AccessibilityProvidersService.cpp
  src/ui/AlertScreen.cpp
  src/ui/Anchor.cpp
  src/ui/AnchoredLayout.cpp
  src/ui/Backend.cpp
  src/ui/BuiltInNavigationEffect.cpp
  src/ui/BuiltInPresentationStyle.cpp
  src/ui/Component.cpp
  src/ui/ComponentKindsService.cpp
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
  src/ui/components/collections/LinePlacement.cpp
  src/ui/components/collections/LinearLayout.cpp
  src/ui/components/collections/List.cpp
  src/ui/components/collections/ListRow.cpp
  src/ui/components/collections/RowWindow.cpp
  src/ui/components/collections/SizeCache.cpp
  src/ui/components/collections/SlotGrid.cpp
  src/ui/components/collections/StaggeredPlacement.cpp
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
  src/ui/components/inputs/CodeEditor.cpp
  src/ui/components/inputs/ColorField.cpp
  src/ui/components/inputs/DatePicker.cpp
  src/ui/components/inputs/FilterField.cpp
  src/ui/components/inputs/Form.cpp
  src/ui/components/inputs/KeyCapture.cpp
  src/ui/components/inputs/LanguagePopups.cpp
  src/ui/components/inputs/LanguageServices.cpp
  src/ui/components/inputs/NumberField.cpp
  src/ui/components/inputs/PlayArea.cpp
  src/ui/components/inputs/RangeSlider.cpp
  src/ui/components/inputs/RichTextEditor.cpp
  src/ui/components/inputs/SecretField.cpp
  src/ui/components/inputs/Slider.cpp
  src/ui/components/inputs/Stepper.cpp
  src/ui/components/inputs/TextArea.cpp
  src/ui/components/inputs/TextEditor.cpp
  src/ui/components/inputs/TextEntry.cpp
  src/ui/components/inputs/TextField.cpp
  src/ui/components/inputs/TimePicker.cpp
  src/ui/components/media/FilePreview.cpp
  src/ui/components/media/ImageView.cpp
  src/ui/components/media/MediaControls.cpp
  src/ui/components/media/RuntimeFocus.cpp
  src/ui/components/media/RuntimeView.cpp
  src/ui/components/media/SoundView.cpp
  src/ui/components/media/VideoView.cpp
  src/ui/components/overlays/ContextMenu.cpp
  src/ui/components/overlays/Dialog.cpp
  src/ui/components/overlays/Window.cpp
  src/ui/components/NumberRange.cpp
  src/ui/components/NumberText.cpp
  src/ui/components/PopupField.cpp
  src/ui/components/PopupList.cpp
  src/ui/components/StepButtons.cpp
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
  src/ui/ContractAccessibility.cpp
  src/ui/ContractLanguageProvider.cpp
  src/ui/ContractComponent.cpp
  src/ui/ContractChildren.cpp
  src/ui/ContractGuiAnchor.cpp
  src/ui/ContractInput.cpp
  src/ui/ContractLayer.cpp
  src/ui/ContractNavigationEffect.cpp
  src/ui/ContractPresentationStyle.cpp
  src/ui/ContractPropertyEditor.cpp
  src/ui/ContractRouter.cpp
  src/ui/ContractScreen.cpp
  src/ui/ContractPainter.cpp
  src/ui/DisplayList.cpp
  src/ui/DerivedThemes.cpp
  src/ui/DragSession.cpp
  src/ui/editing/CodeTyping.cpp
  src/ui/editing/EditableText.cpp
  src/ui/editing/LanguageClient.cpp
  src/ui/editing/LateEdit.cpp
  src/ui/editing/SelectionNotice.cpp
  src/ui/editing/TextEditMenuView.cpp
  src/ui/editing/TextEditorView.cpp
  src/ui/editing/TextFieldLayout.cpp
  src/ui/editing/TextHandles.cpp
  src/ui/editing/TextHandlesView.cpp
  src/ui/editing/TextSession.cpp
  src/ui/editing/TextValue.cpp
  src/ui/editing/ReaderText.cpp
  src/ui/editing/TextView.cpp
  src/ui/EdgeBackView.cpp
  src/ui/EngineTexts.cpp
  src/ui/EventQueue.cpp
  src/ui/FilePreviewsService.cpp
  src/ui/FocusNavigator.cpp
  src/ui/FocusSearch.cpp
  src/ui/IconColor.cpp
  src/ui/KindEvent.cpp
  src/ui/Gui.cpp
  src/ui/GuiHandover.cpp
  src/ui/GuiHost.cpp
  src/ui/GuisService.cpp
  src/ui/ImageLibrary.cpp
  src/ui/input/FileDrag.cpp
  src/ui/input/GestureArena.cpp
  src/ui/input/InputRouter.cpp
  src/ui/input/KeyState.cpp
  src/ui/input/PointerFrame.cpp
  src/ui/input/PointerQueue.cpp
  src/ui/input/PointerState.cpp
  src/ui/input/VelocityTracker.cpp
  src/ui/ItemStack.cpp
  src/ui/KindDescriptor.cpp
  src/ui/LanguageProvider.cpp
  src/ui/LanguageProviders.cpp
  src/ui/LanguageProvidersService.cpp
  src/ui/layers/DebugLayer.cpp
  src/ui/layers/GuiLayer.cpp
  src/ui/layers/Layer.cpp
  src/ui/layers/LayerStack.cpp
  src/ui/LayersService.cpp
  src/ui/layout/Constraints.cpp
  src/ui/layout/DirectionalInsets.cpp
  src/ui/layout/LayoutCache.cpp
  src/ui/layout/LayoutContext.cpp
  src/ui/layout/LayoutEnvironment.cpp
  src/ui/paint/DrawList.cpp
  src/ui/paint/DrawListPlayer.cpp
  src/ui/paint/PaintList.cpp
  src/ui/paint/Painter.cpp
  src/ui/paint/Panes.cpp
  src/ui/Message.cpp
  src/ui/MessageStack.cpp
  src/ui/MessageStyles.cpp
  src/ui/MessageStylesService.cpp
  src/ui/MessageView.cpp
  src/ui/Model.cpp
  src/ui/MountLink.cpp
  src/ui/native/NativeView.cpp
  src/ui/native/NativeViewCompositor.cpp
  src/ui/native/PlatformView.cpp
  src/ui/Navigation.cpp
  src/ui/NavigationEffects.cpp
  src/ui/NavigationEffectsService.cpp
  src/ui/NavigationInput.cpp
  src/ui/NavigationLink.cpp
  src/ui/NavigationService.cpp
  src/ui/RoutersService.cpp
  src/ui/NavigationSplit.cpp
  src/ui/NavigationStack.cpp
  src/ui/NavigationTabs.cpp
  src/ui/NodeKey.cpp
  src/ui/NodeStateStore.cpp
  src/ui/NodeTable.cpp
  src/ui/OverlayCollector.cpp
  src/ui/PixelReads.cpp
  src/ui/Popup.cpp
  src/ui/PopupPlacement.cpp
  src/ui/Presentation.cpp
  src/ui/PresentationStyle.cpp
  src/ui/PresentationStyles.cpp
  src/ui/PresentationStylesService.cpp
  src/ui/PresentationView.cpp
  src/ui/PullToRefresh.cpp
  src/ui/PropertyEditorsService.cpp
  src/ui/PropertyReader.cpp
  src/ui/PropertyWriter.cpp
  src/ui/Router.cpp
  src/ui/Scaling.cpp
  src/ui/Screen.cpp
  src/ui/ScrollArbiter.cpp
  src/ui/ScrollFade.cpp
  src/ui/ScrollFinger.cpp
  src/ui/ScrollFocus.cpp
  src/ui/ScrollStretch.cpp
  src/ui/Scrollbar.cpp
  src/ui/Scroller.cpp
  src/ui/SidewaysScroll.cpp
  src/ui/SoundLibrary.cpp
  src/ui/Style.cpp
  src/ui/motion/Interpolation.cpp
  src/ui/motion/MotionSet.cpp
  src/ui/motion/Transition.cpp
  src/ui/style/BoxStyle.cpp
  src/ui/style/ComponentStyle.cpp
  src/ui/style/PartStyle.cpp
  src/ui/style/Polygon.cpp
  src/ui/style/ResolvedStyle.cpp
  src/ui/style/StyleBlock.cpp
  src/ui/style/StyleCache.cpp
  src/ui/style/StyleKey.cpp
  src/ui/style/StyleProperty.cpp
  src/ui/style/StyleReader.cpp
  src/ui/style/StyleResolver.cpp
  src/ui/style/StyleWriter.cpp
  src/ui/style/TextStyle.cpp
  src/ui/Surface.cpp
  src/ui/SurfaceProjection.cpp
  src/ui/SurfaceRunner.cpp
  src/ui/Surfaces.cpp
  src/ui/SurfacesService.cpp
  src/ui/TextInputSessionsService.cpp
  src/ui/Theme.cpp
  src/ui/ThemeFiles.cpp
  src/ui/ThemeFonts.cpp
  src/ui/ThemesService.cpp
  src/ui/tools/BuiltInEditors.cpp
  src/ui/tools/EditorValue.cpp
  src/ui/tools/FilePreviews.cpp
  src/ui/tools/FuzzyMatch.cpp
  src/ui/tools/GuiInspector.cpp
  src/ui/tools/PropertyEditors.cpp
  src/ui/tools/StyleValues.cpp
  src/ui/tools/UndoStack.cpp
  src/ui/Typography.cpp
  src/ui/Ui.cpp
  src/ui/UiPlugin.cpp
  src/ui/VideoLibrary.cpp
  src/ui/Widgets.cpp
  src/viewport/ViewportPlugin.cpp
  src/viewport/ViewportService.cpp
  src/xr/Anchor.cpp
  src/xr/HitTest.cpp
  src/xr/Extensions.cpp
  src/xr/InlineRuntime.cpp
  src/xr/InlineSession.cpp
  src/xr/InputDevice.cpp
  src/xr/Layer.cpp
  src/xr/Rig.cpp
  src/xr/RuntimeImages.cpp
  src/xr/Session.cpp
  src/xr/XrButton.cpp
  src/xr/SessionsService.cpp
  src/xr/SimulatorRuntime.cpp
  src/xr/SimulatorSession.cpp
  src/xr/TrackedMemory.cpp
  src/xr/TrackingSource.cpp
  src/xr/WindowSessionStates.cpp
  src/xr/Xr.cpp
  src/xr/XrPlugin.cpp
)

# The folder of the executable comes from the system interface of the build, and a system without one tells none.
if(HAYLEN_SYSTEM_API MATCHES "^(posix|windows)$")
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/${HAYLEN_SYSTEM_API}/ExecutableFolder.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/unavailable/ExecutableFolder.cpp)
endif()

# The page of a browser downloads the shader packages of 3D that the SDK keeps, which every other system reads from a folder.
if(HAYLEN_SYSTEM_API STREQUAL "web")
  list(APPEND HAYLEN_ENGINE_SOURCES
    src/platform/web/PageShaderFiles.cpp
    src/platform/web/PageShaderPackage.cpp
    src/platform/web/PageShaderReader.cpp
    src/platform/web/PageShaders.cpp
  )
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/unavailable/PageShaders.cpp)
endif()

# Native libraries load at run time through the dynamic linker of the system where the platform allows `dynamicLibraries`, and only the libraries linked into the app load elsewhere.
if("dynamicLibraries" IN_LIST HAYLEN_CAPABILITIES AND HAYLEN_SYSTEM_API MATCHES "^(posix|windows|web)$")
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/native/${HAYLEN_SYSTEM_API}/LibraryLoader.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/platform/native/unavailable/LibraryLoader.cpp)
endif()

# A WebSocket server listens through the HTTP server of Varn, which its driver `POCO` builds on every platform that accepts connections, while a page of a browser and a port without that driver open no server.
if(VARN_HTTP_SERVER_DRIVER STREQUAL "POCO")
  list(APPEND HAYLEN_ENGINE_SOURCES src/net/poco/WebSocketListener.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/net/unavailable/WebSocketListener.cpp)
endif()

# The WebTransport clients and servers run on QUIC where Varn builds its TLS on OpenSSL, whose API of QUIC ngtcp2 needs, while a build without it, such as the page of a browser, has neither.
if(VARN_ENABLE_TLS)
  list(APPEND HAYLEN_ENGINE_SOURCES src/net/quic/Http3Connection.cpp src/net/quic/QuicConnection.cpp src/net/quic/Quic.cpp src/net/quic/QuicPlugin.cpp src/net/quic/QuicRetry.cpp src/net/quic/QuicTls.cpp src/net/quic/QuicWebTransports.cpp src/net/quic/WebTransportListener.cpp)
  set(HAYLEN_QUIC ON)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/net/unavailable/Quic.cpp src/net/unavailable/WebTransportListener.cpp)
endif()

# The encryption, RSA, the derived keys and the passwords of `core::Crypto` need the library of cryptography that Varn builds with its driver `OPENSSL` or that a port brings, while its driver `PORTABLE`, which the page of a browser takes, has the digests alone.
if(VARN_CRYPTO_DRIVER MATCHES "^(OPENSSL|EXTERNAL)$")
  list(APPEND HAYLEN_ENGINE_SOURCES src/core/varn/Crypto.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/core/unavailable/Crypto.cpp)
endif()

# A direct session needs the UDP sockets of Varn and tells the other player the addresses that the system of the build lists.
if(NOT VARN_SOCKET_DRIVER STREQUAL "DUMMY" AND HAYLEN_SYSTEM_API MATCHES "^(posix|windows)$")
  list(APPEND HAYLEN_ENGINE_SOURCES src/net/${HAYLEN_SYSTEM_API}/LocalAddresses.cpp)
else()
  list(APPEND HAYLEN_ENGINE_SOURCES src/net/unavailable/LocalAddresses.cpp)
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

# The interface with its debug windows, 2D and 3D are libraries of their own beside the core, since a library of Windows holds at most 4 GB, which the core with the debug information of a Release build and those three would pass together.
set(HAYLEN_ENGINE_UI_SOURCES ${HAYLEN_ENGINE_SOURCES})
list(FILTER HAYLEN_ENGINE_UI_SOURCES INCLUDE REGEX "^src/(ui|debug)/")
set(HAYLEN_ENGINE_2D_SOURCES ${HAYLEN_ENGINE_SOURCES})
list(FILTER HAYLEN_ENGINE_2D_SOURCES INCLUDE REGEX "^src/2d/")
set(HAYLEN_ENGINE_3D_SOURCES ${HAYLEN_ENGINE_SOURCES})
list(FILTER HAYLEN_ENGINE_3D_SOURCES INCLUDE REGEX "^src/3d/")
list(FILTER HAYLEN_ENGINE_SOURCES EXCLUDE REGEX "^src/(ui|debug|2d|3d)/")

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
  PRIVATE Clipper2 haylen-msdfgen haylen-harfbuzz haylen-sheenbidi haylen-unibreak haylen-pcre2 haylen-miniaudio haylen-stb haylen-nanosvg haylen-fast-float haylen-monocypher haylen-basis-transcoder libzip::zip ZLIB::ZLIB libzstd_static webpdecoder
)

if(HAYLEN_QUIC)
  target_link_libraries(haylen-engine PRIVATE ngtcp2_crypto_ossl_static ngtcp2_static OpenSSL::SSL OpenSSL::Crypto)
endif()

# The native callbacks of the engine are closures of the libffi that Varn builds.
if(HAYLEN_NATIVE_CALLBACKS_LIBFFI)
  target_link_libraries(haylen-engine PRIVATE varn-ffi-vendor)
endif()

# Native libraries load through the dynamic linker, which Linux keeps in its own library.
target_link_libraries(haylen-engine PRIVATE ${CMAKE_DL_LIBS})

# Windows lists the addresses of the machine in a library of its own.
if(HAYLEN_SYSTEM_API STREQUAL "windows")
  target_link_libraries(haylen-engine PRIVATE iphlpapi)
endif()

# The test kit of plugins and apps holds the fakes of every service and interface of the plugin contract, which "haylen engine contract" generates from its description and which record the calls and answer what a test sets.
add_library(haylen-test INTERFACE)
add_library(haylen::test ALIAS haylen-test)
target_include_directories(haylen-test INTERFACE "${CMAKE_CURRENT_LIST_DIR}/test/include")
target_link_libraries(haylen-test INTERFACE haylen::engine)

# Apple platforms reach Foundation through Objective-C.
if(APPLE)
  target_link_libraries(haylen-engine PRIVATE "-framework Foundation")
endif()

# The parts of the engine compile with what the core compiles with, and whatever links the core links them too, so `haylen::engine` is the whole engine.
get_target_property(engine_links haylen-engine LINK_LIBRARIES)
foreach(part IN ITEMS ui 2d 3d)
  string(TOUPPER "${part}" sources)
  add_library(haylen-engine-${part} STATIC ${HAYLEN_ENGINE_${sources}_SOURCES})
  target_include_directories(haylen-engine-${part} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-engine-${part} PUBLIC haylen-engine PRIVATE ${engine_links})
  target_link_libraries(haylen-engine PUBLIC haylen-engine-${part})
  haylen_enable_warnings(haylen-engine-${part})
  haylen_enable_coverage(haylen-engine-${part})
  haylen_check_library_size(haylen-engine-${part})
endforeach()
haylen_check_library_size(haylen-engine)

# The optional built-in plugins, which follow the libraries of their own of `haylen-plugins.cmake`, each after the plugins it builds on.
haylen_add_plugin(haylen.physics2d CLASS haylen::physics2d::Physics2DPlugin HEADER haylen/2d/physics/Physics2DPlugin.hpp SOURCES
    src/2d/physics/Backend2D.cpp
    src/2d/physics/BackendRegistry2D.cpp
    src/2d/physics/Backends2DService.cpp
    src/2d/physics/Bodies2DService.cpp
    src/2d/physics/Body2D.cpp
    src/2d/physics/BodyComponent2D.cpp
    src/2d/physics/BodyEvents2D.cpp
    src/2d/physics/BodyOccluders2D.cpp
    src/2d/physics/Character2D.cpp
    src/2d/physics/Characters2DService.cpp
    src/2d/physics/CollisionCategories2D.cpp
    src/2d/physics/CollisionShape2D.cpp
    src/2d/physics/ContactListener2D.cpp
    src/2d/physics/ContactRules2D.cpp
    src/2d/physics/ContractBackend2D.cpp
    src/2d/physics/ContractCharacterMotion2D.cpp
    src/2d/physics/ContractContactFilter2D.cpp
    src/2d/physics/ContractSimulation2D.cpp
    src/2d/physics/ContractTypes2D.cpp
    src/2d/physics/ContractWorldHelper2D.cpp
    src/2d/physics/Explosion2D.cpp
    src/2d/physics/Fluid2D.cpp
    src/2d/physics/ForceField2D.cpp
    src/2d/physics/ForceFields2DService.cpp
    src/2d/physics/Fracture2D.cpp
    src/2d/physics/Grabber2D.cpp
    src/2d/physics/Hearing2D.cpp
    src/2d/physics/Joint2D.cpp
    src/2d/physics/Joints2DService.cpp
    src/2d/physics/JointValidator2D.cpp
    src/2d/physics/LentBackend2D.cpp
    src/2d/physics/LentCharacterMotion2D.cpp
    src/2d/physics/LentContactFilter2D.cpp
    src/2d/physics/LentSimulation2D.cpp
    src/2d/physics/PhysicsMaterial2D.cpp
    src/2d/physics/PathPredictor2D.cpp
    src/2d/physics/Physics2DPlugin.cpp
    src/2d/physics/QueryValidator2D.cpp
    src/2d/physics/Ragdoll2D.cpp
    src/2d/physics/RayBatch2D.cpp
    src/2d/physics/RayDebugDraw2D.cpp
    src/2d/physics/RigidCharacter2D.cpp
    src/2d/physics/Rope2D.cpp
    src/2d/physics/Senses2D.cpp
    src/2d/physics/Ragdolls2DService.cpp
    src/2d/physics/Shapes2DService.cpp
    src/2d/physics/Sight2D.cpp
    src/2d/physics/SoundOcclusion2D.cpp
    src/2d/physics/SoundOcclusions2DService.cpp
    src/2d/physics/Terrain2D.cpp
    src/2d/physics/TileCollision2D.cpp
    src/2d/physics/TileLattice2D.cpp
    src/2d/physics/TileLayerCollision2D.cpp
    src/2d/physics/TopDownVehicle2D.cpp
    src/2d/physics/TreeWorlds2D.cpp
    src/2d/physics/ValueValidator2D.cpp
    src/2d/physics/Vehicle2D.cpp
    src/2d/physics/PhysicsWorld2D.cpp
    src/2d/physics/WorldPart2D.cpp
    src/2d/physics/WorldQueries2D.cpp
    src/2d/physics/WorldSettings2D.cpp
    src/2d/physics/WorldSlots2D.cpp
    src/2d/physics/Vehicles2DService.cpp
    src/2d/physics/Worlds2DService.cpp
)
haylen_add_plugin(haylen.physics2d.box2d CLASS haylen::physics2d::box2d::Box2DPlugin HEADER haylen/2d/physics/box2d/Box2DPlugin.hpp NEEDS haylen.physics2d LIBRARIES box2d::box2d SOURCES
    src/2d/physics/box2d/Backend2D.cpp
    src/2d/physics/box2d/BodyParts2D.cpp
    src/2d/physics/box2d/Box2DPlugin.cpp
    src/2d/physics/box2d/CharacterMotion2D.cpp
    src/2d/physics/box2d/ContactFilter2D.cpp
    src/2d/physics/box2d/Converter2D.cpp
    src/2d/physics/box2d/DebugDraw2D.cpp
    src/2d/physics/box2d/Joints2D.cpp
    src/2d/physics/box2d/Queries2D.cpp
    src/2d/physics/box2d/Simulation2D.cpp
    src/2d/physics/box2d/StepTasks2D.cpp
)
haylen_add_plugin(haylen.particles2d CLASS haylen::particles2d::Particles2DPlugin HEADER haylen/2d/particles/Particles2DPlugin.hpp NEEDS haylen.physics2d SOURCES
    src/2d/particles/ParticleEffect2D.cpp
    src/2d/particles/ParticleEmitter2D.cpp
    src/2d/particles/GpuEmitter2D.cpp
    src/2d/particles/GpuSimulation2D.cpp
    src/2d/particles/ImageShape2D.cpp
    src/2d/particles/Particles2DPlugin.cpp
    src/2d/particles/ParticlesComponent2D.cpp
    src/2d/particles/Ribbon2D.cpp
    src/2d/particles/ParticleSystem2D.cpp
    src/2d/particles/Trail2D.cpp
)
haylen_add_plugin(haylen.navigation2d CLASS haylen::navigation2d::Navigation2DPlugin HEADER haylen/2d/navigation/Navigation2DPlugin.hpp SOURCES
    src/2d/navigation/Agent2D.cpp
    src/2d/navigation/AgentComponent2D.cpp
    src/2d/navigation/Avoidance2D.cpp
    src/2d/navigation/Backend2D.cpp
    src/2d/navigation/BackendRegistry2D.cpp
    src/2d/navigation/Backends2DService.cpp
    src/2d/navigation/ContractBackend2D.cpp
    src/2d/navigation/ContractCrowd2D.cpp
    src/2d/navigation/ContractNavMesh2D.cpp
    src/2d/navigation/ContractTypes2D.cpp
    src/2d/navigation/Crowd2D.cpp
    src/2d/navigation/DijkstraMap2D.cpp
    src/2d/navigation/FlowField2D.cpp
    src/2d/navigation/Graph2D.cpp
    src/2d/navigation/GraphSearch2D.cpp
    src/2d/navigation/NavGrid2D.cpp
    src/2d/navigation/GridSearch2D.cpp
    src/2d/navigation/HierarchicalPathfinder2D.cpp
    src/2d/navigation/LentBackend2D.cpp
    src/2d/navigation/LentCrowd2D.cpp
    src/2d/navigation/LentNavMesh2D.cpp
    src/2d/navigation/NavMesh2D.cpp
    src/2d/navigation/NavMeshBackend2D.cpp
    src/2d/navigation/NavMeshes2DService.cpp
    src/2d/navigation/NavMeshSettings2D.cpp
    src/2d/navigation/NavObstacle2D.cpp
    src/2d/navigation/NavQueryFilter2D.cpp
    src/2d/navigation/Navigation2DPlugin.cpp
    src/2d/navigation/NavigationDrawing2D.cpp
    src/2d/navigation/ObstacleComponent2D.cpp
    src/2d/navigation/SourceGeometry2D.cpp
    src/2d/navigation/SteeringAgent2D.cpp
    src/2d/navigation/TreeMeshes2D.cpp
    src/2d/navigation/Wanderer2D.cpp
    src/2d/navigation/WorldMeshes2D.cpp
)
haylen_add_plugin(haylen.navigation2d.delaunay CLASS haylen::navigation2d::delaunay::Delaunay2DPlugin HEADER haylen/2d/navigation/delaunay/Delaunay2DPlugin.hpp NEEDS haylen.navigation2d SOURCES
    src/2d/navigation/delaunay/Backend2D.cpp
    src/2d/navigation/delaunay/BucketGrid2D.cpp
    src/2d/navigation/delaunay/CellLocator2D.cpp
    src/2d/navigation/delaunay/ClearCell2D.cpp
    src/2d/navigation/delaunay/ConstrainedTriangulation2D.cpp
    src/2d/navigation/delaunay/CrowdBackend2D.cpp
    src/2d/navigation/delaunay/CrowdState2D.cpp
    src/2d/navigation/delaunay/Delaunay2DPlugin.cpp
    src/2d/navigation/delaunay/NavGraph2D.cpp
    src/2d/navigation/delaunay/NavMeshBackend2D.cpp
    src/2d/navigation/delaunay/NavMeshFile2D.cpp
    src/2d/navigation/delaunay/NavMeshQuery2D.cpp
    src/2d/navigation/delaunay/NavMeshState2D.cpp
    src/2d/navigation/delaunay/NavTile2D.cpp
    src/2d/navigation/delaunay/TautPath2D.cpp
    src/2d/navigation/delaunay/TileGrid2D.cpp
)
haylen_add_plugin(haylen.gltf CLASS haylen::gltf::Gltf3DPlugin HEADER haylen/3d/gltf/Gltf3DPlugin.hpp LIBRARIES haylen-fast-float haylen-meshoptimizer haylen-draco-decoder SOURCES
    src/3d/gltf/AccessorReader3D.cpp
    src/3d/gltf/AccessorView3D.cpp
    src/3d/gltf/GltfAnimationPointer3D.cpp
    src/3d/gltf/AudioGraphParser3D.cpp
    src/3d/gltf/AudioGraphWriter3D.cpp
    src/3d/gltf/BehaviorParser3D.cpp
    src/3d/gltf/BehaviorWriter3D.cpp
    src/3d/gltf/BufferPacker3D.cpp
    src/3d/gltf/BufferTrimmer3D.cpp
    src/3d/gltf/ContractExtensionDocument3D.cpp
    src/3d/gltf/ContractExtensionReader3D.cpp
    src/3d/gltf/DataValidator3D.cpp
    src/3d/gltf/Diagnostics3D.cpp
    src/3d/gltf/GltfDocument3D.cpp
    src/3d/gltf/DocumentParser3D.cpp
    src/3d/gltf/DocumentWriter3D.cpp
    src/3d/gltf/DracoDecoder3D.cpp
    src/3d/gltf/ExtensionDocument3D.cpp
    src/3d/gltf/ExtensionSet3D.cpp
    src/3d/gltf/ExtensionVisitor3D.cpp
    src/3d/gltf/GltfExtensions3D.cpp
    src/3d/gltf/ExtensionsService3D.cpp
    src/3d/gltf/FormatNames3D.cpp
    src/3d/gltf/GlbContainer3D.cpp
    src/3d/gltf/Gltf3DPlugin.cpp
    src/3d/gltf/LimitOptions3D.cpp
    src/3d/gltf/LinkValidator3D.cpp
    src/3d/gltf/MaterialWriter3D.cpp
    src/3d/gltf/GltfMesh3D.cpp
    src/3d/gltf/MeshSource3D.cpp
    src/3d/gltf/MeshoptDecoder3D.cpp
    src/3d/gltf/MeshoptEncoder3D.cpp
    src/3d/gltf/GltfNode3D.cpp
    src/3d/gltf/ObjectWriter3D.cpp
    src/3d/gltf/PointSource3D.cpp
    src/3d/gltf/PointerRange3D.cpp
    src/3d/gltf/Quantizer3D.cpp
    src/3d/gltf/GltfReader3D.cpp
    src/3d/gltf/GltfTexture3D.cpp
    src/3d/gltf/UriResolver3D.cpp
    src/3d/gltf/GltfWriter3D.cpp
)
haylen_add_plugin(haylen.gltf.draco CLASS haylen::gltf::Draco3DPlugin HEADER haylen/3d/gltf/Draco3DPlugin.hpp NEEDS haylen.gltf LIBRARIES haylen-draco-encoder SOURCES
    src/3d/gltf/DracoMeshEncoder3D.cpp
    src/3d/gltf/Draco3DPlugin.cpp
)
haylen_add_plugin(haylen.animation3d CLASS haylen::animation3d::Animation3DPlugin HEADER haylen/3d/animation/Animation3DPlugin.hpp NEEDS haylen.gltf SOURCES
    src/3d/animation/Animation3DPlugin.cpp
    src/3d/animation/Animator3D.cpp
    src/3d/animation/AnimatorComponent3D.cpp
    src/3d/animation/AnimatorGroup3D.cpp
    src/3d/animation/Animators3DService.cpp
    src/3d/animation/BoneAttachmentComponent3D.cpp
    src/3d/animation/BoneChain3D.cpp
    src/3d/animation/BoneMap3D.cpp
    src/3d/animation/CcdIk3D.cpp
    src/3d/animation/ChainLimits3D.cpp
    src/3d/animation/Clip3D.cpp
    src/3d/animation/ClipPlayer3D.cpp
    src/3d/animation/ClipRetargeter3D.cpp
    src/3d/animation/Clips3DService.cpp
    src/3d/animation/ContractModifierPose3D.cpp
    src/3d/animation/ContractSkeleton3D.cpp
    src/3d/animation/ContractSkeletonModifier3D.cpp
    src/3d/animation/ConvertTransform3D.cpp
    src/3d/animation/CopyTransform3D.cpp
    src/3d/animation/FabrikIk3D.cpp
    src/3d/animation/FootPlacement3D.cpp
    src/3d/animation/GltfAccessors3D.cpp
    src/3d/animation/GltfClip3DReader.cpp
    src/3d/animation/GltfNodeNames3D.cpp
    src/3d/animation/Humanoid3D.cpp
    src/3d/animation/JacobianIk3D.cpp
    src/3d/animation/JointLimit3D.cpp
    src/3d/animation/LimitAngularVelocity3D.cpp
    src/3d/animation/LimitRotation3D.cpp
    src/3d/animation/LookAt3D.cpp
    src/3d/animation/ModifierPose3D.cpp
    src/3d/animation/MorphTargets3D.cpp
    src/3d/animation/Pose3D.cpp
    src/3d/animation/PoseBatch3D.cpp
    src/3d/animation/PoseSampler3D.cpp
    src/3d/animation/RootMotion3D.cpp
    src/3d/animation/ScriptNodes3D.cpp
    src/3d/animation/Skeleton3D.cpp
    src/3d/animation/SkeletonModifier3D.cpp
    src/3d/animation/SkeletonModifiers3D.cpp src/3d/animation/SkeletonRest3D.cpp
    src/3d/animation/SkeletonValues3D.cpp
    src/3d/animation/Skeletons3DService.cpp
    src/3d/animation/Skin3D.cpp
    src/3d/animation/SkinWeights3D.cpp
    src/3d/animation/Skinning3D.cpp
    src/3d/animation/SplineIk3D.cpp
    src/3d/animation/SpringBones3D.cpp
    src/3d/animation/Timeline3D.cpp
    src/3d/animation/TimelinePlayer3D.cpp
    src/3d/animation/TimelinePlayers3DService.cpp
    src/3d/animation/Timelines3DService.cpp
    src/3d/animation/Track3D.cpp
    src/3d/animation/TrackedBody3D.cpp src/3d/animation/TrackedFace3D.cpp src/3d/animation/TrackedHand3D.cpp
    src/3d/animation/TwistDistribution3D.cpp
    src/3d/animation/TwoBoneIk3D.cpp
)
# The 3D renderer also draws the particles, trails and ribbons of 3D.
haylen_add_plugin(haylen.graphics3d CLASS haylen::graphics3d::Graphics3DPlugin HEADER haylen/3d/graphics/Graphics3DPlugin.hpp NEEDS haylen.gltf haylen.animation3d LIBRARIES haylen-fast-float haylen-mikktspace haylen-meshoptimizer haylen-xatlas ZLIB::ZLIB libzstd_static SOURCES
    src/3d/procedural/TextureGraphParser3D.cpp
    src/3d/procedural/TextureNoise3D.cpp
    src/3d/procedural/TextureOperations3D.cpp
    src/3d/procedural/TexturePattern3D.cpp
    src/3d/procedural/TexturePatterns3D.cpp
    src/3d/procedural/TexturePicture3D.cpp
    src/3d/procedural/TextureProgram3D.cpp
    src/3d/graphics/Afterimage3D.cpp
    src/3d/graphics/AmbientOcclusion3D.cpp
    src/3d/graphics/Anchor3D.cpp
    src/3d/graphics/AirOptics3D.cpp
    src/3d/graphics/AirTables3D.cpp
    src/3d/graphics/AnchorProbes3D.cpp
    src/3d/graphics/AntialiasingMaterial3D.cpp
    src/3d/graphics/Antialiasings3DService.cpp
    src/3d/graphics/Ascii3D.cpp
    src/3d/graphics/AtlasModel3D.cpp
    src/3d/graphics/Bend3D.cpp
    src/3d/graphics/Billboard3D.cpp
    src/3d/graphics/BillboardInstance3D.cpp
    src/3d/graphics/BillboardKit3D.cpp
    src/3d/graphics/Bloom3D.cpp
    src/3d/graphics/Blur3D.cpp
    src/3d/graphics/Camera3D.cpp
    src/3d/graphics/CameraChecks3D.cpp
    src/3d/graphics/CameraPrograms3D.cpp
    src/3d/graphics/CameraControl3D.cpp
    src/3d/graphics/CameraEffect3D.cpp
    src/3d/graphics/CameraShake3D.cpp
    src/3d/graphics/CameraComponent3D.cpp
    src/3d/graphics/Captions3D.cpp
    src/3d/graphics/CameraTransition3D.cpp
    src/3d/graphics/Cameras3DService.cpp
    src/3d/graphics/CasterDrawer3D.cpp
    src/3d/graphics/CellShelves3D.cpp
    src/3d/graphics/CellViews3D.cpp
    src/3d/graphics/ClipCap3D.cpp
    src/3d/graphics/ClipCapDrawer3D.cpp
    src/3d/graphics/ClipGroupComponent3D.cpp
    src/3d/graphics/ClipGroups3D.cpp
    src/3d/graphics/ClipOwners3D.cpp
    src/3d/graphics/ClipPlanes3D.cpp
    src/3d/graphics/CloudDrawer3D.cpp
    src/3d/graphics/CloudLayers3D.cpp
    src/3d/graphics/CloudVolumes3D.cpp
    src/3d/graphics/ColorLook3D.cpp
    src/3d/graphics/ColorPass3D.cpp
    src/3d/graphics/ColorVision3D.cpp
    src/3d/graphics/ContactShadows3D.cpp
    src/3d/graphics/ContractAntialiasing3D.cpp
    src/3d/graphics/ContractPickSource3D.cpp
    src/3d/graphics/ContractShader3D.cpp
    src/3d/graphics/ContractViewEffect3D.cpp
    src/3d/graphics/Copies3D.cpp
    src/3d/graphics/CopyBlocks3D.cpp
    src/3d/graphics/CopyCulling3D.cpp
    src/3d/graphics/Crt3D.cpp
    src/3d/graphics/DebugDraw3D.cpp
    src/3d/graphics/DebugLineDrawer3D.cpp
    src/3d/graphics/DebugShapes3D.cpp
    src/3d/graphics/DebugLines3D.cpp
    src/3d/graphics/DebugViewDrawer3D.cpp
    src/3d/graphics/DecalAtlas3D.cpp
    src/3d/graphics/DecalComponent3D.cpp
    src/3d/graphics/Deformations3D.cpp
    src/3d/graphics/Denoiser3D.cpp
    src/3d/graphics/DepthOfField3D.cpp
    src/3d/graphics/Degradations3D.cpp
    src/3d/graphics/DepthPyramid3D.cpp
    src/3d/graphics/DetailLevels3D.cpp
    src/3d/graphics/DeviceSupport3D.cpp
    src/3d/graphics/DrawBinder3D.cpp
    src/3d/graphics/DrawItem3D.cpp
    src/3d/graphics/DrawOptions3D.cpp
    src/3d/graphics/EdgeLines3D.cpp
    src/3d/graphics/EffectMaterial3D.cpp
    src/3d/graphics/EnvironmentBaker3D.cpp
    src/3d/graphics/EnvironmentComponent3D.cpp
    src/3d/graphics/EyeDome3D.cpp
    src/3d/graphics/FaceSorter3D.cpp
    src/3d/graphics/Features3D.cpp
    src/3d/graphics/FogGrid3D.cpp
    src/3d/graphics/FogVolumeComponent3D.cpp
    src/3d/graphics/FlashReduction3D.cpp
    src/3d/graphics/FlyControl3D.cpp
    src/3d/graphics/FollowControl3D.cpp
    src/3d/graphics/Fur3D.cpp
    src/3d/graphics/FrustumCut3D.cpp
    src/3d/graphics/Fxaa3D.cpp
    src/3d/graphics/Gizmo3D.cpp
    src/3d/graphics/Glitch3D.cpp
    src/3d/graphics/GltfClouds3D.cpp
    src/3d/graphics/GltfEnvironment3D.cpp
    src/3d/graphics/GltfProbes3D.cpp
    src/3d/graphics/GltfSounds3D.cpp
    src/3d/graphics/GltfMaterialReader3D.cpp
    src/3d/graphics/GltfMeshReader3D.cpp
    src/3d/graphics/GltfPixels3D.cpp
    src/3d/graphics/GltfPointSource3D.cpp
    src/3d/graphics/GltfProcedurals3D.cpp
    src/3d/graphics/GltfTexturePrograms3D.cpp
    src/3d/graphics/GltfVertices3D.cpp
    src/3d/graphics/GltfSplats3D.cpp
    src/3d/graphics/GltfStrokes3D.cpp
    src/3d/graphics/Graphics3DPlugin.cpp
    src/3d/graphics/Halftone3D.cpp
    src/3d/graphics/ImageTransitions3D.cpp
    src/3d/graphics/Impostor3D.cpp
    src/3d/graphics/ImpostorBakes3D.cpp
    src/3d/graphics/ImpostorCaptures3D.cpp
    src/3d/graphics/ImpostorMaterial3D.cpp
    src/3d/graphics/ImpostorViews3D.cpp
    src/3d/graphics/InstanceAssembly3D.cpp
    src/3d/graphics/InstanceAttributes3D.cpp
    src/3d/graphics/InstanceCulling3D.cpp
    src/3d/graphics/Lens3D.cpp
    src/3d/graphics/GuiPanel3D.cpp
    src/3d/graphics/GuiPanelComponent3D.cpp
    src/3d/graphics/GuiPanelShape3D.cpp
    src/3d/graphics/GuiPanels3D.cpp
    src/3d/graphics/GuiPanels3DService.cpp
    src/3d/graphics/LensFlares3D.cpp
    src/3d/graphics/LightComponent3D.cpp
    src/3d/graphics/LightClusters3D.cpp
    src/3d/graphics/LightCulling3D.cpp
    src/3d/graphics/LightLayers3D.cpp
    src/3d/graphics/LightProbeGridComponent3D.cpp
    src/3d/graphics/LightProbeGrids3D.cpp
    src/3d/graphics/LiveProbes3D.cpp
    src/3d/graphics/LightShafts3D.cpp
    src/3d/graphics/LinearTints3D.cpp
    src/3d/graphics/LightmapBake3D.cpp
    src/3d/graphics/LightmapBakes3D.cpp
    src/3d/graphics/LightmapFilter3D.cpp
    src/3d/graphics/LightmapSeams3D.cpp
    src/3d/graphics/LightmapTexels3D.cpp
    src/3d/graphics/LineComponent3D.cpp
    src/3d/graphics/LineData3D.cpp
    src/3d/graphics/LineMesher3D.cpp
    src/3d/graphics/Lines3D.cpp
    src/3d/graphics/LodGroupComponent3D.cpp
    src/3d/graphics/LodGroups3D.cpp
    src/3d/graphics/LodLevels3D.cpp
    src/3d/graphics/LodPrograms3D.cpp
    src/3d/graphics/MapTexture3D.cpp
    src/3d/graphics/MarchingMesh3D.cpp
    src/3d/graphics/MaskDrawer3D.cpp
    src/3d/graphics/Material3D.cpp
    src/3d/graphics/MaterialFile3D.cpp
    src/3d/graphics/MaterialGraph3D.cpp
    src/3d/graphics/MaterialPasses3D.cpp
    src/3d/graphics/MaterialPointer3D.cpp
    src/3d/graphics/MaterialPresets3D.cpp
    src/3d/graphics/MaterialTrack3D.cpp
    src/3d/graphics/Materials3DService.cpp
    src/3d/graphics/Mesh3D.cpp
    src/3d/graphics/MeshComponent3D.cpp
    src/3d/graphics/MeshData3D.cpp
    src/3d/graphics/MaterialBlocks3D.cpp
    src/3d/graphics/MeshDeformation3D.cpp
    src/3d/graphics/MeshMotion3D.cpp
    src/3d/graphics/MeshEdges3D.cpp
    src/3d/graphics/MeshInspector3D.cpp
    src/3d/graphics/MeshPicking3D.cpp
    src/3d/graphics/MeshPool3D.cpp
    src/3d/graphics/MeshStream3D.cpp
    src/3d/graphics/MeshBooleans3D.cpp
    src/3d/graphics/MemoryPointSource3D.cpp
    src/3d/graphics/MeshTools3D.cpp
    src/3d/graphics/LightProbes3DService.cpp
    src/3d/graphics/LightProfiles3DService.cpp
    src/3d/graphics/Meshes3DService.cpp
    src/3d/graphics/Mirror3D.cpp
    src/3d/graphics/Model3D.cpp
    src/3d/graphics/ModelAtlas3D.cpp
    src/3d/graphics/ModelData3D.cpp
    src/3d/graphics/ModelMerger3D.cpp
    src/3d/graphics/ModelMeter3D.cpp
    src/3d/graphics/ModelShape3D.cpp
    src/3d/graphics/ModelInstancer3D.cpp
    src/3d/graphics/ModelCopies3D.cpp
    src/3d/graphics/ModelPrefabs3D.cpp
    src/3d/graphics/ModelExport3D.cpp
    src/3d/graphics/ModelExporter3D.cpp
    src/3d/graphics/ModelReach3D.cpp
    src/3d/graphics/ModelScene3D.cpp
    src/3d/graphics/ModelMeshes3D.cpp
    src/3d/graphics/ModelMaterials3D.cpp
    src/3d/graphics/ModelClips3D.cpp
    src/3d/graphics/ModelAccessors3D.cpp
    src/3d/graphics/ModelNodes3D.cpp
    src/3d/graphics/ModelObjects3D.cpp
    src/3d/graphics/ModelParts3D.cpp
    src/3d/graphics/ModelSounds3D.cpp
    src/3d/graphics/ModelVideos3D.cpp
    src/3d/graphics/ModelVoices3D.cpp
    src/3d/graphics/Models3DService.cpp
    src/3d/graphics/BehaviorPose3D.cpp
    src/3d/graphics/ModelBehaviorTarget3D.cpp
    src/3d/graphics/BehaviorComponent3D.cpp
    src/3d/graphics/BehaviorOperations3DService.cpp
    src/3d/graphics/ContractBehaviorCall3D.cpp
    src/3d/graphics/ContractBehaviorOperation3D.cpp
    src/3d/graphics/Behavior3D.cpp
    src/3d/graphics/ModelView3D.cpp
    src/3d/graphics/MotionBlur3D.cpp
    src/3d/graphics/NodePointers3D.cpp
    src/3d/graphics/ObliqueView3D.cpp
    src/3d/graphics/OccluderMesh3D.cpp
    src/3d/graphics/OcclusionBuffer3D.cpp
    src/3d/graphics/OrbitControl3D.cpp
    src/3d/graphics/PathPace3D.cpp
    src/3d/graphics/PathTracer3D.cpp
    src/3d/graphics/PathTracing3D.cpp
    src/3d/graphics/PickSources3DService.cpp
    src/3d/graphics/Pixelation3D.cpp
    src/3d/graphics/PluginCameraControl3D.cpp
    src/3d/graphics/Pointer3D.cpp
    src/3d/graphics/PointerComponent3D.cpp
    src/3d/graphics/PointerTarget3D.cpp
    src/3d/graphics/Outline3D.cpp
    src/3d/graphics/PanoramaCapture3D.cpp
    src/3d/graphics/PartInstance3D.cpp
    src/3d/graphics/Parameters3D.cpp
    src/3d/graphics/Parameters3DService.cpp
    src/3d/graphics/Passes3DService.cpp
    src/3d/graphics/PlanarCamera3D.cpp
    src/3d/graphics/PointCloud3D.cpp
    src/3d/graphics/PointCloudBody3D.cpp
    src/3d/graphics/PointCloudComponent3D.cpp
    src/3d/graphics/PointCloudData3D.cpp
    src/3d/graphics/PointCloudKit3D.cpp
    src/3d/graphics/PointComponent3D.cpp
    src/3d/graphics/PointData3D.cpp
    src/3d/graphics/PointImage3D.cpp
    src/3d/graphics/PointListCheck3D.cpp
    src/3d/graphics/PointMesher3D.cpp
    src/3d/graphics/PointNodes3D.cpp
    src/3d/graphics/PointOctree3D.cpp
    src/3d/graphics/PointPacker3D.cpp
    src/3d/graphics/PointPlanner3D.cpp
    src/3d/graphics/PointPool3D.cpp
    src/3d/graphics/Points3D.cpp
    src/3d/graphics/PointScale3D.cpp
    src/3d/graphics/PostChain3D.cpp
    src/3d/graphics/PostEffects3DService.cpp
    src/3d/graphics/Posterize3D.cpp
    src/3d/graphics/PostMaterial3D.cpp
    src/3d/graphics/Primitives3D.cpp
    src/3d/graphics/ProbeFaces3D.cpp
    src/3d/graphics/ProbeRays3D.cpp
    src/3d/graphics/ProbeTiles3D.cpp
    src/3d/graphics/Quality3D.cpp
    src/3d/graphics/QualityChanges3D.cpp
    src/3d/graphics/QualityController3D.cpp
    src/3d/graphics/RadialBlur3D.cpp
    src/3d/graphics/RadianceVolume3D.cpp
    src/3d/graphics/RadianceVolumes3D.cpp
    src/3d/graphics/RailControl3D.cpp
    src/3d/graphics/ReflectionProbeComponent3D.cpp
    src/3d/graphics/ReflectionProbes3D.cpp
    src/3d/graphics/RendererExtensions3D.cpp
    src/3d/graphics/RendererState3D.cpp
    src/3d/graphics/RenderSettings3D.cpp
    src/3d/graphics/RenderWorld3D.cpp
    src/3d/graphics/RenderWorldPart3D.cpp
    src/3d/graphics/RenderWorlds3DService.cpp
    src/3d/graphics/RgbdLight3D.cpp
    src/3d/graphics/Renderer3D.cpp
    src/3d/graphics/RestingModel3D.cpp
    src/3d/graphics/RepeatSizes3D.cpp
    src/3d/graphics/SceneDepth3D.cpp
    src/3d/graphics/SceneDepthPass3D.cpp
    src/3d/graphics/SceneTransition3D.cpp
    src/3d/graphics/ScreenGlobalIllumination3D.cpp
    src/3d/graphics/ScreenPass3D.cpp
    src/3d/graphics/ScreenReflections3D.cpp
    src/3d/graphics/ScreenShadowDrawer3D.cpp
    src/3d/graphics/ScreenShadows3D.cpp
    src/3d/graphics/ScreenTrace3D.cpp
    src/3d/graphics/SessionViews3D.cpp
    src/3d/graphics/ShaderEffect3D.cpp
    src/3d/graphics/Shaders3D.cpp
    src/3d/graphics/ShadingRates3D.cpp
    src/3d/graphics/ShadowAtlas3D.cpp
    src/3d/graphics/ShadowCache3D.cpp
    src/3d/graphics/ShadowMaps3D.cpp
    src/3d/graphics/ShadowPlanner3D.cpp
    src/3d/graphics/ShadowVolume3D.cpp
    src/3d/graphics/ShieldHits3D.cpp
    src/3d/graphics/SkyDrawer3D.cpp
    src/3d/graphics/SkyLights3D.cpp
    src/3d/graphics/Smaa3D.cpp
    src/3d/graphics/SkyBodies3D.cpp
    src/3d/graphics/SkyShader3D.cpp
    src/3d/graphics/SkySight3D.cpp
    src/3d/graphics/SplatData3D.cpp
    src/3d/graphics/SplatDrawer3D.cpp
    src/3d/graphics/SplatKeys3D.cpp
    src/3d/graphics/SplatLayer3D.cpp
    src/3d/graphics/SplatOrder3D.cpp
    src/3d/graphics/SplatOrders3D.cpp
    src/3d/graphics/SplatSorter3D.cpp
    src/3d/graphics/Splats3D.cpp
    src/3d/graphics/SpzReader3D.cpp
    src/3d/graphics/Sprite3D.cpp
    src/3d/graphics/SpriteComponent3D.cpp
    src/3d/graphics/StreamedMesh3D.cpp
    src/3d/graphics/StrokeBody3D.cpp
    src/3d/graphics/StrokeKit3D.cpp
    src/3d/graphics/Substitutes3D.cpp
    src/3d/graphics/SurfaceDrawer3D.cpp
    src/3d/graphics/SurfaceMask3D.cpp
    src/3d/graphics/SunShift3D.cpp
    src/3d/graphics/SurfaceNeeds3D.cpp
    src/3d/graphics/SurfacePicks3D.cpp
    src/3d/graphics/SurfacePipelines3D.cpp
    src/3d/graphics/SurfaceVariants3D.cpp
    src/3d/graphics/SvgExport3D.cpp
    src/3d/graphics/SvgExporter3D.cpp
    src/3d/graphics/SvgWriter3D.cpp
    src/3d/graphics/TangentSpace3D.cpp
    src/3d/graphics/TargetDepth3D.cpp
    src/3d/graphics/TemporalAntialiasing3D.cpp
    src/3d/graphics/Text3D.cpp
    src/3d/graphics/TextComponent3D.cpp
    src/3d/graphics/TextMesher3D.cpp
    src/3d/graphics/TextPath3D.cpp
    src/3d/graphics/TimeOfDayComponent3D.cpp
    src/3d/graphics/ToneVariants3D.cpp
    src/3d/graphics/TraceMaterials3D.cpp
    src/3d/graphics/TraceMesh3D.cpp
    src/3d/graphics/TraceMeshes3D.cpp
    src/3d/graphics/TraceScene3D.cpp
    src/3d/graphics/TraceTextures3D.cpp
    src/3d/graphics/TilePlace3D.cpp
    src/3d/graphics/ToneMappings3DService.cpp
    src/3d/graphics/TransparencyDrawer3D.cpp
    src/3d/graphics/VertexLayout3D.cpp
    src/3d/graphics/SoundTrack3D.cpp
    src/3d/graphics/VideoTrack3D.cpp
    src/3d/graphics/ViewCaptures3D.cpp
    src/3d/graphics/ViewCells3D.cpp
    src/3d/graphics/ViewCulling3D.cpp
    src/3d/graphics/ViewFog3D.cpp
    src/3d/graphics/ViewImages3D.cpp
    src/3d/graphics/ViewLights3D.cpp
    src/3d/graphics/ViewOutput3D.cpp
    src/3d/graphics/ViewPaths3D.cpp
    src/3d/graphics/ViewPlanner3D.cpp
    src/3d/graphics/ViewPreparations3D.cpp
    src/3d/graphics/ViewRays3D.cpp
    src/3d/graphics/ViewFace3D.cpp
    src/3d/graphics/ViewGizmo3D.cpp
    src/3d/graphics/Underwater3D.cpp
    src/3d/graphics/VertexAnimation3D.cpp
    src/3d/graphics/VertexAnimationBaker3D.cpp
    src/3d/graphics/VertexAnimationData3D.cpp
    src/3d/graphics/VertexAnimationFile3D.cpp
    src/3d/graphics/ViewReadiness3D.cpp
    src/3d/graphics/ViewState3D.cpp
    src/3d/graphics/ViewStillness3D.cpp
    src/3d/graphics/Volume3D.cpp
    src/3d/graphics/VolumeComponent3D.cpp
    src/3d/graphics/VolumeData3D.cpp
    src/3d/graphics/VolumeImage3D.cpp
    src/3d/graphics/VolumeKit3D.cpp
    src/3d/graphics/VolumeSpaces3D.cpp
    src/3d/graphics/VolumeTables3D.cpp
    src/3d/graphics/VolumeTransfer3D.cpp
    src/3d/graphics/VertexCodec3D.cpp
    src/3d/graphics/ViewLight3D.cpp
    src/3d/graphics/ViewEffects3DService.cpp
    src/3d/graphics/Views3DService.cpp
    src/3d/graphics/VoxelBlocks3D.cpp
    src/3d/graphics/VoxelGlobalIllumination3D.cpp
    src/3d/graphics/Water3D.cpp
    src/3d/graphics/WaterCaustics3D.cpp
    src/3d/graphics/WaterDetail3D.cpp
    src/3d/graphics/WaterFlow3D.cpp
    src/3d/graphics/WaterKit3D.cpp
    src/3d/graphics/WaterMirror3D.cpp
    src/3d/graphics/WaterUniforms3D.cpp
    src/3d/graphics/WaterWake3D.cpp
    src/3d/graphics/WorldChanges3D.cpp
    src/3d/graphics/WorldInspector3D.cpp
    src/3d/graphics/NodeDrawings3D.cpp
    src/3d/graphics/Visibility3D.cpp
    src/3d/graphics/VisibilityComponent3D.cpp
    src/3d/graphics/WorldEffects3D.cpp
    src/3d/graphics/WorldLight3D.cpp
    src/3d/graphics/WorldPointers3D.cpp
    src/3d/graphics/Wind3D.cpp
    src/3d/graphics/WorldRecords3D.cpp
    src/3d/graphics/WornMaterials3D.cpp
    src/3d/graphics/WrittenCopies3D.cpp
    src/3d/graphics/XrControllers3D.cpp
    src/3d/graphics/XrHands3D.cpp
    src/3d/graphics/XrRuntimeModels3D.cpp
)
haylen_add_plugin(haylen.procedural3d CLASS haylen::procedural3d::Procedural3DPlugin HEADER haylen/3d/procedural/Procedural3DPlugin.hpp NEEDS haylen.graphics3d SOURCES
    src/3d/graphics/MetaballMesh3D.cpp
    src/3d/procedural/Booleans3DService.cpp
    src/3d/procedural/GuardedBoolean3D.cpp
    src/3d/procedural/BuildingMesher3D.cpp
    src/3d/procedural/CityLayout3D.cpp
    src/3d/procedural/ConvexPlan3D.cpp
    src/3d/procedural/DistanceField3D.cpp
    src/3d/procedural/Erosion3D.cpp
    src/3d/procedural/GeneratorAnswers3D.cpp
    src/3d/procedural/GeneratorInputs3D.cpp
    src/3d/procedural/Generators3DService.cpp
    src/3d/procedural/Geometry3D.cpp
    src/3d/procedural/LSystem3D.cpp
    src/3d/procedural/MeshInputs3D.cpp
    src/3d/procedural/Metaballs3D.cpp
    src/3d/procedural/Procedural3DPlugin.cpp
    src/3d/procedural/SpaceColonization3D.cpp
    src/3d/procedural/SurfaceExtraction3D.cpp
    src/3d/procedural/SurfaceScatter3D.cpp
    src/3d/procedural/TileGrid3D.cpp
    src/3d/procedural/TileRuleSet3D.cpp
    src/3d/procedural/TreeMesher3D.cpp
    src/3d/procedural/TreeSkeleton3D.cpp
    src/3d/procedural/VoxelMesher3D.cpp
    src/3d/procedural/VoxelVolume3D.cpp
    src/3d/procedural/WaveFunctionCollapse3D.cpp)
haylen_add_plugin(haylen.procedural3d.manifold CLASS haylen::procedural3d::manifold::Manifold3DPlugin HEADER haylen/3d/procedural/manifold/Manifold3DPlugin.hpp NEEDS haylen.procedural3d LIBRARIES haylen-manifold SOURCES
    src/3d/procedural/manifold/Manifold3DPlugin.cpp
    src/3d/procedural/manifold/ManifoldBoolean3D.cpp)
haylen_add_plugin(haylen.physics3d CLASS haylen::physics3d::Physics3DPlugin HEADER haylen/3d/physics/Physics3DPlugin.hpp NEEDS haylen.gltf haylen.animation3d SOURCES
    src/3d/physics/Articulation3D.cpp
    src/3d/physics/ArticulationContacts3D.cpp
    src/3d/physics/ArticulationDynamics3D.cpp
    src/3d/physics/ArticulationIslands3D.cpp
    src/3d/physics/ArticulationSolver3D.cpp
    src/3d/physics/Backend3D.cpp
    src/3d/physics/BackendRegistry3D.cpp
    src/3d/physics/Backends3DService.cpp
    src/3d/physics/Bodies3DService.cpp
    src/3d/physics/Boat3D.cpp
    src/3d/physics/Body3D.cpp
    src/3d/physics/BodyComponent3D.cpp
    src/3d/physics/BodyEvents3D.cpp
    src/3d/physics/CastBodies3D.cpp
    src/3d/physics/Chain3D.cpp
    src/3d/physics/Character3D.cpp
    src/3d/physics/Characters3DService.cpp
    src/3d/physics/CharacterChecks3D.cpp
    src/3d/physics/CharacterGround3D.cpp
    src/3d/physics/CollisionCategories3D.cpp
    src/3d/physics/CollisionShape3D.cpp
    src/3d/physics/ComponentValues3D.cpp
    src/3d/physics/ContactListener3D.cpp
    src/3d/physics/ContactRules3D.cpp
    src/3d/physics/ContractBackend3D.cpp
    src/3d/physics/ContractCharacterMotion3D.cpp
    src/3d/physics/ContractContactFilter3D.cpp
    src/3d/physics/ContractRigidCharacterMotion3D.cpp
    src/3d/physics/ContractShape3D.cpp
    src/3d/physics/ContractSimulation3D.cpp
    src/3d/physics/ContractSoftBodyShape3D.cpp
    src/3d/physics/ContractTrackedVehicleMotion3D.cpp
    src/3d/physics/ContractTypes3D.cpp
    src/3d/physics/ContractWheeledVehicleMotion3D.cpp
    src/3d/physics/Explosion3D.cpp
    src/3d/physics/ForceField3D.cpp
    src/3d/physics/ForceFields3DService.cpp
    src/3d/physics/Fracture3D.cpp
    src/3d/physics/GltfGeometry3D.cpp
    src/3d/physics/GltfPhysics3D.cpp
    src/3d/physics/GltfPhysicsBuilder3D.cpp
    src/3d/physics/GltfPhysicsParser3D.cpp
    src/3d/physics/Grabber3D.cpp
    src/3d/physics/Hearing3D.cpp
    src/3d/physics/Joint3D.cpp
    src/3d/physics/Joints3DService.cpp
    src/3d/physics/JointValidator3D.cpp
    src/3d/physics/LentBackend3D.cpp
    src/3d/physics/LentCharacterMotion3D.cpp
    src/3d/physics/LentContactFilter3D.cpp
    src/3d/physics/LentRigidCharacterMotion3D.cpp
    src/3d/physics/LentShape3D.cpp
    src/3d/physics/LentSimulation3D.cpp
    src/3d/physics/LentSoftBodyShape3D.cpp
    src/3d/physics/LentTrackedVehicleMotion3D.cpp
    src/3d/physics/LentWheeledVehicleMotion3D.cpp
    src/3d/physics/Physics3DPlugin.cpp
    src/3d/physics/PhysicsGround3D.cpp
    src/3d/physics/PortableState3D.cpp
    src/3d/physics/PortableStateError3D.cpp
    src/3d/physics/QueryValidator3D.cpp
    src/3d/physics/Ragdoll3D.cpp
    src/3d/physics/RagdollModifier3D.cpp
    src/3d/physics/Ragdolls3DService.cpp
    src/3d/physics/RayBatch3D.cpp
    src/3d/physics/Raycast3D.cpp
    src/3d/physics/RigidCharacter3D.cpp
    src/3d/physics/Senses3D.cpp
    src/3d/physics/ShapeCast3D.cpp
    src/3d/physics/Sight3D.cpp
    src/3d/physics/Shapes3DService.cpp
  src/3d/physics/SoftBody3D.cpp
    src/3d/physics/SoftBodyShape3D.cpp
    src/3d/physics/SoundOcclusion3D.cpp
    src/3d/physics/SoundOcclusions3DService.cpp
    src/3d/physics/TrackedVehicle3D.cpp
    src/3d/physics/TreeWorlds3D.cpp
    src/3d/physics/Vehicle3D.cpp
    src/3d/physics/VehicleComponent3D.cpp
    src/3d/physics/VehicleHelper3D.cpp
    src/3d/physics/Vehicles3DService.cpp
    src/3d/physics/VehicleWheelComponent3D.cpp
    src/3d/physics/WheeledVehicle3D.cpp
    src/3d/physics/PhysicsWorld3D.cpp
    src/3d/physics/WorldPart3D.cpp
    src/3d/physics/Worlds3DService.cpp
    src/3d/physics/WorldSettings3D.cpp
    src/3d/physics/WorldSlots3D.cpp
)
haylen_add_plugin(haylen.physics3d.jolt CLASS haylen::physics3d::jolt::Jolt3DPlugin HEADER haylen/3d/physics/jolt/Jolt3DPlugin.hpp NEEDS haylen.physics3d LIBRARIES Jolt SOURCES
    src/3d/physics/jolt/Backend3D.cpp
    src/3d/physics/jolt/BodyEvents3D.cpp
    src/3d/physics/jolt/BodySettings3D.cpp
    src/3d/physics/jolt/CollisionShape3D.cpp
    src/3d/physics/jolt/ContactFilter3D.cpp
    src/3d/physics/jolt/ContactListCollector3D.cpp
    src/3d/physics/jolt/ContactRecorder3D.cpp
    src/3d/physics/jolt/DebugRenderer3D.cpp
    src/3d/physics/jolt/DynamicCharacter3D.cpp
    src/3d/physics/jolt/GroundReader3D.cpp
    src/3d/physics/jolt/IgnoredBodies3D.cpp
    src/3d/physics/jolt/InnerBodies3D.cpp
    src/3d/physics/jolt/JointRows3D.cpp
    src/3d/physics/jolt/Joints3D.cpp
    src/3d/physics/jolt/Jolt3DPlugin.cpp
    src/3d/physics/jolt/Layers3D.cpp
    src/3d/physics/jolt/Library3D.cpp
    src/3d/physics/jolt/Materials3D.cpp
    src/3d/physics/jolt/MotorAim3D.cpp
    src/3d/physics/jolt/Queries3D.cpp
    src/3d/physics/jolt/QueryFilter3D.cpp
    src/3d/physics/jolt/RayListCollector3D.cpp
    src/3d/physics/jolt/ShapeBuilder3D.cpp
    src/3d/physics/jolt/ShapeCastListCollector3D.cpp
    src/3d/physics/jolt/ShapeListCollector3D.cpp
    src/3d/physics/jolt/Simulation3D.cpp
    src/3d/physics/jolt/SoftBodies3D.cpp
    src/3d/physics/jolt/SoftBodyShape3D.cpp
    src/3d/physics/jolt/StartVelocities3D.cpp
    src/3d/physics/jolt/StateHasher3D.cpp
    src/3d/physics/jolt/StateReader3D.cpp
    src/3d/physics/jolt/StateWriter3D.cpp
    src/3d/physics/jolt/StepAllocator3D.cpp
    src/3d/physics/jolt/StepJobs3D.cpp
    src/3d/physics/jolt/TrackedConstraint3D.cpp
    src/3d/physics/jolt/VehicleConstraintBuilder3D.cpp
    src/3d/physics/jolt/VehicleGround3D.cpp
    src/3d/physics/jolt/VirtualCharacter3D.cpp
    src/3d/physics/jolt/WheeledConstraint3D.cpp
)
haylen_add_plugin(haylen.particles3d CLASS haylen::particles3d::Particles3DPlugin HEADER haylen/3d/particles/Particles3DPlugin.hpp NEEDS haylen.graphics3d haylen.physics3d haylen.procedural3d SOURCES
    src/3d/particles/BirthLog3D.cpp
    src/3d/particles/Cloth3D.cpp
    src/3d/particles/ClothShape3D.cpp
    src/3d/particles/ClothSolver3D.cpp
    src/3d/particles/Cloths3DService.cpp
    src/3d/particles/ParticleEffect3D.cpp
    src/3d/particles/EmissionClock3D.cpp
    src/3d/particles/ParticleEmitter3D.cpp
    src/3d/particles/EmitterCheck3D.cpp
    src/3d/particles/EmitterSimulation3D.cpp
    src/3d/particles/EmitterView3D.cpp
    src/3d/particles/Fluid3D.cpp
    src/3d/particles/FluidSolver3D.cpp
    src/3d/particles/Fluids3DService.cpp
    src/3d/particles/GpuCloth3D.cpp
    src/3d/particles/GpuEmitter3D.cpp
    src/3d/particles/GpuFluid3D.cpp
    src/3d/particles/GpuSimulation3D.cpp
    src/3d/particles/HeightField3D.cpp
    src/3d/particles/MeshShape3D.cpp
    src/3d/particles/ParticleKit3D.cpp
    src/3d/particles/ParticleLook3D.cpp
    src/3d/particles/ParticleMotion3D.cpp
    src/3d/particles/ParticleStore3D.cpp
    src/3d/particles/Particles3DPlugin.cpp
    src/3d/particles/ParticlesComponent3D.cpp
    src/3d/particles/RibbonMesh3D.cpp
    src/3d/particles/SpawnShape3D.cpp
    src/3d/particles/ParticleSystem3D.cpp
    src/3d/particles/Trail3D.cpp
    src/3d/particles/VectorField3D.cpp)
haylen_add_plugin(haylen.navigation3d CLASS haylen::navigation3d::Navigation3DPlugin HEADER haylen/3d/navigation/Navigation3DPlugin.hpp SOURCES
    src/3d/navigation/Agent3D.cpp
    src/3d/navigation/AgentComponent3D.cpp
    src/3d/navigation/Backend3D.cpp
    src/3d/navigation/BackendRegistry3D.cpp
    src/3d/navigation/Backends3DService.cpp
    src/3d/navigation/ContractBackend3D.cpp
    src/3d/navigation/ContractCrowd3D.cpp
    src/3d/navigation/ContractNavMesh3D.cpp
    src/3d/navigation/ContractTypes3D.cpp
    src/3d/navigation/Crowd3D.cpp
    src/3d/navigation/Graph3D.cpp
    src/3d/navigation/GraphSearch3D.cpp
    src/3d/navigation/LentBackend3D.cpp
    src/3d/navigation/LentCrowd3D.cpp
    src/3d/navigation/LentNavMesh3D.cpp
    src/3d/navigation/NavMesh3D.cpp
    src/3d/navigation/NavMeshBackend3D.cpp
    src/3d/navigation/NavMeshes3DService.cpp
    src/3d/navigation/NavMeshSettings3D.cpp
    src/3d/navigation/NavQueryFilter3D.cpp
    src/3d/navigation/NavVolume3D.cpp
    src/3d/navigation/NavVolumeState3D.cpp
    src/3d/navigation/Navigation3DPlugin.cpp
    src/3d/navigation/NavigationDrawing3D.cpp
    src/3d/navigation/ObstacleComponent3D.cpp
    src/3d/navigation/PlacedDrawing3D.cpp
    src/3d/navigation/SourceGeometry3D.cpp
    src/3d/navigation/SteeringAgent3D.cpp
    src/3d/navigation/TeleportArc3D.cpp
    src/3d/navigation/TreeMeshes3D.cpp
    src/3d/navigation/VolumeBaker3D.cpp
    src/3d/navigation/VolumeSearch3D.cpp
    src/3d/navigation/Wanderer3D.cpp
    src/3d/navigation/WorldMeshes3D.cpp
)
haylen_add_plugin(haylen.navigation3d.recast CLASS haylen::navigation3d::recast::Recast3DPlugin HEADER haylen/3d/navigation/recast/Recast3DPlugin.hpp NEEDS haylen.navigation3d LIBRARIES haylen-recast libzstd_static SOURCES
    src/3d/navigation/recast/AreaFilter3D.cpp
    src/3d/navigation/recast/Backend3D.cpp
    src/3d/navigation/recast/CrowdBackend3D.cpp
    src/3d/navigation/recast/CrowdState3D.cpp
    src/3d/navigation/recast/LayerCodec3D.cpp
    src/3d/navigation/recast/NavMeshBackend3D.cpp
    src/3d/navigation/recast/NavMeshFile3D.cpp
    src/3d/navigation/recast/NavMeshState3D.cpp
    src/3d/navigation/recast/NearestPolygon3D.cpp
    src/3d/navigation/recast/PolygonValidator3D.cpp
    src/3d/navigation/recast/RandomPoints3D.cpp
    src/3d/navigation/recast/Recast3DPlugin.cpp
    src/3d/navigation/recast/TileAssembler3D.cpp
    src/3d/navigation/recast/TileBaker3D.cpp
    src/3d/navigation/recast/TileGrid3D.cpp
    src/3d/navigation/recast/TileIndex3D.cpp
)
# The terrains draw through the 3D renderer and give their ground to the physics and the navigation meshes of an app that keeps them.
haylen_add_plugin(haylen.terrain3d CLASS haylen::terrain3d::Terrain3DPlugin HEADER haylen/3d/terrain/Terrain3DPlugin.hpp NEEDS haylen.graphics3d CALLS haylen.physics3d haylen.navigation3d SOURCES
    src/3d/terrain/ContractTileSource3D.cpp
    src/3d/terrain/Terrain3D.cpp
    src/3d/terrain/Terrain3DPlugin.cpp
    src/3d/terrain/TerrainChunks3D.cpp
    src/3d/terrain/TerrainComponent3D.cpp
    src/3d/terrain/TerrainFile3D.cpp
    src/3d/terrain/TerrainGround3D.cpp
    src/3d/terrain/TerrainLod3D.cpp
    src/3d/terrain/TerrainMorph3D.cpp
    src/3d/terrain/TerrainScatter3D.cpp
    src/3d/terrain/TerrainSource3D.cpp
    src/3d/terrain/TerrainStream3D.cpp
    src/3d/terrain/TerrainSurface3D.cpp
    src/3d/terrain/TerrainTiles3D.cpp
    src/3d/terrain/Terrains3DService.cpp
    src/3d/terrain/TileMap3D.cpp
    src/3d/terrain/TileMapBake3D.cpp
    src/3d/terrain/TileMapBatches3D.cpp
    src/3d/terrain/TileMapColliders3D.cpp
    src/3d/terrain/TileMapComponent3D.cpp
    src/3d/terrain/TileMapFile3D.cpp
    src/3d/terrain/TileMaps3DService.cpp
    src/3d/terrain/TileOrientation3D.cpp
    src/3d/terrain/TileSources3D.cpp
    src/3d/terrain/TileSources3DService.cpp
    src/3d/terrain/Tileset3D.cpp
    src/3d/terrain/TilesetFile3D.cpp
    src/3d/terrain/Tilesets3DService.cpp
)
haylen_add_plugin(haylen.audio.miniaudio CLASS haylen::audio::MiniaudioPlugin HEADER haylen/audio/MiniaudioPlugin.hpp LIBRARIES haylen-miniaudio SOURCES
    src/audio/MiniaudioDecoder.cpp
    src/audio/MiniaudioPlugin.cpp
    src/audio/MiniaudioStream.cpp
)
haylen_add_plugin(haylen.audio.vorbis CLASS haylen::audio::VorbisPlugin HEADER haylen/audio/VorbisPlugin.hpp LIBRARIES haylen-stb-vorbis SOURCES
    src/audio/VorbisDecoder.cpp
    src/audio/VorbisPlugin.cpp
    src/audio/VorbisStream.cpp
)
haylen_add_plugin(haylen.audio.opus CLASS haylen::audio::OpusPlugin HEADER haylen/audio/OpusPlugin.hpp LIBRARIES haylen-opus SOURCES
    src/audio/OggPacketReader.cpp
    src/audio/OpusDecoder.cpp
    src/audio/OpusPlugin.cpp
    src/audio/OpusStream.cpp
)
# A build without the data channels of WebRTC keeps the plugin, which provides nothing there, so the list of the plugins is the same on every platform.
if(HAYLEN_DATA_CHANNELS)
  set(webrtc_libraries haylen-datachannel)
  set(webrtc_sources
      src/net/webrtc/WebRtcConnection.cpp
      src/net/webrtc/WebRtcConnections.cpp
      src/net/webrtc/WebRtcPlugin.cpp
      src/net/webrtc/WebRtcWire.cpp
  )
else()
  set(webrtc_libraries)
  set(webrtc_sources src/net/unavailable/WebRtcPlugin.cpp)
endif()
haylen_add_plugin(haylen.net.webrtc CLASS haylen::net::WebRtcPlugin HEADER haylen/net/WebRtcPlugin.hpp LIBRARIES ${webrtc_libraries} SOURCES ${webrtc_sources})
haylen_add_built_in_plugins()

# The shader packages of 2D, in the folder `2d`, the filters of the composition of the frame and the conversion of the frames of streams, which every renderer shares, are embedded in the engine, since every app draws through them, and every source declares the variants it compiles with.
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
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/field.glsl" SYMBOL getFieldShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/progressive.glsl" SYMBOL getProgressiveShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/recolor.glsl" SYMBOL getRecolorShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/composite.glsl" SYMBOL getCompositeShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/filter.glsl" SYMBOL getFilterShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/stream.glsl" SYMBOL getStreamShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/texels.glsl" SYMBOL getTexelsShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/algorithms.glsl" SYMBOL getAlgorithmsShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/compression.glsl" SYMBOL getCompressionShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/effect.glsl" SYMBOL getEffectShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/light.glsl" SYMBOL getLightShader)
haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/2d/particles2d.glsl" SYMBOL getParticles2DShader)

# The shader packages of 3D are files that the SDK installs while the build holds the plugin of 3D graphics, of which every app carries the variants that the features of 3D it declares need.
if(HAYLEN_PLUGIN_GRAPHICS3D)
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/mesh3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/weighted3d.glsl")
  foreach(surface bend3d terrain3d water3d foliage3d fur3d contour3d impostor3d octahedral3d particle3d trail3d vertexanimation3d volume3d sprite3d text3d line3d point3d pointcloud3d wire3d retro3d values3d)
    haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/${surface}.glsl")
  endforeach()
  foreach(material effects3d energy3d)
    haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/materials/${material}.glsl")
  endforeach()
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/cloth3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/fluid3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/particles3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/splat3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/splatsort3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/metaballs3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/waterwaves3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/watercaustics3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/waterwake3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/shadowtiles3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/clusters3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/foggrid3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/decals3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/probe3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/impostorbake3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/preskin3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/culling3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/pathtrace3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/tracetextures3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/lightprobes3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/lightmapbake3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/voxels3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/resolve3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/occlusion3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/denoise3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/contact3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/reflection3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/history3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/shadingrate3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/screenshadows3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/sky3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/skymotion3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/environment3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/atmosphere3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/clouds3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/cloudvolumes3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/anchor3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/scenedepth3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/debug3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/inspect3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/transition3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/lens3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/library3d.glsl" SYMBOL getLibrary3DShader)
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/exposure3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/eyelight3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/taa3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/fxaa3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/smaa3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/scale3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/mask3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/present3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/flare3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/outline3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/shafts3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/bloom3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/camera3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/flash3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/colorvision3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/afterimage3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/ascii3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/blur3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/colorlook3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/crt3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/edgelines3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/eyedome3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/glitch3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/halftone3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/mirror3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/pixelation3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/posterize3d.glsl")
  haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/underwater3d.glsl")
  foreach(curve agx aces reinhard cineon neutral none)
    haylen_compile_shader(haylen-engine SOURCE "${shader_dir}/3d/post/tone/${curve}.glsl" FILE "tone3d-${curve}")
  endforeach()
endif()
get_target_property(haylen_shader_files haylen-engine HAYLEN_SHADER_FILES)
haylen_keep_shader_packages("${HAYLEN_SHADERS_DIR}" ${haylen_shader_files})
haylen_join_shaders(haylen-shaders haylen-engine)
haylen_join_shader_files(haylen-shader-files haylen-engine)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/fonts/roboto-medium.ttf" getDefaultFont)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/fonts/space-mono-regular.ttf" getMonospaceFont)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/ltc-ggx.bin" getLtcTable)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/plural-rules.json" getPluralRules)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/highlight/lua.json" getLuaHighlightRules)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/highlight/json.json" getJsonHighlightRules)
haylen_embed_file(haylen-engine "${CMAKE_CURRENT_SOURCE_DIR}/data/highlight/shader.json" getShaderHighlightRules)
haylen_embed_file(haylen-engine "${budoux_SOURCE_DIR}/budoux/models/th.json" getThaiPhraseModel)
haylen_license(cldr NAME "Unicode CLDR" SPDX Unicode-3.0 FILES "${CMAKE_CURRENT_SOURCE_DIR}/data/cldr-license.txt" TARGETS haylen-engine haylen-cldr)
haylen_license(roboto NAME "Roboto" SPDX Apache-2.0 FILES "${CMAKE_CURRENT_SOURCE_DIR}/fonts/roboto-license.txt" TARGETS haylen-engine)
haylen_license(space-mono NAME "Space Mono" SPDX OFL-1.1 FILES "${CMAKE_CURRENT_SOURCE_DIR}/fonts/space-mono-license.txt" TARGETS haylen-engine)

haylen_enable_warnings(haylen-engine)
haylen_enable_coverage(haylen-engine)

haylen_add_gpu_library()

# Every program that links the engine on Linux links with lld, the linker of Linux builds, which reads the intermediate code of a Release SDK, also in a project that adds the engine or finds its SDK.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(haylen-engine INTERFACE -fuse-ld=lld)
endif()

# Android before API 29 keeps thread-local variables in emulated storage, which the compile uses, so the code that the link generates from the intermediate code of a Release build uses it too.
if(HAYLEN_LINK_TIME_OPTIMIZATION AND CMAKE_BUILD_TYPE STREQUAL "Release" AND ANDROID AND ANDROID_PLATFORM_LEVEL LESS 29)
  target_link_options(haylen-engine INTERFACE "LINKER:-plugin-opt=-emulated-tls")
endif()

# The writing side of the content format, which builds, seals and signs releases on the machines that make them with the modules that a module compiler of the scripts compiles: the content tool, the tests and the benchmarks link it, while apps link only the reading side of the engine, so it builds only for them.
add_library(haylen-content-writer STATIC EXCLUDE_FROM_ALL
  src/content/ContentBuilder.cpp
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

# The parts of the runtime that compile on every platform, which the tests link without an app entry point: the process, the player with its service window and launch stack, which every runtime plays apps through, the headless runtime of the tests included, and the services of the platform.
add_library(haylen-portable-runtime STATIC
  src/runtime/EmbeddingService.cpp
  src/runtime/FrameDriverService.cpp
  src/runtime/EventQueueService.cpp
  src/runtime/ServiceWindow.cpp
  src/runtime/Player.cpp
  src/runtime/Process.cpp
  src/runtime/NativeWindow.cpp
  src/runtime/native/PluginLibraries.cpp
  src/runtime/SystemFontReader.cpp
  src/runtime/SystemFontsService.cpp
  src/runtime/NoticesService.cpp
  src/runtime/AccessibilityService.cpp
  src/runtime/UserDataService.cpp
  src/runtime/SharedContainerService.cpp
  src/runtime/NativeViewMakersService.cpp
  src/runtime/PluginViews.cpp
  src/runtime/ControllerRoute.cpp
  src/runtime/GamepadPresses.cpp
  src/runtime/GamepadSlots.cpp
  src/runtime/GamepadTriggers.cpp
  src/runtime/GamepadVendors.cpp
  src/runtime/FrameCallbackGate.cpp
  src/runtime/FrameRateGate.cpp
  src/runtime/FrameTimer.cpp
  src/runtime/GraphicsApiOrder.cpp
  src/runtime/GraphicsStartup.cpp
  src/runtime/KeyboardTranslator.cpp
  src/runtime/ProcessorCheck.cpp
  src/runtime/RuntimePlugin.cpp
  src/runtime/SharedTextInput.cpp
  src/runtime/HeldInput.cpp
  src/runtime/ReportedState.cpp
  src/runtime/SupportedOrientations.cpp
  src/runtime/SurfaceCheck.cpp
)
# Apps see only the public API, so the private headers stay private to the engine libraries.
# The handlers of native crashes are the signals of POSIX and the unhandled exceptions of Windows, while a browser catches no native crash for a page, so its runtime provides no crash reports.
if(HAYLEN_SYSTEM_API MATCHES "^(posix|windows)$")
  target_sources(haylen-portable-runtime PRIVATE src/runtime/CrashGuard.cpp src/runtime/CrashReportsService.cpp)
endif()
if(HAYLEN_SYSTEM_API STREQUAL "posix")
  target_sources(haylen-portable-runtime PRIVATE src/runtime/posix/CrashHandlers.cpp src/runtime/posix/SignalHandlers.cpp)
elseif(HAYLEN_SYSTEM_API STREQUAL "windows")
  target_sources(haylen-portable-runtime PRIVATE src/runtime/windows/CrashHandlers.cpp src/runtime/windows/ExceptionHandler.cpp)
endif()
target_include_directories(haylen-portable-runtime PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(haylen-portable-runtime PUBLIC haylen-engine haylen-gpu)
haylen_enable_warnings(haylen-portable-runtime)
haylen_enable_coverage(haylen-portable-runtime)

# The parts of the platform folders that call nothing of their system, such as the readers of the files of Linux and the states of the gamepads of Android, compile on every platform, so the tests of every host reach them, and the runtime of each platform takes its own from the library.
add_library(haylen-system-readers STATIC
  src/runtime/android/Accessibility.cpp
  src/runtime/android/BatteryStatus.cpp
  src/runtime/android/ThermalStatus.cpp
  src/runtime/android/DeviceInfo.cpp
  src/runtime/android/FramePacer.cpp
  src/runtime/android/GamepadMapping.cpp
  src/runtime/android/GamepadMappings.cpp
  src/runtime/android/GamepadStates.cpp
  src/runtime/android/GlesVersion.cpp
  src/runtime/android/HandledMessages.cpp
  src/runtime/android/KeyClaims.cpp
  src/runtime/android/YuvImage.cpp
  src/runtime/linux/BatteryReader.cpp
  src/runtime/linux/LanguagesReader.cpp
  src/runtime/linux/SystemReader.cpp
  src/runtime/linux/TextOffsets.cpp
  src/runtime/linux/TimeZoneReader.cpp
  src/runtime/linux/VisualColor.cpp
  src/runtime/linux/WaylandInputRegion.cpp
  src/runtime/windows/PowerStatus.cpp
  src/runtime/worker/Events.cpp
  src/runtime/worker/Gamepads.cpp
  src/runtime/worker/Keys.cpp
)
target_include_directories(haylen-system-readers PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(haylen-system-readers PUBLIC haylen-portable-runtime)
# The conversions and the controller profiles of the OpenXR runtime read only the types of OpenXR, so the tests of the hosts that build OpenXR reach them without a headset.
if(HAYLEN_OPENXR)
  target_sources(haylen-system-readers PRIVATE src/runtime/openxr/BodyRest.cpp src/runtime/openxr/Conversions.cpp src/runtime/openxr/FaceShares.cpp src/runtime/openxr/Profiles.cpp)
  target_link_libraries(haylen-system-readers PUBLIC OpenXR::headers)
endif()
haylen_enable_warnings(haylen-system-readers)
haylen_enable_coverage(haylen-system-readers)

# The formatter of the CLDR writes numbers, dates and lists by the data of the CLDR that `haylen_art.cldr_tables` writes into `data/cldr-locales.json`: everything on the headless platform and on Linux, and what the formatter of another system lacks. A page formats through the `Intl` of its browser and takes from the data only the first day of the week that a browser without the week of `Intl.Locale` does not tell.
add_library(haylen-cldr STATIC
  src/runtime/cldr/DatePattern.cpp
  src/runtime/cldr/Decimal.cpp
  src/runtime/cldr/Formatter.cpp
  src/runtime/cldr/Locales.cpp
  src/runtime/cldr/NumberPattern.cpp
)
target_include_directories(haylen-cldr PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(haylen-cldr PUBLIC haylen-engine)
haylen_embed_file(haylen-cldr "${CMAKE_CURRENT_SOURCE_DIR}/data/cldr-locales.json" getCldrLocales)
haylen_enable_warnings(haylen-cldr)
haylen_enable_coverage(haylen-cldr)

# The runtime turns the engine into an app: the services of the platform and the platform layer that opens the window, runs the frames, reads the input and holds the entry point, which play apps through the player of `haylen-portable-runtime`, while the GPU devices of `haylen-gpu` draw the frames. It is an object library so entry points always reach the final binary.
set(HAYLEN_RUNTIME_SOURCES)
# A port brings the platform layer and the services of its platform, which reach the engine through the public API of `haylen/port`.
if(HAYLEN_PORT_PLATFORM)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/port/CheckingDevice.cpp src/port/Process.cpp ${HAYLEN_PORT_RUNTIME_SOURCES})
elseif(APPLE)
  set(HAYLEN_APPLE_SOURCES
    src/runtime/apple/Accessibility.mm
    src/runtime/apple/AccessibilitySettings.mm
    src/runtime/apple/AudioRoute.mm
    src/runtime/apple/AudioSession.mm
    src/runtime/apple/BackgroundAudio.mm
    src/runtime/apple/BackgroundTaskFrames.mm
    src/runtime/apple/BackgroundTime.mm
    src/runtime/apple/Battery.mm
    src/runtime/apple/Bridge.mm
    src/runtime/apple/Desktop.mm
    src/runtime/apple/DisplayFrames.mm
    src/runtime/apple/Displays.mm
    src/runtime/apple/Cutouts.mm
    src/runtime/apple/Fold.mm
    src/runtime/apple/Fonts.mm
    src/runtime/apple/Formatter.mm
    src/runtime/apple/Outputs.mm
    src/runtime/apple/Languages.mm
    src/runtime/apple/Memory.mm
    src/runtime/apple/NativeViews.mm
    src/runtime/apple/Main.cpp
    src/runtime/apple/Network.mm
    src/runtime/apple/Notifications.mm
    src/runtime/apple/Orientation.mm
    src/runtime/apple/PluginList.cpp
    src/runtime/apple/Plugins.mm
    src/runtime/apple/Pointer.mm
    src/runtime/apple/PowerSaving.mm
    src/runtime/apple/ThermalState.mm
    src/runtime/apple/Presenter.mm
    src/runtime/apple/Scroll.mm
    src/runtime/apple/Scenes.mm
    src/runtime/apple/Screens.mm
    src/runtime/apple/Services.mm
    src/runtime/apple/Splash.mm
    src/runtime/apple/StatusBar.mm
    src/runtime/apple/Strings.mm
    src/runtime/apple/SystemGestures.mm
    src/runtime/apple/System.mm
    src/runtime/apple/TextInput.mm
    src/runtime/apple/Theme.mm
    src/runtime/apple/TimeZone.mm
    src/runtime/apple/TurnScreen.mm
    src/runtime/apple/VideoDecoder.mm
    src/runtime/apple/WindowSize.mm
    src/runtime/apple/CatalystWindow.mm
    src/runtime/apple/HaylenAccessibilityElement.mm
    src/runtime/apple/HaylenAccessibilityScrollBar.mm
    src/runtime/apple/HaylenAccessibilityView.mm
    src/runtime/apple/HaylenAudioStream.mm
    src/platform/apple/HaylenAudioStreamOptions.mm
    src/runtime/apple/HaylenBackgroundTask.mm
    src/runtime/apple/HaylenConnection.mm
    src/runtime/apple/HaylenCover.mm
    src/runtime/apple/HaylenDisplay.mm
    src/runtime/apple/HaylenDisplaySceneDelegate.mm
    src/runtime/apple/HaylenDisplayView.mm
    src/runtime/apple/HaylenEngineHold.mm
    src/runtime/apple/HaylenFieldEditor.mm
    src/runtime/apple/HaylenFileDrop.mm
    src/runtime/apple/HaylenFormFields.mm
    src/runtime/apple/HaylenMetalLayerView.mm
    src/runtime/apple/HaylenNativeViewDrag.mm
    src/runtime/apple/HaylenNativeViewHost.mm
    src/runtime/apple/HaylenNativeViewSentinel.mm
    src/runtime/apple/HaylenNativeViewsLayer.mm
    src/runtime/apple/HaylenOverlay.mm
    src/runtime/apple/HaylenOverlayItem.mm
    src/runtime/apple/HaylenOutputView.mm
    src/runtime/apple/HaylenOverlayLayer.mm
    src/platform/apple/HaylenPlacement.mm
    src/runtime/apple/HaylenPluginContext.mm
    src/runtime/apple/HaylenRequirement.mm
    src/runtime/apple/HaylenRequirements.mm
    src/runtime/apple/HaylenScreen.mm
    src/runtime/apple/HaylenScreenController.mm
    src/runtime/apple/HaylenScreenSceneDelegate.mm
    src/runtime/apple/HaylenScrollGesture.mm
    src/runtime/apple/HaylenTextEditor.mm
    src/runtime/apple/HaylenTextField.mm
    src/runtime/apple/HaylenTextView.mm
    src/runtime/apple/HaylenUndoManager.mm
    src/runtime/apple/HaylenVideoLoader.mm
    src/runtime/apple/HaylenThemeView.mm
    src/runtime/apple/HaylenVideoStream.mm
    src/runtime/apple/HaylenViewRequest.mm
    src/runtime/apple/HaylenViews.mm
    src/platform/apple/HaylenVideoStreamOptions.mm
  )
  # Only visionOS shows apps in immersive spaces, through the compositor of the system and world tracking of ARKit.
  if(CMAKE_SYSTEM_NAME STREQUAL "visionOS")
    list(APPEND HAYLEN_APPLE_SOURCES src/platform/apple/HaylenImmersiveLayer.mm src/runtime/apple/xr/Runtime.mm src/runtime/apple/xr/Session.mm)
  endif()
  # Apple TV has no pasteboard, so its apps keep the clipboard of SDL inside the app.
  if(NOT HAYLEN_PLATFORM STREQUAL "tvos")
    list(APPEND HAYLEN_APPLE_SOURCES src/runtime/apple/Pasteboard.mm)
  endif()
  # UIKit apps read their controllers through GameController, while SDL reads the controllers of macOS.
  if(NOT HAYLEN_PLATFORM STREQUAL "macos")
    list(APPEND HAYLEN_APPLE_SOURCES src/runtime/apple/Gamepads.mm src/runtime/apple/Remote.mm)
  endif()
  list(APPEND HAYLEN_RUNTIME_SOURCES ${HAYLEN_APPLE_SOURCES})
  set_source_files_properties(${HAYLEN_APPLE_SOURCES} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
elseif(WIN32)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/windows/Accessibility.cpp src/runtime/windows/AccessibilityElement.cpp src/runtime/windows/AccessibilityHostedWindow.cpp src/runtime/windows/AccessibilityHosts.cpp src/runtime/windows/AccessibilityRoot.cpp src/runtime/windows/AccessibilitySettings.cpp src/runtime/windows/AccessibilityTextRange.cpp src/runtime/windows/AccessibilityTree.cpp src/runtime/windows/AudioRoute.cpp src/runtime/windows/Battery.cpp src/runtime/windows/ChildWindows.cpp src/runtime/windows/CompositionOverlay.cpp src/runtime/windows/Desktop.cpp src/runtime/windows/Fonts.cpp src/runtime/windows/FontText.cpp src/runtime/windows/Formatter.cpp src/runtime/windows/Languages.cpp src/runtime/windows/Links.cpp src/runtime/windows/Main.cpp src/runtime/windows/MediaFoundation.cpp src/runtime/windows/Memory.cpp src/runtime/windows/Messages.cpp src/runtime/windows/Network.cpp src/runtime/windows/PowerSaving.cpp src/runtime/windows/Services.cpp src/runtime/windows/Settings.cpp src/runtime/windows/System.cpp src/runtime/windows/Theme.cpp src/runtime/windows/TimeZone.cpp src/runtime/windows/PackageStream.cpp src/runtime/windows/VideoDecoder.cpp)
elseif(ANDROID)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/android/AccessibilityTree.cpp src/runtime/android/Activity.cpp src/runtime/android/AssetPackage.cpp src/runtime/android/AssetReader.cpp src/runtime/android/AudioRoute.cpp src/runtime/android/AudioSession.cpp src/runtime/android/BackgroundAudio.cpp src/runtime/android/BackgroundTime.cpp src/runtime/android/Bridge.cpp src/runtime/android/Clipboard.cpp src/runtime/android/Context.cpp src/runtime/android/Displays.cpp src/runtime/android/EglContext.cpp src/runtime/android/Fonts.cpp src/runtime/android/Formatter.cpp src/runtime/android/FrameReleases.cpp src/runtime/android/FrameTransactions.cpp src/runtime/android/Gamepads.cpp src/runtime/android/Graphics.cpp src/runtime/android/InputEvents.cpp src/runtime/android/Jni.cpp src/runtime/android/JniExports.cpp src/runtime/android/Keys.cpp src/runtime/android/MainThread.cpp src/runtime/android/MessageQueue.cpp src/runtime/android/MouseWheel.cpp src/runtime/android/NativeViews.cpp src/runtime/android/Network.cpp src/runtime/android/Outputs.cpp src/runtime/android/PluginBackgroundTasks.cpp src/runtime/android/PluginDisplays.cpp src/runtime/android/Plugins.cpp src/runtime/android/Pointer.cpp src/runtime/android/RotaryInput.cpp src/runtime/android/Runtime.cpp src/runtime/android/Screens.cpp src/runtime/android/Services.cpp src/runtime/android/Streams.cpp src/runtime/android/System.cpp src/runtime/android/TextInput.cpp src/runtime/android/TurnScreen.cpp src/runtime/android/VideoDecoder.cpp src/runtime/android/Window.cpp src/runtime/android/WindowService.cpp)
  # The video decoder references the functions of Android 9 that it needs weakly, so the runtime links `mediandk` and runs on older versions, which decode no video, and the transactions of the window reference those of Android 14 the same way, so older versions present every frame through the swapchain.
  set_source_files_properties(src/runtime/android/VideoDecoder.cpp src/runtime/android/FrameTransactions.cpp PROPERTIES COMPILE_DEFINITIONS "__ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__")
elseif(EMSCRIPTEN)
  # The web runs on the page through the platform layer of SDL, or in a dedicated worker through the worker layer, which `platform::web::Main` picks as the page asks.
  list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/web/AudioOutput.cpp src/runtime/web/AudioSession.cpp src/runtime/web/Formatter.cpp src/runtime/web/PeerConnections.cpp src/runtime/web/WebSockets.cpp src/runtime/web/WebTransports.cpp src/runtime/web/AccessibilitySettings.cpp src/runtime/web/Battery.cpp src/runtime/web/Bridge.cpp src/runtime/web/Displays.cpp src/runtime/web/Editor.cpp src/runtime/web/Exports.cpp src/runtime/web/GlColorSpace.cpp src/runtime/web/GlContextLoss.cpp src/runtime/web/Languages.cpp src/runtime/web/Main.cpp src/runtime/web/NativeListeners.cpp src/runtime/web/NativeViews.cpp src/runtime/web/Network.cpp src/runtime/web/Notices.cpp src/runtime/web/Outputs.cpp src/runtime/web/Page.cpp src/runtime/web/PageFiles.cpp src/runtime/web/Services.cpp src/runtime/web/StartScreen.cpp src/runtime/web/StoreFiles.cpp src/runtime/web/Streams.cpp src/runtime/web/SystemObserver.cpp src/runtime/web/TextInput.cpp src/runtime/web/Theme.cpp src/runtime/web/TimeZone.cpp src/runtime/web/VideoDecoder.cpp src/runtime/web/xr/Runtime.cpp src/runtime/web/xr/Session.cpp src/runtime/worker/GlContext.cpp src/runtime/worker/Runtime.cpp src/runtime/worker/Window.cpp src/runtime/worker/WindowService.cpp)
else()
  list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/linux/Accessibility.cpp src/runtime/linux/AccessibilitySettings.cpp src/runtime/linux/AudioPorts.cpp src/runtime/linux/AudioRoute.cpp src/runtime/linux/Battery.cpp src/runtime/linux/X11ChildWindows.cpp src/runtime/linux/X11Desktop.cpp src/runtime/linux/Fonts.cpp src/runtime/linux/Glib.cpp src/runtime/linux/Gstreamer.cpp src/runtime/linux/Languages.cpp src/runtime/linux/Links.cpp src/runtime/linux/Main.cpp src/runtime/linux/Memory.cpp src/runtime/linux/Network.cpp src/runtime/linux/PowerSaving.cpp src/runtime/linux/Services.cpp src/runtime/linux/SessionBus.cpp src/runtime/linux/Signal.cpp src/runtime/linux/System.cpp src/runtime/linux/Theme.cpp src/runtime/linux/TimeZone.cpp src/runtime/linux/ToldElements.cpp src/runtime/linux/VideoDecoder.cpp)
endif()

# The runtime `openXr` of Windows, Linux and Android shows the immersive sessions of an app in the headset of the OpenXR runtime of the system, and its part of Android names the virtual machine and the activity of the app to the loader of OpenXR.
if(HAYLEN_OPENXR)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/openxr/Actions.cpp src/runtime/openxr/Anchors.cpp src/runtime/openxr/AndroidFace.cpp src/runtime/openxr/BdBody.cpp src/runtime/openxr/BdFace.cpp src/runtime/openxr/Body.cpp src/runtime/openxr/Container.cpp src/runtime/openxr/DeviceProvider.cpp src/runtime/openxr/EntityAnchors.cpp src/runtime/openxr/Face.cpp src/runtime/openxr/FbBody.cpp src/runtime/openxr/FbFace.cpp src/runtime/openxr/Foveation.cpp src/runtime/openxr/Hands.cpp src/runtime/openxr/HtcBody.cpp src/runtime/openxr/HtcFace.cpp src/runtime/openxr/Instance.cpp src/runtime/openxr/Layers.cpp src/runtime/openxr/Models.cpp src/runtime/openxr/Runtime.cpp src/runtime/openxr/Session.cpp src/runtime/openxr/SpaceAnchors.cpp)
  if(ANDROID)
    list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/android/OpenXr.cpp)
  endif()
endif()

# Every platform but Android runs apps through the platform layer of SDL, which the web replaces with the worker layer in a dedicated worker. The application delegate of macOS is the runtime's own, so SDL leaves the menus, the quit requests and the events of plugins to it, the scene delegate of UIKit derives from the one of SDL, which runs the app in its scene, and the view controller of the window answers UIKit with the status bar of the app.
if(NOT ANDROID AND NOT HAYLEN_PORT_PLATFORM)
  list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/sdl/Events.cpp src/runtime/sdl/FullscreenRequest.cpp src/runtime/sdl/GlContext.cpp src/runtime/sdl/HeldModifiers.cpp src/runtime/sdl/Hints.cpp src/runtime/sdl/Keys.cpp src/runtime/sdl/OutputPlacement.cpp src/runtime/sdl/OutputWindows.cpp src/runtime/sdl/PostedEvents.cpp src/runtime/sdl/Runtime.cpp src/runtime/sdl/Window.cpp src/runtime/sdl/WindowService.cpp)
  # Windows and Linux type through the text events of SDL, while the other platforms edit text in a native field of their own.
  if(HAYLEN_PLATFORM MATCHES "^(windows|linux)$")
    list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/sdl/TextInput.cpp)
  endif()
  # Plugins see the messages of the queue of the window of Windows through the message hook of SDL.
  if(HAYLEN_PLATFORM STREQUAL "windows")
    list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/sdl/windows/Messages.cpp src/runtime/sdl/windows/SessionEnd.cpp)
  endif()
  # Linux picks the desktop of X11 or of Wayland as SDL chose the window system, reads the displays of a Wayland session through SDL and paces the frames of its window by the frame callbacks of its surface, through the library of Wayland that SDL loads.
  if(HAYLEN_PLATFORM STREQUAL "linux")
    list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/sdl/linux/Desktop.cpp src/runtime/sdl/linux/Displays.cpp src/runtime/sdl/linux/WaylandDesktop.cpp src/runtime/sdl/linux/WaylandDisplays.cpp src/runtime/sdl/linux/WaylandFramePacer.cpp)
  endif()
  # UIKit apps read their controllers through `platform::apple::Gamepads`, and the other platforms through the gamepads of SDL.
  if(NOT HAYLEN_PLATFORM MATCHES "^(ios|tvos)$")
    list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/sdl/Gamepads.cpp)
  endif()
  # The desktops bring the mappings of the controllers that the list of SDL lacks.
  if(HAYLEN_GAMEPAD_MAPPINGS)
    list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/sdl/KnownGamepads.cpp)
  endif()
  # The desktops and Apple platforms keep the clipboard of SDL, while a page keeps the clipboard of the browser.
  if(NOT EMSCRIPTEN)
    list(APPEND HAYLEN_RUNTIME_SOURCES src/runtime/sdl/Clipboard.cpp)
  endif()
  if(APPLE)
    set(HAYLEN_SDL_APPLE_SOURCES src/runtime/sdl/apple/Application.mm src/runtime/sdl/apple/ControllerInput.mm src/runtime/sdl/apple/FramePacer.mm src/runtime/sdl/apple/HaylenAppDelegate.mm src/runtime/sdl/apple/HaylenFramePacer.mm src/runtime/sdl/apple/HaylenRootViewController.mm src/runtime/sdl/apple/HaylenSceneDelegate.mm src/runtime/sdl/apple/RawMouse.mm)
    list(APPEND HAYLEN_RUNTIME_SOURCES ${HAYLEN_SDL_APPLE_SOURCES})
    set_source_files_properties(${HAYLEN_SDL_APPLE_SOURCES} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  endif()
endif()

add_library(haylen-runtime OBJECT ${HAYLEN_RUNTIME_SOURCES})
add_library(haylen::runtime ALIAS haylen-runtime)
if(HAYLEN_GAMEPAD_MAPPINGS)
  haylen_embed_file(haylen-runtime "${HAYLEN_GAMEPAD_MAPPINGS}" getGamepadMappings)
endif()
if(ANDROID)
  haylen_embed_file(haylen-runtime "${HAYLEN_ANDROID_GAMEPAD_MAPPINGS}" getAndroidGamepadMappings)
endif()
target_include_directories(haylen-runtime PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
target_link_libraries(haylen-runtime PUBLIC haylen-portable-runtime haylen-gpu PRIVATE haylen-system-readers haylen-cldr)
if(HAYLEN_PORT_PLATFORM)
  target_link_libraries(haylen-runtime PRIVATE ${HAYLEN_PORT_RUNTIME_LIBRARIES})
elseif(NOT ANDROID)
  target_link_libraries(haylen-runtime PRIVATE SDL3::SDL3-static)
endif()
# The Android host is GameActivity, whose static library holds the native side of the activity, and its context of OpenGL ES comes from EGL.
if(ANDROID)
  target_link_libraries(haylen-runtime PRIVATE haylen-game-activity EGL android log)
endif()
# The headers of OpenXR declare the structs of Android, which the runtime of Android hands the loader, only with the definition of the platform.
if(HAYLEN_OPENXR AND ANDROID)
  target_compile_definitions(haylen-runtime PRIVATE XR_USE_PLATFORM_ANDROID)
endif()
haylen_enable_warnings(haylen-runtime)
if(NOT HAYLEN_PORT_PLATFORM)
  haylen_link_runtime_platform(haylen-runtime PUBLIC)
endif()

add_subdirectory(lua)

# The benchmarks build on the desktops, on Android, on iOS and on tvOS, whose devices, emulators and simulators `haylen engine bench` runs them on.
if(HAYLEN_BUILD_BENCHMARKS AND (HAYLEN_DESKTOP OR ANDROID OR (HAYLEN_PLATFORM MATCHES "^(ios|tvos)$" AND NOT HAYLEN_CATALYST)))
  set(haylen_benchmarks ON)
else()
  set(haylen_benchmarks OFF)
endif()

# The headless runtime plays apps through the player on a device without a screen, whose window draws through the null GPU device, which checks every call of the engine against the contract of the device and draws nothing, and the GPU tests of the platforms that build them alone and the benchmarks of devices run the engine on it with a real device.
if(HAYLEN_DESKTOP OR (HAYLEN_GPU_TESTS_ALONE AND HAYLEN_BUILD_TESTS) OR haylen_benchmarks)
  add_library(haylen-headless-runtime OBJECT
    src/runtime/headless/Device.cpp
    src/runtime/headless/WindowService.cpp
  )
  add_library(haylen::headless ALIAS haylen-headless-runtime)
  # A program without a window runs the main queue of a Mac by itself, while the apps that run the GPU tests on the other Apple platforms have an event loop of the system around their frames.
  if(HAYLEN_PLATFORM STREQUAL "macos")
    target_sources(haylen-headless-runtime PRIVATE src/runtime/headless/apple/SystemEvents.mm)
  else()
    target_sources(haylen-headless-runtime PRIVATE src/runtime/headless/unavailable/SystemEvents.cpp)
  endif()
  target_include_directories(haylen-headless-runtime PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-headless-runtime PUBLIC haylen-portable-runtime PRIVATE haylen-cldr)
  haylen_enable_warnings(haylen-headless-runtime)
endif()

# The player runs any package: a folder or zip from the command line on desktop, or what the page loads through Module.haylen on the web. Every Android app links its own library, `haylen-app`, through `haylen_add_app`.
if(HAYLEN_BUILD_PLAYER AND (HAYLEN_DESKTOP OR EMSCRIPTEN OR HAYLEN_PORT_PLATFORM))
  # The players of the SDK link no plugin and no native library of an app and load the libraries of the plugins that "--plugins" names, while they link every optional built-in plugin of the build.
  add_executable(haylen src/core/AppPlugins.cpp src/platform/native/AppNativeLibraries.cpp)
  target_link_libraries(haylen PRIVATE haylen::runtime haylen::player haylen-built-in-plugins haylen-built-in-modules)
  haylen_open_shader_files(haylen haylen-shader-files)
  # The desktop player sits in `bin` next to the headless player, as in the SDK, so both find the shader packages of 3D in `share` next to it, while the web player keeps its page and its files in a folder of their own. The generator expression keeps multi-config generators such as Xcode and Visual Studio from adding a folder per configuration.
  if(EMSCRIPTEN)
    set_target_properties(haylen PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/haylen/$<0:>")
  else()
    set_target_properties(haylen PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  endif()
  # The runtime of a port holds the entry point of its platform, while the Apple player starts from a main function of its own.
  if(APPLE AND NOT HAYLEN_PORT_PLATFORM)
    target_sources(haylen PRIVATE src/runtime/apple/Program.cpp)
  elseif(WIN32 AND NOT HAYLEN_PORT_PLATFORM)
    set_target_properties(haylen PROPERTIES WIN32_EXECUTABLE ON)
    target_sources(haylen PRIVATE platform/windows/haylen.manifest src/gpu/windows/AdapterPreferenceExports.cpp)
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
  add_library(haylen-headless-player STATIC src/runtime/headless/Main.cpp src/runtime/headless/Player.cpp src/runtime/headless/${HAYLEN_SYSTEM_API}/DataFolder.cpp)
  add_library(haylen::headless-player ALIAS haylen-headless-player)
  target_include_directories(haylen-headless-player PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-headless-player PUBLIC haylen::headless)
  haylen_enable_warnings(haylen-headless-player)
  haylen_open_shader_files(haylen-headless-player haylen-shader-files)
endif()
if(HAYLEN_BUILD_PLAYER AND HAYLEN_DESKTOP)
  add_executable(haylen-headless src/core/AppPlugins.cpp src/platform/native/AppNativeLibraries.cpp)
  target_link_libraries(haylen-headless PRIVATE haylen::headless-player haylen::player haylen-built-in-plugins haylen-built-in-modules)
  set_target_properties(haylen-headless PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  if(WIN32)
    target_sources(haylen-headless PRIVATE platform/windows/haylen.manifest)
  endif()
  haylen_enable_warnings(haylen-headless)
endif()

# The dedicated server plays an app at a fixed tick rate through the player on the headless device, without a window that a person sees, a GPU or an audio device, with the stop signals of the system, health checks and metrics, so the tests reach its parts without its entry point. The `haylen-server` program runs any package with the app of the Lua player, and a C++ app links the server player, a static library whose `main` the link of a program takes from it.
if(HAYLEN_DESKTOP)
  add_library(haylen-server-runtime OBJECT
    src/runtime/server/HealthServer.cpp
    src/runtime/server/Metrics.cpp
    src/runtime/server/Options.cpp
    src/runtime/server/Player.cpp
    src/runtime/server/TickClock.cpp
    src/runtime/server/${HAYLEN_SYSTEM_API}/EnvironmentVariables.cpp
    src/runtime/server/${HAYLEN_SYSTEM_API}/StopSignals.cpp
  )
  target_include_directories(haylen-server-runtime PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-server-runtime PUBLIC haylen::headless)
  haylen_enable_warnings(haylen-server-runtime)

  add_library(haylen-server-player STATIC src/runtime/server/Main.cpp)
  add_library(haylen::server ALIAS haylen-server-player)
  target_include_directories(haylen-server-player PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-server-player PUBLIC haylen-server-runtime haylen::headless)
  haylen_enable_warnings(haylen-server-player)
endif()
if(HAYLEN_BUILD_PLAYER AND HAYLEN_DESKTOP)
  add_executable(haylen-server src/core/AppPlugins.cpp src/platform/native/AppNativeLibraries.cpp)
  target_link_libraries(haylen-server PRIVATE haylen::server haylen::player haylen-built-in-plugins haylen-built-in-modules)
  haylen_open_shader_files(haylen-server haylen-shader-files)
  set_target_properties(haylen-server PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  if(WIN32)
    target_sources(haylen-server PRIVATE platform/windows/haylen.manifest)
  endif()
  haylen_enable_warnings(haylen-server)
endif()

# A port installs the SDK of its platform only when its `haylen_port` says that it builds one.
if(HAYLEN_BUILD_SDK AND HAYLEN_PORT_PLATFORM AND NOT HAYLEN_PORT_SDK)
  message(FATAL_ERROR "The port of \"${HAYLEN_PORT_DIR}\" builds no SDK, since its \"haylen_port\" does not pass \"SDK ON\", so \"HAYLEN_BUILD_SDK\" stays off.")
elseif(HAYLEN_BUILD_SDK)
  include(haylen-install)
endif()

# Each slice of the Apple SDK merges the engine, its dependencies and the runtime into the library of `Haylen.xcframework`, and the Lua layer with the Lua player into the library of `HaylenLua.xcframework`.
if(HAYLEN_BUILD_FRAMEWORK)
  include(haylen-framework)
endif()

# The sprite benchmark runs on the real GPU of the desktop, so it is an app like any other, and the content benchmark builds releases with the writing side of the content tool, which only desktops build.
if(HAYLEN_BUILD_BENCHMARKS AND HAYLEN_DESKTOP)
  haylen_add_app(haylen-sprites2d-benchmark CPP
    SOURCES bench/Sprites2DBenchmark.cpp
    CONTENT "${CMAKE_CURRENT_LIST_DIR}/bench/sprites2d-benchmark"
  )
  target_link_libraries(haylen-sprites2d-benchmark PRIVATE haylen-benchmark-table)

  # The content benchmark times building, opening and reading a protected release, catalog lookups, the planning of update ranges and the local store, with the largest allocation of each.
  add_executable(haylen-content-benchmark bench/ContentBenchmark.cpp bench/support/BenchmarkMain.cpp)
  target_include_directories(haylen-content-benchmark PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src" "${CMAKE_CURRENT_LIST_DIR}/lua/src")
  target_link_libraries(haylen-content-benchmark PRIVATE haylen-benchmark-table haylen-content-writer haylen::lua haylen::headless haylen-built-in-plugins haylen-built-in-modules)
  set_target_properties(haylen-content-benchmark PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(haylen-content-benchmark)
endif()

if(haylen_benchmarks)
  haylen_require_every_plugin("The benchmarks")
  # Every benchmark prints its measurements through one table with the percentiles of its runs, which also writes them into the file of results that the tooling reads.
  add_library(haylen-benchmark-table STATIC bench/support/BenchmarkTable.cpp tests/support/Environment.cpp)
  target_include_directories(haylen-benchmark-table PUBLIC "${CMAKE_CURRENT_LIST_DIR}/bench" PRIVATE "${CMAKE_CURRENT_LIST_DIR}/tests")
  target_link_libraries(haylen-benchmark-table PUBLIC haylen::engine)
  haylen_enable_warnings(haylen-benchmark-table)

  # The benchmarks that time what scripts cost run their Lua through one helper, which times each frame of a script, and the Lua of a benchmark package prints its rows through the module `benchmark`.
  add_library(haylen-benchmark-lua STATIC bench/support/BenchmarkLua.cpp bench/support/BenchmarkModule.cpp)
  target_link_libraries(haylen-benchmark-lua PUBLIC haylen::lua haylen-benchmark-table)
  haylen_enable_warnings(haylen-benchmark-lua)

  # The benchmarks that run an engine play their app through the player of a process of their own on the headless device, as the headless player does.
  add_library(haylen-benchmark-app STATIC bench/support/BenchmarkApp.cpp)
  target_include_directories(haylen-benchmark-app PUBLIC "${CMAKE_CURRENT_LIST_DIR}/bench" "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-benchmark-app PUBLIC haylen::engine haylen-portable-runtime)
  haylen_enable_warnings(haylen-benchmark-app)

  # The benchmarks of the renderer take `--graphics-api` to draw their frames offscreen through a device of the build instead of the null GPU device of the headless platform, with the offscreen contexts of OpenGL that the GPU tests draw through.
  add_library(haylen-benchmark-gpu STATIC
    bench/support/BenchmarkArguments.cpp
    bench/support/BenchmarkGpu.cpp
    bench/support/OffscreenSwapchain.cpp
    tests/gpu/support/OffscreenSurface.cpp
    ${HAYLEN_GPU_OFFSCREEN_SOURCES}
  )
  target_include_directories(haylen-benchmark-gpu PUBLIC "${CMAKE_CURRENT_LIST_DIR}/bench" "${CMAKE_CURRENT_LIST_DIR}/src" "${CMAKE_CURRENT_LIST_DIR}/tests")
  target_link_libraries(haylen-benchmark-gpu PUBLIC haylen::engine haylen::gpu haylen-benchmark-table ${HAYLEN_GPU_OFFSCREEN_LIBRARIES})
  haylen_enable_warnings(haylen-benchmark-gpu)

  # The benchmarks of the renderer time whole frames through one helper, which counts the allocations of the frame thread with the allocation functions that it replaces in the programs that link it.
  add_library(haylen-benchmark-frames STATIC bench/support/BenchmarkAllocations.cpp bench/support/BenchmarkFrames.cpp)
  target_link_libraries(haylen-benchmark-frames PUBLIC haylen-benchmark-app haylen-benchmark-gpu)
  haylen_enable_warnings(haylen-benchmark-frames)

  # The render benchmark of 3D counts on the CPU what a culling of the meshlets of large meshes would spare the GPU.
  add_library(haylen-benchmark-meshlets STATIC bench/support/BenchmarkMeshlets.cpp)
  target_include_directories(haylen-benchmark-meshlets PUBLIC "${CMAKE_CURRENT_LIST_DIR}/bench" PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
  target_link_libraries(haylen-benchmark-meshlets PUBLIC haylen::engine)
  haylen_enable_warnings(haylen-benchmark-meshlets)

  # The render benchmark of 3D counts the rays that a compute program of its own follows through the trees of a world of 3D.
  add_library(haylen-benchmark-rays STATIC bench/support/BenchmarkRays.cpp)
  target_link_libraries(haylen-benchmark-rays PUBLIC haylen-benchmark-frames)
  haylen_compile_shader(haylen-benchmark-rays SOURCE "${CMAKE_CURRENT_LIST_DIR}/bench/shaders/benchmark-rays.glsl" SYMBOL getBenchmarkRaysShader)
  haylen_join_shaders(haylen-benchmark-shaders haylen-benchmark-rays)
  haylen_enable_warnings(haylen-benchmark-rays)

  # Adds a benchmark from its source, a file of `bench` or the path of one elsewhere, which defines `bench::BenchmarkProgram::run`, with the libraries it links and every optional plugin of the build, with their Lua modules for a benchmark that runs Lua. It is a program on a machine, on a simulator and for `adb shell`, the library of the test app of Android for a benchmark that DRAWS, since a program that adb starts reaches the Vulkan driver of some devices only from an app, and the test app of an iOS or tvOS device for every benchmark, since a device starts no plain executable. That app carries the folder that PACKAGE names in its resources, as the package of the Lua benchmark, which a program reads from the folder of this machine. Its program, library or app sits in the folder `bin` of the tree.
  function(haylen_add_benchmark target source)
    cmake_parse_arguments(PARSE_ARGV 2 benchmark "DRAWS" "PACKAGE" "LIBRARIES")
    set(bench_dir "${HAYLEN_ENGINE_DIR}/bench")
    set(tests_dir "${HAYLEN_ENGINE_DIR}/tests")
    cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${bench_dir}")
    if(ANDROID AND benchmark_DRAWS)
      add_library(${target} SHARED
        "${source}"
        "${bench_dir}/support/BenchmarkShell.cpp"
        "${bench_dir}/support/android/BenchmarkMain.cpp"
        "${bench_dir}/support/app/BenchmarkShaders.cpp"
        "${tests_dir}/gpu/android/GpuTestActivity.cpp"
        "${tests_dir}/gpu/android/GpuTestFiles.cpp"
        "${tests_dir}/gpu/android/TestShaders.cpp"
        "${tests_dir}/support/TestFiles.cpp"
      )
      target_link_libraries(${target} PRIVATE android log)
      set_target_properties(${target} PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
      # The APK carries the library without its debug information, as the GPU test app does.
      add_custom_command(TARGET ${target} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/bin/stripped"
        COMMAND "${CMAKE_STRIP}" --strip-debug "$<TARGET_FILE:${target}>" -o "${CMAKE_BINARY_DIR}/bin/stripped/lib${target}.so"
        VERBATIM
      )
    elseif(HAYLEN_PLATFORM MATCHES "^(ios|tvos)$" AND NOT CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
      # The app carries the shader packages of 3D of the build, which the benchmarks of 3D play with.
      get_target_property(shaders haylen-engine HAYLEN_SHADER_FILES)
      add_executable(${target}
        "${source}"
        "${bench_dir}/support/BenchmarkShell.cpp"
        "${bench_dir}/support/apple/BenchmarkMain.cpp"
        "${bench_dir}/support/app/BenchmarkShaders.cpp"
        "${tests_dir}/gpu/apple/GpuTestApp.mm"
        "${tests_dir}/gpu/apple/GpuTestFiles.mm"
        "${tests_dir}/gpu/apple/HaylenGpuTestSceneDelegate.mm"
        "${tests_dir}/gpu/apple/TestShaders.mm"
        ${shaders}
      )
      set_source_files_properties(${shaders} PROPERTIES GENERATED ON MACOSX_PACKAGE_LOCATION "Resources/shaders/haylen-shaders")
      if(benchmark_PACKAGE)
        get_filename_component(package_name "${benchmark_PACKAGE}" NAME)
        file(GLOB_RECURSE package_files CONFIGURE_DEPENDS RELATIVE "${benchmark_PACKAGE}" "${benchmark_PACKAGE}/*")
        foreach(package_file IN LISTS package_files)
          get_filename_component(package_folder "Resources/${package_name}/${package_file}" DIRECTORY)
          target_sources(${target} PRIVATE "${benchmark_PACKAGE}/${package_file}")
          set_source_files_properties("${benchmark_PACKAGE}/${package_file}" PROPERTIES MACOSX_PACKAGE_LOCATION "${package_folder}")
        endforeach()
      endif()
      set_target_properties(${target} PROPERTIES
        MACOSX_BUNDLE ON
        MACOSX_BUNDLE_INFO_PLIST "${tests_dir}/gpu/apple/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "Haylen GPU Tests"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.haylen.app.gputests"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0"
        MACOSX_BUNDLE_BUNDLE_VERSION "1"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.haylen.app.gputests"
        XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
      )
      target_link_libraries(${target} PRIVATE "-framework UIKit")
    else()
      add_executable(${target} "${source}" "${bench_dir}/support/BenchmarkMain.cpp" "${bench_dir}/support/BenchmarkShaders.cpp")
      set_target_properties(${target} PROPERTIES MACOSX_BUNDLE OFF)
    endif()
    target_include_directories(${target} PRIVATE "${HAYLEN_ENGINE_DIR}/src" "${tests_dir}" "${bench_dir}")
    target_link_libraries(${target} PRIVATE ${benchmark_LIBRARIES} haylen-built-in-plugins)
    haylen_open_shader_files(${target} haylen-shader-files)
    if("haylen::lua" IN_LIST benchmark_LIBRARIES)
      target_link_libraries(${target} PRIVATE haylen-built-in-modules)
    endif()
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
    haylen_enable_warnings(${target})
  endfunction()

  # The procedural benchmark times the heavy generation, geometry and destruction algorithms on the CPU, so it is a plain executable on the headless platform.
  haylen_add_benchmark(haylen-procedural-benchmark ProceduralBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::headless)

  # The model benchmark times each step of reading a large glTF file on the CPU, with the pass of the rules of its data on its own, its loads as an asset inside an engine on the headless platform, and the mesh tools.
  haylen_add_benchmark(haylen-models3d-benchmark Models3DBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app)

  # The 3D animation benchmark times clips, poses, crowds of characters and skinning on the CPU.
  haylen_add_benchmark(haylen-animation3d-benchmark Animation3DBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::engine)

  # The terrain benchmark times the chunks of a large terrain, the meshes of its chunks, brushes, queries, rays and scattering on the CPU.
  haylen_add_benchmark(haylen-terrain3d-benchmark Terrain3DBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::engine)

  # The text benchmark times documents, undo history, highlighting, search and the line heights of views on the CPU.
  haylen_add_benchmark(haylen-text-benchmark TextBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::engine)

  # The network benchmark times the steps of sessions of players on the local network and counts their allocations, and times how long Lua takes to decode the state of a match on the headless platform.
  haylen_add_benchmark(haylen-net-benchmark NetBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app)

  # The algorithm benchmark times path finding, crowds of 2D, spatial queries, ray casts, batch math and the assembly of the instance records of 3D on the CPU. The physics world links the debug drawing of the renderer, whose GPU calls the null GPU device of the headless platform satisfies.
  haylen_add_benchmark(haylen-algorithm-benchmark AlgorithmBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::engine haylen::headless)

  # The navigation benchmark of 3D times the bakes, paths, crowds, obstacles and volumes of 3D navigation on the CPU.
  haylen_add_benchmark(haylen-navigation3d-benchmark Navigation3DBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::engine haylen::headless)

  # The physics benchmark times the steps, fluids, queries, transform sync, debug drawing and Lua events of physics worlds on the CPU, inside an engine on the headless platform.
  haylen_add_benchmark(haylen-physics2d-benchmark Physics2DBenchmark.cpp DRAWS LIBRARIES haylen-benchmark-table haylen-benchmark-lua haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)

  # The physics benchmark of 3D times the steps, ragdolls, vehicles, queries, senses, transform sync and the hand-over to meshes from Lua of 3D physics worlds on the CPU, inside an engine on the headless platform.
  haylen_add_benchmark(haylen-physics3d-benchmark Physics3DBenchmark.cpp LIBRARIES haylen-benchmark-table haylen-benchmark-lua haylen::lua haylen::headless haylen-benchmark-app)

  # The UI benchmark times a settings screen, collections of a hundred thousand items, native views and an editor on the headless platform, which is what the frame thread spends on them, and measures the heap bytes of a node and of its style.
  haylen_add_benchmark(haylen-ui-benchmark UiBenchmark.cpp DRAWS LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)

  # The render benchmark times whole frames of sprites, shapes, text, rich text and interface components on the headless platform, with the draw calls, uploads and allocations of each frame.
  haylen_add_benchmark(haylen-render2d-benchmark Render2DBenchmark.cpp DRAWS LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-frames)
  haylen_compile_shader(haylen-render2d-benchmark SOURCE "${CMAKE_CURRENT_LIST_DIR}/bench/shaders/benchmark-layer.glsl" SYMBOL getBenchmarkLayerShader)
  haylen_join_shaders(haylen-render2d-benchmark-shaders haylen-render2d-benchmark)

  # The render benchmark of 3D times whole frames of views of 3D the same way, with their lights, shadows, instances, materials, water, crowds and skinned characters.
  haylen_add_benchmark(haylen-render3d-benchmark Render3DBenchmark.cpp DRAWS LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-frames haylen-benchmark-meshlets haylen-benchmark-rays)

  # The particle benchmark times the simulation and the drawing of emitters on the CPU, inside an engine on the headless platform.
  haylen_add_benchmark(haylen-particles2d-benchmark Particles2DBenchmark.cpp DRAWS LIBRARIES haylen-benchmark-table haylen-benchmark-lua haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)

  # The particle benchmark of 3D times the simulation of the emitters of 3D, the batches they write, the liquids and the cloths on the CPU, inside an engine on the headless platform.
  haylen_add_benchmark(haylen-particles3d-benchmark Particles3DBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app)

  # The node benchmark times the update and the draw of large node trees on the CPU, inside an engine on the headless platform.
  haylen_add_benchmark(haylen-nodes2d-benchmark Nodes2DBenchmark.cpp DRAWS LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)

  # The node benchmark of 3D times the update of a large tree of 3D nodes and of the cells of a large world on the CPU, inside an engine on the headless platform.
  haylen_add_benchmark(haylen-nodes3d-benchmark Nodes3DBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app)

  # The animation benchmark times animated batches and crowds animated from Lua on the CPU, inside an engine on the headless platform.
  haylen_add_benchmark(haylen-animation2d-benchmark Animation2DBenchmark.cpp DRAWS LIBRARIES haylen-benchmark-table haylen-benchmark-lua haylen::lua haylen::headless haylen-benchmark-app haylen-benchmark-gpu)

  # The Lua benchmark runs the sprite package in lua/bench/script-benchmark on the headless platform, which times what Lua costs to update and draw many sprites through tables and through float buffers, to hear the hits of 2D physics, to move many 3D nodes and to run many components of Lua.
  haylen_add_benchmark(haylen-lua-benchmark "${CMAKE_CURRENT_LIST_DIR}/lua/bench/ScriptBenchmark.cpp" PACKAGE "${CMAKE_CURRENT_LIST_DIR}/lua/bench/script-benchmark" LIBRARIES haylen-benchmark-lua haylen::lua haylen::headless haylen-benchmark-app)

  # The core benchmark times the frame loop, events, owners, timers, tweens, jobs and asset loading on the headless platform.
  haylen_add_benchmark(haylen-core-benchmark CoreBenchmark.cpp LIBRARIES haylen-benchmark-table haylen::lua haylen::headless haylen-benchmark-app)
endif()

if((HAYLEN_BUILD_TOOLS OR HAYLEN_BUILD_TESTS) AND HAYLEN_DESKTOP)
  add_subdirectory(tools/common)
  add_subdirectory(tools/model)
  add_subdirectory(tools/content)
endif()
if(HAYLEN_BUILD_SDK)
  haylen_install_sdk_licenses()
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
    target_link_libraries(haylen-android-tests PRIVATE haylen::runtime haylen::player haylen-built-in-plugins haylen-built-in-modules)
    haylen_enable_warnings(haylen-android-tests)
  endif()
endif()
