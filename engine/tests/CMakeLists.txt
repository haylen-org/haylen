# The engine tests test every optional plugin of the engine.
haylen_require_every_plugin("The engine tests")

set(HAYLEN_TEST_SOURCES
  2d/animation/Animator2DTests.cpp
  2d/animation/Animators2DServiceTests.cpp
  2d/animation/AtlasBuilder2DTests.cpp
  2d/animation/BatchAnimator2DTests.cpp
  2d/animation/Chain2DTests.cpp
  2d/animation/ClipPlayer2DTests.cpp
  2d/animation/FrameDataTests.cpp
  2d/animation/Pose2DTests.cpp
  2d/animation/Skeleton2DTests.cpp
  2d/animation/Skeletons2DServiceTests.cpp
  2d/animation/SkeletonModifier2DTests.cpp
  2d/animation/SpriteAnimation2DTests.cpp
  2d/animation/SpriteAnimators2DServiceTests.cpp
  2d/animation/SpriteAtlas2DTests.cpp
  2d/graphics/AnimatedBatch2DTests.cpp
  2d/graphics/AnimatedBatches2DServiceTests.cpp
  2d/graphics/AtlasRegion2DTests.cpp
  2d/graphics/BlurMap2DTests.cpp
  2d/graphics/BlurKernel2DTests.cpp
  2d/graphics/BlurPyramid2DTests.cpp
  2d/graphics/BoxTests.cpp
  2d/graphics/CameraRig2DTests.cpp
  2d/graphics/Camera2DTests.cpp
  2d/graphics/DebugDraw2DTests.cpp
  2d/graphics/DistanceField2DTests.cpp
  2d/graphics/DrawList2DTests.cpp
  2d/graphics/DrawLists2DTests.cpp
  2d/graphics/Drawables2DServiceTests.cpp
  2d/graphics/EdgeColor2DTests.cpp
  2d/graphics/Filter2DTests.cpp
  2d/graphics/Glass2DTests.cpp
  2d/graphics/GpuInstance2DTests.cpp
  2d/graphics/GroupTests.cpp
  2d/graphics/Material2DTests.cpp
  2d/graphics/MeshFringe2DTests.cpp
  2d/graphics/NineSlice2DTests.cpp
  2d/graphics/NodeDrawer2DTests.cpp
  2d/graphics/TextComponent2DTests.cpp
  2d/graphics/PartMaskTests.cpp
  2d/graphics/Path2DTests.cpp
  2d/graphics/Paths2DServiceTests.cpp
  2d/graphics/Pointer2DTests.cpp
  2d/graphics/PolygonPainter2DTests.cpp
  2d/graphics/PolygonShape2DTests.cpp
  2d/graphics/Renderer2DPlacementTests.cpp
  2d/graphics/Shape2DTests.cpp
  2d/graphics/SkeletonRenderer2DTests.cpp
  2d/graphics/StrokeBuilder2DTests.cpp
  2d/graphics/SceneTransition2DTests.cpp
  2d/graphics/ScreenEffectsTests.cpp
  2d/graphics/SpriteData2DTests.cpp
  2d/graphics/SpriteLayout2DTests.cpp
  2d/graphics/RendererState2DTests.cpp
  2d/graphics/Renderer2DTests.cpp
  2d/graphics/TextPainter2DTests.cpp
  2d/graphics/TextPath2DTests.cpp
  2d/graphics/TileLayer2DTests.cpp
  2d/graphics/TileMapRenderer2DTests.cpp
  2d/graphics/TileMaps2DServiceTests.cpp
  2d/graphics/VectorAtlas2DTests.cpp
  2d/lighting/Lighting2DServiceTests.cpp
  2d/lighting/Lighting2DTests.cpp
  2d/navigation/AgentComponent2DTests.cpp
  2d/navigation/AvoidanceTests.cpp
  2d/navigation/Backends2DTests.cpp
  2d/navigation/CrowdTests.cpp
  2d/navigation/Navigation2DTests.cpp
  2d/navigation/NavMeshTests.cpp
  2d/navigation/NavMeshes2DServiceTests.cpp
  2d/navigation/ObstacleComponent2DTests.cpp
  2d/navigation/PathfindingTests.cpp
  2d/navigation/SmallNavigationBackend2DTests.cpp
  2d/nodes/NodeTree2DTests.cpp
  2d/particles/Emitters2DServiceTests.cpp
  2d/particles/GpuSimulation2DTests.cpp
  2d/particles/Particles2DTests.cpp
  2d/physics/AssemblyTests.cpp
  2d/physics/BackendRegistry2DTests.cpp
  2d/physics/BodyComponent2DTests.cpp
  2d/physics/BodyMotionTests.cpp
  2d/physics/BodyOccluders2DTests.cpp
  2d/physics/BodyTransferTests.cpp
  2d/physics/Character2DTests.cpp
  2d/physics/CollisionShape2DTests.cpp
  2d/physics/ContractBodies2DTests.cpp
  2d/physics/ContractCharacters2DTests.cpp
  2d/physics/ContractForceFields2DTests.cpp
  2d/physics/ContractJoints2DTests.cpp
  2d/physics/ContractRagdolls2DTests.cpp
  2d/physics/ContractVehicles2DTests.cpp
  2d/physics/ContactTests.cpp
  2d/physics/DestructionTests.cpp
  2d/physics/DeterminismTests.cpp
  2d/physics/FluidTests.cpp
  2d/physics/ForceFieldTests.cpp
  2d/physics/JointRuntimeTests.cpp
  2d/physics/PhysicsServices2DTests.cpp
  2d/physics/RigidCharacterTests.cpp
  2d/physics/SensesTests.cpp
  2d/physics/SmallBackend2DTests.cpp
  2d/physics/SoundOcclusionTests.cpp
  2d/physics/TileCollision2DTests.cpp
  2d/physics/TileLayerCollision2DTests.cpp
  2d/physics/VehicleTests.cpp
  2d/physics/WorldQueries2DTests.cpp
  2d/physics/WorldStateTests.cpp
  2d/physics/WorldTests.cpp
  2d/physics/WorldTuningTests.cpp
  2d/physics/box2d/SimulationTests.cpp
  2d/procedural/GeneratorHashes2DTests.cpp
  2d/procedural/Generators2DServiceTests.cpp
  2d/procedural/Placement2DTests.cpp
  2d/procedural/Procedural2DTests.cpp
  2d/procedural/TilingTests.cpp
  2d/spatial/GridAlgorithmTests.cpp
  2d/spatial/Indexes2DServiceTests.cpp
  2d/spatial/OverlapWorld2DTests.cpp
  2d/spatial/Spatial2DTests.cpp
  2d/tiled/AutoMapper2DTests.cpp
  2d/tiled/MapAssetTests.cpp
  2d/tiled/MapQuery2DTests.cpp
  2d/tiled/Maps2DServiceTests.cpp
  2d/tiled/TiledTests.cpp
  3d/animation/Animation3DRedrawTests.cpp
  3d/animation/Animator3DTests.cpp
  3d/animation/Animators3DServiceTests.cpp
  3d/animation/BoneAttachment3DTests.cpp
  3d/animation/BoneMap3DTests.cpp
  3d/animation/Clip3DTests.cpp
  3d/animation/ClipPlayer3DTests.cpp
  3d/animation/ContractSkeletonModifier3DTests.cpp
  3d/animation/MorphTargets3DTests.cpp
  3d/animation/Skeleton3DTests.cpp
  3d/animation/SkeletonModifier3DTests.cpp
  3d/animation/Timeline3DTests.cpp
  3d/animation/TimelinePlayer3DTests.cpp
  3d/animation/TimelinePlayers3DServiceTests.cpp
  3d/animation/Track3DTests.cpp
  3d/gltf/AccessorReader3DTests.cpp
  3d/gltf/GltfAnimationPointer3DTests.cpp
  3d/gltf/AudioGraphParser3DTests.cpp
  3d/gltf/BehaviorParser3DTests.cpp
  3d/gltf/ContractExtensions3DTests.cpp
  3d/gltf/GltfExtensions3DTests.cpp
  3d/gltf/GltfReaderRules3DTests.cpp
  3d/gltf/GltfReader3DTests.cpp
  3d/gltf/GltfWriter3DTests.cpp
  3d/graphics/AirOptics3DTests.cpp
  3d/graphics/Anchor3DTests.cpp
  3d/graphics/AntialiasingMaterial3DTests.cpp
  3d/graphics/Behavior3DTests.cpp
  3d/graphics/BehaviorOperations3DContractTests.cpp
  3d/graphics/Camera3DTests.cpp
  3d/graphics/CameraControl3DTests.cpp
  3d/graphics/Capabilities3DTests.cpp
  3d/graphics/Captions3DTests.cpp
  3d/graphics/EffectMaterial3DTests.cpp
  3d/graphics/Frame3DTests.cpp
  3d/graphics/Gizmo3DTests.cpp
  3d/graphics/Graphics3DContractTests.cpp
  3d/graphics/GuiPanel3DTests.cpp
  3d/graphics/GuiPanelShape3DTests.cpp
  3d/graphics/InstanceAssembly3DTests.cpp
  3d/graphics/InstanceAttributes3DTests.cpp
  3d/graphics/LightClusters3DTests.cpp
  3d/graphics/FogVolumeComponent3DTests.cpp
  3d/graphics/LightProbeGridComponent3DTests.cpp
  3d/graphics/LodLevels3DTests.cpp
  3d/graphics/MapTexture3DTests.cpp
  3d/graphics/Material3DTests.cpp
  3d/graphics/MaterialFile3DTests.cpp
  3d/graphics/MaterialGraph3DTests.cpp
  3d/graphics/MaterialPresets3DTests.cpp
  3d/graphics/Mesh3DTests.cpp
  3d/graphics/MeshPool3DTests.cpp
  3d/graphics/EnvironmentBaker3DTests.cpp
  3d/graphics/EnvironmentComponent3DTests.cpp
  3d/graphics/LightComponent3DTests.cpp
  3d/graphics/MeshComponent3DTests.cpp
  3d/graphics/MeshData3DTests.cpp
  3d/graphics/MeshBooleans3DTests.cpp
  3d/graphics/MeshTools3DTests.cpp
  3d/graphics/Meshes3DServiceTests.cpp
  3d/graphics/Model3DTests.cpp
  3d/graphics/ModelExport3DTests.cpp
  3d/graphics/ModelObjects3DTests.cpp
  3d/graphics/ModelAtlas3DTests.cpp
  3d/graphics/ModelView3DTests.cpp
  3d/graphics/ModelVoices3DTests.cpp
  3d/graphics/OccluderMesh3DTests.cpp
  3d/graphics/OcclusionBuffer3DTests.cpp
  3d/graphics/PathPace3DTests.cpp
  3d/graphics/PlanarCamera3DTests.cpp
  3d/graphics/Pointer3DTests.cpp
  3d/graphics/Visibility3DTests.cpp
  3d/graphics/Parameters3DTests.cpp
  3d/graphics/PostMasks3DTests.cpp
  3d/graphics/PostMaterial3DTests.cpp
  3d/graphics/QualityController3DTests.cpp
  3d/graphics/Primitives3DTests.cpp
  3d/graphics/ProbeTiles3DTests.cpp
  3d/graphics/RawShaders3DTests.cpp
  3d/graphics/ClipCap3DTests.cpp
  3d/graphics/ClipPlanes3DTests.cpp
  3d/graphics/Contour3DTests.cpp
  3d/graphics/ContractBakedLight3DTests.cpp
  3d/graphics/ContractPickSources3DTests.cpp
  3d/graphics/ContractScenes3DTests.cpp
  3d/graphics/CopyBlocks3DTests.cpp
  3d/graphics/SvgExport3DTests.cpp
  3d/graphics/Wireframe3DTests.cpp
  3d/graphics/DebugDraw3DTests.cpp
  3d/graphics/DecalComponent3DTests.cpp
  3d/graphics/ReflectionProbeComponent3DTests.cpp
  3d/graphics/RenderPasses3DTests.cpp
  3d/graphics/MaterialMaps3DTests.cpp
  3d/graphics/MaterialModels3DTests.cpp
  3d/graphics/RenderState3DTests.cpp
  3d/graphics/RenderSettings3DTests.cpp
  3d/graphics/Renderer3DTests.cpp
  3d/graphics/Renderer3DViewsTests.cpp
  3d/graphics/ShaderEffect3DTests.cpp
  3d/graphics/Shaders3DTests.cpp
  3d/graphics/ShadowAtlas3DTests.cpp
  3d/graphics/ShadowCache3DTests.cpp
  3d/graphics/ShadowPlanner3DTests.cpp
  3d/graphics/SkyBodies3DTests.cpp
  3d/graphics/SplatOrder3DTests.cpp
  3d/graphics/Splats3DTests.cpp
  3d/graphics/SpzReader3DTests.cpp
  3d/graphics/SurfaceShaders3DTests.cpp
  3d/graphics/RenderWorld3DTests.cpp
  3d/graphics/SceneTransition3DTests.cpp
  3d/graphics/Lines3DTests.cpp
  3d/graphics/PointCloud3DTests.cpp
  3d/graphics/PointOctree3DTests.cpp
  3d/graphics/PointPlanner3DTests.cpp
  3d/graphics/Points3DTests.cpp
  3d/graphics/Sprite3DTests.cpp
  3d/graphics/SpriteComponent3DTests.cpp
  3d/graphics/Text3DTests.cpp
  3d/graphics/TextComponent3DTests.cpp
  3d/graphics/TextMesher3DTests.cpp
  3d/graphics/TextPath3DTests.cpp
  3d/graphics/MeshLevels3DTests.cpp
  3d/graphics/TextureLevels3DTests.cpp
  3d/graphics/TimeOfDayComponent3DTests.cpp
  3d/graphics/VertexAnimation3DTests.cpp
  3d/graphics/Volume3DTests.cpp
  3d/graphics/VoxelBlocks3DTests.cpp
  3d/graphics/Water3DTests.cpp
  3d/graphics/WorldInspector3DTests.cpp
  3d/graphics/XrControllers3DTests.cpp
  3d/graphics/XrHands3DTests.cpp
  3d/lighting/Environment3DTests.cpp
  3d/lighting/Fog3DTests.cpp
  3d/lighting/Light3DTests.cpp
  3d/lighting/LightHarmonics3DTests.cpp
  3d/lighting/LightProbes3DTests.cpp
  3d/lighting/LightProfile3DTests.cpp
  3d/lighting/TimeOfDay3DTests.cpp
  3d/navigation/AgentComponent3DTests.cpp
  3d/navigation/Backends3DTests.cpp
  3d/navigation/CrowdTests.cpp
  3d/navigation/NavMeshTests.cpp
  3d/navigation/NavMeshes3DServiceTests.cpp
  3d/navigation/NavVolume3DTests.cpp
  3d/navigation/NavigationDrawing3DTests.cpp
  3d/navigation/ObstacleComponent3DTests.cpp
  3d/navigation/SmallNavigationBackend3DTests.cpp
  3d/navigation/Steering3DTests.cpp
  3d/navigation/TeleportArc3DTests.cpp
  3d/nodes/AudioComponents3DTests.cpp
  3d/nodes/BehaviorGraph3DTests.cpp
  3d/nodes/BehaviorOperations3DTests.cpp
  3d/nodes/BehaviorPlayer3DTests.cpp
  3d/nodes/BehaviorReference3DTests.cpp
  3d/nodes/Component3DTests.cpp
  3d/nodes/HostileBehaviorGraphs3DTests.cpp
  3d/nodes/NodeTree3DTests.cpp
  3d/nodes/Path3DTests.cpp
  3d/nodes/WorldCells3DTests.cpp
  3d/physics/ArticulationTests.cpp
  3d/physics/BackendRegistry3DTests.cpp
  3d/physics/BoatTests.cpp
  3d/physics/BodyComponent3DTests.cpp
  3d/physics/Body3DTests.cpp
  3d/physics/ChainTests.cpp
  3d/physics/CharacterTests.cpp
  3d/physics/CollisionFilter3DTests.cpp
  3d/physics/CollisionShape3DTests.cpp
  3d/physics/ContactTests.cpp
  3d/physics/ContractBodies3DTests.cpp
  3d/physics/ContractForceFields3DTests.cpp
  3d/physics/ContractJoints3DTests.cpp
  3d/physics/ContractRagdolls3DTests.cpp
  3d/physics/ContractVehicles3DTests.cpp
  3d/physics/DeterminismTests.cpp
  3d/physics/ForceFieldTests.cpp
  3d/physics/FractureTests.cpp
  3d/physics/GltfPhysicsTests.cpp
  3d/physics/HelperTests.cpp
  3d/physics/Joint3DTests.cpp
  3d/physics/PhysicsDrawing3DTests.cpp
  3d/physics/PhysicsServices3DTests.cpp
  3d/physics/PhysicsTypes3DTests.cpp
  3d/physics/PortableStateTests.cpp
  3d/physics/QueryTests.cpp
  3d/physics/RagdollTests.cpp
  3d/physics/RigidCharacterTests.cpp
  3d/physics/SensesTests.cpp
  3d/physics/SmallBackend3DTests.cpp
  3d/physics/SoftBodyTests.cpp
  3d/physics/SoundOcclusionTests.cpp
  3d/physics/VehicleComponent3DTests.cpp
  3d/physics/VehicleTests.cpp
  3d/physics/WorldStateTests.cpp
  3d/physics/PhysicsWorld3DTests.cpp
  3d/physics/jolt/Library3DTests.cpp
  3d/physics/jolt/Simulation3DTests.cpp
  3d/procedural/Booleans3DServiceTests.cpp
  3d/procedural/BuildingMesher3DTests.cpp
  3d/procedural/CityLayout3DTests.cpp
  3d/procedural/DistanceField3DTests.cpp
  3d/procedural/Erosion3DTests.cpp
  3d/procedural/GeneratorHashes3DTests.cpp
  3d/procedural/Generators3DServiceTests.cpp
  3d/procedural/LSystem3DTests.cpp
  3d/procedural/Metaballs3DTests.cpp
  3d/procedural/SpaceColonization3DTests.cpp
  3d/procedural/SurfaceExtraction3DTests.cpp
  3d/procedural/SurfaceScatter3DTests.cpp
  3d/procedural/TexturePattern3DTests.cpp
  3d/procedural/TextureProgram3DTests.cpp
  3d/procedural/TreeMesher3DTests.cpp
  3d/procedural/VoxelMesher3DTests.cpp
  3d/procedural/WaveFunctionCollapse3DTests.cpp
  3d/spatial/GridRay3DTests.cpp
  3d/spatial/Indexes3DServiceTests.cpp
  3d/spatial/KdTreeTests.cpp
  3d/spatial/MeshBvh3DTests.cpp
  3d/spatial/Spatial3DTests.cpp
  3d/particles/Cloth3DTests.cpp
  3d/particles/ContractHarbor3DTests.cpp
  3d/particles/ParticleEffect3DTests.cpp
  3d/particles/ParticleEmitter3DTests.cpp
  3d/particles/Particles3DPluginTests.cpp
  3d/particles/Emitters3DServiceTests.cpp
  3d/particles/FluidSolver3DTests.cpp
  3d/particles/GpuSimulation3DTests.cpp
  3d/particles/Trail3DTests.cpp
  3d/terrain/Terrain3DTests.cpp
  3d/terrain/ContractTerrain3DTests.cpp
  3d/terrain/ContractTileMap3DTests.cpp
  3d/terrain/CopiedAsset3DTests.cpp
  3d/terrain/TerrainComponent3DTests.cpp
  3d/terrain/TerrainLod3DTests.cpp
  3d/terrain/TerrainScatter3DTests.cpp
  3d/terrain/TerrainStream3DTests.cpp
  3d/terrain/TerrainSurface3DTests.cpp
  3d/terrain/TerrainTiles3DTests.cpp
  3d/terrain/TileMap3DTests.cpp
  3d/terrain/TileMapBake3DTests.cpp
  3d/terrain/TileMapComponent3DTests.cpp
  3d/terrain/TileMapWithoutPhysics3DTests.cpp
  ai/AiServicesTests.cpp
  ai/DecisionTests.cpp
  ai/PerceptionTests.cpp
  ai/StateMachineTests.cpp
  animation/BlendTreeTests.cpp
  animation/PlayheadTests.cpp
  animation/StateGraphPlayerTests.cpp
  animation/StateGraphPlayersServiceTests.cpp
  assets/AssetIdsTests.cpp
  assets/AssetReloadTests.cpp
  assets/AssetTests.cpp
  assets/ContractAssetsTests.cpp
  assets/ContractConverterTests.cpp
  assets/ContractKindTests.cpp
  assets/GuardedLoadTests.cpp
  assets/SharedAssetTests.cpp
  audio/AcousticsTests.cpp
  audio/AnalyzerTests.cpp
  audio/AudioAssetTests.cpp
  audio/AudioCaptureTests.cpp
  audio/AudioEffectTests.cpp
  audio/AudioClosingTests.cpp
  audio/AudioInterruptionTests.cpp
  audio/AudioOutputTests.cpp
  audio/AudioPauseTests.cpp
  audio/AudioReplacementTests.cpp
  audio/AudioSessionTests.cpp
  audio/AudioStreamTests.cpp
  audio/AudioTapTests.cpp
  audio/BinauralTests.cpp
  audio/ContractEffectTests.cpp
  audio/DecodersTests.cpp
  audio/FormattedOutputTests.cpp
  audio/FreeverbTests.cpp
  audio/HrtfFileTests.cpp
  audio/HrtfSetTests.cpp
  audio/MixerServiceTests.cpp
  audio/MixerTests.cpp
  audio/OggPageIndexTests.cpp
  audio/OpusStreamTests.cpp
  audio/OutputRestTests.cpp
  audio/OutputWatchTests.cpp
  audio/PulledOutputTests.cpp
  audio/RemoteSoundTests.cpp
  audio/SoundEffectsServiceTests.cpp
  audio/SoundGraphTests.cpp
  audio/SoundTests.cpp
  audio/SoundsServiceTests.cpp
  audio/SpatializationTests.cpp
  audio/SurroundTests.cpp
  audio/StreamedSoundTests.cpp
  audio/VoiceSmoothnessTests.cpp
  audio/WaveformTests.cpp
  audio/VorbisStreamTests.cpp
  content/BinaryTests.cpp
  content/BootstrapTests.cpp
  content/BootstrapWriterTests.cpp
  content/CatalogTests.cpp
  content/ChannelPublisherTests.cpp
  content/ChunkerTests.cpp
  content/CompressionTests.cpp
  content/ContentContractTests.cpp
  content/ContentBuilderTests.cpp
  content/ContentCryptoTests.cpp
  content/ContentManagerTests.cpp
  content/ContentPackTests.cpp
  content/ContentStartTests.cpp
  content/HostileInputTests.cpp
  content/HpakPackageTests.cpp
  content/HttpTransportTests.cpp
  content/KeyStoreTests.cpp
  content/LocalStoreTests.cpp
  content/ManifestTests.cpp
  content/RecordCacheTests.cpp
  content/ReleaseAcceptanceTests.cpp
  content/ReleaseBuilderTests.cpp
  content/ReleaseInspectorTests.cpp
  content/ReleaseStagerTests.cpp
  content/ReleaseStreamingTests.cpp
  content/ReleaseTests.cpp
  content/ShardTests.cpp
  content/UpdaterTests.cpp
  conversation/ConversationTests.cpp
  conversation/ConversationsServiceTests.cpp
  core/AppConfigTests.cpp
  core/AppIdentifierTests.cpp
  core/BackgroundTasksTests.cpp
  core/Base64Tests.cpp
  core/ByteReaderTests.cpp
  core/ContainerTests.cpp
  core/ContractArgumentsTests.cpp
  core/ContractLayerTests.cpp
  core/BackendRegistryTests.cpp
  core/ContractRegistryTests.cpp
  core/ContractTablesTests.cpp
  core/CoreTests.cpp
  core/CryptoTests.cpp
  core/DateTimeTests.cpp
  core/EngineEventsTests.cpp
  core/EngineTests.cpp
  core/ErrorScreenTests.cpp
  core/ErrorScreensTests.cpp
  core/EventBusTests.cpp
  core/ExceptionTextTests.cpp
  core/FloatBufferTests.cpp
  core/Fnv1aTests.cpp
  core/FrameClockTests.cpp
  core/FrameOrderTests.cpp
  core/FrameThreadTests.cpp
  core/FunctionTests.cpp
  core/HeldCallbackTests.cpp
  core/HexTests.cpp
  core/JobSystemTests.cpp
  core/JsonReaderTests.cpp
  core/JsonValidatorTests.cpp
  core/kernel/ApplicationsTests.cpp
  core/kernel/ContractChecksTests.cpp
  core/kernel/ContractServicesTests.cpp
  core/kernel/EnginePluginsTests.cpp
  core/kernel/KernelTests.cpp
  core/kernel/PluginSetTests.cpp
  core/kernel/ProcessTests.cpp
  core/kernel/SnapshotStoresServiceTests.cpp
  core/kernel/StageRunnerTests.cpp
  core/LifetimeTests.cpp
  core/LogTests.cpp
  core/MessagePackReaderTests.cpp
  core/MessagePackTests.cpp
  core/PluginCallsTests.cpp
  core/RedrawTests.cpp
  core/ResultTests.cpp
  core/SceneManagerTests.cpp
  core/SerialQueueTests.cpp
  core/SignalTests.cpp
  core/SimilarNameTests.cpp
  core/SnapshotsTests.cpp
  core/StepHashesTests.cpp
  core/TweenSchedulerTests.cpp
  core/TweenTests.cpp
  core/TypeRegistryTests.cpp
  core/VariantTests.cpp
  core/WindowShapeTests.cpp
  core/XmlTests.cpp
  debug/ConsoleTests.cpp
  debug/CountersTests.cpp
  debug/DebugPluginTests.cpp
  debug/DebugServicesTests.cpp
  debug/DrawingTests.cpp
  debug/GpuCaptureTests.cpp
  debug/GuiCommandsTests.cpp
  debug/ObjectAccountTests.cpp
  debug/ObjectCounterTests.cpp
  debug/PickingTests.cpp
  debug/ProfilerTests.cpp
  debug/StatisticsServiceTests.cpp
  debug/StatsTests.cpp
  debug/StatsWindowTests.cpp
  debug/TraceRecorderTests.cpp
  debug/TypeInspectorTests.cpp
  gpu/CodeStoreTests.cpp
  gpu/ContractDeviceTests.cpp
  gpu/DeviceRequestsTests.cpp
  gpu/DevicesTests.cpp
  gpu/FrameArenaTests.cpp
  gpu/FrameCaptureTests.cpp
  gpu/FrameConversionTests.cpp
  gpu/direct3d/CompileQueueTests.cpp
  gpu/AdapterPreferenceTests.cpp
  gpu/HandleTableTests.cpp
  gpu/NullDeviceTests.cpp
  gpu/PassTimelineTests.cpp
  gpu/PipelineCompilesTests.cpp
  gpu/PipelineFileTests.cpp
  gpu/PipelineKeyTests.cpp
  gpu/PixelConverterTests.cpp
  gpu/ResourceSetsTests.cpp
  gpu/RetireQueueTests.cpp
  gpu/SurfaceTurnTests.cpp
  gpu/WindowBuffersTests.cpp
  graphics/ColorVisionTests.cpp
  graphics/CurrentDeviceTests.cpp
  graphics/ExternalTextureTests.cpp
  graphics/FrameComposerTests.cpp
  graphics/FrameSourcesTests.cpp
  graphics/ImageComparisonTests.cpp
  graphics/ImageDecodersTests.cpp
  graphics/PictureTurnTests.cpp
  graphics/VectorFormatsServiceTests.cpp
  graphics/VectorImageTests.cpp
  graphics/VideoDecodersTests.cpp
  graphics/VideosServiceTests.cpp
  graphics/NativeInteropTests.cpp
  graphics/PresenterServiceTests.cpp
  graphics/QueuedWorkTests.cpp
  graphics/GradientTests.cpp
  graphics/RenderGraphTests.cpp
  graphics/GizmoInputTests.cpp
  graphics/GizmoTests.cpp
  graphics/ColorLutTests.cpp
  graphics/ComputeProgramTests.cpp
  graphics/ContractTexturesTests.cpp
  graphics/SamplerCacheTests.cpp
  graphics/ScreenCanvasTests.cpp
  graphics/BasisTextureTests.cpp
  graphics/TextureCompressionTests.cpp
  graphics/TextureImageTests.cpp
  graphics/TextureSimulationTests.cpp
  graphics/StreamingTests.cpp
  graphics/TextureStreamingTests.cpp
  graphics/TextureWriterTests.cpp
  graphics/GraphicsTests.cpp
  graphics/ImageFiltersTests.cpp
  graphics/ImageOutlineTests.cpp
  graphics/ImagePaletteTests.cpp
  graphics/MemoryTrimTests.cpp
  graphics/PipelineQueuesTests.cpp
  graphics/PipelineWritesTests.cpp
  graphics/ShaderLocationsTests.cpp
  graphics/ShaderTests.cpp
  graphics/WebpImageTests.cpp
  input/ActionMapTests.cpp
  input/ActionMapsServiceTests.cpp
  input/ActionSequencesTests.cpp
  input/DevicesTests.cpp
  input/FiltersTests.cpp
  input/GamepadMotionTests.cpp
  input/GamepadsTests.cpp
  input/GestureTests.cpp
  input/ContractActionsTests.cpp
  input/GlyphSetsTests.cpp
  input/RecordingTests.cpp
  input/EditingKeysTests.cpp
  input/InputPluginTests.cpp
  input/InputTests.cpp
  input/TouchResamplerTests.cpp
  input/PenReadingTests.cpp
  input/PointerEmulationTests.cpp
  input/RecognizersTests.cpp
  input/SettingsServiceTests.cpp
  input/UsersTests.cpp
  io/AddressTests.cpp
  io/ContractPackageTests.cpp
  io/FileSystemsServiceTests.cpp
  io/FilesServiceTests.cpp
  io/MountsServiceTests.cpp
  io/IoTests.cpp
  io/PackageWatcherTests.cpp
  io/ZipFileTests.cpp
  localization/CalendarTests.cpp
  localization/CatalogSourcesTests.cpp
  localization/CatalogTests.cpp
  localization/PluralRulesTests.cpp
  math/AngleLimitTests.cpp
  math/BatchMathTests.cpp
  math/ColorSpaceTests.cpp
  math/ColorTransformTests.cpp
  math/Geometry3DTests.cpp
  math/GerstnerWaves3DTests.cpp
  math/MathTests.cpp
  math/MatrixTests.cpp
  math/Morph2DTests.cpp
  math/Noise3DTests.cpp
  math/PolygonSampler2DTests.cpp
  math/Polygon2DTests.cpp
  math/ProceduralTests.cpp
  math/QuatTests.cpp
  math/Raycast2DTests.cpp
  math/ParametricCurve3DTests.cpp
  math/RoundedPolygon2DTests.cpp
  math/Spline3DTests.cpp
  math/SignalFilterTests.cpp
  math/SphericalCoordinatesTests.cpp
  math/SphericalHarmonicsTests.cpp
  math/Transform3DTests.cpp
  math/TriangulatorTests.cpp
  math/UtilityTests.cpp
  math/Vec3Tests.cpp
  math/Voronoi2DTests.cpp
  math/VectorTests.cpp
  math/WaveSpectrum3DTests.cpp
  model/BakedSkyTests.cpp
  model/BooleanBakerTests.cpp
  model/ClipPreparerTests.cpp
  model/CollisionBakerTests.cpp
  model/ExrConverterTests.cpp
  model/FractureBakerTests.cpp
  model/IconDrawerTests.cpp
  model/ImpostorBakerTests.cpp
  model/LightmapBakerTests.cpp
  model/ModelPreparerTests.cpp
  model/NavMeshBakerTests.cpp
  model/TextureEncoderTests.cpp
  model/VertexAnimationBakerTests.cpp
  net/BitStreamTests.cpp
  net/CommandHistoryTests.cpp
  net/ConnectTokenTests.cpp
  net/ContractSocketTests.cpp
  net/ContractWebSocketTests.cpp
  net/DirectExchangeTests.cpp
  net/DirectSessionTests.cpp
  net/HttpServiceTests.cpp
  net/HttpTests.cpp
  net/LobbiesServiceTests.cpp
  net/LobbyConnectionTests.cpp
  net/LocalNetworkTests.cpp
  net/MatchClockTests.cpp
  net/MatchReplayTests.cpp
  net/MessageFramingTests.cpp
  net/NatSimulator.cpp
  net/NetRedrawTests.cpp
  net/NetworkAddressTests.cpp
  net/NetworkExtensionsTests.cpp
  net/NetworkToolsPluginTests.cpp
  net/PeerContractTests.cpp
  net/PeerMembersContractTests.cpp
  net/PeerWatchTests.cpp
  net/RemoteFileTests.cpp
  net/RemoteFilesPluginTests.cpp
  net/SessionsServiceTests.cpp
  net/SocketTests.cpp
  net/SocketsServiceTests.cpp
  net/StateReplicatorTests.cpp
  net/StateSchemaTests.cpp
  net/StunMessageTests.cpp
  net/UdpCipherTests.cpp
  net/UdpConnectionTests.cpp
  net/UdpHandshakeTests.cpp
  net/UdpProtocolTests.cpp
  net/UdpSessionTests.cpp
  net/UdpSocketTests.cpp
  net/WebRtcSessionTests.cpp
  net/WebTransportSessionTests.cpp
  net/WebTransportTests.cpp
  net/WebSocketProtocolTests.cpp
  net/WebSocketServerTests.cpp
  net/WebSocketTests.cpp
  net/quic/Http3WireTests.cpp
  net/quic/QpackTests.cpp
  net/quic/WebTransportWireTests.cpp
  nodes/ComponentTypesServiceTests.cpp
  nodes/NodeSerializerTests.cpp
  nodes/PrefabTests.cpp
  nodes/TreesServiceTests.cpp
  nodes/WorldTests.cpp
  particles/ModuleOptionsTests.cpp
  physics/ContactFiltersTests.cpp
  runtime/AccessibilityServiceTests.cpp
  platform/AccessibilityTests.cpp
  runtime/android/AccessibilityTests.cpp
  runtime/android/BatteryStatusTests.cpp
  runtime/android/DeviceInfoTests.cpp
  runtime/android/FramePacerTests.cpp
  runtime/android/ThermalStatusTests.cpp
  runtime/CrashGuardTests.cpp
  runtime/CrashReportsServiceTests.cpp
  platform/DevelopmentConnectionTests.cpp
  platform/FoldTests.cpp
  platform/LaunchStackTests.cpp
  platform/NativeOverlaysTests.cpp
  platform/PackageReloadTests.cpp
  platform/StreamTests.cpp
  runtime/SystemFontReaderTests.cpp
  runtime/FrameCallbackGateTests.cpp
  runtime/FrameDriverServiceTests.cpp
  runtime/FrameRateGateTests.cpp
  runtime/headless/DeviceTests.cpp
  runtime/InputAgeTests.cpp
  runtime/ProcessorCheckTests.cpp
  platform/PixelDensityCapTests.cpp
  runtime/android/GamepadMappingsTests.cpp
  runtime/android/GamepadStatesTests.cpp
  runtime/android/GlesVersionTests.cpp
  runtime/android/HandledMessagesTests.cpp
  runtime/android/KeyClaimsTests.cpp
  runtime/android/YuvImageTests.cpp
  runtime/cldr/FormatterTests.cpp
  runtime/PluginViewsTests.cpp
  runtime/FrameTimerTests.cpp
  runtime/GraphicsStartupTests.cpp
  runtime/GraphicsApiOrderTests.cpp
  platform/KeptEventsTests.cpp
  platform/FileUrlTests.cpp
  platform/LaunchOptionsTests.cpp
  runtime/linux/BatteryReaderTests.cpp
  runtime/linux/LanguagesReaderTests.cpp
  runtime/linux/SystemReaderTests.cpp
  runtime/linux/TextOffsetsTests.cpp
  runtime/linux/TimeZoneReaderTests.cpp
  runtime/linux/WaylandInputRegionTests.cpp
  runtime/linux/VisualColorTests.cpp
  platform/NativeCallsTests.cpp
  platform/NativePartServicesTests.cpp
  platform/SystemDisplaysTests.cpp
  platform/BackgroundHoldsServiceTests.cpp
  platform/ClipboardTests.cpp
  platform/ContractEventsTests.cpp
  platform/DesktopTests.cpp
  platform/MainThreadServiceTests.cpp
  platform/NativeHandlesTests.cpp
  platform/GamepadsServiceTests.cpp
  platform/AppOutputsServiceTests.cpp
  platform/OutputsServiceTests.cpp
  platform/TextInputServiceTests.cpp
  platform/WindowContractTests.cpp
  platform/WindowRequestsTests.cpp
  platform/DeviceScreenTests.cpp
  platform/NativeLibrariesTests.cpp
  platform/NativeSignatureTests.cpp
  platform/PlatformTests.cpp
  platform/HotReloadPluginTests.cpp
  platform/ReloadHandlersTests.cpp
  platform/PluginManifestTests.cpp
  platform/PluginScenesTests.cpp
  runtime/PlayerTests.cpp
  platform/ReturnHoldTests.cpp
  runtime/RuntimePluginTests.cpp
  platform/SdkShadersTests.cpp
  platform/SafeAreaTests.cpp
  runtime/ProcessTests.cpp
  runtime/SharedTextInputTests.cpp
  runtime/sdl/EventsTests.cpp
  runtime/sdl/GamepadsTests.cpp
  runtime/sdl/HeldModifiersTests.cpp
  runtime/sdl/HintsTests.cpp
  runtime/sdl/PostedEventsTests.cpp
  runtime/sdl/MouseMotionTests.cpp
  runtime/sdl/OutputPlacementTests.cpp
  runtime/sdl/FullscreenRequestTests.cpp
  runtime/sdl/TextInputTests.cpp
  runtime/sdl/linux/WaylandDisplaysTests.cpp
  runtime/sdl/WindowTests.cpp
  runtime/SupportedOrientationsTests.cpp
  runtime/SurfaceCheckTests.cpp
  runtime/ControllerRouteTests.cpp
  runtime/GamepadPressesTests.cpp
  runtime/GamepadTriggersTests.cpp
  platform/SystemTests.cpp
  platform/TextCurveTests.cpp
  platform/TakingFramesTests.cpp
  platform/UnseenAppTests.cpp
  platform/SystemVideoDecodersServiceTests.cpp
  platform/BoundaryGuardTests.cpp
  platform/MouseModeTests.cpp
  platform/WindowConfigTests.cpp
  platform/WindowPlacementTests.cpp
  platform/DisplayTests.cpp
  platform/DisplaysTests.cpp
  platform/EmbeddedRecordingTests.cpp
  platform/EmbeddedRuntimeTests.cpp
  runtime/windows/PowerStatusTests.cpp
  runtime/worker/EventsTests.cpp
  runtime/worker/GamepadsTests.cpp
  runtime/worker/KeysTests.cpp
  scenes/SceneNodesTests.cpp
  scenes/ScenesTests.cpp
  scenes/ViewsTests.cpp
  storage/AsyncStorageTests.cpp
  storage/CloudSavesTests.cpp
  storage/PreferencesReplacementTests.cpp
  storage/SaveConflictTests.cpp
  storage/SharedStorageTests.cpp
  storage/StorageFilesTests.cpp
  storage/StoragePluginTests.cpp
  storage/StorageServicesTests.cpp
  storage/FileLocksTests.cpp
  storage/StorageTests.cpp
  test/FakesTests.cpp
  test/PluginHarnessTests.cpp
  text/BitmapFontTests.cpp
  text/BufferTests.cpp
  text/ChangeSetTests.cpp
  text/CharacterSetTests.cpp
  text/ColorGlyphTests.cpp
  text/DocumentTests.cpp
  text/EditingTests.cpp
  text/EditingWindowTests.cpp
  text/EffectsServiceTests.cpp
  text/FontFormatsTests.cpp
  text/FontLibraryTests.cpp
  text/FontTests.cpp
  text/GlyphFieldsTests.cpp
  text/GlyphTablesTests.cpp
  text/HighlightRulesTests.cpp
  text/IconsServiceTests.cpp
  text/LanguageSegmentersTests.cpp
  text/HunkMapperTests.cpp
  text/LineDiffTests.cpp
  text/LayoutCacheTests.cpp
  text/LineHeightTests.cpp
  text/LineHeightsTests.cpp
  text/OutlinesTests.cpp
  text/RangeSetTests.cpp
  text/RichTextLayoutTests.cpp
  text/RichTextMarkupTests.cpp
  text/RuleHighlighterTests.cpp
  text/SearchTests.cpp
  text/SelectionTests.cpp
  text/ShapersTests.cpp
  text/ShapingTests.cpp
  text/SystemFontTests.cpp
  timers/TimersTests.cpp
  tweens/TweensTests.cpp
  ui/accessibility/AccessibilityTreeTests.cpp
  ui/AnchoredLayoutTests.cpp
  ui/AnchorTests.cpp
  ui/BackendTests.cpp
  ui/ChartTests.cpp
  ui/CodeEditorTests.cpp
  ui/CollectionDiffTests.cpp
  ui/CollectionTests.cpp
  ui/CollectionTreeTests.cpp
  ui/CommandPaletteTests.cpp
  ui/ComponentAssetTests.cpp
  ui/components/containers/SplitterTests.cpp
  ui/components/containers/SplitterTouchTests.cpp
  ui/components/containers/TabsTests.cpp
  ui/ComponentTests.cpp
  ui/DataGridTests.cpp
  ui/DatePickerTests.cpp
  ui/DerivedThemesTests.cpp
  ui/DirectionalInsetsTests.cpp
  ui/DisplayListTests.cpp
  ui/DragFollowTests.cpp
  ui/DragSessionTests.cpp
  ui/editing/CodeTypingTests.cpp
  ui/editing/EditableTextTests.cpp
  ui/editing/TextEditorViewTests.cpp
  ui/editing/TextFieldLayoutTests.cpp
  ui/editing/TextHandlesTests.cpp
  ui/editing/TextHandlesViewTests.cpp
  ui/editing/TextSessionTests.cpp
  ui/FilePreviewsServiceTests.cpp
  ui/FocusRingTests.cpp
  ui/FocusSearchTests.cpp
  ui/GuiAnchorTests.cpp
  ui/GuiHandoverTests.cpp
  ui/GuiLayerTests.cpp
  ui/GuiTests.cpp
  ui/GuisServiceTests.cpp
  ui/ImageLibraryTests.cpp
  ui/MessageTests.cpp
  ui/NavigationTests.cpp
  ui/LongPressTests.cpp
  ui/NodeEventTests.cpp
  ui/OutputPluginTests.cpp
  ui/PlayAreaTests.cpp
  ui/RoutersServiceTests.cpp
  ui/RouterTests.cpp
  ui/SceneGuiTests.cpp
  ui/ScrollbarTests.cpp
  ui/StyleTests.cpp
  ui/SurfacesServiceTests.cpp
  ui/ImmediateGuiTests.cpp
  ui/InspectorTests.cpp
  ui/KindEventTests.cpp
  ui/LabelTests.cpp
  ui/LanguageServicesTests.cpp
  ui/LayerTests.cpp
  ui/LayoutEngineTests.cpp
  ui/LayoutTests.cpp
  ui/MediaViewTests.cpp
  ui/MessageStackTests.cpp
  ui/RuntimeViewTests.cpp
  ui/FocusTests.cpp
  ui/GameComponentTests.cpp
  ui/GestureArenaTests.cpp
  ui/GridLayoutTests.cpp
  ui/MountLinkTests.cpp
  ui/NativeViewSceneTests.cpp
  ui/NativeViewTests.cpp
  ui/NavigationResumeTests.cpp
  ui/NodeGestureTests.cpp
  ui/NodeKeyTests.cpp
  ui/NestedScrollTests.cpp
  ui/NodeStateTests.cpp
  ui/NodeTableTests.cpp
  ui/OverlayTests.cpp
  ui/PaintTests.cpp
  ui/PolygonNodeTests.cpp
  ui/PopupPlacementTests.cpp
  ui/PopupTests.cpp
  ui/PropertyEditorsServiceTests.cpp
  ui/PropertyReaderTests.cpp
  ui/RichTextComponentTests.cpp
  ui/RichTextEditorTests.cpp
  ui/RightToLeftTests.cpp
  ui/ScalingTests.cpp
  ui/ScrollArbiterTests.cpp
  ui/ScrollStretchTests.cpp
  ui/ScrollEventTests.cpp
  ui/ScrollerTests.cpp
  ui/SizeCacheTests.cpp
  ui/SlowFrameTests.cpp
  ui/SmoothEdgeTests.cpp
  ui/StaggeredPlacementTests.cpp
  ui/SurfaceTests.cpp
  ui/motion/InterpolationTests.cpp
  ui/motion/MotionTests.cpp
  ui/style/ComponentStyleTests.cpp
  ui/style/EffectsTests.cpp
  ui/style/StyleKeyTests.cpp
  ui/style/StyleWriterTests.cpp
  ui/style/ThemeTokenTests.cpp
  ui/TextEditorTests.cpp
  ui/TextFieldTests.cpp
  ui/ThemeFontsTests.cpp
  ui/ThemeSoundTests.cpp
  ui/ThemeTests.cpp
  ui/ThemesServiceTests.cpp
  ui/TimePickerTests.cpp
  ui/TimelineTests.cpp
  ui/TouchTargetTests.cpp
  ui/TreeTableTests.cpp
  ui/tools/FuzzyMatchTests.cpp
  ui/tools/GuiInspectorTests.cpp
  ui/tools/PropertyEditorsTests.cpp
  ui/tools/UndoStackTests.cpp
  ui/UiRedrawTests.cpp
  ui/UiServicesTests.cpp
  ui/VelocityTrackerTests.cpp
  ui/WheelTests.cpp
  viewport/ViewportTests.cpp
  xr/RigTests.cpp
  xr/XrButtonTests.cpp
  xr/XrRoomServiceTests.cpp
  xr/XrSessionsServiceTests.cpp
  xr/XrTests.cpp
)

# The helpers that the tests of the core and the tests of the Lua layer share, one object library that both programs link, so each program replaces the global allocation functions for `test::AllocationTracker`.
set(HAYLEN_TEST_SUPPORT_SOURCES
  support/ActionBindings.cpp
  support/AllocationTracker.cpp
  support/AudioFiles.cpp
  support/ContentParsers.cpp
  support/BehaviorGraphBuilder.cpp
  support/BehaviorGraphRun.cpp
  support/BehaviorModel.cpp
  support/ConsoleRequests.cpp
  support/ContentAppFixture.cpp
  support/ContentServer.cpp
  support/CountingPackage.cpp
  support/DamagedFonts.cpp
  support/DamagedNavMeshes.cpp
  support/DamagedNavMeshes2D.cpp
  support/FontCollection.cpp
  support/EngineFixture.cpp
  support/Environment.cpp
  support/EventLog.cpp
  support/LocalTransport.cpp
  support/LogListener.cpp
  support/LoopbackPeer.cpp
  support/LoopbackServer.cpp
  support/LoopbackWebSocket.cpp
  support/EventLoop.cpp
  support/FakeVideoDecoder.cpp
  support/TurnedVideo.cpp
  support/FeatureViews3D.cpp
  support/GltfFiles.cpp
  support/HeldAuthenticator.cpp
  support/HttpHead.cpp
  support/ImmediateGuiPlugin.cpp
  support/MaterialShaders.cpp
  support/MemoryMatchmaker.cpp
  support/MeshChecks3D.cpp
  support/NavMeshBackends2D.cpp
  support/NavMeshBackends3D.cpp
  support/ArrivingShadersPackage.cpp
  support/ReadRecordingPackage.cpp
  support/RecordingNativeViews.cpp
  support/ShaderPackages.cpp
  support/SpzFiles.cpp
  support/OggPages.cpp
  support/PhysicsQuery3DInputs.cpp
  support/PhysicsShapeInputs.cpp
  support/PortableStates3D.cpp
  support/ReleaseFixture.cpp
  support/TemporaryDirectory.cpp
  support/TestDevice.cpp
  support/TestFiles.cpp
  support/TestPaths.cpp
  support/TestProgram.cpp
  support/TestShaders.cpp
  support/ThreadExecutor.cpp
  support/RecordedEvent.cpp
  support/UiFixture.cpp
  support/ZipArchives.cpp
)

# The tests of the platform layer of SDL compile the translation of its events, the controllers, which virtual controllers of SDL stand in for, and the requests of fullscreen, which need no window.
add_library(haylen-test-support OBJECT ${HAYLEN_TEST_SUPPORT_SOURCES})
target_link_libraries(haylen-test-support PUBLIC haylen::engine haylen-plugins haylen-content-releases haylen::headless haylen::gpu SDL3::SDL3-static haylen-harfbuzz haylen-miniaudio haylen-stb haylen-monocypher libzip::zip ZLIB::ZLIB libzstd_static GTest::gtest)
# The tests reach into the engine's private headers on purpose, to check internals the public API hides.
target_include_directories(haylen-test-support PUBLIC "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
haylen_enable_warnings(haylen-test-support)
haylen_enable_coverage(haylen-test-support)

add_executable(haylen-tests ${HAYLEN_TEST_SOURCES})
# On Linux the tests start a process with the services of the platform, so they link the runtime of Linux whole but its entry, which holds the `main` of the apps. The other systems compile the parts of the platform layer that the tests reach.
if(HAYLEN_PLATFORM STREQUAL "linux")
  target_sources(haylen-tests PRIVATE "$<FILTER:$<TARGET_OBJECTS:haylen-runtime>,EXCLUDE,/runtime/linux/Main\\.cpp>")
  haylen_link_runtime_platform(haylen-tests PRIVATE)
else()
  target_sources(haylen-tests PRIVATE "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/Events.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/FullscreenRequest.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/Gamepads.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/GlContext.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/HeldModifiers.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/Hints.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/Keys.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/KnownGamepads.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/OutputPlacement.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/PostedEvents.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/TextInput.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/linux/WaylandDisplays.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/Window.cpp")
  haylen_embed_file(haylen-tests "${HAYLEN_GAMEPAD_MAPPINGS}" getGamepadMappings)
endif()
haylen_embed_file(haylen-tests "${HAYLEN_ANDROID_GAMEPAD_MAPPINGS}" getAndroidGamepadMappings)
set_target_properties(haylen-tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
# The tests export the variables that the drivers of a laptop with two GPUs read, like the player and the apps.
if(WIN32)
  target_sources(haylen-tests PRIVATE "${HAYLEN_ENGINE_DIR}/src/gpu/windows/AdapterPreferenceExports.cpp")
endif()
# The objects of the headless runtime reach only the programs that link it themselves, and the tests add every optional plugin of the build to their engines.
target_link_libraries(haylen-tests PRIVATE haylen-test-support haylen::test haylen-built-in-plugins haylen::headless haylen-system-readers haylen-cldr haylen-model-tool)
# The tests of the dedicated server run where the server builds, on the desktops.
if(TARGET haylen-server-runtime)
  target_sources(haylen-tests PRIVATE runtime/server/MetricsTests.cpp runtime/server/OptionsTests.cpp runtime/server/TickClockTests.cpp)
  target_link_libraries(haylen-tests PRIVATE haylen-server-runtime)
endif()
# The tests of the backend of Jolt build bodies with the API of Jolt itself.
target_link_libraries(haylen-tests PRIVATE Jolt)
# The tests of QUIC run where the engine builds it, and its private headers name the connections of ngtcp2 and the TLS of OpenSSL.
if(HAYLEN_QUIC)
  target_sources(haylen-tests PRIVATE net/quic/Http3ConnectionTests.cpp net/quic/WebTransportServerTests.cpp)
  target_link_libraries(haylen-tests PRIVATE ngtcp2_crypto_ossl_static ngtcp2_static OpenSSL::SSL OpenSSL::Crypto)
  # Windows trusts the root certificates in its store, which a test does not change.
  if(NOT WIN32)
    target_sources(haylen-tests PRIVATE net/quic/WebTransportTrustTests.cpp)
  endif()
endif()
# The tests of the data channels of WebRTC run where the engine builds them, and its private headers name the library that carries them.
if(HAYLEN_DATA_CHANNELS)
  target_sources(haylen-tests PRIVATE net/webrtc/WebRtcConnectionsTests.cpp)
  target_link_libraries(haylen-tests PRIVATE haylen-datachannel)
endif()
# The tests of the OpenXR runtime run where the engine builds OpenXR, and check what needs no headset.
if(HAYLEN_OPENXR)
  target_sources(haylen-tests PRIVATE runtime/openxr/BodyRestTests.cpp runtime/openxr/ConversionsTests.cpp runtime/openxr/FaceSharesTests.cpp runtime/openxr/ProfilesTests.cpp)
endif()
# The tests of the backend of Box2D read the limits of its simulation, whose header includes Box2D.
target_link_libraries(haylen-tests PRIVATE box2d::box2d)
# The header that native parts of plugins open the libraries of the system with calls the dynamic linker of POSIX.
if(HAYLEN_SYSTEM_API STREQUAL "posix")
  target_sources(haylen-tests PRIVATE native/posix/SystemLibraryTests.cpp)
endif()
# The queue of the compilations of Direct3D holds plain threads, so its tests run on every desktop, with its source from the GPU library on Windows and compiled into the tests elsewhere.
if(NOT WIN32)
  target_sources(haylen-tests PRIVATE "${HAYLEN_ENGINE_DIR}/src/gpu/direct3d/CompileQueue.cpp")
endif()
# The shader tests read the shaders of apps in `data/shaders`, which the build compiles with the pinned compiler as the engine compiles its own, the font tests read subsets of open fonts in `data/fonts` that keep the characters the tests use, the audio tests read short tones made for them in `data/audio`, in every compressed format the engine decodes, and the video tests read a clip made for them in `data/video`, the glTF tests read the files of `data/gltf`, which `haylen_art.gltf_fixtures` writes, and the WebP tests read the images of `data/images`.
# The checkout is the folder that holds the engine, without a separator at its end, so the paths that start from it join with one separator.
cmake_path(GET HAYLEN_ENGINE_DIR PARENT_PATH haylen_checkout_dir)
foreach(haylen_test_shader IN ITEMS antialiasing-gather compute effect-corners fog glow particles-drift3d particles-wind post-glow post-parameters post-scanlines raw-flat raw-pattern samples simulation sky sky-faces soft-tone surface-attributes surface-edges surface-glow surface-glow-edited surface-hooked surface-moved surface-painted surface-parameters surface-sky tint)
  haylen_compile_shader(haylen-test-support SOURCE "${CMAKE_CURRENT_LIST_DIR}/data/shaders/${haylen_test_shader}.glsl" DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shaders")
endforeach()
haylen_join_shader_files(haylen-test-shaders haylen-test-support)
haylen_open_shader_files(haylen-tests haylen-shader-files haylen-test-shaders)
get_filename_component(haylen_tests_shaders "${HAYLEN_SHADERS_DIR}" DIRECTORY)
set(haylen_test_paths data "${CMAKE_CURRENT_LIST_DIR}/data" testShaders "${CMAKE_CURRENT_BINARY_DIR}/shaders" shaders "${haylen_tests_shaders}")
# On Windows the tests also convert text to the UTF-16 of the system, run the decoder of Media Foundation, the font fallback of DirectWrite, the formatter of the ICU of Windows and the reader of the accessibility settings, which need no window, on the clip made for the tests in `data/video`.
if(WIN32)
  target_sources(haylen-tests PRIVATE core/WideTextTests.cpp runtime/windows/AccessibilityTests.cpp runtime/windows/FontsTests.cpp runtime/windows/FormatterTests.cpp runtime/windows/AccessibilitySettingsTests.cpp runtime/windows/VideoDecoderTests.cpp "${HAYLEN_ENGINE_DIR}/src/runtime/windows/AccessibilityElement.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/AccessibilityHostedWindow.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/AccessibilityHosts.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/AccessibilityRoot.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/AccessibilityTextRange.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/AccessibilityTree.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/Fonts.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/FontText.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/Formatter.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/AccessibilitySettings.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/Messages.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/Settings.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/MediaFoundation.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/VideoDecoder.cpp" "${HAYLEN_ENGINE_DIR}/src/runtime/windows/PackageStream.cpp")
  target_link_libraries(haylen-tests PRIVATE advapi32 dwrite ole32 oleaut32 mfuuid uiautomationcore)
endif()
# On Linux the tests also find the fonts of the system through fontconfig, where the system has it, tell the changes of the accessible elements as the assistive technologies of AT-SPI hear them, drive the desktop of a Wayland session on the compositor that "HAYLEN_TEST_WAYLAND_DISPLAY" names and run the decoder of GStreamer on the clip made for the tests in `data/video`, where the system has GStreamer and the plugins of the clip.
if(HAYLEN_PLATFORM STREQUAL "linux")
  target_sources(haylen-tests PRIVATE runtime/linux/FontsTests.cpp runtime/linux/ServicesTests.cpp runtime/linux/ToldElementsTests.cpp runtime/sdl/linux/WaylandDesktopTests.cpp runtime/linux/VideoDecoderTests.cpp)
  if(HAYLEN_SANITIZERS STREQUAL "THREAD")
    target_sources(haylen-tests PRIVATE support/ThreadSanitizer.cpp)
  endif()
endif()
# On Apple platforms the tests also read the list of the plugins of an app, find the fonts of the system through CoreText, turn the text of apps into strings of Foundation, format numbers, dates and lists through Foundation and push the frames of a plugin through its video stream, and on macOS they type into the view that edits the fields of the UI, which opens no window, and send tasks to the main queue of a program without one.
if(APPLE)
  target_sources(haylen-tests PRIVATE runtime/apple/PluginListTests.cpp "${HAYLEN_ENGINE_DIR}/src/runtime/apple/PluginList.cpp")
  target_sources(haylen-tests PRIVATE runtime/apple/FontsTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/Fonts.mm")
  set_source_files_properties(runtime/apple/FontsTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/Fonts.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_sources(haylen-tests PRIVATE runtime/apple/StringsTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/Strings.mm")
  set_source_files_properties(runtime/apple/StringsTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/Strings.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_sources(haylen-tests PRIVATE runtime/apple/FormatterTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/Formatter.mm")
  set_source_files_properties(runtime/apple/FormatterTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/Formatter.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_sources(haylen-tests PRIVATE runtime/apple/VideoDecoderTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/VideoDecoder.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenVideoLoader.mm")
  set_source_files_properties(runtime/apple/VideoDecoderTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/VideoDecoder.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenVideoLoader.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_sources(haylen-tests PRIVATE runtime/apple/HaylenVideoStreamTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenVideoStream.mm")
  set_source_files_properties(runtime/apple/HaylenVideoStreamTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenVideoStream.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  if(HAYLEN_PLATFORM STREQUAL "macos")
    target_sources(haylen-tests PRIVATE runtime/apple/HaylenFieldEditorTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenFieldEditor.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenFormFields.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenUndoManager.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/TextInput.mm")
    set_source_files_properties(runtime/apple/HaylenFieldEditorTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenFieldEditor.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenFormFields.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenUndoManager.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/TextInput.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_sources(haylen-tests PRIVATE runtime/apple/HaylenAccessibilityElementTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenAccessibilityElement.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenAccessibilityScrollBar.mm")
    set_source_files_properties(runtime/apple/HaylenAccessibilityElementTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenAccessibilityElement.mm" "${HAYLEN_ENGINE_DIR}/src/runtime/apple/HaylenAccessibilityScrollBar.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_sources(haylen-tests PRIVATE runtime/headless/apple/SystemEventsTests.mm)
    target_sources(haylen-tests PRIVATE runtime/sdl/apple/HaylenFramePacerTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/apple/HaylenFramePacer.mm")
    set_source_files_properties(runtime/sdl/apple/HaylenFramePacerTests.mm "${HAYLEN_ENGINE_DIR}/src/runtime/sdl/apple/HaylenFramePacer.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(haylen-tests PRIVATE "-framework AppKit" "-framework QuartzCore")
  endif()
  target_link_libraries(haylen-tests PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreText" "-framework CoreVideo" "-framework Foundation" "-framework UniformTypeIdentifiers")
endif()
haylen_enable_warnings(haylen-tests)
haylen_enable_coverage(haylen-tests)

# The plugins of the tests that are written in C11 and compile as C, so the tests prove that a plugin reaches the engine through the headers of the contract alone, which the engine tests and the Lua tests link.
add_library(haylen-test-c-plugin STATIC data/contract/c-plugin/BakePlugin.c data/contract/c-plugin/BoardPlugin.c data/contract/c-plugin/BuilderPlugin.c data/contract/c-plugin/BumperPlugin.c data/contract/c-plugin/CapePlugin.c data/contract/c-plugin/CatalogPlugin.c data/contract/c-plugin/ConvertersPlugin.c data/contract/c-plugin/CounterPlugin.c data/contract/c-plugin/CourierPlugin.c data/contract/c-plugin/CurtainPlugin.c data/contract/c-plugin/DepotPlugin.c data/contract/c-plugin/DiggerPlugin.c data/contract/c-plugin/FlagPlugin.c data/contract/c-plugin/FollowBonePlugin.c data/contract/c-plugin/GaitsPlugin.c data/contract/c-plugin/GatePlugin.c data/contract/c-plugin/HarborPlugin.c data/contract/c-plugin/HazePlugin.c data/contract/c-plugin/HillsPlugin.c data/contract/c-plugin/HoverPlugin.c data/contract/c-plugin/HyphensPlugin.c data/contract/c-plugin/JinglePlugin.c data/contract/c-plugin/KartPlugin.c data/contract/c-plugin/KeysPlugin.c data/contract/c-plugin/KnobPlugin.c data/contract/c-plugin/LanternPlugin.c data/contract/c-plugin/LevelPlugin.c data/contract/c-plugin/LeverPlugin.c data/contract/c-plugin/LockerPlugin.c data/contract/c-plugin/MarkersPlugin.c data/contract/c-plugin/MotionsPlugin.c data/contract/c-plugin/MufflePlugin.c data/contract/c-plugin/NotesPlugin.c data/contract/c-plugin/OutpostPlugin.c data/contract/c-plugin/PackedPointsPlugin.c data/contract/c-plugin/PanelPlugin.c data/contract/c-plugin/PartiesPlugin.c data/contract/c-plugin/PatrolPlugin.c data/contract/c-plugin/PicturesPlugin.c data/contract/c-plugin/PilotPlugin.c data/contract/c-plugin/PlatesPlugin.c data/contract/c-plugin/PortalPlugin.c data/contract/c-plugin/PuppetPlugin.c data/contract/c-plugin/QuillPlugin.c data/contract/c-plugin/RacerPlugin.c data/contract/c-plugin/ReplayPlugin.c data/contract/c-plugin/RoomPlugin.c data/contract/c-plugin/RulerPlugin.c data/contract/c-plugin/ScenePlugin.c data/contract/c-plugin/ScoutPlugin.c data/contract/c-plugin/ShadePlugin.c data/contract/c-plugin/ShelterPlugin.c data/contract/c-plugin/SketchPlugin.c data/contract/c-plugin/SparksPlugin.c data/contract/c-plugin/StudioPlugin.c data/contract/c-plugin/StuntPlugin.c data/contract/c-plugin/TallyPlugin.c data/contract/c-plugin/TilesPlugin.c data/contract/c-plugin/TinyLanguage.c data/contract/c-plugin/TrafficPlugin.c data/contract/c-plugin/TumblePlugin.c data/contract/c-plugin/UsherPlugin.c data/contract/c-plugin/VortexPlugin.c data/contract/c-plugin/WalkerPlugin.c)
set_target_properties(haylen-test-c-plugin PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(haylen-test-c-plugin PUBLIC "${CMAKE_CURRENT_LIST_DIR}/data/contract/c-plugin" PRIVATE "${HAYLEN_ENGINE_DIR}/include")
target_link_libraries(haylen-test-c-plugin PRIVATE varn-runtime)
haylen_enable_warnings(haylen-test-c-plugin)
target_link_libraries(haylen-tests PRIVATE haylen-test-c-plugin)

# The layers that "haylen engine contract" generates from the description of the tests in data/contract/description, which the tests of the events and registries of a description include.
target_include_directories(haylen-tests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/data/contract/include")

include("${CMAKE_CURRENT_LIST_DIR}/gpu/gpu-tests.cmake")
add_subdirectory(gpu/gltf)

# The native library that the native interop tests call, a C++ library behind the C entry points that the tests declare. It sits next to the test executable and the headless player, where `native.load` finds it by its exact name.
find_package(Threads REQUIRED)
add_library(haylen-native-test SHARED native/FailingListener.cpp native/NativeTest.cpp native/NativeTestValues.cpp)
set_target_properties(haylen-native-test PROPERTIES OUTPUT_NAME native-test CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
target_compile_definitions(haylen-native-test PRIVATE NATIVE_TEST_ORIGIN="dynamic")
target_include_directories(haylen-native-test PRIVATE "${HAYLEN_ENGINE_DIR}/include")
target_link_libraries(haylen-native-test PRIVATE Threads::Threads)
haylen_enable_warnings(haylen-native-test)
add_dependencies(haylen-tests haylen-native-test)
list(APPEND haylen_test_paths nativeTestLibrary "$<TARGET_FILE:haylen-native-test>" nativeSearchFolder "${CMAKE_CURRENT_BINARY_DIR}/native-search")

# The engine part of the plugin "native-test", which the tests of the bridge, the screens, the streams and the covers add to the engines they play, as an app links in the engine parts of its plugins.
add_library(haylen-test-native-plugin STATIC native/NativeTestPlugin.cpp native/NativeTestWorkers.cpp)
target_include_directories(haylen-test-native-plugin PUBLIC "${CMAKE_CURRENT_LIST_DIR}/native" PRIVATE "${HAYLEN_ENGINE_DIR}/include")
target_link_libraries(haylen-test-native-plugin PUBLIC nlohmann_json::nlohmann_json PRIVATE Threads::Threads)
haylen_enable_warnings(haylen-test-native-plugin)

# The counter of C as the library of a plugin of an app, which the players load through its entry from the list of "--plugins".
add_library(haylen-plugin-test SHARED data/contract/c-plugin/CounterPlugin.c)
set_target_properties(haylen-plugin-test PROPERTIES OUTPUT_NAME plugin-test C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF WINDOWS_EXPORT_ALL_SYMBOLS ON LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
target_include_directories(haylen-plugin-test PRIVATE "${HAYLEN_ENGINE_DIR}/include")
haylen_enable_warnings(haylen-plugin-test)
list(APPEND haylen_test_paths pluginTestLibrary "$<TARGET_FILE:haylen-plugin-test>")

# Both players sit next to the library, where the tests of native libraries in the test project load it by name.
if(TARGET haylen AND TARGET haylen-headless)
  target_compile_definitions(haylen-test-support PUBLIC HAYLEN_TEST_PLAYERS)
  list(APPEND haylen_test_paths playerFolder "$<TARGET_FILE_DIR:haylen>" headlessPlayerFolder "$<TARGET_FILE_DIR:haylen-headless>")
endif()

# Every object of the build names the files of the repository, of the build tree, of the CPM cache and of the prebuilt packages of Varn by `engine`, `build`, `deps` and `packages`, so it is the same in every folder. The test runs where the compiler maps every path that it writes: MSVC maps none, the programs of a coverage build name the folder of their profiles, AddressSanitizer names each instrumented object after the path of its source, and the intermediate code of link-time optimization keeps the path of its source, as `docs/tools/build.md` describes. The test reads the objects of the compile commands that Ninja and Makefile builds write into `compile_commands.json`. A build without a cache keeps the sources of the dependencies and the packages in its tree.
if(CMAKE_GENERATOR MATCHES "Ninja|Makefiles" AND NOT MSVC AND NOT HAYLEN_ENABLE_COVERAGE AND NOT HAYLEN_SANITIZERS STREQUAL "ADDRESS" AND NOT HAYLEN_BUILD_FUZZERS AND NOT (HAYLEN_LINK_TIME_OPTIMIZATION AND CMAKE_BUILD_TYPE STREQUAL "Release"))
  target_sources(haylen-tests PRIVATE cmake/ObjectPathsTests.cpp)
  list(APPEND haylen_test_paths sourceTree "${CMAKE_SOURCE_DIR}" buildTree "${CMAKE_BINARY_DIR}" cpmCache "$<IF:$<BOOL:${haylen_cpm_cache}>,${haylen_cpm_cache},${CMAKE_BINARY_DIR}>" packageCache "$<IF:$<BOOL:${haylen_package_cache}>,${haylen_package_cache},${CMAKE_BINARY_DIR}>")
endif()

# The programs of the tests of the core and of Lua find these files and folders in the paths file that the build writes next to them, and the tests of Lua also find the reference of the Lua API there.
include("${CMAKE_CURRENT_LIST_DIR}/cmake/test-paths.cmake")
haylen_write_test_paths(haylen-tests ${haylen_test_paths})
haylen_write_test_paths(haylen-lua-tests ${haylen_test_paths} docs "${haylen_checkout_dir}/docs")

# The starter C++ apps that the project names, of 2D and of 3D, build as programs of the headless player in the scope of the engine, with its compile settings and its pool of links, so a change of the public API that breaks one fails the build of the tests.
foreach(haylen_template IN ITEMS haylen-cpp-template haylen-cpp-template-3d)
  set(haylen_template_source "${HAYLEN_CPP_TEMPLATE}")
  if(haylen_template STREQUAL "haylen-cpp-template-3d")
    set(haylen_template_source "${HAYLEN_CPP_TEMPLATE_3D}")
  endif()

  if(NOT haylen_template_source)
    continue()
  endif()

  # The generated project of an app writes the plugins and the native libraries that it links in, and the program of the template links no plugin of an app and no native library, and every optional plugin of the build, as the players of the SDK.
  add_executable(${haylen_template} "${haylen_template_source}" "${HAYLEN_ENGINE_DIR}/src/core/AppPlugins.cpp" "${HAYLEN_ENGINE_DIR}/src/platform/native/AppNativeLibraries.cpp")
  target_link_libraries(${haylen_template} PRIVATE haylen::headless-player haylen-built-in-plugins)
  set_target_properties(${haylen_template} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  haylen_enable_warnings(${haylen_template})
endforeach()

# The links of a Ninja build run in the pool of links, which the memory of the machine sizes, so a build that links many large programs at once never runs the machine out of memory.
if(CMAKE_GENERATOR STREQUAL "Ninja")
  add_test(NAME LinkJobsTest.LinksRunInThePoolOfLinks COMMAND "${CMAKE_COMMAND}" "-DTREE=${CMAKE_BINARY_DIR}" "-DDEPTH=${haylen_link_jobs}" -P "${CMAKE_CURRENT_LIST_DIR}/cmake/link-pool-check.cmake")
endif()

# The tests find their data through the paths file next to their program, so they run in the build tree and write nothing into the sources.
include("${CMAKE_CURRENT_LIST_DIR}/cmake/test-suites.cmake")
haylen_add_test_suites(haylen-tests)

# The fuzzers of the content formats, of the zip archives of packages, of input recordings, of MessagePack, of the messages of peers and their framing, of the packets of UDP sessions, of the connections of QUIC, of the messages of HTTP/3, QPACK and WebTransport, of the messages of lobby servers, of the state packets of a match, of the recordings of a match, of the portable states of a simulation, of highlight rules, of state graphs, of timelines, of prefabs, of particle effects of 3D, of image placeholders, of image files, of the OpenEXR images that the model tool converts, of color lookup tables, of SVG documents, of the navigation meshes of 2D and 3D, of the shapes and the queries of 3D physics, of the pages of Ogg files, of the files of head-related transfer functions, of TrueType and OpenType fonts, of BMFont files, of the markup of rich text, of glTF files and of their behavior graphs, of compressed splats, of vertex animations, of shader packages and of the code that a GPU device keeps between runs run their parsers on the inputs libFuzzer generates.
if(HAYLEN_BUILD_FUZZERS)
  add_executable(haylen-content-fuzzer fuzz/ContentFuzzer.cpp support/ContentParsers.cpp support/ReleaseFixture.cpp support/TemporaryDirectory.cpp support/TestFiles.cpp)
  set_target_properties(haylen-content-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-content-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-content-fuzzer PRIVATE haylen-content-writer haylen-built-in-plugins haylen::headless haylen-stb haylen-monocypher GTest::gtest)
  target_link_options(haylen-content-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-content-fuzzer)

  add_executable(haylen-input-fuzzer fuzz/RecordingFuzzer.cpp)
  set_target_properties(haylen-input-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-input-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-input-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-input-fuzzer)

  add_executable(haylen-messagepack-fuzzer fuzz/MessagePackFuzzer.cpp)
  set_target_properties(haylen-messagepack-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-messagepack-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-messagepack-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-messagepack-fuzzer)

  add_executable(haylen-message-framing-fuzzer fuzz/MessageFramingFuzzer.cpp)
  set_target_properties(haylen-message-framing-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-message-framing-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-message-framing-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-message-framing-fuzzer)

  add_executable(haylen-webtransport-wire-fuzzer fuzz/WebTransportWireFuzzer.cpp)
  set_target_properties(haylen-webtransport-wire-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-webtransport-wire-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-webtransport-wire-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-webtransport-wire-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-webtransport-wire-fuzzer)

  add_executable(haylen-http3-wire-fuzzer fuzz/Http3WireFuzzer.cpp)
  set_target_properties(haylen-http3-wire-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-http3-wire-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-http3-wire-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-http3-wire-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-http3-wire-fuzzer)

  # The connections of QUIC run where the engine builds it, and its private headers name those of ngtcp2 and the TLS of OpenSSL, so this fuzzer stands in the folder of their tests.
  if(HAYLEN_QUIC)
    add_executable(haylen-quic-fuzzer net/quic/QuicFuzzer.cpp)
    set_target_properties(haylen-quic-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
    target_include_directories(haylen-quic-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
    target_link_libraries(haylen-quic-fuzzer PRIVATE haylen::engine ngtcp2_crypto_ossl_static ngtcp2_static OpenSSL::SSL OpenSSL::Crypto)
    target_link_options(haylen-quic-fuzzer PRIVATE -fsanitize=fuzzer)
    haylen_enable_warnings(haylen-quic-fuzzer)
  endif()

  add_executable(haylen-qpack-fuzzer fuzz/QpackFuzzer.cpp)
  set_target_properties(haylen-qpack-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-qpack-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-qpack-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-qpack-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-qpack-fuzzer)

  add_executable(haylen-state-packet-fuzzer fuzz/StatePacketFuzzer.cpp)
  set_target_properties(haylen-state-packet-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-state-packet-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-state-packet-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-state-packet-fuzzer)

  add_executable(haylen-udp-packet-fuzzer fuzz/UdpPacketFuzzer.cpp)
  set_target_properties(haylen-udp-packet-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-udp-packet-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-udp-packet-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-udp-packet-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-udp-packet-fuzzer)

  add_executable(haylen-lobby-message-fuzzer fuzz/LobbyMessageFuzzer.cpp)
  set_target_properties(haylen-lobby-message-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-lobby-message-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-lobby-message-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-lobby-message-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-lobby-message-fuzzer)

  add_executable(haylen-match-replay-fuzzer fuzz/MatchReplayFuzzer.cpp)
  set_target_properties(haylen-match-replay-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-match-replay-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-match-replay-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-match-replay-fuzzer)

  add_executable(haylen-highlight-rules-fuzzer fuzz/HighlightRulesFuzzer.cpp)
  set_target_properties(haylen-highlight-rules-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-highlight-rules-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-highlight-rules-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-highlight-rules-fuzzer)

  add_executable(haylen-state-graph-fuzzer fuzz/StateGraphFuzzer.cpp)
  set_target_properties(haylen-state-graph-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-state-graph-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-state-graph-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-state-graph-fuzzer)

  add_executable(haylen-prefab-fuzzer fuzz/PrefabFuzzer.cpp)
  set_target_properties(haylen-prefab-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-prefab-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-prefab-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-prefab-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-prefab-fuzzer)

  add_executable(haylen-particles3d-fuzzer fuzz/Particles3DFuzzer.cpp)
  set_target_properties(haylen-particles3d-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-particles3d-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-particles3d-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-particles3d-fuzzer)

  add_executable(haylen-timeline-fuzzer fuzz/TimelineFuzzer.cpp)
  set_target_properties(haylen-timeline-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-timeline-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-timeline-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-timeline-fuzzer)

  add_executable(haylen-vertex-animation-fuzzer fuzz/VertexAnimationFuzzer.cpp)
  set_target_properties(haylen-vertex-animation-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-vertex-animation-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-vertex-animation-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-vertex-animation-fuzzer)

  add_executable(haylen-placeholder-fuzzer fuzz/ImagePlaceholderFuzzer.cpp)
  set_target_properties(haylen-placeholder-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-placeholder-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-placeholder-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-placeholder-fuzzer)

  add_executable(haylen-code-store-fuzzer fuzz/CodeStoreFuzzer.cpp)
  set_target_properties(haylen-code-store-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-code-store-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-code-store-fuzzer PRIVATE haylen::engine haylen::gpu)
  target_link_options(haylen-code-store-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-code-store-fuzzer)

  add_executable(haylen-shader-package-fuzzer fuzz/ShaderPackageFuzzer.cpp support/ShaderPackages.cpp support/TestFiles.cpp)
  set_target_properties(haylen-shader-package-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-shader-package-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-shader-package-fuzzer PRIVATE haylen-content-writer haylen::engine haylen::gpu libzstd_static)
  target_link_options(haylen-shader-package-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-shader-package-fuzzer)

  add_executable(haylen-color-lut-fuzzer fuzz/ColorLutFuzzer.cpp)
  set_target_properties(haylen-color-lut-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-color-lut-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-color-lut-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-color-lut-fuzzer)

  add_executable(haylen-image-fuzzer fuzz/ImageFuzzer.cpp)
  set_target_properties(haylen-image-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-image-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-image-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-image-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-image-fuzzer)

  add_executable(haylen-exr-fuzzer fuzz/ExrFuzzer.cpp)
  set_target_properties(haylen-exr-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-exr-fuzzer PRIVATE haylen-model-tool)
  target_link_options(haylen-exr-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-exr-fuzzer)

  add_executable(haylen-vector-image-fuzzer fuzz/VectorImageFuzzer.cpp)
  set_target_properties(haylen-vector-image-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-vector-image-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-vector-image-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-vector-image-fuzzer)

  add_executable(haylen-navmesh-fuzzer fuzz/NavMeshFuzzer.cpp support/DamagedNavMeshes.cpp support/NavMeshBackends3D.cpp)
  set_target_properties(haylen-navmesh-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-navmesh-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-navmesh-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-navmesh-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-navmesh-fuzzer)

  add_executable(haylen-hrtf-fuzzer fuzz/HrtfFileFuzzer.cpp)
  set_target_properties(haylen-hrtf-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-hrtf-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-hrtf-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-hrtf-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-hrtf-fuzzer)

  add_executable(haylen-navmesh2d-fuzzer fuzz/NavMesh2DFuzzer.cpp support/DamagedNavMeshes2D.cpp support/NavMeshBackends2D.cpp)
  set_target_properties(haylen-navmesh2d-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-navmesh2d-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-navmesh2d-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-navmesh2d-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-navmesh2d-fuzzer)

  add_executable(haylen-ogg-fuzzer fuzz/OggPageFuzzer.cpp)
  set_target_properties(haylen-ogg-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-ogg-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-ogg-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-ogg-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-ogg-fuzzer)

  add_executable(haylen-opus-fuzzer fuzz/OpusFuzzer.cpp support/OggPages.cpp)
  set_target_properties(haylen-opus-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-opus-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-opus-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-opus-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-opus-fuzzer)

  add_executable(haylen-vorbis-fuzzer fuzz/VorbisFuzzer.cpp support/OggPages.cpp)
  set_target_properties(haylen-vorbis-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-vorbis-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-vorbis-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-vorbis-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-vorbis-fuzzer)

  add_executable(haylen-sound-fuzzer fuzz/SoundFuzzer.cpp support/OggPages.cpp)
  set_target_properties(haylen-sound-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-sound-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-sound-fuzzer PRIVATE haylen::engine haylen-plugins haylen-miniaudio)
  target_link_options(haylen-sound-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-sound-fuzzer)

  add_executable(haylen-font-fuzzer fuzz/FontFuzzer.cpp)
  set_target_properties(haylen-font-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-font-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-font-fuzzer PRIVATE haylen::engine haylen::gpu haylen-harfbuzz)
  target_link_options(haylen-font-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-font-fuzzer)

  add_executable(haylen-behavior-graph-fuzzer fuzz/BehaviorGraphFuzzer.cpp support/BehaviorGraphRun.cpp)
  set_target_properties(haylen-behavior-graph-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-behavior-graph-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-behavior-graph-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-behavior-graph-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-behavior-graph-fuzzer)

  add_executable(haylen-gltf-fuzzer fuzz/GltfFuzzer.cpp)
  set_target_properties(haylen-gltf-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-gltf-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-gltf-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-gltf-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-gltf-fuzzer)

  add_executable(haylen-point-octree-fuzzer fuzz/PointOctreeFuzzer.cpp)
  set_target_properties(haylen-point-octree-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-point-octree-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-point-octree-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-point-octree-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-point-octree-fuzzer)

  add_executable(haylen-spz-fuzzer fuzz/SpzFuzzer.cpp support/SpzFiles.cpp)
  set_target_properties(haylen-spz-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-spz-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}")
  target_link_libraries(haylen-spz-fuzzer PRIVATE haylen::engine haylen-plugins ZLIB::ZLIB libzstd_static)
  target_link_options(haylen-spz-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-spz-fuzzer)

  add_executable(haylen-bitmap-font-fuzzer fuzz/BitmapFontFuzzer.cpp)
  set_target_properties(haylen-bitmap-font-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-bitmap-font-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-bitmap-font-fuzzer PRIVATE haylen::engine haylen::gpu)
  target_link_options(haylen-bitmap-font-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-bitmap-font-fuzzer)

  add_executable(haylen-rich-text-fuzzer fuzz/RichTextFuzzer.cpp)
  set_target_properties(haylen-rich-text-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-rich-text-fuzzer PRIVATE "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-rich-text-fuzzer PRIVATE haylen::engine haylen::gpu)
  target_link_options(haylen-rich-text-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-rich-text-fuzzer)

  add_executable(haylen-physics-shape-fuzzer fuzz/PhysicsShapeFuzzer.cpp support/PhysicsShapeInputs.cpp)
  set_target_properties(haylen-physics-shape-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-physics-shape-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-physics-shape-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-physics-shape-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-physics-shape-fuzzer)

  add_executable(haylen-portable-state-fuzzer fuzz/PortableStateFuzzer.cpp support/PortableStates3D.cpp)
  set_target_properties(haylen-portable-state-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-portable-state-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-portable-state-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-portable-state-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-portable-state-fuzzer)

  add_executable(haylen-physics-query-fuzzer fuzz/PhysicsQueryFuzzer.cpp support/PhysicsQuery3DInputs.cpp)
  set_target_properties(haylen-physics-query-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_include_directories(haylen-physics-query-fuzzer PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-physics-query-fuzzer PRIVATE haylen::engine haylen-plugins)
  target_link_options(haylen-physics-query-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-physics-query-fuzzer)

  add_executable(haylen-zip-package-fuzzer fuzz/ZipPackageFuzzer.cpp)
  set_target_properties(haylen-zip-package-fuzzer PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_link_libraries(haylen-zip-package-fuzzer PRIVATE haylen::engine)
  target_link_options(haylen-zip-package-fuzzer PRIVATE -fsanitize=fuzzer)
  haylen_enable_warnings(haylen-zip-package-fuzzer)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC)
  # The sources of the fuzzers compile with the tests as plain objects that nothing links, so a change of a header of the engine that breaks a fuzzer fails the build of the tests. Only Clang builds the fuzzers.
  file(GLOB haylen_fuzzer_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/fuzz/*.cpp")
  add_library(haylen-fuzzer-sources OBJECT ${haylen_fuzzer_sources})
  target_include_directories(haylen-fuzzer-sources PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${HAYLEN_ENGINE_DIR}/src")
  target_link_libraries(haylen-fuzzer-sources PRIVATE haylen-test-support haylen-model-tool)
  if(HAYLEN_QUIC)
    target_sources(haylen-fuzzer-sources PRIVATE net/quic/QuicFuzzer.cpp)
    target_link_libraries(haylen-fuzzer-sources PRIVATE ngtcp2_crypto_ossl_static ngtcp2_static OpenSSL::SSL OpenSSL::Crypto)
  endif()
  haylen_enable_warnings(haylen-fuzzer-sources)
endif()
