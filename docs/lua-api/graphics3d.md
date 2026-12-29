# 📖 `haylen.graphics3d`

The module `haylen.graphics3d` holds the cameras and their controls, the meshes with their primitives and tools, the materials, the render worlds and the lights of 3D, in meters and radians, and draws worlds through cameras. The [cameras guide](../3d/cameras.md) explains projections, views that keep their shape, physical cameras, depth, camera controls and how points of the world and of the screen turn into each other, and the [meshes guide](../3d/meshes.md) explains attributes, indices, submeshes, normals, tangents, dynamic meshes, primitives and the mesh tools.

```lua
local graphics3d = require('haylen.graphics3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`graphics3d.newCamera(options)`](#graphics3dnewcameraoptions) | A new camera | [Camera3D](#camera3d) |
| [`graphics3d.reflect(camera, mirror)`](#graphics3dreflectcamera-mirror) | A new camera or `nil` | [Mirrors, refractors and portals](#mirrors-refractors-and-portals) |
| [`graphics3d.refract(camera, surface, indexOfRefraction)`](#graphics3drefractcamera-surface-indexofrefraction) | A new camera or `nil` | [Mirrors, refractors and portals](#mirrors-refractors-and-portals) |
| [`graphics3d.throughPortal(camera, entrance, exit)`](#graphics3dthroughportalcamera-entrance-exit) | A new camera or `nil` | [Mirrors, refractors and portals](#mirrors-refractors-and-portals) |
| [`graphics3d.framing(camera, box, aspect, options)`](#graphics3dframingcamera-box-aspect-options) | A table of the position, target, distance and edges | [Camera controls](#camera-controls) |
| [`graphics3d.framingDistance(camera, sphere, aspect, padding)`](#graphics3dframingdistancecamera-sphere-aspect-padding) | A number of meters | [Camera controls](#camera-controls) |
| [`graphics3d.newOrbitControl(camera, options)`](#graphics3dneworbitcontrolcamera-options) | A new orbit control | [CameraControl3D](#cameracontrol3d) |
| [`graphics3d.newFlyControl(camera, options)`](#graphics3dnewflycontrolcamera-options) | A new fly control | [CameraControl3D](#cameracontrol3d) |
| [`graphics3d.newFollowControl(camera, options)`](#graphics3dnewfollowcontrolcamera-options) | A new follow control | [CameraControl3D](#cameracontrol3d) |
| [`graphics3d.newRailControl(camera, rail, options)`](#graphics3dnewrailcontrolcamera-rail-options) | A new rail control | [CameraControl3D](#cameracontrol3d) |
| [`graphics3d.newCameraControl(name, camera, options)`](#graphics3dnewcameracontrolname-camera-options) | A new control of a kind of a plugin | [CameraControl3D](#cameracontrol3d) |
| [`graphics3d.newCameraShake(options)`](#graphics3dnewcamerashakeoptions) | A new camera shake | [CameraShake3D](#camerashake3d) |
| [`graphics3d.newCameraTransition(camera, options)`](#graphics3dnewcameratransitioncamera-options) | A new camera transition | [CameraTransition3D](#cameratransition3d) |
| [`graphics3d.newMesh(options)`](#graphics3dnewmeshoptions) | A new mesh on the GPU | [Mesh3D](#mesh3d) |
| [`graphics3d.newMeshAsync(options)`](#graphics3dnewmeshasyncoptions) | A promise of a new mesh on the GPU | [Mesh3D](#mesh3d) |
| [`graphics3d.newMeshData(options)`](#graphics3dnewmeshdataoptions) | A new mesh on the CPU | [MeshData3D](#meshdata3d) |
| [`graphics3d.newMeshPool(options)`](#graphics3dnewmeshpooloptions) | A new pool of meshes | [MeshPool3D](#meshpool3d) |
| [`graphics3d.newOccluderMesh(data, options)`](#graphics3dnewoccludermeshdata-options) | A new shape of an occluder | [OccluderMesh3D](#occludermesh3d) |
| [`graphics3d.newModel(options)`](#graphics3dnewmodeloptions) | A new model | [Model3D](#model3d) |
| [`graphics3d.newModelAsync(bytes, options)`](#graphics3dnewmodelasyncbytes-options) | A promise of a new model | [Model3D](#model3d) |
| [`graphics3d.encodeModelAsync(nodes, options)`](#graphics3dencodemodelasyncnodes-options) | A promise of the bytes of a GLB file | [Model3D](#model3d) |
| [`graphics3d.writeModelAsync(nodes, path, options)`](#graphics3dwritemodelasyncnodes-path-options) | A promise of `true` | [Model3D](#model3d) |
| [`graphics3d.setMaterialVariant(root, name)`](#graphics3dsetmaterialvariantroot-name) | Nothing | [Model3D](#model3d) |
| [`graphics3d.materialVariant(root)`](#graphics3dmaterialvariantroot) | A string or `nil` | [Model3D](#model3d) |
| [`graphics3d.modelVideos(root)`](#graphics3dmodelvideosroot) | A list of `Video` | [Model3D](#model3d) |
| [`graphics3d.modelSounds(root)`](#graphics3dmodelsoundsroot) | A `ModelSounds3D` or `nil` | [Model3D](#model3d) |
| [`graphics3d.newModelAtlas(options)`](#graphics3dnewmodelatlasoptions) | A new atlas of models | [ModelAtlas3D](#modelatlas3d) |
| [`graphics3d.newVertexAnimation(data, name)`](#graphics3dnewvertexanimationdata-name) | A new vertex animation on the GPU | [VertexAnimation3D](#vertexanimation3d) |
| [`graphics3d.newVertexAnimationData(options)`](#graphics3dnewvertexanimationdataoptions) | A new vertex animation on the CPU | [VertexAnimationData3D](#vertexanimationdata3d) |
| [`graphics3d.newVertexAnimationDataAsync(options)`](#graphics3dnewvertexanimationdataasyncoptions) | A promise of a new vertex animation on the CPU | [VertexAnimationData3D](#vertexanimationdata3d) |
| [`graphics3d.bakeVertexAnimationAsync(bytes, options)`](#graphics3dbakevertexanimationasyncbytes-options) | A promise of the vertex animation of a model | [VertexAnimationData3D](#vertexanimationdata3d) |
| [`graphics3d.decodeVertexAnimation(bytes, name)`](#graphics3ddecodevertexanimationbytes-name) | The vertex animation of a file | [VertexAnimationData3D](#vertexanimationdata3d) |
| [`graphics3d.primitives`](#primitives) | The generators of meshes on the CPU | [Primitives](#primitives) |
| [`graphics3d.meshTools`](#mesh-tools) | The tools that change meshes on the CPU | [Mesh tools](#mesh-tools) |
| [`graphics3d.newMaterial(options)`](#graphics3dnewmaterialoptions) | A new material | [Material3D](#material3d) |
| [`graphics3d.newMaterialGraph(text)`](#graphics3dnewmaterialgraphtext) | A new graph of a material | [MaterialGraph3D](#materialgraph3d) |
| [`graphics3d.newMapTexture(images)`](#graphics3dnewmaptextureimages) | The texture array of the maps of a material | [Material3D](#material3d) |
| [`graphics3d.addShieldHit(material, point, time)`](#graphics3daddshieldhitmaterial-point-time) | Nothing | [Surface shaders](#surface-shaders) |
| [`graphics3d.surfaceShader(name)`](#graphics3dsurfaceshadername) | A surface shader of the engine | [Surface shaders](#surface-shaders) |
| [`graphics3d.setBend(material, box, curve, options)`](#graphics3dsetbendmaterial-box-curve-options) | A `Box3D` | [Surface shaders](#surface-shaders) |
| [`graphics3d.setFur(material, fur)`](#graphics3dsetfurmaterial-fur) | Nothing | [Surface shaders](#surface-shaders) |
| [`graphics3d.setSceneWind(wind)`](#graphics3dsetscenewindwind) | Nothing | [Surface shaders](#surface-shaders) |
| [`graphics3d.shiftWind(wind, offset)`](#graphics3dshiftwindwind-offset) | Nothing | [Surface shaders](#surface-shaders) |
| [`graphics3d.setParameters(name, values)`](#graphics3dsetparametersname-values) | Nothing | [Surface shaders](#surface-shaders) |
| [`graphics3d.parameters(name)`](#graphics3dparametersname) | A table or `nil` | [Surface shaders](#surface-shaders) |
| [`graphics3d.removeParameters(name)`](#graphics3dremoveparametersname) | A boolean | [Surface shaders](#surface-shaders) |
| [`graphics3d.newImpostorMesh()`](#graphics3dnewimpostormesh) | A new mesh on the GPU | [Surface shaders](#surface-shaders) |
| [`graphics3d.bakeImpostorAsync(mesh, materials, options)`](#graphics3dbakeimpostorasyncmesh-materials-options) | A promise of a table with the mesh and the material of an impostor | [Surface shaders](#surface-shaders) |
| [`graphics3d.bakeLightmapAsync(instance, progress, options)`](#graphics3dbakelightmapasyncinstance-progress-options) | A promise of the light of a lightmap | [Lightmaps](#lightmaps) |
| [`graphics3d.renderWorld(world)`](#graphics3drenderworldworld) | The render world of a world | [RenderWorld3D](#renderworld3d) |
| [`graphics3d.newTextPath(curve, options)`](#graphics3dnewtextpathcurve-options) | A curve that a text follows | [TextPath3D](#textpath3d) |
| [`graphics3d.setClipCap(component, material)`](#graphics3dsetclipcapcomponent-material) | Nothing | [The clip group component](#the-clip-group-component) |
| [`graphics3d.setTexture(component, texture)`](#graphics3dsettexturecomponent-texture) | Nothing | [The sprite component](#the-sprite-component) |
| [`graphics3d.setFont(component, font)`](#graphics3dsetfontcomponent-font) | Nothing | [The text component](#the-text-component) |
| [`graphics3d.setLineData(component, data)`](#graphics3dsetlinedatacomponent-data) | Nothing | [The line component](#the-line-component) |
| [`graphics3d.setPointData(component, data)`](#graphics3dsetpointdatacomponent-data) | Nothing | [The point component](#the-point-component) |
| [`graphics3d.setVolumeData(component, data)`](#graphics3dsetvolumedatacomponent-data) | Nothing | [The volume component](#the-volume-component) |
| [`graphics3d.newVolumeData(options)`](#graphics3dnewvolumedataoptions) | New values of a volume | [VolumeData3D](#volumedata3d) |
| [`graphics3d.newVolumeDataAsync(options, control)`](#graphics3dnewvolumedataasyncoptions-control) | A promise of new values of a volume | [VolumeData3D](#volumedata3d) |
| [`graphics3d.setPointCloudData(component, data)`](#graphics3dsetpointclouddatacomponent-data) | Nothing | [The point cloud component](#the-point-cloud-component) |
| [`graphics3d.guiPanel(component)`](#graphics3dguipanelcomponent) | The panel of a component | [The panel component](#the-panel-component) |
| [`graphics3d.setMesh(component, mesh, materials)`](#graphics3dsetmeshcomponent-mesh-materials) | Nothing | [The mesh component](#the-mesh-component) |
| [`graphics3d.setMorphWeights(component, weights)`](#graphics3dsetmorphweightscomponent-weights) | Nothing | [The mesh component](#the-mesh-component) |
| [`graphics3d.morphWeights(component)`](#graphics3dmorphweightscomponent) | A list of numbers | [The mesh component](#the-mesh-component) |
| [`graphics3d.setBatch(component, copies, lists)`](#graphics3dsetbatchcomponent-copies-lists) | Nothing | [The mesh component](#the-mesh-component) |
| [`graphics3d.setAttributes(component, attributes)`](#graphics3dsetattributescomponent-attributes) | Nothing | [The mesh component](#the-mesh-component) |
| [`graphics3d.attributes(component)`](#graphics3dattributescomponent) | A list of `Vec4` | [The mesh component](#the-mesh-component) |
| [`graphics3d.clearBatch(component)`](#graphics3dclearbatchcomponent) | Nothing | [The mesh component](#the-mesh-component) |
| [`graphics3d.batch(component)`](#graphics3dbatchcomponent) | A `FloatBuffer` or nil | [The mesh component](#the-mesh-component) |
| [`graphics3d.setSplats(component, splats)`](#graphics3dsetsplatscomponent-splats) | Nothing | [The mesh component](#the-mesh-component) |
| [`graphics3d.splats(component)`](#graphics3dsplatscomponent) | A [`Splats3D`](#splats3d) or `nil` | [The mesh component](#the-mesh-component) |
| [`graphics3d.newSplats(splats, options)`](#graphics3dnewsplatssplats-options) | A new cloud of gaussian splats | [Splats3D](#splats3d) |
| [`graphics3d.newPointCloudData(cloud)`](#graphics3dnewpointclouddatacloud) | The points of a new cloud | [PointCloudData3D](#pointclouddata3d) |
| [`graphics3d.newPointCloudDataAsync(cloud, options)`](#graphics3dnewpointclouddataasynccloud-options) | A promise of the points of a new cloud | [PointCloudData3D](#pointclouddata3d) |
| [`graphics3d.setDecal(component, options)`](#graphics3dsetdecalcomponent-options) | Nothing | [The decal component](#the-decal-component) |
| [`graphics3d.setReflectionProbe(component, options)`](#graphics3dsetreflectionprobecomponent-options) | Nothing | [The reflection probe component](#the-reflection-probe-component) |
| [`graphics3d.refreshReflectionProbe(component)`](#graphics3drefreshreflectionprobecomponent) | Nothing | [The reflection probe component](#the-reflection-probe-component) |
| [`graphics3d.setLightProbeGrid(component, options)`](#graphics3dsetlightprobegridcomponent-options) | Nothing | [The light probe grid component](#the-light-probe-grid-component) |
| [`graphics3d.refreshLightProbeGrid(component)`](#graphics3drefreshlightprobegridcomponent) | Nothing | [The light probe grid component](#the-light-probe-grid-component) |
| [`graphics3d.setFogVolume(component, options)`](#graphics3dsetfogvolumecomponent-options) | Nothing | [The fog volume component](#the-fog-volume-component) |
| [`graphics3d.setEnvironment(component, environment)`](#graphics3dsetenvironmentcomponent-environment) | Nothing | [The environment component](#the-environment-component) |
| [`graphics3d.environment(component)`](#graphics3denvironmentcomponent) | An [`Environment3D`](lighting3d.md#environment3d) or `nil` | [The environment component](#the-environment-component) |
| [`graphics3d.behavior(component)`](#graphics3dbehaviorcomponent) | A [`Behavior3D`](#behavior3d) | [Behavior3D](#behavior3d) |
| [`graphics3d.pointer(component)`](#graphics3dpointercomponent) | A [`Pointer3D`](#pointer3d) | [Pointer3D](#pointer3d) |
| [`graphics3d.visibility(component)`](#graphics3dvisibilitycomponent) | A [`Visibility3D`](#visibility3d) | [Visibility3D](#visibility3d) |
| [`graphics3d.selectNode(world, ray, options)`](#graphics3dselectnodeworld-ray-options) | A table or `nil` | [Behavior3D](#behavior3d) |
| [`graphics3d.hoverNode(world, ray, options)`](#graphics3dhovernodeworld-ray-options) | A table or `nil` | [Behavior3D](#behavior3d) |
| [`graphics3d.addBehaviorOperation(extension, name, definition, options)`](#graphics3daddbehavioroperationextension-name-definition-options) | A `Connection` | [BehaviorCall3D](#behaviorcall3d) |
| [`graphics3d.bounds(node)`](#graphics3dboundsnode) | A `Box3D` or `nil` | [The mesh component](#the-mesh-component) |
| [`graphics3d.setOutline(node, outline)`](#graphics3dsetoutlinenode-outline) | Nothing | [The mesh component](#the-mesh-component) |
| [`graphics3d.outline(node)`](#graphics3doutlinenode) | A table or `nil` | [The mesh component](#the-mesh-component) |
| [`graphics3d.camera(component, into)`](#graphics3dcameracomponent-into) | A [`Camera3D`](#camera3d) | [The camera component](#the-camera-component) |
| [`graphics3d.setCamera(component, camera)`](#graphics3dsetcameracomponent-camera) | Nothing | [The camera component](#the-camera-component) |
| [`graphics3d.render(world, camera, options)`](#graphics3drenderworld-camera-options) | Nothing | [Views](#views) |
| [`graphics3d.renderGroup(world, group, subcameras, options)`](#graphics3drendergroupworld-group-subcameras-options) | Nothing | [Views](#views) |
| [`graphics3d.renderSession(world, session, camera, options)`](#graphics3drendersessionworld-session-camera-options) | Nothing | [Views](#views) |
| [`graphics3d.colorFormat()`](#graphics3dcolorformat) | A string | [Views](#views) |
| [`graphics3d.depthFormat()`](#graphics3ddepthformat) | A string | [Views](#views) |
| [`graphics3d.depthConvention()`](#graphics3ddepthconvention) | A table | [Views](#views) |
| [`graphics3d.defaultSamples()`](#graphics3ddefaultsamples) | An integer | [Views](#views) |
| [`graphics3d.capturing()`](#graphics3dcapturing) | A boolean | [Views](#views) |
| [`graphics3d.settling()`](#graphics3dsettling) | A boolean | [Views](#views) |
| [`graphics3d.features()`](#graphics3dfeatures) | A list of strings or `nil` | [Views](#views) |
| [`graphics3d.maxViewLights()`](#graphics3dmaxviewlights) | A whole number | [Views](#views) |
| [`graphics3d.maxPoints()`](#graphics3dmaxpoints) | A whole number | [Views](#views) |
| [`graphics3d.setMaxPoints(count)`](#graphics3dsetmaxpointscount) | Nothing | [Views](#views) |
| [`graphics3d.stats()`](#graphics3dstats) | A table | [Views](#views) |
| [`graphics3d.quality()`](#graphics3dquality) | A table | [Views](#views) |
| [`graphics3d.qualityAdaptation()`](#graphics3dqualityadaptation) | A table or `nil` | [Views](#views) |
| [`graphics3d.qualityPreset(name)`](#graphics3dqualitypresetname) | A table | [Views](#views) |
| [`graphics3d.setQualityAsync(quality, options)`](#graphics3dsetqualityasyncquality-options) | A promise | [Views](#views) |
| [`graphics3d.setDebugView(name)`](#graphics3dsetdebugviewname) | Nothing | [Views](#views) |
| [`graphics3d.debugView()`](#graphics3ddebugview) | A string | [Views](#views) |
| [`graphics3d.captureAsync(world, camera, options)`](#graphics3dcaptureasyncworld-camera-options) | A promise of a table | [Views](#views) |
| [`graphics3d.capturePanoramaAsync(world, camera, options)`](#graphics3dcapturepanoramaasyncworld-camera-options) | A promise of a table | [Views](#views) |
| [`graphics3d.encodeSvgAsync(world, camera, options)`](#graphics3dencodesvgasyncworld-camera-options) | A promise of the text of an SVG image | [Views](#views) |
| [`graphics3d.writeSvgAsync(world, camera, path, options)`](#graphics3dwritesvgasyncworld-camera-path-options) | A promise of `true` | [Views](#views) |
| [`graphics3d.captureSkyAsync(world, camera, environment, options)`](#graphics3dcaptureskyasyncworld-camera-environment-options) | A promise of the `Environment3D` | [Views](#views) |
| [`graphics3d.pickAsync(world, camera, x, y, options)`](#graphics3dpickasyncworld-camera-x-y-options) | A promise of a table or `nil` | [Views](#views) |
| [`graphics3d.prepareAsync(world, camera, options)`](#graphics3dprepareasyncworld-camera-options) | A promise | [Views](#views) |
| [`graphics3d.newAnchor(camera, target, options)`](#graphics3dnewanchorcamera-target-options) | A new anchor | [Anchor3D](#anchor3d) |
| [`graphics3d.newGizmo(options)`](#graphics3dnewgizmooptions) | A new transform gizmo | [Gizmo3D](#gizmo3d) |
| [`graphics3d.newViewGizmo(options)`](#graphics3dnewviewgizmooptions) | A new view gizmo | [ViewGizmo3D](#viewgizmo3d) |
| [`graphics3d.newXrControllers(world, options)`](#graphics3dnewxrcontrollersworld-options) | New controllers of XR | [XrControllers3D](#xrcontrollers3d) |
| [`graphics3d.newXrHands(world, options)`](#graphics3dnewxrhandsworld-options) | New hands of XR | [XrHands3D](#xrhands3d) |
| [`graphics3d.newAmbientOcclusion(options)`](#graphics3dnewambientocclusionoptions) | A new ambient occlusion | [AmbientOcclusion3D](#ambientocclusion3d) |
| [`graphics3d.newContactShadows(options)`](#graphics3dnewcontactshadowsoptions) | New contact shadows | [ContactShadows3D](#contactshadows3d) |
| [`graphics3d.newScreenReflections(options)`](#graphics3dnewscreenreflectionsoptions) | New reflections of the screen | [ScreenReflections3D](#screenreflections3d) |
| [`graphics3d.newScreenGlobalIllumination(options)`](#graphics3dnewscreenglobalilluminationoptions) | A new global illumination of the screen | [ScreenGlobalIllumination3D](#screenglobalillumination3d) |
| [`graphics3d.newVoxelGlobalIllumination(options)`](#graphics3dnewvoxelglobalilluminationoptions) | A new global illumination of the voxels | [VoxelGlobalIllumination3D](#voxelglobalillumination3d) |
| [`graphics3d.tier()`](#graphics3dtier) | A string | [Effects](#effects) |
| [`graphics3d.capabilities()`](#graphics3dcapabilities) | A table | [Effects](#effects) |
| [`graphics3d.addEffect(name, effect, options)`](#graphics3daddeffectname-effect-options) | A `Connection` | [Effects](#effects) |
| [`graphics3d.newEffectMaterial(shader, options)`](#graphics3dneweffectmaterialshader-options) | A new effect material | [EffectMaterial3D](#effectmaterial3d) |
| [`graphics3d.addPass(name, pass, options)`](#graphics3daddpassname-pass-options) | A `Connection` | [Passes](#passes) |
| [`graphics3d.addPickSource(name, source, options)`](#graphics3daddpicksourcename-source-options) | A `Connection` | [Debug drawings](#debug-drawings) |
| [`graphics3d.addDebugDrawer(name, fn, options)`](#graphics3dadddebugdrawername-fn-options) | A `Connection` | [Debug drawings](#debug-drawings) |
| [`graphics3d.debugDraw`](#graphics3ddebugdraw) | A [`DebugDraw3D`](#debugdraw3d) | [Debug drawings](#debug-drawings) |
| [`graphics3d.addToneMapping(name, shader, options)`](#graphics3daddtonemappingname-shader-options) | A `Connection` | [Tone mappings](#tone-mappings) |
| [`graphics3d.addAntialiasing(name, antialiasing, options)`](#graphics3daddantialiasingname-antialiasing-options) | A `Connection` | [Antialiasing](#antialiasing) |
| [`graphics3d.newAntialiasingMaterial(shader, options)`](#graphics3dnewantialiasingmaterialshader-options) | A new antialiasing material | [AntialiasingMaterial3D](#antialiasingmaterial3d) |
| [`graphics3d.newTemporalAntialiasing(options)`](#graphics3dnewtemporalantialiasingoptions) | A new temporal antialiasing | [TemporalAntialiasing3D](#temporalantialiasing3d) |
| [`graphics3d.newFxaa(options)`](#graphics3dnewfxaaoptions) | A new fast approximate antialiasing | [Fxaa3D](#fxaa3d) |
| [`graphics3d.newSmaa(options)`](#graphics3dnewsmaaoptions) | A new subpixel morphological antialiasing | [Smaa3D](#smaa3d) |
| [`graphics3d.addPostEffect(name, effect, options)`](#graphics3daddposteffectname-effect-options) | A `Connection` | [Effects of the lens](#effects-of-the-lens) |
| [`graphics3d.newBloom(options)`](#graphics3dnewbloomoptions) | A new bloom | [Bloom3D](#bloom3d) |
| [`graphics3d.newLensFlares(options)`](#graphics3dnewlensflaresoptions) | New lens flares | [LensFlares3D](#lensflares3d) |
| [`graphics3d.newLightShafts(options)`](#graphics3dnewlightshaftsoptions) | New light shafts | [LightShafts3D](#lightshafts3d) |
| [`graphics3d.newLens(options)`](#graphics3dnewlensoptions) | A new lens | [Lens3D](#lens3d) |
| [`graphics3d.newDepthOfField(options)`](#graphics3dnewdepthoffieldoptions) | A new depth of field | [DepthOfField3D](#depthoffield3d) |
| [`graphics3d.newMotionBlur(options)`](#graphics3dnewmotionbluroptions) | A new motion blur | [MotionBlur3D](#motionblur3d) |
| [`graphics3d.newRadialBlur(options)`](#graphics3dnewradialbluroptions) | A new radial blur | [RadialBlur3D](#radialblur3d) |
| [`graphics3d.newColorVision(options)`](#graphics3dnewcolorvisionoptions) | A new color vision | [ColorVision3D](#colorvision3d) |
| [`graphics3d.newFlashReduction(options)`](#graphics3dnewflashreductionoptions) | A new flash reduction | [FlashReduction3D](#flashreduction3d) |
| [`graphics3d.newEdgeLines(options)`](#graphics3dnewedgelinesoptions) | New edge lines | [EdgeLines3D](#edgelines3d) |
| [`graphics3d.newEyeDome(options)`](#graphics3dneweyedomeoptions) | A new eye-dome lighting | [EyeDome3D](#eyedome3d) |
| [`graphics3d.newPixelation(options)`](#graphics3dnewpixelationoptions) | A new pixelation | [Pixelation3D](#pixelation3d) |
| [`graphics3d.newPosterize(options)`](#graphics3dnewposterizeoptions) | A new posterization | [Posterize3D](#posterize3d) |
| [`graphics3d.newHalftone(options)`](#graphics3dnewhalftoneoptions) | A new halftone | [Halftone3D](#halftone3d) |
| [`graphics3d.newGlitch(options)`](#graphics3dnewglitchoptions) | A new glitch | [Glitch3D](#glitch3d) |
| [`graphics3d.newColorLook(options)`](#graphics3dnewcolorlookoptions) | A new color look | [ColorLook3D](#colorlook3d) |
| [`graphics3d.newMirror(options)`](#graphics3dnewmirroroptions) | A new mirror | [Mirror3D](#mirror3d) |
| [`graphics3d.newAscii(options)`](#graphics3dnewasciioptions) | New characters | [Ascii3D](#ascii3d) |
| [`graphics3d.newCrt(options)`](#graphics3dnewcrtoptions) | A new tube | [Crt3D](#crt3d) |
| [`graphics3d.newBlur(options)`](#graphics3dnewbluroptions) | A new blur | [Blur3D](#blur3d) |
| [`graphics3d.newAfterimage(options)`](#graphics3dnewafterimageoptions) | A new afterimage | [Afterimage3D](#afterimage3d) |
| [`graphics3d.newPostMaterial(shader, options)`](#graphics3dnewpostmaterialshader-options) | A new post material | [PostMaterial3D](#postmaterial3d) |

### Mirrors, refractors and portals

The functions of this section make the camera of the view that a flat surface shows, which draws into a render target that the material of the surface reads, as the [cameras guide](../3d/cameras.md#mirrors-refractors-and-portals) explains. A surface is a table of its three corners in meters, `lowerLeft`, `lowerRight` and `upperLeft`, whose front faces the side where the edges from the lower left corner to the lower right corner and to the upper left corner turn counter-clockwise. Each function returns a new `Camera3D` with the `'screen'` projection through the surface and an `obliquePlane` at the surface, which keeps the settings of `camera` but its `effects`, its `pathTracing`, its `logarithmicDepth`, its jitter, its `viewport` and its `scissor`, or `nil` when `camera` does not stand in front of the surface.

A surface without one of its corners raises `A surface needs the three corners "lowerLeft", "lowerRight" and "upperLeft".`, another key raises `Unknown option "<key>".`, and corners that form no rectangle raise the sentence of the `screen` of a camera. An `orthographic` camera raises `A camera that looks into a mirror, a refractor or a portal must have a perspective, since the view through the surface starts from its eye.`, and a camera with `stereo` raises `A camera with two eyes cannot look into a mirror, a refractor or a portal. Give each eye a camera of its own at the position of that eye.`

#### graphics3d.reflect(camera, mirror)

Returns the camera that sees what the `mirror` shows to `camera`, whose image a mirror mesh reads with `u` from 1 at its left edge to 0 at its right one. The `mirror` is a surface with corners or a [`Plane3D`](math.md#plane3d) whose normal faces the camera, for a mirror without edges, such as still water. The camera of a plane keeps the projection of `camera`, an `orthographic` one too, and its image shows the same view turned left to right.

```lua
local m = require('haylen.math')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')

local mirror = {lowerLeft = m.vec3(-1, 0, -3), lowerRight = m.vec3(1, 0, -3), upperLeft = m.vec3(-1, 2, -3)}
local reflection = graphics.newRenderTarget(512, 512, {filter = 'linear'})

function Scene:render()
    local mirrored = graphics3d.reflect(camera, mirror)
    if mirrored then
        graphics.beginCapture(reflection)
        graphics3d.render(world, mirrored)
        graphics.endCapture()
    end

    graphics3d.render(world, camera)
end
```

#### graphics3d.refract(camera, surface, indexOfRefraction)

Returns the camera that sees what lies behind the `surface`, such as the face of water or a block of glass, whose `indexOfRefraction` is the ratio of the speed of light in front of the surface to the speed behind it, such as 1.33 from air into water. Each point behind the surface shows at the depth that refraction gives it for a view straight onto the surface. The image maps onto the surface with `u` from 0 at its left edge. An index that is not a finite number above 0 raises `The index of refraction of a surface must be a finite number above 0.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local pool = {lowerLeft = m.vec3(-2, 0, 2), lowerRight = m.vec3(2, 0, 2), upperLeft = m.vec3(-2, 0, -2)}
local underwater = graphics3d.refract(camera, pool, 1.33)
```

#### graphics3d.throughPortal(camera, entrance, exit)

Returns the camera that looks out of the `exit` of a portal as `camera` looks into its `entrance`, so the entrance shows what lies in front of the exit, scaled by the width of the exit over the width of the entrance. The image maps onto the entrance with `u` from 0 at its left edge. An exit whose proportions differ from those of the entrance raises `The exit of a portal must have the proportions of its entrance, so the view out of it keeps its shape.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local door = {lowerLeft = m.vec3(-1, 0, 0), lowerRight = m.vec3(1, 0, 0), upperLeft = m.vec3(-1, 2.5, 0)}
local far = {lowerLeft = m.vec3(40, 0, 1), lowerRight = m.vec3(40, 0, -1), upperLeft = m.vec3(40, 2.5, 1)}
local beyond = graphics3d.throughPortal(camera, door, far)
```

### Camera controls

A camera control moves a [`Camera3D`](#camera3d) from the input of each frame, which it reads the same way from the mouse, touch, the keyboard, gamepads and TV remotes, as the [cameras guide](../3d/cameras.md#camera-controls) explains. The orbit, fly, follow and rail controls are [`CameraControl3D`](#cameracontrol3d) values. A [`CameraShake3D`](#camerashake3d) and a [`CameraTransition3D`](#cameratransition3d) act on the camera after its control placed it in the frame.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), target = m.vec3(0, 1, 0)})
local orbit = graphics3d.newOrbitControl(camera, {target = m.vec3(0, 1, 0)})

scene.push({
    update = function(self, dt)
        orbit:update(dt)
    end,
    render = function()
        graphics3d.render(world, camera)
    end,
})
```

#### graphics3d.framing(camera, box, aspect, options)

Returns where the `camera` stands to frame the `Box3D` in a part of a view of the `aspect`, the width over the height, with the turn of the camera and its field of view, from `fieldOfView` and `fovAxis` or its physical camera, whatever its projection, so a camera that took the edges of an earlier framing frames again. Every corner of the box lies inside the area with its padding, and the box touches the area along the axis that limits it and stays in its middle along the other.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `area` | Rect | `{x = 0, y = 0, width = 1, height = 1}` | The part of the view the box fills, from `(0, 0)` at the top-left to `(1, 1)` at the bottom-right. |
| `padding` | number | `0.05` | The share of the width and the height of the area kept clear on each side, from 0 up to below 0.5. |

The table it returns holds `position`, the place of the camera, `target`, the point on the direction the camera looks along at the depth of the middle of the box, `distance`, the meters from the target to the position, and `edges`, the angles `left`, `right`, `bottom` and `top` of a frustum projection whose middle is the middle of the area. An unknown option raises `Unknown option "<key>".`, a box without a size raises `Framing needs a box with a size, whose corners are finite numbers.`, an area outside the view raises `The area of framing must lie inside the view, from 0 to 1 along each axis, with a width and a height above 0.`, and a padding outside its range raises `The padding of framing must be a number from 0 up to below 0.5, the share of the area kept clear on each side.`

```lua
local framed = graphics3d.framing(camera, m.box3d({-1, 0, -1}, {1, 1.2, 1}), 16 / 9, {area = {x = 0.3, y = 0, width = 0.7, height = 1}})
camera.projection = 'frustum'
camera.edges = framed.edges
orbit.target = framed.target
orbit.distance = framed.distance
```

#### graphics3d.framingDistance(camera, sphere, aspect, padding)

Returns the distance in meters from the center of the `Sphere3D` at which the perspective `camera` sees all of the sphere in a view of the `aspect`, the width over the height, with `padding` around it as a share of the radius, `0.1` by default, such as the distance of an orbit control that frames what a person picked. An aspect or a radius that is not above 0 raises `Framing needs an aspect and a radius that are finite numbers above 0.`, and a padding below 0 raises `The padding of framing must be a finite number of 0 or more.`

```lua
local hit = world:raycast(camera:ray(x, y))
if hit then
    orbit.target = hit.instance.bounds.center
    orbit.distance = graphics3d.framingDistance(camera, hit.instance.bounds, 16 / 9)
end
```

### Primitives

The table `graphics3d.primitives` holds the generators of meshes, which each return a new [`MeshData3D`](#meshdata3d) in meters around the origin, with positions, normals, texture coordinates and tangents, and front faces that run counter-clockwise seen from outside, as the [meshes guide](../3d/meshes.md#primitives) explains. A primitive stands along `y`, and a flat one lies on the ground facing `+y`, except the quad, which faces `+z`. The texture coordinates of a primitive run from 0 to 1 over each of its faces or around it, with `v` down the image, and those of `shape`, `extrude` and `sweep` are meters, so a texture repeats once in each meter. Every generator also takes the option `tangents`, `true` by default, which computes the tangents in the MikkTSpace convention, and its table of options is optional. An unknown option raises `Unknown option "<key>".`

| Function | What it makes | Options and their defaults |
| --- | --- | --- |
| `primitives.box(options)` | A box split into segments on each axis, whose faces look out, or into the box with `inward`, as the walls of a room seen from inside. | `size`, `(1, 1, 1)`, `widthSegments`, `heightSegments` and `depthSegments`, `1`, and `inward`, `false`. |
| `primitives.roundedBox(options)` | A box whose edges and corners round with the radius, at most half of its smallest side, through the segments of each rounded edge. | `size`, `(1, 1, 1)`, `radius`, `0.1`, and `segments`, `4`. |
| `primitives.sphere(options)` | A sphere of rings of latitude and segments of longitude, whose texture wraps once around it, the middle of the texture along negative `z`, or the part of the turn around that middle that `arc` keeps, whose faces look out, or into the sphere with `inward`, with its texture running the other way around it, so a panorama on it reads right from its middle. | `radius`, `0.5`, `widthSegments`, `32`, `heightSegments`, `16`, `arc`, a whole turn of `2 * math.pi`, and `inward`, `false`. |
| `primitives.icosphere(options)` | A sphere of triangles of nearly one size, an icosahedron whose edges split into one more segment than `subdivisions` says, so `subdivisions` of 1 gives 80 triangles and 3 gives 320. | `radius`, `0.5`, and `subdivisions`, `3`. |
| `primitives.capsule(options)` | A cylinder with half spheres at its ends, whose height runs from the bottom of one end to the top of the other. | `radius`, `0.5`, `height`, `2`, `radialSegments`, `32`, `capSegments`, `8`, and `heightSegments`, `1`. |
| `primitives.cylinder(options)` | A cylinder, a cone with a top radius of 0 or a truncated cone, closed at its ends unless `capped` is `false`. | `topRadius` and `bottomRadius`, `0.5`, `height`, `1`, `radialSegments`, `32`, `heightSegments`, `1`, and `capped`, `true`. |
| `primitives.prism(options)` | A prism with flat sides around `y`, its corners on the circle of the radius. | `sides`, `6`, `radius`, `0.5`, and `height`, `1`. |
| `primitives.plane(options)` | A flat rectangle on the ground facing `+y`, split into a grid. | `size`, a `Vec2` of `(1, 1)`, and `widthSegments` and `depthSegments`, `1`. |
| `primitives.quad(options)` | A rectangle facing `+z`. | `size`, a `Vec2` of `(1, 1)`. |
| `primitives.ring(options)` | A ring on the ground facing `+y` between two radii, a disc with an inner radius of 0, over the arc from `thetaStart` that runs `thetaLength` radians around `+y`. | `innerRadius`, `0.25`, `outerRadius`, `0.5`, `thetaSegments`, `32`, `radialSegments`, `1`, `thetaStart`, `0`, and `thetaLength`, `2 * math.pi`. |
| `primitives.torus(options)` | A tube of the radius `tube` around the circle of `radius` on the ground, over `arc` radians. | `radius`, `0.5`, `tube`, `0.2`, `radialSegments`, `16`, `tubularSegments`, `48`, and `arc`, `2 * math.pi`. |
| `primitives.torusKnot(options)` | A tube along the knot that winds `p` times around `y` and `q` times through the hole of a torus of the radius. | `radius`, `0.5`, `tube`, `0.15`, `tubularSegments`, `128`, `radialSegments`, `16`, `p`, `2`, and `q`, `3`. |
| `primitives.tetrahedron(options)`, `primitives.octahedron(options)`, `primitives.dodecahedron(options)` and `primitives.icosahedron(options)` | The regular solids besides the cube, with corners on the sphere of the radius and flat faces, or faces that split onto the sphere and shade smooth with `subdivisions`. | `radius`, `0.5`, and `subdivisions`, `0`. |
| `primitives.teapot(options)` | The classic teapot of shading tests, `size` tall from its base to the top of its lid, its patches split into `segments` on each side. | `size`, `1`, and `segments`, `8`. |
| `primitives.polyhedron(vertices, faces, options)` | A solid from the list of `Vec3` `vertices` and the list `faces`, each a list of three or more vertices counted from 1 that runs counter-clockwise seen from outside, scaled so its farthest corner lies on `radius` when it is above 0, and projected onto the sphere with `subdivisions`. | `radius`, `0`, and `subdivisions`, `0`. |
| `primitives.surface(points, options)` | A surface through a grid of `Vec3` points, `columns + 1` points along `u` in each of `rows + 1` rows along `v`, whose normals point where `u` crossed with `v` points, smooth across the edges below `smoothingAngle`. | `columns` and `rows`, `1`, and `smoothingAngle`, `math.pi`. |
| `primitives.parametric(fn, options)` | The surface through the points that the function `fn` places. It runs once with two [`FloatBuffer`](collections.md#floatbuffer) values: the `u` and `v` of every point of the grid, from 0 to 1, row after row, and three numbers for each point, which it fills with the position of the point. | The options of `surface`. |
| `primitives.shape(outlines, options)` | A flat shape on the ground facing `+y` from a list of outlines, each a list of `Vec2` points whose `x` and `y` lie along `x` and `-z`, filled by the nonzero rule, so an outline wound against the outline around it cuts a hole. | Only `tangents`. |
| `primitives.extrude(outlines, options)` | The shape of outlines on the plane of `x` and `y` pushed along `+z` over `depth` in `steps`, with a bevel of `bevelThickness` along `z` and `bevelSize` into the shape at both ends, rounded through `bevelSegments`, and closed at its ends unless `capped` is `false`. | `depth`, `1`, `steps`, `1`, `bevelThickness` and `bevelSize`, `0`, `bevelSegments`, `3`, `capped`, `true`, and `smoothingAngle`, `math.pi / 6`. |
| `primitives.text(font, text, options)` | The letters of a text raised along `+z` and standing upright on the plane of `x` and `y`, from a [`Font`](text.md#font), which draws only what it holds, or a [`FontFamily`](text.md#fontfamily). Glyphs that draw in their own colors, such as emoji, leave no letter. | `size`, `1`, the meters that the `size` of the style takes, `style`, the table of [`font:layout`](text.md#fontlayouttext-style), `anchor`, a `Vec2` of `(0.5, 0.5)`, the place of the block that sits at the origin from `(0, 0)` at its top left to `(1, 1)` at its bottom right, `tolerance`, how far the curves stray from the font in meters, a two hundredth of the size of the letters by default, and the options of `extrude`, with a `depth` of `0.1`. |
| `primitives.vectorImage(image, options)` | The fills and strokes of a [`VectorImage`](graphics.md#vectorimage) of an SVG document raised along `+z` in the same way. It returns the data, whose submeshes take one material slot for each color, and the list of the colors of the slots. | `scale`, `0.01`, the meters of one unit of the document, `anchor`, a `Vec2` of `(0.5, 0.5)`, `tolerance`, how far the curves stray from the document in meters, a thousandth of its longer side by default, and the options of `extrude`, with a `depth` of `0.1`. |
| `primitives.lathe(points, options)` | A solid of revolution: the outline of `Vec2` points on the plane of `x` and `y`, each with an `x` of 0 or more, in the order that runs up the side seen from outside, turned around `y` over `phiLength` radians from `phiStart`, with discs that close the ends away from the axis when `capped` is `true`. | `segments`, `32`, `phiStart`, `0`, `phiLength`, `2 * math.pi`, `capped`, `false`, and `smoothingAngle`, `math.pi / 6`. |
| `primitives.tube(curve, options)` | A tube of the radius along a [`Spline3D`](math.md#spline3d), whose frames follow the curve without twisting. | `tubularSegments`, `64`, `radius`, `0.1`, `radialSegments`, `12`, and `capped`, `false`. |
| `primitives.sweep(profile, curve, options)` | A closed profile of `Vec2` points on the plane of the normal and the binormal of each frame, carried along a `Spline3D`, which closes its ends when `capped` is `true`. | `segments`, `64`, `capped`, `true`, and `smoothingAngle`, `math.pi / 6`. |
| `primitives.loft(profiles, options)` | A skin through a list of closed profiles of `Vec3` points, of one count each, each running counter-clockwise seen from the end of the loft, whose first and last profiles close its ends when `capped` is `true`. | `capped`, `true`, and `smoothingAngle`, `math.pi / 6`. |
| `primitives.nurbs(surface, options)` | The tessellation of a [`NurbsSurface`](math.md#nurbssurface). | `segmentsU` and `segmentsV`, `32`. |

A value that a check refuses raises its sentence:

- `The <size> of a primitive must be a finite number above 0.`
- `A primitive needs <least> or more <segments>, but it has <count>.`
- `A primitive takes at most 16777216 <segments>, but it has <count>.`
- `A <primitive> of <count> vertices passes the most of 16777216 that a primitive makes. Ask for fewer segments.`
- `The radius of a rounded box must be above 0 and at most <radius>, half of its smallest side.`
- `The height of a capsule must be at least twice its radius, since it holds both of its ends.`
- `The radii of a cylinder must be finite numbers of 0 or more, and one of them above 0.`
- `The inner radius of a ring must be a finite number of 0 or more below its outer radius.`
- `The start of the arc of a ring must be a finite number.`
- `The faces of a polyhedron name its vertices counting from 1.`
- `Face <face> of a polyhedron names corner <corner>, past the last of its <count> corners.`
- `A polyhedron needs 4 corners or more, but it has <count>.`
- `A corner of a polyhedron is not finite.`
- `Face <face> of a polyhedron needs 3 corners or more, but it has <count>.`
- `The corners of a polyhedron all lie at the origin.`
- `A surface of <columns> columns and <rows> rows takes <count> points, but it has <count>.`
- `A point of a surface is not finite.`
- `A parametric surface needs 1 or more columns and rows, and at most 16777216 points.`
- `A <shape> needs one outline or more.`
- `Each outline of a <shape> needs 3 points or more, but one has <count>.`
- `An outline of a <shape> holds a point that is not finite.`
- `The outlines of a shape enclose no area.`
- `The bevel of an extrusion takes a thickness and a size that are finite numbers of 0 or more.`
- `The text shows no outline to raise. Write letters of a TrueType or an OpenType font.`
- `The vector image shows no shape to raise. Use an SVG document with fills or strokes.`
- `A lathe needs 2 points or more in its outline, but it has <count>.`
- `A point of the outline of a lathe must be finite, at a distance of 0 or more from the axis.`
- `A loft needs 2 profiles or more, but it has <count>.`
- `Every profile of a loft needs the same count of 3 points or more, but one has <count> against <count>.`
- `A point of a profile of a loft is not finite.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local primitives = graphics3d.primitives

local crate = graphics3d.newMesh(primitives.roundedBox({size = m.vec3(1, 0.6, 1), radius = 0.05}))
local track = m.spline3d({{0, 0, 0}, {4, 1, -4}, {8, 0, 0}})
local rail = graphics3d.newMesh(primitives.tube(track, {radius = 0.04, tubularSegments = 128}))
local vase = graphics3d.newMesh(primitives.lathe({m.vec2(0, 0), m.vec2(0.3, 0.05), m.vec2(0.2, 0.5), m.vec2(0.25, 0.8)}, {capped = true}))
local wave = graphics3d.newMesh(primitives.parametric(function(uvs, positions)
    for point = 0, #uvs // 2 - 1 do
        local u, v = uvs[point * 2 + 1], uvs[point * 2 + 2]
        positions[point * 3 + 1] = u * 4
        positions[point * 3 + 2] = math.sin(u * 2 * math.pi) * 0.2
        positions[point * 3 + 3] = -v * 4
    end
end, {columns = 64, rows = 64}))
```

#### graphics3d.primitives.edges(data, thresholdAngle)

Returns the edges of the [`MeshData3D`](#meshdata3d) between faces that turn by more than `thresholdAngle` radians, `math.rad(1)` by default, and the edges that only one face holds, as a list of `Vec3` with the two ends of each edge one after another, which lines draw. Faces meet where their corners share a position. An angle outside 0 to pi raises `The threshold angle of the edges of a mesh must be an angle from 0 to pi radians.`

```lua
local graphics3d = require('haylen.graphics3d')

local outline = graphics3d.primitives.edges(graphics3d.primitives.box(), math.rad(30))
print(#outline // 2 .. ' edges')
```

#### graphics3d.primitives.lineBox(options)

Returns the twelve edges of a box around the origin as a list of `Vec3` with the two ends of each segment one after another, such as the frame of a room or of a volume. The options are `size`, a `Vec3` of `(1, 1, 1)`, and `widthSegments`, `heightSegments` and `depthSegments`, `1`, which split the edges along `x`, `y` and `z`, so lines that take a color or a width at each point change along an edge.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local room = graphics3d.primitives.lineBox({size = m.vec3(4, 2.5, 6), widthSegments = 4, depthSegments = 6})
print(#room // 2 .. ' segments')
```

#### graphics3d.primitives.wireframe(data)

Returns every edge of the triangles of the [`MeshData3D`](#meshdata3d) once, as a list of `Vec3` with the two ends of each edge one after another.

```lua
local graphics3d = require('haylen.graphics3d')

local lines = graphics3d.primitives.wireframe(graphics3d.primitives.icosphere({subdivisions = 1}))
```

### Mesh tools

The table `graphics3d.meshTools` holds the tools that work on meshes of the CPU, as the [meshes guide](../3d/meshes.md#mesh-tools) explains. Each tool reads the [`MeshData3D`](#meshdata3d) values it takes and returns new data, and only `sculpt` and `undo` change the data they take. Every tool checks its meshes as [`graphics3d.newMeshData`](#graphics3dnewmeshdataoptions) does, and a table of options is optional. An unknown option raises `Unknown option "<key>".`

| Function | Returns | Meaning |
| --- | --- | --- |
| `meshTools.merge(parts)` | `MeshData3D` | Joins the list `parts`. A part is a `MeshData3D`, or a table with the `MeshData3D` in `mesh`, the optional `Mat4` that places it in `transform` and an optional list of material slots, `slots`. The joined mesh has every attribute that one of the parts has, with a normal along `+y`, a tangent along `+x`, texture coordinates of 0 and white for the vertices of the parts that lack one. The list `slots` holds the slot of the joined mesh for each material slot of the part, counted from 1. A part without it takes slots of its own after every slot that the parts before it take. The triangles that share a slot become one submesh, which draws at once. The submeshes stand in the order of their slots, and a slot without triangles has none. The levels of detail and the morph targets stay behind. |
| `meshTools.weld(data, options)` | `MeshData3D` | Joins the vertices whose positions lie within `tolerance` meters, `0.0001`, and whose other attributes differ by at most `attributeTolerance`, `0.0001`, so a seam of texture coordinates stays apart. The joined vertex keeps the attributes of the first. The triangles that lose their area go, and the data is empty when none is left. |
| `meshTools.deindex(data)` | `MeshData3D` | Gives every corner of the triangles a vertex of its own. |
| `meshTools.reindex(data)` | `MeshData3D` | Shares one vertex among the corners whose attributes are the same, in the order the corners first name them. |
| `meshTools.splitSubmeshes(data)` | list of `MeshData3D` | A mesh of each submesh, with the vertices it names and its material slot, which is empty for a submesh without triangles. |
| `meshTools.separate(data)` | list of `MeshData3D` | A mesh of each connected part of the surface, in the order of their first triangles, such as the wheels and the body of a car that came as one mesh. Triangles that share a position belong to one part, so a seam of texture coordinates or a hard edge splits nothing. Each part keeps its material slots and its morph targets, and no level of detail. |
| `meshTools.stripToList(indices)` | list of integers | Turns the indices of a strip of triangles, counted from 1, into a list of triangles that all face the way the first one does, without the triangles that repeat a vertex. |
| `meshTools.interleave(data, attributes)` | table | The values of a list of attributes interleaved in their order, each its name, such as `'position'`, or a table of its name in `attribute` and its `format`, such as `{attribute = 'normal', format = 'octahedral'}`, one of the [formats of quantized vertices](../3d/meshes.md#quantized-vertices). The table holds `data`, the bytes, `stride`, the bytes from one vertex to the next, and `attributes`, the offset of each attribute, or a table of its `offset` and `format`, as the key `vertices` of `graphics3d.newMesh` takes them. |
| `meshTools.simplify(data, options)` | `MeshData3D` and a number | Takes out triangles down to the share `ratio` of them, `0.5`, unless that moves the surface farther than `maxError`, `0.01`, a share of the size of the mesh, or meters with `absoluteError`, `false`, and keeps the edges that only one triangle holds in place with `lockBorder`, `false`. The number is the error it reached. |
| `meshTools.generateLods(data, options)` | `MeshData3D` | The mesh with `levels` levels of detail, `3`, from 1 to 8, over its own indices, each with the share `ratio`, `0.5`, of the triangles of the level before within `maxError`, `0.05`, the first drawing below the share `screenSize`, `0.5`, of the narrower side of the view and each next one below half the share of the one before, with `lockBorder`, `false`. It stops at the first level that cannot get simpler, so a mesh whose triangles keep corners of their own, such as an icosphere, joins them with `weld` first. |
| `meshTools.optimize(data)` | `MeshData3D` | Orders the triangles of each submesh for the cache of vertices of the GPU and against overdraw, and the vertices in the order the triangles first name them. |
| `meshTools.buildMeshlets(data, options)` | table | The triangles split into meshlets, as [its section](#graphics3dmeshtoolsbuildmeshletsdata-options) describes. |
| `meshTools.subdivide(data, options)` | `MeshData3D` | Smooths the mesh `iterations` times, `1`, from 1 to 6, by the `scheme` `'loop'`, the default, which splits each triangle into four, or `'catmullClark'`, which splits each triangle into three quads of two triangles. The edges that only one triangle holds stay on their curve, a seam of vertices at one position stays closed, the normals and tangents come again from the smooth positions, and a triangle with two corners at one position, which covers nothing, leaves the mesh. |
| `meshTools.tessellate(data, maxEdgeLength)` | `MeshData3D` | Splits the edges longer than `maxEdgeLength` meters at their middles until none is longer, and the triangles around them with them, so no crack opens. |
| `meshTools.addBarycentrics(data, options)` | `MeshData3D`, string | Gives the corners of each triangle the coordinates that the [wireframes](../3d/materials.md#wireframes) of materials and the shaders of apps find the edges with, splitting only the vertices whose triangles do not agree on theirs. The option `edgeAngle`, 0 by default, leaves out the edges whose two faces meet at less than that angle in radians, and an angle outside 0 to pi raises `The edge angle of the barycentric coordinates of a mesh must be an angle from 0 to pi radians.` The string holds the vertex of `data` that each new vertex copies, as 32-bit numbers that count from 0. |
| `meshTools.addImpostorLevel(data, options)` | `MeshData3D`, integer | Adds the quad of an [impostor](#graphics3dbakeimpostorasyncmesh-materials-options) as the last level of detail, which draws below the share `screenSize`, `0.05`, of the narrower side of the view, and returns the material slot that the level draws with, counted from 1, the first one that the mesh leaves free. The data needs normals and texture coordinates, no skin, no morph targets and no last level that draws nothing, and the share must lie below the one of the level before it. |
| `meshTools.samplePoints(data, options)` | list of tables | Places `count` points, `100`, on the surface, the same points for the same `seed`, `1`, each on a triangle by the share of its area, times the mean of the `weights` of its corners when the list of one weight for each vertex is there. Each point is a table of its `position`, `normal`, `uv` and `triangle`, the triangle among the indices, counted from 1. |
| `meshTools.convexHull(points)` | `MeshData3D` | The smallest convex solid around a list of `Vec3` points, with flat faces that face out. |
| `meshTools.bend(data, curve, options)` | `MeshData3D` | Lays the length of the mesh along `-z` onto the [`Spline3D`](math.md#spline3d) `curve` from `offset` meters along it, `0`, with `x` along the binormal and `y` along the normal of the frames of the curve, or over the whole curve with `stretch`, `false`. |
| `meshTools.sculpt(data, stroke)` | `SculptUndo3D` | Moves the vertices under a brush, as [its section](#graphics3dmeshtoolssculptdata-stroke) describes. |
| `meshTools.undo(data, undo)` | nothing | Puts back what the `SculptUndo3D` `undo` of the data changed. |
| `meshTools.pose(data, morphWeights, palette, skinWeights)` | `MeshData3D` | The mesh in the pose of the optional list of the weights of its morph targets, one for each target, and of the optional list of the `Mat4` of the palette of its skin, one for each joint, without morph targets and skin, as picking, bakes and exports need. The optional [`SkinWeights3D`](animation3d.md#skinweights3d) gives the joints of a mesh that keeps them beside its data, such as those of 8 influences for each vertex. |
| `meshTools.unwrap(data, options)` | table | `mesh`, the `MeshData3D` with the texture coordinates of a lightmap in `uv1`, and `width` and `height`, the size in texels of the image to bake for it. The charts of its triangles fill one square image of `resolution` texels on a side, `1024`, from 64 to 8192, with `padding` texels between them, `2`, from 0 to 64. A `density` above `0` gives each meter of the surface that many texels and packs the charts into an image as small as they need, whose sides differ and reach up to the `resolution`. |
| `meshTools.dilateLightmap(data, light, distance)` | nothing | Spreads the light of each chart of the mesh over the empty texels around it, up to `distance` texels, `4`, from 1 to 64, in place. The table `light` holds `width`, `height` and `light`, a [`FloatBuffer`](collections.md#floatbuffer) of four numbers for each texel, as [`graphics.readTargetLightAsync`](graphics.md#graphicsreadtargetlightasynctarget-options) gives it. |
| `meshTools.stitchLightmap(data, light, options)` | nothing | Changes the texels of `light` along the seams of the charts so both sides sample the same light, in place, in `iterations` passes, `32`, from 1 to 1024. It leaves the edges whose faces meet at more than `smoothingAngle` radians, `0.35`, as they are, since the light of a hard edge differs on purpose. |
| `meshTools.encodeLightmap(light, range)` | `Image` | The light as RGBM, its color times the fourth power of its alpha times `range`, `8`, the brightest light it holds, which [`graphics3d.newMapTexture`](#graphics3dnewmaptextureimages) takes for the option `lightMap` of a material with the same `lightMapRange`. |
| `meshTools.byteSize(data)` | table | `cpu`, the bytes that the data holds on the CPU, and `gpu`, the bytes that its buffers take on the GPU, with indices of 16 bits where every vertex fits in them. |

The tools `mergeAsync`, `weldAsync`, `separateAsync`, `simplifyAsync`, `generateLodsAsync`, `optimizeAsync`, `subdivideAsync`, `tessellateAsync`, `addBarycentricsAsync`, `convexHullAsync`, `bendAsync` and `unwrapAsync` take the arguments of the tool of the same name, work on a copy of the data on the job system and return a promise of the new `MeshData3D`, which rejects with the sentence of the error. The promises of `simplifyAsync` and `addBarycentricsAsync` resolve with the data alone, the one of `separateAsync` resolves with the list and the one of `unwrapAsync` with the table of `unwrap`. The options of all these tools also take two keys of the call, which the tools without `Async` do not take. The tools `mergeAsync`, `separateAsync`, `optimizeAsync`, `tessellateAsync` and `convexHullAsync` take them in a table of options after their other arguments, such as `meshTools.optimizeAsync(data, {owner = level})`. The two keys are:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A value that a check refuses raises its sentence:

- `The <tool> would make <count> vertices, past the most of 16777216 that a mesh tool makes.`
- `The submeshes of a mesh overlap, so its triangles cannot be reordered. Give each submesh and level of detail a range of indices of its own.`
- `Merging needs one mesh or more.`
- `The part <place> of a merge needs its "mesh", a "MeshData3D".`
- `The slots of the part <place> of a merge count from 1.`
- `The part <place> of a merge, counted from 1, has <count> material slots, but its list of slots holds <count>. Give it one slot of the merged mesh for each of them, or no list.`
- `The part <place> of a merge, counted from 1, takes a material slot past the 4294967295 that a mesh has. Give it lower slots.`
- `The merge would make <count> indices, past the most of 4294967295 that a mesh takes.`
- `Merging needs every mesh to have joints and weights, or none of them, since a skin cannot join a mesh without one.`
- `The tolerance of a weld must be a finite number of 0 or more.`
- `The attribute tolerance of a weld must be a finite number of 0 or more.`
- `The indices of a strip count the vertices from 1.`
- `A strip of triangles needs 3 indices or more, but it has <count>.`
- `Interleaving needs one attribute or more.`
- `The mesh has no attribute "<name>" to interleave.`
- `The attribute "<name>" is named twice to interleave.`
- `A table of the attributes to interleave needs the name of its attribute in "attribute".`
- `The attribute "<name>" of a mesh takes the formats <formats>, not "<format>".`
- `The attribute "<name>" of the mesh holds <number> at vertex <vertex>, but the format "<format>" holds only numbers from <lowest> to <highest>.`
- `The ratio of a simplification must be from 0 to 1.`
- `The error of a simplification must be a finite number of 0 or more.`
- `The simplification left no triangles. Ask for a larger ratio.`
- `A mesh takes 1 to 8 levels of detail, but <count> were asked for.`
- `The ratio of the levels of detail must lie between 0 and 1.`
- `The screen size of the first level of detail must lie between 0 and 1.`
- `The error of the levels of detail must be a finite number of 0 or more.`
- `Subdivision takes 1 to 6 iterations, but <count> were asked for.`
- `The longest edge of a tessellation must be a finite number above 0.`
- `Sampling takes at most 16777216 points, but <count> were asked for.`
- `Sampling takes one weight for each of the <count> vertices, but it has <count>.`
- `The weights of sampling must be finite numbers of 0 or more.`
- `Sampling needs a surface with area and weight to place points on.`
- `A convex hull needs 4 points or more that do not lie on one plane, but it has <count>.`
- `The points of a convex hull must be finite.`
- `The points of a convex hull lie on one plane, so they wrap no solid.`
- `The offset of a bend must be finite.`
- `Posing takes one weight for each of the <count> morph targets, but it has <count>.`
- `Posing takes a palette only for a mesh with joints and weights.`
- `Vertex <vertex> of the mesh names a joint past the <count> matrices of the palette.`
- `The resolution of a lightmap must be from 64 to 8192, but it is <resolution>.`
- `The padding of a lightmap must be from 0 to 64, but it is <padding>.`
- `The mesh cannot be unwrapped, since its triangles or indices are damaged.`
- `The charts of the mesh do not fit one lightmap of <resolution> texels. Ask for a larger resolution, a lower density or less padding.`
- `The density of a lightmap must be a finite number of texels for each meter, or 0 to fill its resolution.`
- `The sides of a lightmap must be from 1 to 8192 texels, but they are <width> and <height>.`
- `A lightmap of <width> by <height> texels holds <count> numbers, four for each texel, not <count>.`
- `A lightmap lies on the second texture coordinates of its mesh, which this mesh lacks. Unwrap the mesh first.`
- `The dilation of a lightmap reaches from 1 to 64 texels, but it is <distance>.`
- `The stitch of a lightmap takes from 1 to 1024 iterations, but it is <iterations>.`
- `The smoothing angle of the stitch of a lightmap must be from 0 to pi radians.`
- `The range of a lightmap must be a finite number above 0.`

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local tools = graphics3d.meshTools

local rock = tools.subdivide(graphics3d.primitives.icosphere({subdivisions = 1}), {iterations = 2})
local simpler, reached = tools.simplify(rock, {ratio = 0.25})

async.spawn(function()
    local detailed = tools.generateLodsAsync(rock, {levels = 3}):await()
    local mesh = graphics3d.newMesh(detailed)
end)
```

#### graphics3d.meshTools.buildMeshlets(data, options)

Splits the triangles of the [`MeshData3D`](#meshdata3d) into meshlets, small clusters that mesh shaders and the culling of clusters take, and returns a table of `meshlets`, `vertices` and `triangles`. The offsets and the vertices count from 0, so the bytes reach buffers of the GPU as they are.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maxVertices` | integer | `64` | The most vertices of a meshlet, from 4 to 256. |
| `maxTriangles` | integer | `124` | The most triangles of a meshlet, from 1 to 512. |
| `coneWeight` | number | `0.25` | How much the split favors meshlets whose triangles face one way, which culls them better, from 0 to 1. |

The list `meshlets` holds a table for each meshlet with `vertexOffset` and `vertexCount`, its range of `vertices`, `triangleOffset` and `triangleCount`, its range of `triangles`, `bounds`, the `Sphere3D` around it, `coneAxis`, the `Vec3` that its triangles face around, and `coneCutoff`, the cosine of the angle past which a view along the axis sees none of them. The string `vertices` holds the vertices of the mesh that each meshlet names, as integers of 32 bits, and the string `triangles` holds three bytes for each triangle, each the place of a corner among the vertices of its meshlet. Counts out of range raise `A meshlet takes 4 to 256 vertices and 1 to 512 triangles, but <count> vertices and <count> triangles were asked for.`, and a cone weight out of range raises `The cone weight of meshlets must be from 0 to 1.`

```lua
local graphics3d = require('haylen.graphics3d')

local clusters = graphics3d.meshTools.buildMeshlets(graphics3d.primitives.teapot(), {maxVertices = 64, maxTriangles = 124})
print(#clusters.meshlets, #clusters.triangles // 3)
```

#### graphics3d.meshTools.sculpt(data, stroke)

Moves the vertices of the [`MeshData3D`](#meshdata3d) under the brush of the table `stroke` and the normals around them, and returns a `SculptUndo3D`, whose property `vertexCount` reads the count of the vertices the stroke moved, and which `meshTools.undo` takes to put them back. An unknown key raises `Unknown option "<key>".`

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `brush` | string | `'pull'` | `'pull'` pulls the vertices along the direction, `'smooth'` smooths them toward their neighbors, `'flatten'` flattens them onto the plane under the brush, `'inflate'` swells them along their normals and `'pinch'` pinches them toward the center. |
| `center` | `Vec3` | `(0, 0, 0)` | The center of the brush, in meters. |
| `radius` | number | `0.5` | The radius of the brush in meters. |
| `strength` | number | `0.1` | The meters that a vertex at the center travels. |
| `direction` | `Vec3` or `nil` | `nil` | The direction of a pull, or the mean normal under the brush without one. |

A center that is not finite raises `The center of a stroke must be finite.`, a radius or a strength that is not above 0 raises `The radius and the strength of a stroke must be finite numbers above 0.`, a direction without length raises `The direction of a stroke must be finite and longer than 0.`, and the undo of another mesh raises `The undo of a stroke belongs to another mesh, so it cannot put that mesh back.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local tools = graphics3d.meshTools

local clay = graphics3d.primitives.icosphere({subdivisions = 5})
local undo = tools.sculpt(clay, {brush = 'pull', center = m.vec3(0, 0.5, 0), radius = 0.3, strength = 0.1, direction = m.vec3(0, 1, 0)})
print(undo.vertexCount)
tools.undo(clay, undo)
```

### The mesh component

The `mesh3d` component of a [3D node](nodes.md#component) shows a mesh at the world transform of its node in the render world of the [world](nodes.md#world) of its tree. Before each frame draws, the engine places only the instances of the nodes that moved or changed their visibility, as the [render worlds guide](../3d/render-worlds.md#meshes-of-nodes) explains. Its instance shows while the component is `visible` and its node is visible in the hierarchy, and a clone of its node shows the same mesh.

```lua
local bulb = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.1}))
local glow = graphics3d.newMaterial({emissiveColor = {r = 1, g = 0.9, b = 0.6, a = 1}, emissiveStrength = 4})
local tree = nodes3d.tree(scene.world(self))
local lamp = tree:add({position = m.vec3(0, 2, 0)})
graphics3d.setMesh(lamp:addComponent('mesh3d', {castsShadows = false}), bulb, {glow})
```

#### graphics3d.setMesh(component, mesh, materials)

Gives a [`Component`](nodes.md#component) of the type `mesh3d` the [`Mesh3D`](#mesh3d) `mesh` and the list of [`Material3D`](#material3d) `materials`, one for each material slot, which it shows from the next frame. A mesh with another count of morph targets than the one before starts with every weight at 0, and a mesh without joints in the place of a skinned one shows as it is. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`, and an empty list raises `A mesh component needs at least one material, and every material must be valid.`.

#### graphics3d.setMorphWeights(component, weights)

Gives a [`Component`](nodes.md#component) of the type `mesh3d` the weights of the morph targets of its mesh that it starts from, a list of one number for each target, which may lie below 0 or above 1, or an empty list, which leaves every weight at 0. The tracks of weights of the [animator](animation3d.md#animator3d) above its node replace them while they play. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`, weights for a mesh without morph targets raise `The mesh of the component has no morph targets, so it takes no morph weights.`, another count `The mesh of the component takes one morph weight for each of its <count> targets, while <count> were given.` and weights that are not finite `The morph weights of a mesh component must be finite numbers.`.

```lua
local face = hero:find('Face'):component('mesh3d')
graphics3d.setMorphWeights(face, {0.8, 0, 0.3})
```

#### graphics3d.morphWeights(component)

Returns the list of the weights of the morph targets that a [`Component`](nodes.md#component) of the type `mesh3d` starts from, the weights of its node in the file for a model, and an empty list for a mesh that holds none. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`.

#### graphics3d.setAttributes(component, attributes)

Gives a [`Component`](nodes.md#component) of the type `mesh3d` the list `attributes` of up to 8 `Vec4` that its surface shader reads, as the `attributes` of a [mesh instance](#meshinstance3d) are, and an empty list takes them away. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`, and a longer list and numbers that are not finite raise the errors of `instance.attributes`.

```lua
local sign = tree:find('Sign'):component('mesh3d')
graphics3d.setAttributes(sign, {m.vec4(1, 0.8, 0.2, 1), m.vec4(0, 0, 0.5, 0.25)})
```

#### graphics3d.attributes(component)

Returns the list of the attributes of a [`Component`](nodes.md#component) of the type `mesh3d`, empty for one without any. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`.

#### graphics3d.setBatch(component, copies, lists)

Draws the mesh of a [`Component`](nodes.md#component) of the type `mesh3d` once for each copy in one draw call, as [`world:setBatch`](#worldsetbatchinstance-copies-lists) draws an instance, with the `FloatBuffer` `copies` of 16 floats by columns for the matrix of each copy in the space of its node and the optional table `lists` of what each copy holds besides. The copies of a node of a glTF file that uses `EXT_mesh_gpu_instancing` come this way, and a model keeps the batch that the app gives a copy when the file reloads. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`, and copies and lists that no batch takes raise the errors of `world:setBatch`.

```lua
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')

local fence = tree:add({})
graphics3d.setMesh(fence:addComponent('mesh3d'), post, {wood})
local copies = collections.newFloatBuffer(16 * 10)
for copy = 0, 9 do
    for axis = 0, 3 do
        copies[copy * 16 + axis * 5 + 1] = 1
    end
    copies[copy * 16 + 13] = copy * 0.5
end
graphics3d.setBatch(fence:component('mesh3d'), copies)
```

#### graphics3d.clearBatch(component)

Draws the mesh of a [`Component`](nodes.md#component) of the type `mesh3d` once at its node again. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`.

#### graphics3d.batch(component)

Returns a `FloatBuffer` of the matrices of the copies of a batched [`Component`](nodes.md#component) of the type `mesh3d`, 16 floats by columns for each copy, or nil for a component without a batch. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`.

```lua
local trees = assets.load('models/orchard.glb'):instantiate(tree)
local copies = graphics3d.batch(trees:find('Apple Trees'):component('mesh3d'))
print(#copies / 16)
```

#### graphics3d.setSplats(component, splats)

Draws the [`Splats3D`](#splats3d) `splats` with a [`Component`](nodes.md#component) of the type `mesh3d` in place of its mesh from the next frame, as the property `splats` of an [instance](#meshinstance3d) draws them, and a later `graphics3d.setMesh` ends the cloud. The nodes of a model whose meshes hold gaussian splats draw their clouds this way. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`, and a component with copies raises `A mesh component with copies draws no cloud of splats. Draw each cloud with a component of its own.`.

```lua
local room = assets.load('captures/room.glb')
local wall = tree:add({position = m.vec3(0, 0, -4)})
graphics3d.setSplats(wall:addComponent('mesh3d'), room.splats[1])
```

#### graphics3d.splats(component)

Returns the [`Splats3D`](#splats3d) that a [`Component`](nodes.md#component) of the type `mesh3d` draws, or `nil` for a component that draws a mesh. A component of another type raises `A mesh of a node needs a component of the type "mesh3d".`.

#### graphics3d.bounds(node)

Returns the box in the world, a [`Box3D`](math.md), that holds the meshes and the clouds of splats at a node and below it, such as a model that a camera frames, or `nil` for a node without one. A skinned or morphed mesh, a cloud and a batch of copies count with the sphere that holds them as of the last frame.

```lua
local box = graphics3d.bounds(ship)
print(box.min, box.max)
```

#### graphics3d.setOutline(node, outline)

Draws an [outline](../3d/rendering.md#outlines) around every mesh that the `mesh3d` components of a [3D node](nodes3d.md#node3d) and of the nodes below it show, such as the mark of a model that the person picked. The `outline` is what the property `outline` of a [mesh instance](#meshinstance3d) takes: `true` for the defaults, a table with `color`, `width` and the other keys, or `nil` or `false` to remove it. The components keep the outline when they get another mesh, and a clone of a node keeps it too, while a node that joins later gets none. Clouds of splats draw no outline, and values out of their range raise the errors of `instance.outline`.

```lua
graphics3d.setOutline(ship, {color = '#FFFFC93C', width = 3})
graphics3d.setOutline(ship, nil)
```

#### graphics3d.outline(node)

Returns the outline of the mesh that draws one nearest to the node, at the node or below it, as the table of [`graphics3d.setOutline`](#graphics3dsetoutlinenode-outline) with every key, or `nil` when none draws one.

#### Mesh component properties

The properties of the `mesh3d` component, which `node:addComponent('mesh3d', options)` takes and `component:set` changes, with the meanings of the options of [`world:add`](#worldaddoptions).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `tint` | Color | white | The color that multiplies the materials, which tweens animate. |
| `customData` | `Vec4` | zero | The four numbers of the app that the shaders of the instance read, which tweens animate. |
| `lightMapPlace` | `Vec4` | `Vec4(0, 0, 1, 1)` | The part of the light map of its material that holds its light, as the property of a [MeshInstance3D](#meshinstance3d) explains. |
| `layers` | integer | every layer | The layers of the instance, which cameras pick by. |
| `castsShadows` | boolean | `true` | Whether the instance casts shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on the instance. |
| `shadowOnly` | boolean | `false` | Whether the instance draws in no view and only casts its shadows. |
| `visible` | boolean | `true` | Whether the instance shows while its node is visible. |
| `lodBias` | number | `1` | How early the instance takes its finer levels of detail. A value that is not a finite number above 0 raises `The bias of the levels of detail of a mesh instance must be a finite number above 0.` |
| `lodGroupLevel` | integer | `0` | The level of the nearest [`lodGroup3d` component](#the-group-of-levels-component) at its node or above it that shows the instance, which means nothing without one. |
| `dualQuaternions` | boolean | `false` | Whether the skin of the mesh bends the instance by dual quaternions. |

### The group of levels component

The `lodGroup3d` component of a [3D node](nodes.md#component) is a [group of levels of detail](#lodgroup3d) in the render world of the [world](nodes.md#world) of its tree, as [groups of levels](../3d/performance.md#groups-of-levels) explains. The meshes at its node and below it are its members, each at the `lodGroupLevel` of its [`mesh3d` component](#mesh-component-properties). A component below the node of another one makes its group a member of that one, at its own `lodGroupLevel`. A node that moves below another group changes its group with it, and a clone of the node has a group of its own.

```lua
local tree = nodes3d.tree(scene.world(self))
local block = tree:add({name = 'block'})
block:addComponent('lodGroup3d', {screenSizes = {0.3}})
for _, house in ipairs(houses) do
    house:reparent(block)
end

local far = block:add({name = 'far block'})
graphics3d.setMesh(far:addComponent('mesh3d', {lodGroupLevel = 1}), blockMesh, {brick})
```

#### Group of levels component properties

The properties of the `lodGroup3d` component, which `node:addComponent('lodGroup3d', options)` takes and `component:set` changes, with the meanings and the errors of the properties of a [`LodGroup3D`](#lodgroup3d).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `screenSizes` | list of numbers | empty | The share of the view under which each level after the first shows, the largest first. A component without any puts a whole subtree, such as a model, at one level of the group above it. |
| `lodBias` | number | `1` | The factor of the share of the view that the group covers. |
| `minLodLevel` | integer | `0` | The finest level that the group shows. |
| `lodGroupLevel` | integer | `0` | The level of the group above it that shows this one, which means nothing without one. |
| `lodLevel` | integer, read-only | `0` | The level that the views drew last, which is never below `minLodLevel`. |

### The clip group component

The `clipGroup3d` component of a [3D node](nodes.md#component) is a [clip group](#clipgroup3d) in the render world of the [world](nodes.md#world) of its tree, as [clip groups](../3d/materials.md#clip-groups) explains. Its planes stand in the space of its node and cut every mesh, sprite, text, line, point, point cloud, panel, particle effect, terrain and tile map that shows at the node and below it. A component below the node of another one is cut by the planes of both. A clone of the node has a group of its own.

```lua
local tree = nodes3d.tree(scene.world(self))
local model = tree:add({name = 'engine', position = m.vec3(0, 1, -4)})
local section = model:addComponent('clipGroup3d', {planes = {m.vec4(-1, 0, 0, 0)}})
section:set('planes', {m.vec4(-1, 0, 0, -0.2)})
```

#### Clip group component properties

The properties of the `clipGroup3d` component, which `node:addComponent('clipGroup3d', options)` takes and `component:set` changes:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `planes` | list of `Vec4` | empty | The planes in the space of the node, at most 8, each with the normal that points at the side that stays in `x`, `y` and `z` and the distance of the plane from the node along that normal in `w`. The normal takes any length above 0. A longer list raises `At most 8 clip planes cut a surface, not <count>.`, and a plane without a direction raises `A plane of a clip group takes four finite numbers, the x, y and z of a normal that is not zero and the distance of the plane along it.` |
| `mode` | string | `'union'` | How the planes cut: `'union'` cuts a point behind any of them, `'intersection'` only a point behind all of them. |
| `shadows` | boolean | `false` | Whether the planes cut the shadows too. |
| `cap` | string | `''` | The path of the [`.material3d` file](../3d/materials.md#material-files) whose material closes the cuts, as [caps](../3d/materials.md#caps) explain, with the errors of the `clipCap` of a [Material3D](#material3d). An empty path leaves the cuts open, or keeps the material that `graphics3d.setClipCap` gave. |

#### graphics3d.setClipCap(component, material)

Closes the cuts of a [`Component`](nodes.md#component) of the type `clipGroup3d` with the [`Material3D`](#material3d) `material`, such as one that the app made itself, or leaves them open for `nil`. The path in `cap` becomes empty, and saving the node leaves the material out. A component of another type raises `The cap of a clip group needs a component of the type "clipGroup3d".`.

### The sprite component

The `sprite3d` component of a [3D node](nodes.md#component) shows a [`Sprite3D`](#sprite3d) at the world transform of its node in the render world of the [world](nodes.md#world) of its tree, as the [billboards guide](../3d/billboards.md#on-nodes) explains. The sprite leaves the render world while its node is off, and a component without a texture shows nothing. A clone of its node shows the same picture.

```lua
local tree = nodes3d.tree(scene.world(self))
local pine = tree:add({name = 'pine', position = m.vec3(4, 0, -3)})
local sprite = pine:addComponent('sprite3d', {texture = 'trees/pine.png', pivot = m.vec2(0.5, 1), billboard = 'cylindrical'})
sprite:set('color', {r = 0.8, g = 1, b = 0.8, a = 1})
```

#### graphics3d.setTexture(component, texture)

Shows the `Texture` `texture` in a [`Component`](nodes.md#component) of the type `sprite3d` or `points3d`, such as a texture that the app made itself. A texture that loaded from the package saves by its path. A component of another type raises `A texture of a node needs a component of the type "sprite3d" or "points3d".`.

#### Sprite component properties

The properties of the `sprite3d` component, which `node:addComponent('sprite3d', options)` takes and `component:set` changes, with the meanings and the errors of the options of [`world:addSprite`](#worldaddspriteoptions). Tweens animate `size`, `rotation` and `color`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `texture` | string | `''` | The package path of the picture, or `''` for none. |
| `filter` | string or nil | `nil` | The filter of the texture, `'linear'` or `'nearest'`, or `nil` for the filter of the app. The filter `'pixelArt'` of 2D draws like `'linear'` here, without anisotropic filtering. |
| `wrap` | string | `'clamp'` | How the texture goes on past its edges, as in [`assets.texture`](assets.md). |
| `source` | Vec4 | zero | The part of the texture that shows, its `x`, `y`, width and height in pixels, and all of it for a size of 0. |
| `offset` | Vec2 | zero | Where the source sits in the original picture of a trimmed frame, in pixels. |
| `originalSize` | Vec2 | zero | The size of the original picture of a trimmed frame, and that of the source for 0. |
| `size` | Vec2 | zero | The size of the picture in pixels, which stretches it, and its own along a side of 0. |
| `pivot` | Vec2 | `(0.5, 0.5)` | The point of the picture that lies at the node, from the top left to the bottom right. |
| `rotation` | number | `0` | The turn around the pivot in radians, counter-clockwise as the viewer sees it. |
| `flipHorizontal` | boolean | `false` | Whether the picture mirrors from left to right. |
| `flipVertical` | boolean | `false` | Whether the picture mirrors from top to bottom. |
| `color` | Color | white | The color that multiplies the picture. |
| `alphaMode` | string | `'blend'` | How its alpha draws, as that of a material. |
| `alphaCutoff` | number | `0.5` | The least alpha that shows with the alpha mode `'mask'`. |
| `billboard` | string | `'none'` | How it turns toward the camera: `'none'`, `'spherical'` or `'cylindrical'`. |
| `screenSize` | boolean | `false` | Whether a pixel covers a point of the screen at any distance. |
| `pixelsPerMeter` | number | `100` | The pixels in one meter. |
| `depthTest` | boolean | `true` | Whether what stands in front hides it. |
| `lit` | boolean | `false` | Whether the lights of the world reach it. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach its colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of it, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet its rectangle. |
| `renderOrder` | integer | `0` | Its order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see it. |
| `castsShadows` | boolean | `false` | Whether it casts shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on it while it is `lit`. |
| `visible` | boolean | `true` | Whether it shows while its node is on. |

### The text component

The `text3d` component of a [3D node](nodes.md#component) shows a [`Text3D`](#text3d) at the world transform of its node in the render world of the [world](nodes.md#world) of its tree, as the [billboards guide](../3d/billboards.md#on-nodes) explains. The text leaves the render world while its node is off. An app without the plugin `haylen.text` has no such component.

```lua
local label = hero:add({name = 'label', position = m.vec3(0, 1.9, 0)})
local text = label:addComponent('text3d', {text = 'Ada', size = 22, billboard = 'spherical', screenSize = true})
text:set('text', 'Ada, level 2')
```

#### graphics3d.setFont(component, font)

Draws a [`Component`](nodes.md#component) of the type `text3d` in `font`, a `Font` or a `FontFamily` that the app made itself, which saving the node leaves out. A `Font` draws only what it holds, with no letter from the [fonts of the system](../graphics/text.md#fonts-of-the-system), and a family also draws with its fallbacks. A component of another type raises `A font of a node needs a component of the type "text3d".`.

#### Text component properties

The properties of the `text3d` component, which `node:addComponent('text3d', options)` takes and `component:set` changes, with the meanings and the errors of the [text style](graphics2d.md#text-style) and of the options of [`world:addText`](#worldaddtextoptions). Tweens animate `size` and the colors, widths and offsets of the paint.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `font` | string | `''` | The package path of the font, which draws what it lacks with the fonts of the system, or `''` for the family `default`. |
| `text` | string | `''` | The text. |
| `size` | number | `32` | The size of the font in pixels. |
| `color` | Color | white | The color of the text. |
| `outlineWidth` | number | `0` | The width of the outline in pixels. |
| `outlineColor` | Color | black | The color of the outline. |
| `shadowOffset` | Vec2 | zero | How far the shadow falls, in pixels to the right and down. |
| `shadowColor` | Color | transparent | The color of the shadow. |
| `shadowBlur` | number | `0` | How soft the shadow is, in pixels. |
| `align` | string | `'start'` | The alignment of the lines. |
| `maxWidth` | number | `0` | The width in pixels that the lines wrap at, or 0 for none. |
| `maxHeight` | number | `0` | The height in pixels that the text shrinks into, or 0 for none. |
| `minScale` | number | `1` | The least share of its size that the text shrinks to. |
| `wrap` | boolean | `true` | Whether the lines wrap at `maxWidth`. |
| `lineSpacing` | number | `1.2` | The distance between lines as a multiple of their height. |
| `lineHeight` | string | `'natural'` | How tall the lines are, `'natural'` or `'uniform'`. |
| `anchor` | Vec2 | `(0.5, 0.5)` | The point of the block of the text that lies at the node, from the top left to the bottom right. |
| `billboard` | string | `'none'` | How it turns toward the camera: `'none'`, `'spherical'` or `'cylindrical'`. |
| `screenSize` | boolean | `false` | Whether a pixel covers a point of the screen at any distance. |
| `pixelsPerMeter` | number | `100` | The pixels in one meter. |
| `depthTest` | boolean | `true` | Whether what stands in front hides it. |
| `lit` | boolean | `false` | Whether the lights of the world reach it. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach its colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of it, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet its block, or its letters along a `path`. |
| `renderOrder` | integer | `0` | Its order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see it. |
| `castsShadows` | boolean | `false` | Whether it casts shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on it while it is `lit`. |
| `visible` | boolean | `true` | Whether it shows while its node is on. |
| `followsTextScale` | boolean | `true` | Whether a text with `screenSize` grows with the text size of the system. |
| `followsContrast` | boolean | `true` | Whether its letters take an outline of black or white that stands out from their color while the system asks for more contrast. |

### The line component

The `lines3d` component of a [3D node](nodes.md#component) shows [`Lines3D`](#lines3d) at the world transform of its node in the render world of the [world](nodes.md#world) of its tree, as the [lines and points guide](../3d/lines-and-points.md#on-nodes) explains. The lines leave the render world while their node is off, and a component without points shows nothing.

```lua
local tree = nodes3d.tree(scene.world(self))
local field = tree:add({name = 'field'})
local border = field:addComponent('lines3d', {points = {m.vec3(-5, 0, -5), m.vec3(5, 0, -5), m.vec3(5, 0, 5), m.vec3(-5, 0, 5)}, closed = true, width = 3})
border:set('color', {r = 1, g = 0.9, b = 0.4, a = 1})
```

#### graphics3d.setLineData(component, data)

Gives a [`Component`](nodes.md#component) of the type `lines3d` the points of the table `data`, which takes the options of [`lines:setData`](#linessetdatadata) and raises its errors. A component of another type raises `The lines of a node need a component of the type "lines3d".`.

#### Line component properties

The properties of the `lines3d` component, which `node:addComponent('lines3d', options)` takes and `component:set` changes, with the meanings and the errors of the options of [`world:addLines`](#worldaddlinesoptions). Tweens animate `width`, `dashOffset` and `color`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | list of `Vec3` | none | The points in meters of the node. |
| `colors` | list of `Color` | none | One color for each point, which `color` multiplies and which blends along each segment. |
| `widths` | list of numbers | none | One width for each point, which takes the place of `width` and blends along each segment. |
| `starts` | list of integers | none | The places of the first points of the lines, counted from 1, for points that hold several lines. |
| `closed` | boolean | `false` | Whether the last point of each line joins its first. |
| `segments` | boolean | `false` | Whether each pair of points is a line of its own. |
| `width` | number | `2` | The width in points of the screen, or in meters without `screenSize`. |
| `join` | string | `'round'` | How two segments join: `'miter'`, `'round'` or `'bevel'`. |
| `cap` | string | `'butt'` | How a line ends: `'butt'`, `'round'` or `'square'`. |
| `miterLimit` | number | `4` | How far a corner of `'miter'` reaches at most, in halves of the width, before it is cut off. |
| `dashes` | list of numbers | none | The lengths of the dashes and the gaps in turn, in the unit of the width, up to 8 of them, or 3 for an odd count, which repeats twice. |
| `dashOffset` | number | `0` | How far into the dashes each line starts. |
| `color` | Color | white | The color that multiplies the colors of the points. |
| `screenSize` | boolean | `true` | Whether the width and the dashes are in points of the screen, the same at any distance, and in meters otherwise. |
| `depthTest` | boolean | `true` | Whether what stands in front hides them. |
| `lit` | boolean | `false` | Whether the lights of the world shade each line as a tube. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach their colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of them, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet them. |
| `renderOrder` | integer | `0` | Their order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see them. |
| `castsShadows` | boolean | `false` | Whether they cast shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on them while they are `lit`. |
| `visible` | boolean | `true` | Whether they show while their node is on. |

### The point component

The `points3d` component of a [3D node](nodes.md#component) shows [`Points3D`](#points3d) at the world transform of its node in the render world of the [world](nodes.md#world) of its tree, as the [lines and points guide](../3d/lines-and-points.md#on-nodes) explains. The points leave the render world while their node is off, and a component without points shows nothing.

```lua
local marks = tree:add({name = 'marks'}):addComponent('points3d', {points = {m.vec3(0, 1, 0), m.vec3(1, 2, 0)}, size = 12})
marks:set('shape', 'square')
```

#### graphics3d.setPointData(component, data)

Gives a [`Component`](nodes.md#component) of the type `points3d` the points of the table `data`, which takes the options of [`points:setData`](#pointssetdatadata) and raises its errors. A component of another type raises `The points of a node need a component of the type "points3d".`.

#### Point component properties

The properties of the `points3d` component, which `node:addComponent('points3d', options)` takes and `component:set` changes, with the meanings and the errors of the options of [`world:addPoints`](#worldaddpointsoptions). Tweens animate `size`, `rotation` and `color`. The function [`graphics3d.setTexture`](#graphics3dsettexturecomponent-texture) gives it a texture that the app made itself.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | list of `Vec3` | none | The places of the points in meters of the node. |
| `colors` | list of `Color` | none | One color for each point, which `color` multiplies. |
| `sizes` | list of numbers | none | One size for each point, which takes the place of `size`. |
| `rotations` | list of numbers | none | One turn for each point in radians, which joins `rotation`. |
| `size` | number | `4` | The whole width of a point in points of the screen, or in meters without `screenSize`. |
| `shape` | string | `'circle'` | The shape of the points, `'circle'` or `'square'`. |
| `texture` | string | `''` | The package path of the picture that covers the square around each point, or `''` for none. |
| `filter` | string or nil | `nil` | The filter of the texture, `'linear'` or `'nearest'`, or `nil` for the filter of the app. The filter `'pixelArt'` of 2D draws like `'linear'` here, without anisotropic filtering. |
| `wrap` | string | `'clamp'` | How the texture goes on past its edges, as in [`assets.texture`](assets.md). |
| `rotation` | number | `0` | The turn of every point in radians, counter-clockwise as the viewer sees it. |
| `color` | Color | white | The color that multiplies the texture and the colors of the points. |
| `screenSize` | boolean | `true` | Whether the sizes are in points of the screen, the same at any distance, and in meters otherwise. |
| `depthTest` | boolean | `true` | Whether what stands in front hides them. |
| `lit` | boolean | `false` | Whether the lights of the world shade a round point as a ball. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach their colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of them, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet them. |
| `renderOrder` | integer | `0` | Their order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see them. |
| `castsShadows` | boolean | `false` | Whether they cast shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on them while they are `lit`. |
| `visible` | boolean | `true` | Whether they show while their node is on. |

### The volume component

The `volume3d` component of a [3D node](nodes.md#component) shows a [`Volume3D`](#volume3d) at the world transform of its node in the render world of the [world](nodes.md#world) of its tree, as the [volumes guide](../3d/volumes.md#on-nodes) explains. The volume leaves the render world while its node is off, and a component without values shows nothing.

```lua
local engine = tree:add({name = 'engine'}):addComponent('volume3d', {volume = 'scans/engine.ktx2', density = 40})
engine:set('cropMax', m.vec3(0.5, 1, 1))
```

#### graphics3d.setVolumeData(component, data)

Shows the [`VolumeData3D`](#volumedata3d) `data` in a [`Component`](nodes.md#component) of the type `volume3d` in place of the values of its path, so a save of the node leaves the data out. A component of another type raises `The volume of a node needs a component of the type "volume3d".`.

```lua
graphics3d.setVolumeData(tree:add({name = 'heat'}):addComponent('volume3d', {lit = false}), data)
```

#### Volume component properties

The properties of the `volume3d` component, which `node:addComponent('volume3d', options)` takes and `component:set` changes, with the meanings and the errors of [`Volume3D`](#volume3d). Tweens animate `windowStart`, `windowEnd`, `density`, `color`, `emission`, `noiseAmount`, `noiseFrequency`, `noiseGain`, `cropMin` and `cropMax`. Lists of `transferValues` and `transferColors` that differ in length raise `The transfer function of a "volume3d" component needs one color in "transferColors" for each value in "transferValues".`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `volume` | string | `''` | The package path of the KTX2 file of the values, or `''` for none. |
| `size` | `Vec3` or `nil` | `nil` | The sides of the box in meters of the node. |
| `transferValues` | list of numbers | `{0, 1}` | The values of the points of `transfer`. |
| `transferColors` | list of `Color` | from clear to white | The colors of the points of `transfer`, one for each value. |
| `windowStart` | number | `0` | The first value of `window`. |
| `windowEnd` | number | `1` | The second value of `window`. |
| `density` | number | `10` | How much light a value with an alpha of 1 takes in each meter of the world. |
| `color` | Color | white | The color that multiplies the light of the volume, whose alpha multiplies the `density`. |
| `emission` | number | `0` | The light that each value adds in its own color. |
| `noiseAmount` | number | `0` | The `amount` of the noise. |
| `noiseFrequency` | number | `2` | The `frequency` of the noise. |
| `noiseSpeed` | `Vec3` | `{0, 0, 0}` | The `speed` of the noise. |
| `noiseOctaves` | integer | `3` | The `octaves` of the noise. |
| `noiseGain` | number | `0.5` | The `gain` of the noise. |
| `noiseSeed` | integer | `0` | The `seed` of the noise. |
| `cropMin` | `Vec3` | `{0, 0, 0}` | The lower corner of `crop`. |
| `cropMax` | `Vec3` | `{1, 1, 1}` | The upper corner of `crop`. |
| `stepSize` | number | `1` | The size of a step of a ray in cells of the data. |
| `maxSteps` | integer | `512` | The most steps of a ray, from 1 to 1024. A box that needs more takes longer steps. |
| `lit` | boolean | `true` | Whether the lights of the world shine on it. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach its colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of it, with no effect while `toneMapped` is `false`. |
| `renderOrder` | integer | `0` | Its order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see it. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on it while it is `lit`. |
| `visible` | boolean | `true` | Whether it shows while its node is on. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet it. |

### The point cloud component

The `pointCloud3d` component of a [3D node](nodes.md#component) shows a [`PointCloud3D`](#pointcloud3d) at the world transform of its node in the render world of the [world](nodes.md#world) of its tree, as the [guide of large point clouds](../3d/point-clouds.md) explains. A model places one at every node whose mesh holds a cloud with an octree. The cloud leaves the render world while its node is off, and a component without data shows nothing.

```lua
local scan = tree:add({name = 'scan'}):addComponent('pointCloud3d', {pixelSpacing = 1.5})
graphics3d.setPointCloudData(scan, assets.load('scans/street.glb', nil, {stream = true}).pointClouds[1])
```

#### graphics3d.setPointCloudData(component, data)

Shows the points of the [`PointCloudData3D`](#pointclouddata3d) `data` in a [`Component`](nodes.md#component) of the type `pointCloud3d`. A saved scene leaves them out, so the app gives them again. A component of another type raises `The point cloud of a node needs a component of the type "pointCloud3d".`.

#### Point cloud component properties

The properties of the `pointCloud3d` component, which `node:addComponent('pointCloud3d', options)` takes and `component:set` changes, are `pixelSpacing`, `size`, `shape`, `color`, `screenSize`, `depthTest`, `lit`, `toneMapped`, `fog`, `pickable`, `renderOrder`, `layers`, `castsShadows`, `receivesShadows` and `visible`, with the defaults, the meanings and the errors of the properties of [`PointCloud3D`](#pointcloud3d). The `size` alone differs: it is `0` by default, which makes each point as wide as the gap to its neighbors. Tweens animate `pixelSpacing`, `size` and `color`.

### The panel component

The `guiPanel3d` component of a [3D node](nodes.md#component) shows a [`GuiPanel3D`](#guipanel3d) at the world transform of its node in the render world of the [world](nodes.md#world) of its tree, as the [guide of GUIs in the world](../3d/world-guis.md#on-nodes) explains. The panel leaves the render world while its node is off. An app without the plugin `haylen.ui` has no such component.

```lua
local component = machine:addComponent('guiPanel3d', {size = m.vec2(0.6, 0.4)})
ui.mount(ui.button{text = 'Brew'}, {surface = graphics3d.guiPanel(component).surface})
```

#### graphics3d.guiPanel(component)

Returns the [`GuiPanel3D`](#guipanel3d) of a [`Component`](nodes.md#component) of the type `guiPanel3d`, whose `surface` takes its GUIs. The component keeps the panel, so change it through the properties of the component. A component of another type raises `The component is no "guiPanel3d" component.`.

#### Panel component properties

The properties of the `guiPanel3d` component are the options of [`GuiPanel3D`](#guipanel3d) without `transform`, which is that of the node, with the same defaults, meanings and errors: `size`, `unitsPerMeter`, `curveRadius`, `resolution`, `maxSide`, `clearColor`, `color`, `interactive`, `focusOnPress`, `decorative`, `depthTest`, `lit`, `toneMapped`, `fog`, `renderOrder`, `layers`, `castsShadows`, `receivesShadows` and `visible`. Tweens animate `color`.

### The pointer component

The `pointer3d` component of a [3D node](nodes.md#component) hears the pointers over what its node and the nodes below it show, up to those with a `pointer3d` of their own, as the [guide of pointers over nodes](../3d/pointer.md) explains. The function [`graphics3d.pointer`](#graphics3dpointercomponent) returns the [`Pointer3D`](#pointer3d) that tells its events.

```lua
local component = drawer:addComponent('pointer3d', {drag = 'axis', direction = m.vec3(0, 0, 1), space = 'local'})
graphics3d.pointer(component):on('dragEnd', function(event) print(event.travel) end, {owner = self})
```

#### Pointer component properties

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `interactive` | boolean | `true` | Whether it hears pointers. While it is `false`, the nearest `pointer3d` above it hears them. |
| `capture` | boolean | `false` | Whether it keeps the pointer from the camera controls and the gameplay, which a component that drags or pinches does by itself. |
| `drag` | string | `'none'` | How a drag moves the node: `'none'`, `'view'`, on the plane that faces the ray of the press, `'axis'`, along `direction`, or `'plane'`, on the plane whose normal is `direction`. The left button of the mouse, a finger and a pen drag. |
| `direction` | `Vec3` | `(0, 1, 0)` | The axis of a drag or the normal of its plane, of any length above 0. |
| `space` | string | `'world'` | Whether `direction` is one of the `'world'` or of the node as the drag starts, `'local'`. |
| `snap` | number | `0` | The steps of a drag in meters, or 0 for none. |
| `moves` | boolean | `true` | Whether a drag moves the node, or only tells how far it travelled. |
| `pinch` | boolean | `false` | Whether two fingers pinch it. |
| `feedsBehavior` | boolean | `true` | Whether its clicks and hovers reach the [behavior graph](#behavior3d) of the copy of a model that holds the node. |

A `direction` without a length raises `The direction of a "pointer3d" component must be a finite vector with a length.`, and a `snap` below 0 raises `The "snap" of a "pointer3d" component must be a finite number of meters of 0 or more.`.

### The visibility component

The `visibility3d` component of a [3D node](nodes.md#component) tells when a box around its node comes on the screen and leaves it, as the [guide](../3d/paths.md#knowing-what-the-screen-shows) explains. The function [`graphics3d.visibility`](#graphics3dvisibilitycomponent) returns the [`Visibility3D`](#visibility3d) that tells its events.

```lua
local component = guard:addComponent('visibility3d', {center = m.vec3(0, 1, 0), size = m.vec3(1, 2, 1)})
graphics3d.visibility(component):on('exit', function() self:rest() end, {owner = self})
```

#### Visibility component properties

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `center` | `Vec3` | `(0, 0, 0)` | The middle of the box in meters in the space of the node. |
| `size` | `Vec3` | `(1, 1, 1)` | The size of the box in meters along each axis of the node. |
| `renderTargets` | boolean | `false` | Whether the views into render targets count beside those on the screen. The faces that a reflection probe captures never count, since nobody sees them. |
| `onScreen` | boolean | `false` | Whether the last frame that drew saw the box. Read-only. |

A box that is not finite or that has a size below 0 raises `The box of a "visibility3d" component takes a finite "center" and a finite "size" of at least 0.`.

### The environment component

The `environment3d` component of a [3D node](nodes.md#component) gives the render world of the [world](nodes.md#world) of its tree the [`Environment3D`](lighting3d.md#environment3d) that `setEnvironment` gave it, while its node is on, as the [environment guide](../3d/environment.md#environments-on-nodes) explains. The first component of a tree whose node is on and that holds an environment wins, and the rotation of its node becomes the `environmentRotation` of the world, so the sky turns with its node without a bake, besides the sky of an atmosphere, which follows the sun of the world and turns its stars alone. Once no component is on, the world has no environment again. The component has no properties of its own, and a clone of its node holds the same environment.

```lua
local sky = lighting3d.newEnvironment({sky = 'atmosphere'})
local tree = nodes3d.tree(scene.world(self))
local holder = tree:add({name = 'sky'})
graphics3d.setEnvironment(holder:addComponent('environment3d'), sky)
```

#### graphics3d.setEnvironment(component, environment)

Gives a [`Component`](nodes.md#component) of the type `environment3d` the [`Environment3D`](lighting3d.md#environment3d) `environment`, or none for `nil`, which reaches its world in the next frame. A component of another type raises `An environment of a node needs a component of the type "environment3d".`.

#### graphics3d.environment(component)

Returns the [`Environment3D`](lighting3d.md#environment3d) of a [`Component`](nodes.md#component) of the type `environment3d`, or `nil` when it has none. A component of another type raises `An environment of a node needs a component of the type "environment3d".`.

### The time of day component

The `timeOfDay3d` component of a [3D node](nodes.md#component) turns the sun, the moon and the stars of the [world](nodes.md#world) of its tree, as [the time of day](../3d/environment.md#the-time-of-day) explains. In every frame, after the scenes update, it turns the node of every `light3d` of the tree that is directional and whose `skyBody` is `'sun'` or `'moon'`, and its own node with the stars, so an `environment3d` of the same node turns its stars. One component serves a world.

```lua
local sky = tree:add({name = 'sky'})
local clock = sky:addComponent('timeOfDay3d', {hour = 6, latitude = math.rad(40), dayLength = 600})
clock:set('hour', 20)
```

Its properties are options of `node:addComponent('timeOfDay3d', options)`, which `component:set` changes and a tween animates. The errors are those of [`TimeOfDay3D`](lighting3d.md#timeofday3d).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `hour` | number | `12` | The hour by the sun, which a running day moves on and keeps from 0 to 24. |
| `day` | number | `80` | The day of the year from 1, one more after each midnight. |
| `latitude` | number | `0.7` | The place between the poles in radians. |
| `north` | number | `0` | The turn of the north from negative z toward positive x in radians. |
| `moonAge` | number | `14` | The days since the new moon as the day starts, one more after each midnight. |
| `dayLength` | number | `0` | The seconds that a whole day lasts, or 0 for a time that stands still. A number below 0 raises `The length of the day of a time of day takes a number of seconds from 0, which stands still.` |

A component whose tree holds no sun and no moon warns once in the log and names the `skyBody` that the lights need. A component whose node is off rests, and its hour stands still.

### The light component

The `light3d` component of a [3D node](nodes.md#component) shines a light in the render world of the [world](nodes.md#world) of its tree at the world position of its node, along the negative z axis of its node, with the width of a rectangle or disk light along its x axis, so a lamp on a moving node goes where its node goes, as the [lighting guide](../3d/lighting.md#lights-of-nodes) explains. The light joins the world in the next frame, goes dark while its node is off and leaves with its component. A model gives every light of `KHR_lights_punctual` and of `EXT_lights_ies` of its file such a component, and a clone of its node shines with the whole light of its source.

```lua
local tree = nodes3d.tree(scene.world(self))
local lamp = tree:add({name = 'lamp', position = m.vec3(0, 2.5, 0)})
local light = lamp:addComponent('light3d', {type = 'point', intensity = 40, range = 8})
light:set('color', {r = 1, g = 0.8, b = 0.6, a = 1})
```

#### Light component properties

The properties of the `light3d` component, which `node:addComponent('light3d', options)` takes and `component:set` changes, with the meanings and the errors of the options of [`world:addLight`](#worldaddlightoptions). The node gives the `position`, the `direction` and the `widthAxis` of the light.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'directional'` | `'directional'`, `'point'`, `'spot'`, `'ambient'`, `'hemisphere'`, `'rectangle'` or `'disk'`. |
| `color` | Color | white | The color of the light in sRGB, which tweens animate. |
| `groundColor` | Color | black | The color of the side of a hemisphere light that faces away from the sky. |
| `temperature` | number | `6500` | The kelvin of the glow that tints the color, which tweens animate. |
| `intensity` | number | `1` | The lux, candela, nits or lumens of the light, which tweens animate. |
| `intensityUnit` | string | `'standard'` | `'standard'` or `'lumens'`. |
| `specular` | number | `1` | The factor of the highlights that the light gives, which tweens animate. |
| `fogIntensity` | number | `1` | The factor of the light that a volumetric fog scatters of the light, which tweens animate. |
| `layers` | integer | every layer | The layers of the instances that the light lights. |
| `range` | number | `10` | The meters at which a point, spot, rectangle or disk light reaches 0. |
| `maxDistance` | number | `math.huge` | The meters from the camera past which the light shines no more. |
| `fadeDistance` | number | `1` | The meters before that distance over which the light fades. |
| `innerConeAngle` | number | `0` | The angle in radians where the cone of a spot light starts to fade. |
| `outerConeAngle` | number | `math.pi / 4` | The angle in radians where the cone of a spot light ends. |
| `size` | Vec2 | `(1, 1)` | The width and height of a rectangle or disk light in meters. |
| `castsShadows` | boolean | `false` | Whether the light casts the shadows of the instances that cast shadows. |
| `shadowMethod` | string | `'map'` | `'map'`, `'volume'` or `'planar'`. |
| `shadowMapSize` | integer or `nil` | `nil` | The texels on a side of the shadow maps, 256, 512, 1024 or 2048, or `nil` for those of the [quality](#graphics3dquality). |
| `shadowCascades` | integer or `nil` | `nil` | The cascades of the shadows of a directional light, or `nil` for those of the [quality](#graphics3dquality). |
| `shadowDistance` | number or `nil` | `nil` | The meters of the view that the shadows of a directional light cover, or `nil` for those of the quality. |
| `shadowCascadeSplit` | number | `0.75` | How much longer the far cascades are than the near ones, from 0 to 1. |
| `shadowCascadeBlend` | number | `0.1` | The last share of each cascade that blends into the next one. |
| `shadowDistanceFade` | number | `0.1` | The last share of the shadow distance over which the shadows fade out. |
| `shadowBias` | number | `1` | The bias toward the light, in texels of the shadow map. |
| `shadowNormalBias` | number | `1` | The bias along the normal of a surface. |
| `shadowFilter` | string or `nil` | `nil` | The filter that softens the edges of the shadows, or `nil` for the one of the quality. |
| `sourceRadius` | number | `0.05` | The meters of the sphere of a point or spot light that soften its shadows. |
| `sourceAngle` | number | `0.0093` | The radians of the sky that a directional light covers. |
| `skyBody` | string | `'auto'` | What a directional light is in the sky: `'auto'`, `'sun'`, `'moon'` or `'none'`. |
| `shadowBlur` | number | `2` | The texels that the variance filters blur. |
| `shadowLeakReduction` | number | `1` | How strongly the variance filters cut the light that leaks through shadows, from 0 to 3. |
| `shadowIntensity` | number | `1` | How much light the shadows hold back, from 0 to 1. |
| `shadowMask` | string | `'none'` | The channel of the shadow mask of the materials that holds the baked shadows of the light: `'none'`, `'red'`, `'green'`, `'blue'` or `'alpha'`. |
| `contactShadows` | boolean | `false` | Whether the light takes the contact shadows of a view. |
| `lensFlare` | boolean | `false` | Whether the light shows the lens flare of a view. |
| `lightShafts` | boolean | `false` | Whether the light casts the light shafts of a view. |
| `profile` | string | `''` | The package path of the IES file of the [profile](lighting3d.md#lightprofile3d) that a point light shines by, which loads as a `lightProfile3d` asset, or `''` for a light without a profile. |
| `cookie` | string | `''` | The package path of the texture that a directional, point or spot light shines through, as the [lighting guide](../3d/lighting.md#light-cookies) explains, or `''` for a light without one. |
| `visible` | boolean | `true` | Whether the light shines while its node is on. |

### The decal component

The `decal3d` component of a [3D node](nodes.md#component) shows a [decal](#decalinstance3d) in the render world of the [world](nodes.md#world) of its tree at the world position and rotation of its node, with its `size` times the world scale of the node, so a logo on a moving door goes where its node goes, as the [decals guide](../3d/decals.md#decals-of-nodes) explains. The decal joins the world in the next frame, hides while its node is off or scaled to nothing and leaves with its component. A clone of its node shows the whole decal of its source.

```lua
local tree = nodes3d.tree(scene.world(self))
local floor = tree:add({name = 'stain', position = m.vec3(0, 0, 2), rotation = m.fromAxisAngle(m.right(), -math.pi / 2)})
local decal = floor:addComponent('decal3d', {size = m.vec3(1, 1, 0.3), baseColorTexture = 'decals/stain.png'})
decal:set('color', {r = 1, g = 1, b = 1, a = 0.5})
```

#### graphics3d.setDecal(component, options)

Gives a [`Component`](nodes.md#component) of the type `decal3d` the decal of the table `options`, which takes the options of [`world:addDecal`](#worldadddecaloptions) with their checks and their defaults, such as textures that the app made itself. The node gives the `position` and the `rotation` in place of those of the table. A texture that loaded from the package saves by its path. A component of another type raises `A decal of a node needs a component of the type "decal3d".`.

#### Decal component properties

The properties of the `decal3d` component, which `node:addComponent('decal3d', options)` takes and `component:set` changes, with the meanings and the errors of the options of [`world:addDecal`](#worldadddecaloptions).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | Vec3 | `(1, 1, 1)` | The width, height and depth of the box in meters before the scale of the node, which tweens animate. |
| `color` | Color | white | The color with the share by which the decal covers, which tweens animate. |
| `baseColorTexture` | string | `''` | The package path of the image of the colors, or `''` for none. |
| `coversColor` | boolean | `true` | Whether the decal covers the base color of the surface. |
| `normalTexture` | string | `''` | The package path of the normal texture. |
| `normalScale` | number | `1` | How far the normals tilt, which tweens animate. |
| `ormTexture` | string | `''` | The package path of the image of the occlusion, the roughness and the metallic share. |
| `metallic` | number or `nil` | `nil` | The metallic share, or `nil` to keep the one of the surface. |
| `roughness` | number or `nil` | `nil` | The roughness, or `nil` to keep the one of the surface. |
| `emissiveColor` | Color | black | The color of the light that the decal gives off, which tweens animate. |
| `emissiveStrength` | number | `1` | The factor of the emission, which tweens animate. |
| `emissiveTexture` | string | `''` | The package path of the image of the emission. |
| `region` | Vec4 | `(0, 0, 1, 1)` | The part of the images that the decal shows: the left, the top, the width and the height in shares of their size. |
| `maxAngle` | number | `1.396` | The largest angle in radians between a surface and the decal. |
| `fadeAngle` | number | `0.349` | The radians before that angle over which the decal fades. |
| `maxDistance` | number | `math.huge` | The largest distance from the camera in meters. |
| `fadeDistance` | number | `1` | The meters before that distance over which the decal fades. |
| `layers` | integer | all | The layers of the instances that take the decal. |
| `order` | integer | `0` | Which decal lies on top where decals cross. |
| `visible` | boolean | `true` | Whether the decal shows while its node is on. |

### The reflection probe component

The `reflectionProbe3d` component of a [3D node](nodes.md#component) keeps a [reflection probe](#reflectionprobeinstance3d) in the render world of the [world](nodes.md#world) of its tree at the world position and rotation of its node, with its `size` and its `captureOffset` times the world scale of the node, as the [reflection probes guide](../3d/reflection-probes.md#probes-of-nodes) explains. The probe joins the world in the next frame, hides while its node is off or scaled to nothing and leaves with its component. A clone of its node shows the whole probe of its source.

```lua
local tree = nodes3d.tree(scene.world(self))
local room = tree:add({name = 'kitchen', position = m.vec3(0, 1.5, 0)})
local probe = room:addComponent('reflectionProbe3d', {size = m.vec3(6, 3, 4), resolution = 256})
probe:set('intensity', 0.8)
```

#### graphics3d.setReflectionProbe(component, options)

Gives a [`Component`](nodes.md#component) of the type `reflectionProbe3d` the probe of the table `options`, which takes the options of [`world:addReflectionProbe`](#worldaddreflectionprobeoptions) with their checks and their defaults, such as an `environment`, which no property of the component holds and no save of the node keeps. The node gives the `position` and the `rotation` in place of those of the table. A component of another type raises `A reflection probe of a node needs a component of the type "reflectionProbe3d".`.

#### graphics3d.refreshReflectionProbe(component)

Captures the world again for the probe of a [`Component`](nodes.md#component) of the type `reflectionProbe3d`, as [`probe:refresh`](#proberefresh) does, with the errors of `graphics3d.setReflectionProbe` for the component.

#### Reflection probe component properties

The properties of the `reflectionProbe3d` component, which `node:addComponent('reflectionProbe3d', options)` takes and `component:set` changes, with the meanings and the errors of the properties of a [`ReflectionProbeInstance3D`](#reflectionprobeinstance3d).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | Vec3 | `(10, 10, 10)` | The size of the box in meters before the scale of the node, which tweens animate. |
| `captureOffset` | Vec3 | `(0, 0, 0)` | Where the capture stands from the node, along its axes and before its scale. |
| `blendDistance` | number | `0.5` | The meters outside the faces of the box over which the share of the probe shrinks to nothing, which tweens animate. |
| `boxProjection` | boolean | `true` | Whether the reflections meet the walls of the box. |
| `intensity` | number | `1` | The scale of the light of the probe, which tweens animate. |
| `priority` | integer | `0` | Which probe gives its share first where the light of two meets. |
| `resolution` | integer | `128` | The side in pixels of the faces of the capture. |
| `update` | string | `'sky'` | `'sky'`, `'once'`, `'interval'` or `'move'`. |
| `updateInterval` | number | `0` | The seconds between the captures of `'interval'`. |
| `facesPerFrame` | integer or `nil` | `nil` | The faces of a capture that one frame draws, or `nil` for those of the [quality](#graphics3dquality). Until the app shows its first complete frame, a frame draws all six. |
| `layers` | integer | every layer | The layers of the instances that take the light of the probe. |
| `captureLayers` | integer | every layer | The layers of the instances that its captures draw. |
| `nearPlane` | number | `0.1` | The nearest distance in meters that a capture draws. |
| `farPlane` | number | `100` | The farthest distance in meters that a capture draws. |
| `clearColor` | Color | black | The color behind the surfaces of a capture in a world without an environment. |
| `turnsEnvironment` | boolean | `false` | Whether the environment that the probe shows instead of a capture turns with the box. |
| `visible` | boolean | `true` | Whether the probe gives its light while its node is on. |

### The light probe grid component

The `lightProbeGrid3d` component of a [3D node](nodes.md#component) keeps a [grid of light probes](#lightprobegridinstance3d) in the render world of the [world](nodes.md#world) of its tree at the world position and rotation of its node, with its `size` times the world scale of the node, as the [light probes guide](../3d/light-probes.md#grids-of-nodes) explains. The grid joins the world in the next frame, hides while its node is off or scaled to nothing and leaves with its component. A clone of its node shows the whole grid of its source.

```lua
local tree = nodes3d.tree(scene.world(self))
local room = tree:add({name = 'hall', position = m.vec3(0, 1.5, 0)})
local grid = room:addComponent('lightProbeGrid3d', {size = m.vec3(9.6, 2.8, 5.6), counts = m.vec3(7, 3, 5)})
grid:set('intensity', 1.2)
```

#### graphics3d.setLightProbeGrid(component, options)

Gives a [`Component`](nodes.md#component) of the type `lightProbeGrid3d` the grid of the table `options`, which takes the options of [`world:addLightProbeGrid`](#worldaddlightprobegridoptions) with their checks and their defaults, such as `probes`, which no property of the component holds and no save of the node keeps. The node gives the `position` and the `rotation` in place of those of the table. A component of another type raises `A grid of light probes of a node needs a component of the type "lightProbeGrid3d".`.

#### graphics3d.refreshLightProbeGrid(component)

Captures the world again for the grid of a [`Component`](nodes.md#component) of the type `lightProbeGrid3d`, as [`grid:refresh`](#gridrefresh) does, with the errors of `graphics3d.setLightProbeGrid` for the component.

#### Light probe grid component properties

The properties of the `lightProbeGrid3d` component, which `node:addComponent('lightProbeGrid3d', options)` takes and `component:set` changes, with the meanings and the errors of the properties of a [`LightProbeGridInstance3D`](#lightprobegridinstance3d).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | Vec3 | `(10, 4, 10)` | The size of the box in meters before the scale of the node, which tweens animate. |
| `counts` | Vec3 | `(6, 3, 6)` | The probes along the x, y and z axis of the box. |
| `blendDistance` | number | `1` | The meters outside the faces of the box over which the share of the grid shrinks to nothing, which tweens animate. |
| `normalBias` | number | `0.2` | How far from a surface along its normal it reads the light, in meters. |
| `intensity` | number | `1` | The scale of the light of the grid, which tweens animate. |
| `priority` | integer | `0` | Which grid gives its share first where the light of two meets. |
| `resolution` | integer | `32` | The side in pixels of the faces of the capture of a probe. |
| `update` | string | `'once'` | `'once'`, `'interval'`, `'move'` or `'live'`. |
| `updateInterval` | number | `0` | The seconds between the captures of `'interval'`. |
| `probesPerFrame` | integer | `1` | The probes that one frame captures. Until the app shows its first complete frame, a frame captures 8. |
| `bounces` | integer | `2` | How often a capture goes over the grid. |
| `levels` | integer | `1` | The boxes of a `'live'` grid around the node, each twice as large as the one before it. |
| `raysPerProbe` | integer | `64` | The rays that each probe of a `'live'` grid sends each time that the rays go over the grid. |
| `hysteresis` | number | `0.9` | The share of its light that a probe of a `'live'` grid keeps from the pass before. |
| `layers` | integer | every layer | The layers of the instances that take the light of the grid. |
| `captureLayers` | integer | every layer | The layers of the instances that its captures draw. |
| `nearPlane` | number | `0.05` | The nearest distance in meters that a capture draws. |
| `farPlane` | number | `100` | The farthest distance in meters that a capture draws. |
| `clearColor` | Color | black | The color behind the surfaces of a capture in a world without an environment. |
| `visible` | boolean | `true` | Whether the grid gives its light while its node is on. |

### The fog volume component

The `fogVolume3d` component of a [3D node](nodes.md#component) keeps a [volume of fog](#fogvolumeinstance3d) in the render world of the [world](nodes.md#world) of its tree at the world position and rotation of its node, with its `size` times the world scale of the node, as the [fog guide](../3d/fog.md#volumes-of-nodes) explains. The volume joins the world in the next frame, hides while its node is off or scaled to nothing and leaves with its component. A clone of its node shows the whole volume of its source.

```lua
local tree = nodes3d.tree(scene.world(self))
local chimney = tree:add({name = 'chimney', position = m.vec3(0, 4, 0)})
local smoke = chimney:addComponent('fogVolume3d', {shape = 'ellipsoid', size = m.vec3(2, 3, 2), scattering = 0.5})
smoke:set('density', 0.4)
```

#### graphics3d.setFogVolume(component, options)

Gives a [`Component`](nodes.md#component) of the type `fogVolume3d` the volume of the table `options`, which takes the options of [`world:addFogVolume`](#worldaddfogvolumeoptions) with their checks and their defaults. The node gives the `position` and the `rotation` in place of those of the table. A component of another type raises `A volume of fog of a node needs a component of the type "fogVolume3d".`.

#### Fog volume component properties

The properties of the `fogVolume3d` component, which `node:addComponent('fogVolume3d', options)` takes and `component:set` changes, with the meanings and the errors of the properties of a [`FogVolumeInstance3D`](#fogvolumeinstance3d). Tweens animate every number, the `size` and the colors, but not the `noiseVelocity`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | string | `'box'` | `'box'`, or `'ellipsoid'` for the ellipsoid that touches the faces of the box from inside. |
| `size` | Vec3 | `(4, 4, 4)` | The width, the height and the depth in meters along its own axes, above 0. |
| `density` | number | `0.2` | The share of the light that each meter takes away where the volume is whole, from 0 to 100. |
| `fadeDistance` | number | `1` | The meters from the faces inward over which the volume grows whole, 0 or more, at most to its middle. At 0 it ends at its faces. |
| `color` | Color | `'#B8C4CF'` | The color in sRGB of the light that the volume gives by itself. |
| `intensity` | number | `1` | The scale of that light, 0 or more. |
| `environment` | number | `0` | The share of that light that comes from the environment around the volume, from 0 to 1. |
| `scattering` | number | `0` | The share of the light of the lights that shines through the volume, from 0 to 1. |
| `tint` | Color | white | The color in sRGB that it gives the light that it scatters. |
| `anisotropy` | number | `0` | Where that light goes: above 0 on along its way, below 0 back to the light, from -0.95 to 0.95. |
| `noise` | number | `0` | How much the density changes from place to place, from 0 for an even volume to 1 for one with holes. |
| `noiseSize` | number | `1` | The size of its puffs in meters, above 0. |
| `noiseVelocity` | Vec3 | `(0, 0, 0)` | The meters per second that the puffs drift along the axes of the world. |
| `layers` | integer | every layer | The cameras that see the volume, those whose `layers` share a bit with its own. |
| `visible` | boolean | `true` | Whether the volume shows. |

### The camera component

The `camera3d` component of a [3D node](nodes.md#component) holds a [`Camera3D`](#camera3d) at the world position and rotation of its node, which looks along the negative z axis of its node, so a camera that a model places or that rides on a moving node goes where its node goes, as the [cameras guide](../3d/cameras.md#cameras-on-nodes) explains. A new component starts from the camera of `graphics3d.newCamera()`, its projection is a property of the component, and `setCamera` gives it the rest of how its view draws. A model gives every camera of its file such a component, with the projection of the file, and a clone of its node draws with the whole camera of its source.

```lua
local tree = nodes3d.tree(scene.world(self))
local ship = assets.load('models/ship.glb'):instantiate(tree)
local cockpit = ship:find('Cockpit'):component('camera3d')
local camera = graphics3d.newCamera()

function MyScene:render()
    graphics3d.render(graphics3d.renderWorld(scene.world(self)), graphics3d.camera(cockpit, camera))
end
```

#### Camera component properties

The properties of the `camera3d` component, which `node:addComponent('camera3d', options)` takes and `component:set` changes, with the meanings of the fields of [`Camera3D`](#camera3d).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `projection` | string | from the settings | `'perspective'`, `'orthographic'`, `'frustum'` or `'screen'`. |
| `fieldOfView` | number | from the settings | The angle a perspective spans along `fovAxis`, in radians, which tweens animate. |
| `fovAxis` | string | from the settings | `'vertical'` or `'horizontal'`. |
| `orthographicSize` | number | from the settings | The meters an orthographic view spans along `fovAxis`, which tweens animate. |
| `nearPlane` | number | from the settings | The meters from the camera of the nearest things it draws. |
| `farPlane` | number | from the settings | The meters from the camera of the farthest things it draws, `math.huge` for a perspective without an end. |

#### graphics3d.camera(component, into)

Returns the [`Camera3D`](#camera3d) of a [`Component`](nodes.md#component) of the type `camera3d` at the world position and rotation of its node, a new camera, or the camera `into` that it writes into, so a view that follows the node in every frame makes no new camera. A component of another type raises `A camera of a node needs a component of the type "camera3d".`.

#### graphics3d.setCamera(component, camera)

Gives a [`Component`](nodes.md#component) of the type `camera3d` the [`Camera3D`](#camera3d) `camera`, whose position and rotation its node gives. A component of another type raises `A camera of a node needs a component of the type "camera3d".`.

### Surface shaders

A surface shader gives a material its own look, as the [surface shaders guide](../3d/surfaces.md) explains. The engine brings surfaces for water, foliage, fur, meshes that bend along a curve, impostors, terrains, particles and trails, and these functions write their uniforms from the types of the engine.

#### graphics3d.surfaceShader(name)

Returns the surface shader of the engine of the name: `'bend'`, `'effects'`, `'energy'`, `'foliage'`, `'fur'`, `'impostor'`, `'particle'`, `'retro'`, `'terrain'`, `'trail'`, `'vertexAnimation'` or `'water'`, which a material takes in its `shader` option. The uniforms of `'water'` and `'foliage'` start with the values of the [preset](#graphics3dnewmaterialoptions) of the same name in every material that does not set them, and those of the others start at 0, so set each one that the look needs or take a preset, which brings the shader with its values. Another name raises `The engine has no surface shader "<name>". The surface shaders are "bend", "effects", "energy", "foliage", "fur", "impostor", "particle", "retro", "terrain", "trail", "vertexAnimation" and "water".`

```lua
local graphics3d = require('haylen.graphics3d')

local sea = graphics3d.newMaterial({shader = graphics3d.surfaceShader('water'), alphaMode = 'blend'})
sea:set('water_color', {0.02, 0.12, 0.16, 0.85})
sea:set('water_foam', {0.9, 0.95, 1, 0.3})
sea:set('water_surface', {0.05, 0.2, 2, 0.5})
```

#### graphics3d.addShieldHit(material, point, time)

Adds a hit to a material of the surface `energy`, such as the [preset](../3d/materials.md#holograms-and-shields) `'shield'`. A ring of light spreads from the [`Vec3`](math.md#vec3) `point`, in the space of the mesh, from the `time` on, the [`time`](#renderworld3d) of the render world. The material shows its last 8 hits, so a new one takes the place of the oldest. A material of another shader raises `Only a material with the energy surface shader of "graphics3d.surfaceShader", such as the presets "shield" and "hologram", shows hits.`, and a point or a time out of range raises `A hit needs a finite point in the space of the mesh and the time of the world in seconds, a finite number above 0.`

```lua
local shield = graphics3d.newMaterial({preset = 'shield'})
graphics3d.addShieldHit(shield, m.vec3(0, 1.5, 0), world.time)
```

#### graphics3d.setBend(material, box, curve, options)

Writes the [`Spline3D`](math.md#spline3d) `curve` into a material of the bend surface, or of a surface shader that bends with `haylen/3d/bend3d.glsl`, for a mesh whose straight vertices lie in the [`Box3D`](math.md#box3d) `box`, such as the `box` of its [`MeshData3D`](#meshdata3d), and returns the `Box3D` around the bent mesh, which [`mesh:setBounds`](#meshsetboundsbox) takes. The [surface shaders guide](../3d/surfaces.md#bending-along-a-curve) explains how the mesh follows the curve. The material keeps the place it had before, so the motion of the mesh reaches the effects of the screen, and a mesh that stops takes one more call. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `offset` | number | `0` | The distance along the curve in meters where the front of the mesh lies with `stretch`, or its height `0` along `z` without it. |
| `stretch` | boolean | `false` | Whether the mesh takes the whole curve from the offset to its end. |

A closed curve goes around again past its end, and a mesh goes on straight past the ends of an open one. A material of another shader raises `Only a material whose surface shader bends along a curve takes a bend, such as the surface shader "bend" of "graphics3d.surfaceShader".`, a box or an offset that is not finite raises `A bend needs a mesh whose box is finite and a finite offset along the curve.`, and an unknown option raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local pipe = graphics3d.meshTools.tessellate(graphics3d.primitives.box({size = m.vec3(0.3, 0.3, 4), tangents = false}), 0.2)
local steel = graphics3d.newMaterial({shader = graphics3d.surfaceShader('bend')})
steel:set('bend_color', {0.6, 0.62, 0.65, 1})
steel:set('bend_settings', {0.3, 1, 0, 0})
local mesh = graphics3d.newMesh(pipe)
mesh:setBounds(graphics3d.setBend(steel, pipe.box, m.spline3d({{0, 0, 0}, {2, 1, -3}, {5, 0, -4}}), {stretch = true}))
```

#### graphics3d.setFur(material, fur)

Writes a coat into a material of the fur surface, whose option `shells` counts the slices of the strands, as the [surface shaders guide](../3d/surfaces.md#fur) explains. The table `fur` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `length` | number | `0.04` | The length of the longest strands in meters, which the scale of an instance multiplies. |
| `lengthVariation` | number | `0.4` | How much shorter the shortest strands are, from 0 for a coat cut to one length to 1. |
| `density` | `Vec2` | `{200, 200}` | The strands along each texture coordinate from 0 to 1, each 1 or more. |
| `thickness` | number | `0.7` | The thickness of a strand at its root as a share of the room between two strands, from 0 to 1. |
| `droop` | number | `0.4` | How far gravity pulls the strands down, 0 for bristles that stand out of the skin, where 1 pulls the tips as hard as the skin holds them up. |
| `windInfluence` | number | `1` | How much of the wind of [`graphics3d.setSceneWind`](#graphics3dsetscenewindwind) the strands take, from 0 up. |
| `color` | color | white | The color of the coat, whose alpha is a share of the length of every strand. |
| `texture` | `Texture` | none | The colors of the coat, whose alpha gives the length of the strands at each point as a share of `length`, 0 for bare skin. |
| `rootShade` | number | `0.7` | How much the coat darkens toward the roots, from 0 to 1. |
| `roughness` | number | `0.45` | The roughness of the strands, from 0 to 1. |
| `shadeVariation` | number | `0.25` | How much the strands differ in their shade, from 0 to 1. |

A key that the table leaves out takes its default. A material of another shader raises `Only a material with the fur surface shader of "graphics3d.surfaceShader" takes a coat of fur.`, one of another alpha mode raises `The shells of fur show its strands by what their alpha cuts away, so a material of fur takes the alpha mode "mask" or "hashed".`, values out of range raise `A coat of fur needs finite numbers, a length, a droop and a wind influence of 0 or more and a density of 1 strand or more along each texture coordinate.`, `The "color" of a coat of fur must be a color of finite numbers.` or `The length variation, the thickness, the root shade, the roughness and the shade variation of a coat of fur must lie from 0 to 1.`, and an unknown key raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local coat = graphics3d.newMaterial({shader = graphics3d.surfaceShader('fur'), alphaMode = 'mask', shells = 32})
graphics3d.setFur(coat, {length = 0.05, density = m.vec2(160, 160), color = {0.75, 0.5, 0.3, 1}})
```

#### graphics3d.setSceneWind(wind)

Sets the wind of the scene, which every material of the foliage surface, every coat of fur and every surface shader with the library `haylen/3d/wind3d.glsl` sways in from the next frame, as [foliage and wind](../3d/surfaces.md#foliage-and-wind) explain. The table `wind` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `direction` | `Vec3` | `{1, 0, 0}` | The direction the wind blows along the ground, whose height the wind ignores. |
| `strength` | number | `0.1` | How many meters the wind moves the top of a plant 1 meter tall. |
| `frequency` | number | `0.5` | The gusts that pass a point each second. |
| `gustLength` | number | `12` | The meters between two gusts across the world. |
| `gustStrength` | number | `0.65` | The share of the strength that comes and goes with the gusts, from 0 for a steady wind to 1 for calms without any wind. |
| `flutter` | number | `0.3` | The share of the sway that the leaves flutter, from 0 to 1. |
| `benders` | list | none | Up to 16 spheres, tables `{center, radius}` in the world, that push the plants they touch away from their centers, such as characters that walk through grass. |
| `phase` | `Vec3` | `(0, 0, 0)` | Where the gusts along and across the wind, in lengths of a gust, and the flutter, in radians, stand at the zero of the world, which `graphics3d.shiftWind` keeps. |

The values are the collection `haylen_wind` of [`graphics3d.parameters`](#graphics3dparametersname), and the call `graphics3d.removeParameters('haylen_wind')` takes the wind away. Values out of range raise `A wind needs finite numbers, a strength and a frequency of 0 or more, a gust strength and a flutter from 0 to 1 and a gust length above 0.` or `A bender of a wind needs a finite center and a radius of 0 or more.`, more benders raise `A wind takes at most 16 benders, not <count>.`, and an unknown key raises `Unknown option "<key>".`

```lua
local grassMaterial = graphics3d.newMaterial({shader = graphics3d.surfaceShader('foliage'), alphaMode = 'mask', doubleSided = true})
grassMaterial:set('foliage_bend', {0.5, 1, 1, 1})
graphics3d.setSceneWind({direction = m.vec3(1, 0, 0.3), strength = 0.2, benders = {{center = player.position, radius = 0.8}}})
```

#### graphics3d.shiftWind(wind, offset)

Keeps the benders, the gusts and the flutter of a wind in place as the [origin](nodes3d.md#treeorigin) of the world moves by `offset`, a `DVec3`. It writes the `phase` and the centers of the `benders` of the table `wind`, which the next `graphics3d.setSceneWind` takes, and raises the errors of a table of a wind.

```lua
events.on('originShifted', function(event)
    graphics3d.shiftWind(self.wind, event.offset)
    graphics3d.setSceneWind(self.wind)
end, {owner = self})
```

#### graphics3d.setParameters(name, values)

Sets the parameters of the scene of the collection `name`, which the uniform blocks `scene_<name>` of surface shaders, raw shaders and post materials read in every view from the next frame, as the [surface shaders guide](../3d/surfaces.md#parameters-that-materials-share) explains. The table `values` gives a uniform by its name a number, a `Vec2`, a `Vec3`, a `Mat4`, a color or a list of numbers, and the uniforms that it leaves out keep their values. Each value takes finite numbers, and the names of the collection and of its uniforms hold letters, digits and underscores. A name that ends in `_before` belongs to a uniform that Haylen fills with what the frame before drew, so a call that sets one raises `The parameter "<name>_before" of the scene holds what the frame before drew of "<name>", which Haylen keeps by itself. Set "<name>" alone.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

graphics3d.setParameters('wind', {wind_push = m.vec3(0.3, 0, 0), wind_time = 0})
graphics3d.setParameters('wind', {wind_time = 1.5})
```

#### graphics3d.parameters(name)

Returns the values of a collection of the scene by the names of its uniforms, a number for one number, a color for a color and a list of numbers for every other value, or `nil` for a collection that was never set.

```lua
print(graphics3d.parameters('wind').wind_time) -- 1.5
print(graphics3d.parameters('rain')) -- nil
```

#### graphics3d.removeParameters(name)

Takes a collection of the scene away, so the blocks that read it hold zeros, and returns whether it was there.

```lua
print(graphics3d.removeParameters('wind')) -- true
```

#### graphics3d.newImpostorMesh()

Returns the quad of the impostor surface, a [`Mesh3D`](#mesh3d) from `-0.5` to `0.5` along `x` and from `0` to `1` along `y`, facing `+z`, with normals and texture coordinates. The matrix of each copy of a batch gives its width with its `x` axis and its height with its `y` axis, and the material takes the atlas of the views of the model as `impostor_atlas` and the count of its frames in the first number of `impostor_frames`.

```lua
local forest = world:add({mesh = graphics3d.newImpostorMesh(), materials = {graphics3d.newMaterial({shader = graphics3d.surfaceShader('impostor'), alphaMode = 'mask'})}})
forest.materials[1]:set('impostor_atlas', assets.texture('textures/tree-views.png'))
forest.materials[1]:set('impostor_frames', {8, 0, 0, 0})
```

#### graphics3d.bakeImpostorAsync(mesh, materials, options)

Bakes the impostor of a model, the [`Mesh3D`](#mesh3d) `mesh` with the list of its [`Material3D`](#material3d) `materials`, one for each material slot, over the next frames, as the guide of [impostors](../3d/surfaces.md#impostors-baked-while-the-app-runs) explains. It returns a promise of a table with the `mesh`, two triangles that take the box of the model, and the `material`, which shows the views of the model on that mesh or on the level that [`meshTools.addImpostorLevel`](#mesh-tools) added to the model itself. Bakes run one after another.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `views` | integer | `12` | The views along each side of their square grid, from 2 to 64. More views turn the model in smaller steps. |
| `viewSize` | integer | `128` | The pixels along each side of a view, a power of two from 16 to 512, about as many as the model spans on the screen where the impostor takes over. The images span the views times this size. |
| `hemisphere` | boolean | `false` | Whether the views look from above the horizon alone, so the same count of views lies closer together, for a model that no camera sees from below. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local impostor = graphics3d.bakeImpostorAsync(mesh, {bark, leaf}, {hemisphere = true}):await()
local far = world:add({mesh = impostor.mesh, materials = {impostor.material}})
```

An unknown option raises `Unknown option "<key>".`, and these raise their sentences:

- `An impostor needs the mesh of a model and its materials.`
- `An impostor holds one surface at each of its points, so it takes no material that shows what lies behind it. Give the material the alpha mode "mask" or "opaque".`
- `An impostor takes 2 to 64 views along each side of their grid, but <count> were asked for.`
- `The size of a view of an impostor is a power of two from 16 to 512 pixels, but it is <size>.`
- `The <count> views of <size> pixels along each side make images of <side> pixels, longer than the <largest> pixels that an image of this device holds. Bake fewer views or smaller ones.`
- `The mesh of an impostor covers a single point, so no view shows it.`
- `This device samples no depth image of 3D views or draws into no images of half floats, which the bake of an impostor needs. Bake the impostor with "haylen app bake impostors" instead.`
- The error of a [feature of 3D](../3d/rendering.md#features-of-3d) that the app leaves out and the views need, `screenEffects` or `alphaMask`, and the error of a surface shader that lacks the variant of a view.

### Lightmaps

A lightmap holds the light that reaches a mesh that stands still, as the [lightmaps guide](../3d/lightmaps.md) explains.

#### graphics3d.bakeLightmapAsync(instance, progress, options)

Gathers the light that reaches a mesh into a lightmap while the app runs, through paths of light that the GPU follows over many frames, as the guide of [baking while the app runs](../3d/lightmaps.md#baking-while-the-app-runs) explains. The `instance` is a [`MeshInstance3D`](#meshinstance3d) or the `mesh3d` component of a node, and its mesh has the texture coordinates `uv1` that [`meshTools.unwrap`](#mesh-tools) makes. The function `progress`, or `nil` for none, hears the share that is done, from 0 to 1, as it grows. The call returns a promise of the table `{width, height, light}`, whose [`FloatBuffer`](collections.md#floatbuffer) holds four linear numbers for each texel, which [`meshTools.encodeLightmap`](#mesh-tools) turns into the image of a material. Bakes run one after another.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width`, `height` | integer | required | The size of the lightmap in texels, each from 1 to 4096. |
| `samples` | integer | `256` | The paths of light that each texel follows, from 1 to 65536, rounded up to a multiple of 16. More samples leave less noise and take longer. |
| `bounces` | integer | `8` | The most surfaces that the light of a path bounces off, from 0 to 32. |
| `frameTime` | number | `0.033` | The seconds that a frame may take while the bake runs, above 0. The bake sends as many paths in a frame as fit. |
| `layers` | integer | every layer | The [layers](#meshinstance3d) of the instances that throw their light and their shadows on the mesh. |
| `copy` | integer | none | The copy of a batch that the lightmap belongs to, from 1. A batch needs it, and an instance without a batch takes none. |
| `baked` | list | `{}` | The lights whose direct light the lightmap holds beside what bounces, each a [`LightInstance3D`](#lightinstance3d) or a `light3d` component. |
| `realTime` | list | `{}` | The lights that the bake leaves out, in the same forms. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local lit = graphics3d.bakeLightmapAsync(floor, nil, {width = 256, height = 256, baked = {lamp}}):await()
local stone = floor.materials[1]
stone.mapTexture = graphics3d.newMapTexture({graphics3d.meshTools.encodeLightmap(lit, 8)})
stone.lightMap = {layer = 1, texCoord = 1}
```

On a device that cannot bake, the promise rejects with the code `unsupported` and the sentence `This device lacks compute programs that read 8 storage buffers, so it bakes no lightmaps. Bake them ahead with "haylen app bake lightmaps".`. The field `features.pathTracing` of [`graphics3d.capabilities`](#graphics3dcapabilities) tells it ahead. A world with more surfaces, materials or textures than the rays of this device can meet rejects with the code `unsupported` too, and the sentence says which. The promise rejects with the code `failed` when the instance leaves its world before the bake read its mesh, when no triangle covers a texel and when no still surface shares a layer with the bake.

An unknown option raises `Unknown option "<key>".`, and these raise their sentences:

- `The width and the height of a lightmap must be whole numbers from 1 to 4096 texels, but they are <width> and <height>.`
- `The samples of a lightmap must be a whole number from 1 to 65536.`
- `The bounces of a lightmap must be a whole number from 0 to 32.`
- `The frame time of the bake of a lightmap must be a finite number of seconds above 0, such as 0.033.`
- `A light is either baked into a lightmap or stays in real time, but one stands in both lists of the bake.`
- `The "<field>" of the bake of a lightmap must be a list of lights.`
- `The "<field>" of the bake of a lightmap must hold lights that a render world or a component of the type "light3d" shines.`
- `This light belongs to another render world.`
- `A light of the bake of a lightmap stands in no list of its world. Name only lights that the world of the mesh holds.`
- `A lightmap belongs to an instance of a mesh that its world holds, and this one left the world.`
- `A component of the type "mesh3d" bakes a lightmap from the first frame that shows its mesh. Give it a mesh and wait for the next frame.`
- `A cloud of splats and the copies that a compute program writes take no lightmap.`
- `A mesh that a skeleton or morph targets bend takes no lightmap, since its light changes with its shape. Light it with a grid of light probes.`
- `A lightmap lies on the second texture coordinates of its mesh, which this mesh lacks. Unwrap the mesh before the world takes it.`
- `Every copy of a batch takes light of its own, so a lightmap names one of the <count> copies of its instance.`
- `An instance without a batch has no copies, so its lightmap names none.`
- `The "copy" of the bake of a lightmap must be a whole number from 1.`
- `A mesh that its scale squashes flat takes no lightmap.`
- The error of the [feature of 3D](../3d/rendering.md#features-of-3d) `pathTracing`, when the app leaves it out.

### Views

A view draws a render world through a camera into the frame. The [rendering guide](../3d/rendering.md) explains how a view draws, what it costs and how views and 2D canvases share the screen. The shader packages of 3D start reading when a script first requires the module, and views draw nothing until they are read, in frames that keep the splash screen, as the [guide](../3d/rendering.md) says.

#### graphics3d.render(world, camera, options)

Draws the `RenderWorld3D` through the `Camera3D` into a view of the screen, or of the capture that `graphics.beginCapture` opened, covering the `viewport` of the camera. A viewport that reaches past the destination keeps the projection of its whole part and draws only what lies inside the destination, and a view wholly outside it draws nothing. A stereo camera draws a view for each eye and lays them out by the `layout` of its `stereo`, as the [guide](../3d/cameras.md#stereo) shows. Call it in the `render` hook of a scene. The view draws the world as it is when the frame ends, so a change later in the same frame shows in this frame too.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `order` | integer | `0` | Views and 2D canvases reach the screen by order, lowest first, and those with the same order in the order they began. |
| `without` | [`Material3D`](#material3d) | none | The material whose surfaces the view leaves out, such as the one of a mirror in the view that draws what the mirror shows. |
| `feedsWorld` | boolean | `false` | Whether the view draws an image that surfaces of the world read, such as what a mirror shows. No debug view takes its place, and what follows the cameras of the world, such as the wakes of [`Water3D`](#water3d), takes no notice of it. It marches through the clouds with a body in half the steps and shows a [volumetric fog](../3d/fog.md#how-the-grid-works) by its formula alone. |

A call outside the drawing of a frame raises `A 3D view draws only while the frame draws, such as in the render hook of a scene.`, an unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence of the field, such as `The field of view of a camera must be an angle above 0 and below pi radians.` A camera that names a tone mapping that nobody added raises `No tone mapping of 3D views has the name "<name>". Add the tone mapping with "addToneMapping" before a camera names it.`, and one whose connection is blocked raises `The tone mapping of 3D views "<name>" is blocked. Unblock its connection before a camera names it.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, mesh, camera

scene.push({
    enter = function(self)
        world = graphics3d.renderWorld(scene.world(self))
        mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
        world:add({mesh = mesh, materials = {graphics3d.newMaterial({baseColor = {r = 0.9, g = 0.6, b = 0.2, a = 1}})}})
        world:addLight({intensity = 3, direction = m.vec3(0, -1, -1)})
        camera = graphics3d.newCamera({position = m.vec3(0, 0.5, 3), clearColor = {r = 0.1, g = 0.12, b = 0.16, a = 1}})
    end,
    render = function()
        graphics3d.render(world, camera)
        graphics2d.beginScreen({order = 1})
        graphics2d.drawText(nil, 'Score 10', 16, 16)
    end,
})
```

#### graphics3d.renderGroup(world, group, subcameras, options)

Draws the `RenderWorld3D` through a group camera, a `Camera3D` that sees the world once for every subcamera of the list `subcameras`, from 1 to 16 cameras, each of which draws a view of its own into its `viewport` of the destination, as the [cameras guide](../3d/cameras.md#group-cameras) explains. The frustum, the levels of detail, the layers, the lights, the shadows and the order of the draws come from the sight of the group camera, the shadows draw once for the group, and each subcamera draws from its own position, projection and viewport. The group camera sees everything that its subcameras see. It takes the options of [`graphics3d.render`](#graphics3drenderworld-camera-options) and raises its sentences for a camera that cannot draw.

A list without subcameras or with more than 16 raises `A group camera draws from 1 to 16 subcameras.`, an entry that is no camera raises `Every subcamera of a group camera must be a camera.`, a group camera with `stereo` raises `A group camera sees for its subcameras through one sight, so it takes no stereo. Give each eye a subcamera of its own.`, and a subcamera with `stereo` raises `A subcamera of a group camera draws one view, so it takes no stereo. Give each eye a subcamera of its own.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local group = graphics3d.newCamera({position = m.vec3(0, 1.6, 0), fieldOfView = 2.2})
local left = graphics3d.newCamera({position = group.position, viewport = {x = 0, y = 0, width = 0.5, height = 1}})
local right = graphics3d.newCamera({position = group.position, viewport = {x = 0.5, y = 0, width = 0.5, height = 1}})
left.rotation = m.fromAxisAngle(m.up(), 0.4)
right.rotation = m.fromAxisAngle(m.up(), -0.4)

function Scene:render()
    graphics3d.renderGroup(world, group, {left, right})
end
```

#### graphics3d.renderSession(world, session, camera, options)

Draws the `RenderWorld3D` through every view of the frame of an [`XrSession`](xr.md#xrsession) into the image of that view, which the runtime of the session shows, as the [guide of the rendering of XR](../xr/rendering.md#drawing-a-session) explains. The `Camera3D` places the space of the session in the world: each eye looks from the camera moved and turned by the pose of its view, through the field of view of its eye, with the settings, effects and tone mapping of the camera. The eyes that share an image draw with one preparation of the world, as [`graphics3d.renderGroup`](#graphics3drendergroupworld-group-subcameras-options) does, and a frame that the person does not see draws nothing. It raises the sentences of [`graphics3d.render`](#graphics3drenderworld-camera-options) for a camera that cannot draw.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `order` | integer | `0` | The order of the views among the other views of the frame, as in `graphics3d.render`. |
| `mirror` | boolean | `false` | Whether the first eye also draws into the viewport of the camera in the window, with the vertical field of view of that eye, such as a desktop that shows what the person in the headset sees. |
| `cameraImage` | boolean | `true` | Whether each view whose runtime publishes the image of its camera, such as a phone in augmented reality, shows that image behind the world in place of what the camera clears to, as the [guide of augmented reality](../xr/augmented-reality.md#the-camera-behind-the-world) explains. |
| `lightEstimate` | boolean | `true` | Whether the views take the ambient light of the room that the runtime estimates in place of the ambient light of the environment of the camera or the world, which keeps its sky for the reflections and the background, as the [guide of augmented reality](../xr/augmented-reality.md#the-light-around-the-person) explains. |
| `depthOcclusion` | boolean | `true` | Whether each view whose runtime publishes the depth of the room hides the parts of the world behind what the camera sees, through the `depth` of the background of its camera, as the [guide of augmented reality](../xr/augmented-reality.md#the-depth-of-the-room) explains. A camera with logarithmic depth or an oblique plane raises the errors of a background with a depth, so such a camera turns this option off. |

A camera with `stereo` raises `The camera of an XR session draws the eyes that the runtime gives, so it takes no stereo.`, a frame with more than four views raises `The frame of the XR session has more views than the 3D renderer draws.`, and the images of another graphics API than the one that the app draws through raise `The XR runtime "<runtime>" hands images of the graphics API "<api>", while the app draws through "<api>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 0, 0)})

function Scene:render()
    if self.session.shown then
        graphics3d.renderSession(world, self.session, camera, {mirror = true})
    end
end
```

#### graphics3d.colorFormat()

Returns the format that the views of cameras without a `colorFormat` draw their light into on this device: `'rgba16Float'` where the device draws, blends and filters half floats, and `'rgba8Srgb'` elsewhere, where a view keeps its light compressed in 8 bits, as the [rendering guide](../3d/rendering.md#color-formats) explains.

```lua
local graphics3d = require('haylen.graphics3d')

if graphics3d.colorFormat() == 'rgba8Srgb' then
    print('This device draws no light above white.')
end
```

#### graphics3d.depthFormat()

Returns the format of the depth images that the views draw on this device: `'depth32Float'` where the device draws floats of depth, and `'depth24Stencil8'` elsewhere. A view that draws a surface with a [`stencil`](../3d/rendering.md#stencil) holds its depth in a format with one instead.

```lua
local graphics3d = require('haylen.graphics3d')

print(graphics3d.depthFormat())
```

#### graphics3d.depthConvention()

Returns a new table with the range and direction of depth that the views draw with on this device: `depthRange`, `'zeroToOne'` or `'negativeOneToOne'`, the range of depth in clip space, and `reversed`, `true` where depth runs from the far plane to the near plane, which keeps far surfaces apart. A shader of the app that reads the depth of a view, or a projection that an app builds for one, follows it, as the [coordinates guide](../3d/coordinates.md) explains.

```lua
local graphics3d = require('haylen.graphics3d')

local convention = graphics3d.depthConvention()
print(convention.depthRange, convention.reversed)
```

#### graphics3d.defaultSamples()

Returns the samples of each pixel of the views of cameras that name no `samples` and no `antialiasing` that gathers them over frames: those of the [quality](#graphics3dquality) of the moment, or 4 for a quality that leaves the count to the device, and in both cases at most what the device draws.

```lua
local graphics3d = require('haylen.graphics3d')

print(graphics3d.defaultSamples())
```

#### graphics3d.capturing()

Returns `true` while a capture of [`graphics3d.captureAsync`](#graphics3dcaptureasyncworld-camera-options), [`graphics3d.capturePanoramaAsync`](#graphics3dcapturepanoramaasyncworld-camera-options) or [`graphics3d.captureSkyAsync`](#graphics3dcaptureskyasyncworld-camera-environment-options), a pick of [`graphics3d.pickAsync`](#graphics3dpickasyncworld-camera-x-y-options), or a preparation of [`graphics3d.prepareAsync`](#graphics3dprepareasyncworld-camera-options) or of a new [quality](#graphics3dsetqualityasyncquality-options), waits or runs, which keeps an app whose `window.redraw` is `onChange` drawing.

```lua
local graphics3d = require('haylen.graphics3d')

if graphics3d.capturing() then
    print('A capture runs.')
end
```

#### graphics3d.settling()

Returns `true` when a view of the last frame still adapts its exposure or runs an effect whose images change while the view holds still, such as a temporal antialiasing, so the picture keeps changing for a few frames after the scene stopped. It also returns `true` while a view draws a surface that [moves with the time of its world](../3d/surfaces.md#the-time-of-a-world), such as water or grass, or a sky whose [clouds](../3d/environment.md#clouds) drift or whose [shader](../3d/environment.md#the-time-of-a-sky-shader) reads the time, unless the `timeScale` of the world is 0. The ambient light and the reflections count too: it returns `true` while those of an [atmosphere](../3d/environment.md#what-it-costs) follow a sun, a moon, an air or clouds that changed, and while those of a [sky shader](../3d/environment.md#when-the-light-of-a-sky-shader-follows) follow a new value or wait for a shader that compiles.

```lua
local graphics3d = require('haylen.graphics3d')

if not graphics3d.settling() then
    print('The picture is still.')
end
```

#### graphics3d.features()

Returns the features of 3D that `graphics3d.features` of `haylen.json` lists, in the order of their names, or `nil` for an app without the key, which keeps every feature. An app that draws with the [shaders of the app around it](../platform/embedded-apps.md#the-shaders-of-3d) gets the features that both apps keep. The app carries only the variants of the shaders of 3D that these features need, and a draw that needs a feature the list leaves out fails at its first draw with `The draw needs the feature of 3D "<feature>", which "graphics3d.features" in "haylen.json" does not list, so the app holds no shaders for it. Add "<feature>" to "graphics3d.features", or remove the key so the app keeps every feature.`, as the [rendering guide](../3d/rendering.md#features-of-3d) explains. The features are `'alphaMask'`, `'contours'`, `'displayModels'`, `'lampShadows'`, `'logarithmicDepth'`, `'materialDisplacement'`, `'materialExtensions'`, `'materialTextures'`, `'morphTargets'`, `'outlines'`, `'pathTracing'`, `'readyMaterials'`, `'screenEffects'`, `'shadows'`, `'simpleModels'`, `'skinning'`, `'softShadows'`, `'stereoViews'`, `'transmission'`, `'transparentViews'`, `'vertexColors'`, `'weightedTransparency'`, `'wireframes'` and `'worldEffects'`.

```lua
local graphics3d = require('haylen.graphics3d')

local features = graphics3d.features()
if features then
    print('This app draws 3D with ' .. table.concat(features, ', ') .. '.')
end
```

#### graphics3d.maxViewLights()

Returns the most lights that one view takes, the key `lights` of the `graphics3d` section of `haylen.json`, from 1 to 2048 and 1024 without the key. A view takes the lights without a position first and then those that shine strongest at its camera, and cuts the rest, which `debug.stats()` counts, as the [lighting guide](../3d/lighting.md#the-lights-that-a-view-takes) explains.

```lua
local graphics3d = require('haylen.graphics3d')

print('Each view takes up to ' .. graphics3d.maxViewLights() .. ' lights.')
```

#### graphics3d.maxPoints()

Returns the most points that all the [large point clouds](#pointcloud3d) of the app draw together in a frame, the key `maxPoints` of the `graphics3d` section of `haylen.json` or what `graphics3d.setMaxPoints` set last, and 1,000,000 without either.

#### graphics3d.setMaxPoints(count)

Sets the most points that all the [large point clouds](#pointcloud3d) of the app draw together from the next frame on, from 10,000 to 100,000,000, as the [guide](../3d/point-clouds.md#how-many-points-draw) explains. Another count raises `The most points that the point clouds draw must be from 10000 to 100000000.`

```lua
graphics3d.setMaxPoints(3000000)
```

#### graphics3d.quality()

Returns a table with the quality that the views draw with, which [`graphics3d.setQualityAsync`](#graphics3dsetqualityasyncquality-options) takes back, as the [rendering guide](../3d/rendering.md#quality) explains:

| Field | Type | Meaning |
| --- | --- | --- |
| `shadows` | table | The shadows of the lights that name no values of their own: `mapSize`, 256, 512, 1024 or 2048, the texels on a side of a shadow map, `cascades`, from 1 to 4, `distance` in meters and `filter`, `'pcf'`, `'pcss'`, `'vsm'` or `'evsm'`. |
| `lights` | integer | The most lights that one view takes, up to [`graphics3d.maxViewLights`](#graphics3dmaxviewlights). |
| `reflectionProbes` | table | The reflection probes that name no value of their own: `facesPerFrame`, from 1 to 6. |
| `lightProbes` | table | The grids of light probes that follow their world: `raysPerFrame`, from 1024 to 1048576, the rays that all of them trace together in a frame. |
| `voxels` | table | The [volumes of voxels](../3d/post-processing.md#global-illumination-of-the-voxels) around the cameras: `resolution`, a multiple of 16 from 32 to 128, the voxels along the width of each level, and `blocksPerFrame`, from 1 to 64, the most blocks whose surfaces change in a frame. |
| `fog` | table | The grids that the views gather their [volumetric fog](../3d/fog.md#shafts-shadows-and-lamps-in-the-fog) in: `resolution`, the cells in each pixel of the area of a view along both of its sides, from 1/32 to 1/8, whatever the resolution scale, and `slices`, the slices of the distance that the fog reaches, from 32 to 128. |
| `clouds` | table | The [clouds with a body](../3d/environment.md#clouds-with-a-body): `volumes`, whether they stand in the world or show the flat form of their layer, `resolution`, 1, 0.5 or 0.25, the size of their image against the view, `steps`, from 8 to 256, along the ray of a pixel of that image, and `lightSteps`, from 1 to 16, from each of them toward the sun and the moon. |
| `levels` | table | The [levels of detail that a build adds](../3d/models.md#levels-of-detail-that-a-build-adds): `trianglePixels`, from 1 to 256, the pixels that a triangle covers on average before a mesh gives way to its next level. |
| `antialiasing` | string | The antialiasing that a new camera starts with, empty for none. |
| `samples` | integer or `nil` | The samples of every camera that names none, or `nil` for the count that suits the device. |
| `resolutionScale` | number | The resolution scale that a new camera starts with. |
| `adaptive` | table or boolean | The options of the [adaptive quality](../3d/rendering.md#adaptive-quality), `budget` in seconds or `nil`, `minScale` from 0.25 to 1 and the booleans `resolution`, `clouds`, `shadows`, `probes`, `thermal` and `powerSaving`, or `false` while it is off. An app starts with it on. |

```lua
local quality = graphics3d.quality()
print(string.format('%d cascades up to %d meters', quality.shadows.cascades, math.floor(quality.shadows.distance)))
```

#### graphics3d.qualityAdaptation()

Returns what the renderer takes away from the quality at the moment to keep the frames in their budget, or `nil` while the `adaptive` of the quality is off. The [rendering guide](../3d/rendering.md#adaptive-quality) explains the steps.

| Field | Type | Meaning |
| --- | --- | --- |
| `step` | string | The last step that the renderer took: `'none'`, `'resolution'`, `'clouds'`, `'reflectionProbes'`, `'localShadows'` or `'sunShadows'`. |
| `reason` | string | Why it took it: `'none'`, `'gpuTime'`, `'thermal'`, `'powerSaving'`, or `'pace'` on a device that does not measure the time of the GPU, whose frames came late or have not yet shown that larger views fit. |
| `resolutionScale` | number | What multiplies the `resolutionScale` of the cameras, from `minScale` to 1. |
| `localShadowScale` | number | What multiplies the texels on a side of the shadows of spot and point lights, 0.5 or 1. |
| `sunShadowScale` | number | What multiplies the texels on a side of the shadows of directional lights, 0.5 or 1. |
| `cloudStepScale` | number | What multiplies the steps through the clouds with a body, 0.5 or 1. |
| `facesPerFrame` | integer | The faces that a frame draws of a reflection probe that names no value of its own. |
| `measured` | boolean | Whether the device measures the time of the GPU. |

```lua
local adaptation = graphics3d.qualityAdaptation()
if adaptation then
    print(string.format('The 3D views draw at %d%% of their size.', math.floor(adaptation.resolutionScale * 100 + 0.5)))
end
```

#### graphics3d.qualityPreset(name)

Returns a table with the values of the preset `'low'`, `'medium'` or `'high'`, with the fields of [`graphics3d.quality`](#graphics3dquality) but `adaptive`, which no preset sets, such as to show them in a menu. The [rendering guide](../3d/rendering.md#quality) lists them. Another name raises an argument error that lists the presets.

#### graphics3d.setQualityAsync(quality, options)

Changes the quality while the app runs, and returns a promise that resolves once the views draw with it. The argument `quality` is the name of a preset, or a table with a `preset` and any field of [`graphics3d.quality`](#graphics3dquality), where the fields that it leaves out keep the values of the preset, or those of the moment without one. The field `adaptive` takes `true` for its defaults, `false` or a table whose missing options take their defaults, and stays as it is when the call leaves it out. The [rendering guide](../3d/rendering.md#quality) explains when a change takes effect.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the change up when the owner ends before it took effect. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the change up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
graphics3d.setQualityAsync({preset = 'medium', shadows = {distance = 35, filter = 'pcss'}}, {owner = self}):await()
```

Another call before the change took effect takes its place, and the first promise rejects with the code `cancelled` and the message `Another call of "graphics3d.setQualityAsync" took the place of this one before it took effect.` An unknown field or a value out of its range raises the sentence that names it, such as `The key "shadows.cascades" of the table of "graphics3d.setQualityAsync" needs a whole number from 1 to 4, not 5.` A filter that `graphics3d.features` of `haylen.json` leaves out raises the sentence with the feature to add, and an unknown option raises `Unknown option "<key>".`

#### graphics3d.setDebugView(name)

Shows one value of the surfaces in place of their light in every view, besides the views whose camera names a `debugView` of its own, until another call changes it. The [performance guide](../3d/performance.md#seeing-why-with-a-debug-view) tells what each view shows.

```lua
graphics3d.setDebugView('lods')
```

The name is `'none'`, `'wireframe'`, `'normals'`, `'uvs'`, `'overdraw'`, `'lightComplexity'`, `'cascades'`, `'mipLevels'`, `'lods'`, `'baseColor'`, `'roughness'`, `'metallic'`, `'occlusion'`, `'velocity'` or `'depth'`. A view that needs a feature that `graphics3d.features` of `haylen.json` leaves out raises the error of that feature, and a device that samples no depth image or, for `'velocity'`, draws into no images of half floats raises an error that says so. A camera whose field `debugView` names such a view raises the same error when it draws.

#### graphics3d.debugView()

Returns the name of the debug view that `graphics3d.setDebugView` picked, `'none'` unless the app or the console picked one.

#### graphics3d.stats()

Returns a table with what the 3D views of the last frame drew and the memory that 3D takes. The same counters stand in the `rendering` of [`debug.stats()`](debug.md#debugstats), next to those of 2D, and in the statistics window.

| Field | Type | Meaning |
| --- | --- | --- |
| `views` | integer | The views that the frame drew. |
| `stillViews` | integer | The views that held still since the frame before. |
| `settledViews` | integer | The views that hold still and finished gathering the frames of their effects and their antialiasing. |
| `stereoViews` | integer | The views of the two eyes of an XR session that drew both eyes in one pass. |
| `passes` | integer | The passes of the views. |
| `drawCalls` | integer | The draw calls of the views. |
| `triangles` | integer | The triangles of the meshes that every pass sent to the GPU, the shadow maps included, once for each instance and before the GPU culled any copy itself. |
| `effects` | integer | The effects that the views ran. |
| `instances` | integer | The instances that the views drew. |
| `culled` | integer | The instances outside the views. |
| `distanceCulled` | integer | The instances past their draw distances. |
| `occlusionCulled` | integer | The instances that occluders hid. |
| `testedCopies` | integer | The copies of batches and runs that the GPU tested. |
| `lodDraws` | integer | The instances drawn at a coarser level of detail. |
| `lights` | integer | The lights that the views took. |
| `lightsCut` | integer | The lights past the light budget. |
| `decals` | integer | The decals that the views drew. |
| `decalsCut` | integer | The decals past the limit of a view. |
| `reflectionProbes` | integer | The reflection probes that the views took. |
| `reflectionProbesCut` | integer | The reflection probes past the limit of a view. |
| `reflectionProbeFaces` | integer | The faces of the captures of reflection probes that the frame drew. |
| `lightProbeGrids` | integer | The grids of light probes that the views took, where each level of a grid counts as one. |
| `lightProbeGridsCut` | integer | The grids of light probes past the limit of a view. |
| `lightProbeFaces` | integer | The faces of the captures of light probes that the frame drew. |
| `lightProbeRays` | integer | The rays that the grids of light probes that follow their world sent in the frame. |
| `fogVolumes` | integer | The volumes of fog that the views showed. |
| `fogVolumesCut` | integer | The volumes of fog past the limit of a view. |
| `shadowCasters` | integer | The instances that the shadow maps drew, once for each tile that drew them. |
| `shadowTiles` | integer | The tiles of the shadow atlas that the frame drew. |
| `shadowTilesCached` | integer | The tiles of spot and point lights that the atlas kept without a draw. |
| `pipelineChanges` | integer | The changes of pipeline between draws. |
| `waitingDraws` | integer | The draws that the frame skipped while their pipelines compiled. |
| `uploadedBytes` | integer | The bytes of instances, lights and the other streams of 3D that the frame sent to the GPU. |
| `pipelines` | integer | The pipelines that the GPU device holds, those of 2D included. |
| `memory` | table | Estimated bytes of GPU memory: `textures`, `targets` for the render targets, and `meshes` for the vertices, indices, skins and morph targets of the meshes and for the whole buffers of the mesh pools. Textures and render targets of 2D count too. |
| `degraded` | list | What the views drew with less than the app asked for, because of the device or of a limit, as the [performance guide](../3d/performance.md#what-a-device-draws-with-less) explains. Each entry is a table with its `kind`, the `name` of the effect or antialiasing for the kinds that have one, the `reason` as a sentence and the `count`. |
| `gpuPasses` | list or `nil` | The passes of the whole frame with their times, as [`debug.frame()`](debug.md#debugframe) returns them, while [`debug.setPassTiming`](debug.md#debugsetpasstimingenabled) is on. |

```lua
local graphics3d = require('haylen.graphics3d')

local stats = graphics3d.stats()
print(string.format('%d draw calls and %d triangles.', stats.drawCalls, stats.triangles))
print(string.format('%d instances in the shadow maps.', stats.shadowCasters))
print(string.format('%.1f MB of meshes.', stats.memory.meshes / 1048576))
```

#### graphics3d.captureAsync(world, camera, options)

Draws the `RenderWorld3D` through the `Camera3D` into an image of its own over the next frames and returns a promise of a table with the `Image` as `image`, the count of the tiles that drew it as `tiles` and the sentences that say what the capture draws differently from the screen as `changes`. The image may be larger than the largest image the device holds, since the capture draws it in tiles, each with a guard band of 384 pixels around it, as the [rendering guide](../3d/rendering.md#captures) explains. The capture draws the world and the camera as they are when the call is made, the whole view of the camera without its `viewport` and its `scissor`, and one capture after another. Its owner or its cancellation stops it when they end first, and its promise then rejects with the code `cancelled` and the message `The call "graphics3d.captureAsync" was cancelled.`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width` | integer | | The width of the image in pixels, from 1 to 16384. |
| `height` | integer | | The height of the image in pixels, from 1 to 16384. |
| `tileSize` | integer or `nil` | `nil` | The most pixels on a side of each tile, a multiple of 64, or `nil` for the largest tile the device draws up to 2048. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A world that is no `RenderWorld3D` or a camera that is no `Camera3D` raises an argument error, an unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence that `graphics3d.render` raises. These raise their sentences:

- `A capture draws one view, so it takes a camera without stereo.`
- `A capture of a 3D view must be from 1 to 16384 pixels on a side.`
- `The tile size of a capture must be a multiple of 64 from 64 to <size>, the largest tile that this device draws with its guard band at the resolution scale <scale>.`
- `This device holds images of <size> pixels on a side, too few for a tile of a capture with its guard band at the resolution scale <scale>. Lower the resolution scale of the camera.`

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local storage = require('haylen.storage')

async.spawn(function()
    local shot = graphics3d.captureAsync(world, camera, {width = 7680, height = 4320}):await()
    for _, change in ipairs(shot.changes) do
        print(change)
    end
    storage.writeTextAsync('screenshots/poster.png', shot.image:encodePngAsync():await()):await()
end)
```

#### graphics3d.capturePanoramaAsync(world, camera, options)

Draws every direction around the `Camera3D` in the `RenderWorld3D` into an image of its own over the next frames and returns a promise of a table with the `Image` as `image`, the count of the tiles of the captures that drew it as `tiles` and the sentences that say what the panorama draws differently from the screen as `changes`, as the [rendering guide](../3d/rendering.md#panoramas) explains. A camera with `stereo` draws a panorama for each eye, the first eye in the upper half. The panorama draws the world and the camera as they are when the call is made, without the `viewport`, the `scissor` and the `autoExposure` of the camera. Its owner or its cancellation stops it when they end first, and its promise then rejects with the code `cancelled` and the message `The call "graphics3d.capturePanoramaAsync" was cancelled.`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `layout` | string | `'equirectangular'` | `'equirectangular'`, an image twice as wide as it is high whose middle column looks where the camera looks, or `'cube'`, the six faces of a cube side by side in the order positive x, negative x, positive y, negative y, positive z and negative z of the axes of the camera. |
| `size` | integer | `1024` | The height of the image of one eye in pixels, from 1 to 8192 for `'equirectangular'` and to 2730 for `'cube'`. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A world that is no `RenderWorld3D` or a camera that is no `Camera3D` raises an argument error, an unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence that `graphics3d.render` raises. These raise their sentences:

- `A panorama of a 3D view needs a render world to draw.`
- `The size of a panorama must be from 1 to <most> pixels, so its image stays within 16384 pixels on a side.`
- `A panorama looks in every direction, so its camera takes no oblique plane.`
- `A panorama looks in every direction, so its camera clears to a color instead of a background image, which fits one view.`

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local storage = require('haylen.storage')

async.spawn(function()
    local photo = graphics3d.capturePanoramaAsync(world, camera, {size = 2048}):await()
    storage.writeTextAsync('photos/room.png', photo.image:encodePngAsync():await()):await()
end)
```

#### graphics3d.encodeSvgAsync(world, camera, options)

Draws the `RenderWorld3D` through the `Camera3D` into an SVG image, whose faces and lines stay sharp at every size, and returns a promise of its text, as the [rendering guide](../3d/rendering.md#vector-images) explains. The image shows the world and the camera as they are when the call is made, the whole view without the `viewport` and the `scissor` of the camera. The workers draw it over the frames that follow.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width` | integer | | The width of the image in its own units, pixels at its natural size, from 1 to 16384. |
| `height` | integer | | The height of the image in the same units, from 1 to 16384. |
| `background` | `Color` | none | The color behind the world. Without one the image shows what lies under it. |
| `shading` | number | `0.6` | How much a face darkens as it turns away from the light behind the camera, from `0` for flat colors to `1` for black. |
| `edgeWidth` | number | `1` | The width of the lines in the units of the image, `0` for no lines. |
| `edgeColor` | `Color` | black | The color of the lines. |
| `edgeAngle` | number | `math.pi / 6` | The angle in radians between two faces from which their edge has a line, from `0` to `math.pi`. An outline and the border of an open surface have one at every angle. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

An unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence that `graphics3d.render` raises. These raise their sentences:

- `An SVG image shows one view, so it takes a camera without stereo.`
- `An SVG image of a 3D view takes a "width" and a "height" from 1 to 16384.`
- `The option "shading" of an SVG image of a 3D view must be a number from 0 to 1.`
- `The option "edgeWidth" of an SVG image of a 3D view must be a finite number that is not negative.`
- `The option "edgeAngle" of an SVG image of a 3D view must be an angle from 0 to pi radians.`
- `The "<option>" of an SVG image of a 3D view must be a color of finite numbers.`, for `background` and `edgeColor`.
- `The mesh of the node "<path>" keeps no triangles in memory, which an SVG image of the view draws. Make the mesh with the option "keepData", load its model with it, or hide the mesh from the layers of the camera.`

A view with too many faces rejects the promise with `The view shows more than 250000 faces, the most that an SVG image of a 3D view holds, counting the parts of faces that pass through each other. Hide meshes from the layers of the camera, or give them fewer triangles.`.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

async.spawn(function()
    local image = graphics3d.encodeSvgAsync(world, camera, {width = 800, height = 600, background = m.color('#FFFFFFFF')}):await()
    print('The drawing has ' .. #image .. ' bytes.')
end)
```

#### graphics3d.writeSvgAsync(world, camera, path, options)

Writes the image of [`graphics3d.encodeSvgAsync`](#graphics3dencodesvgasyncworld-camera-options) into the [user storage](storage.md) under `path`, such as `manual/step-3.svg`, and returns a promise of `true` once it is on the disk. It takes the same options and raises the same errors, and a write that fails rejects the promise.

```lua
graphics3d.writeSvgAsync(world, camera, 'manual/step-3.svg', {width = 1200, height = 800, shading = 0})
```

#### graphics3d.captureSkyAsync(world, camera, environment, options)

Draws the `RenderWorld3D` from the position of the `Camera3D`, once along each axis of the world with a field of view of 90 degrees, into six images of linear light in half floats, which become the `faces` of the `Environment3D` as a `'faces'` sky with its other properties as they were, besides the `clouds`, which the faces hold already, and returns a promise of the environment once it holds them, as the [environment guide](../3d/environment.md#skies-captured-from-the-scene) explains. The environment keeps its sky until one frame drew all six with everything that they show, so a world that is new waits for its shaders to compile and for the light of its sky and its probes. The views keep the settings of the camera and leave out its turn, its `exposure`, its `physical` settings, its `autoExposure`, its `post` chain with the tone mapping, its `effects`, its `antialiasing`, its `stereo`, its `viewport` and its `scissor`. Its owner or its cancellation stops it when they end first, and its promise then rejects with the code `cancelled` and the message `The call "graphics3d.captureSkyAsync" was cancelled.`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `resolution` | integer | `256` | The side in pixels of each face, from 1 to 2048. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A world that is no `RenderWorld3D`, a camera that is no `Camera3D` or an environment that is no `Environment3D` raises an argument error, an unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence that `graphics3d.render` raises. These raise their sentences:

- `A capture of a sky needs a render world to draw.`
- `The resolution of a captured sky must be from 1 to 2048 pixels.`
- `A sky looks in every direction, so the camera that captures it takes no oblique plane.`
- `A sky looks in every direction, so the camera that captures it clears to a color instead of a background image, which fits one view.`

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')

async.spawn(function()
    local probe = graphics3d.newCamera({position = m.vec3(0, 1.2, 0)})
    car.camera.environment = graphics3d.captureSkyAsync(world, probe, lighting3d.newEnvironment(), {resolution = 128}):await()
end)
```

#### graphics3d.pickAsync(world, camera, x, y, options)

Finds the surface of the `RenderWorld3D` that the `Camera3D` shows at the point `x` and `y` of the screen, in design units, by drawing it on the GPU, as [picking through the GPU](../3d/render-worlds.md#picking-through-the-gpu) explains. It returns a promise that a later frame resolves with a table of the surface, or with `nil` where no surface shows and where the [interface covers](ui.md#uicoveringx-y) the point. The pick sees the camera as it is when the call is made and the world as the next frame draws it. Its owner or its cancellation stops it when they end first, and its promise then rejects with the code `cancelled` and the message `The call "graphics3d.pickAsync" was cancelled.`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `destination` | `Rect2D` | the visible part of the screen | The rectangle that the camera draws its view into, in the units of the point, as in [`camera:ray`](#camerarayx-y-destination). |
| `layers` | integer | `0xFFFFFFFF` | The layers whose instances the pick finds, among those that the camera sees. |
| `minAlpha` | number | `0.01` | The least alpha with which a blended surface counts, from 0 to 1, so a pick passes the empty parts of a picture. |
| `throughUi` | boolean | `false` | Whether the pick looks through the interface. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

The table holds these fields, which say the same as those of [`world:raycast`](#worldraycastray-options):

| Field | Type | Meaning |
| --- | --- | --- |
| `instance` | [`MeshInstance3D`](#meshinstance3d) | The instance that shows at the point. |
| `copy` | integer | The copy of its batch, counted from 1, and 1 for an instance without a batch. |
| `submesh` | integer | The submesh, counted from 1. |
| `point` | `Vec3` | The point of the surface in the world. |
| `distance` | number | The meters from the start of the ray of the camera to the point. |
| `part` | userdata | The [`Sprite3D`](#sprite3d), [`Text3D`](#text3d), [`Lines3D`](#lines3d), [`Points3D`](#points3d), [`Volume3D`](#volume3d), [`PointCloud3D`](#pointcloud3d), [`GuiPanel3D`](#guipanel3d) or [`Captions3D`](#captions3d) that shows the instance, absent for every other instance. |

An unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence that `graphics3d.render` raises. These raise their sentences:

- `A pick looks through one view, so it takes a camera without stereo.`
- `The view that a pick looks through must be at least a pixel on each side.`
- `The least alpha of a pick must be a number from 0 to 1.`
- `This device samples no depth image of 3D views, which the surfaces of a pick draw with. Cast a ray into the render world instead.`

A pick whose surface needs a feature that `graphics3d.features` leaves out rejects with the sentence that names it.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')

async.spawn(function()
    local x, y = input.mousePosition()
    local found = graphics3d.pickAsync(world, camera, x, y, {layers = 1}):await()
    if found then
        found.instance.tint = {r = 1, g = 0.8, b = 0.3, a = 1}
    end
end)
```

#### graphics3d.prepareAsync(world, camera, options)

Compiles the pipelines that the views of the `RenderWorld3D` need through a `Camera3D` with these settings, and returns a promise that resolves with `true` once they are ready, so the first view of the world shows at once, as the [performance guide](../3d/performance.md#a-world-that-is-ready-before-it-shows) explains. It covers every mesh and material of the world, also those of hidden instances and of instances out of sight, and the shadows of the lights that the camera sees. One preparation runs after another. Its owner or its cancellation stops it when they end first, and its promise then rejects with the code `cancelled` and the message `The call "graphics3d.prepareAsync" was cancelled.`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A world that is no `RenderWorld3D` or a camera that is no `Camera3D` raises an argument error, an unknown option raises `Unknown option "<key>".`, and a camera whose fields cannot draw raises the sentence that `graphics3d.render` raises. A camera with `stereo` raises `The preparation of a 3D world draws one view, so it takes a camera without stereo.`.

```lua
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')
local scene = require('haylen.scene')

function Level:load()
    self:buildLevel()
    graphics3d.prepareAsync(graphics3d.renderWorld(scene.world(self)), self.camera, {owner = self}):await()
end
```

### Effects

The effects of the screen run on the surfaces of a view before they light themselves, in the order that the `effects` of its camera name them, as the [post-processing guide](../3d/post-processing.md#effects-of-the-screen) explains. The renderer offers the built-in ones as `'ambientOcclusion'`, `'contactShadows'`, `'screenReflections'`, `'screenGlobalIllumination'` and `'voxelGlobalIllumination'`, each with its default options. Every effect has the method `effect:support()`, which returns how it runs on this device: a table whose `state` is `'supported'`, `'fallback'` where it runs another way, or `'unsupported'` where views leave it out, and whose `reason` says why for the last two.

#### graphics3d.tier()

Returns the tier of the 3D renderer on this device: `'modern'` where buffers serve as storage that shaders read and write, and `'portable'` on WebGL2 and OpenGL ES 3.0, as the [post-processing guide](../3d/post-processing.md#tiers) explains.

```lua
local graphics3d = require('haylen.graphics3d')

if graphics3d.tier() == 'portable' then
    print(graphics3d.newScreenGlobalIllumination():support().reason)
end
```

#### graphics3d.capabilities()

Returns what the 3D renderer does on this device, before any view draws. An app picks its quality with it, or tells the person why something looks simpler. Each call makes a new table, so an app asks once and keeps the answer.

| Field | Type | Meaning |
| --- | --- | --- |
| `tier` | string | The tier of the renderer, as [`graphics3d.tier()`](#graphics3dtier) returns it. |
| `features` | table | How each feature that depends on the device runs, under its kind. |
| `effects` | table | How each effect of the screen runs, under the name that a camera gives it in `effects`. |
| `postEffects` | table | How each effect of the lens runs, under the name that a camera gives it in `post.effects`. |
| `antialiasings` | table | How each antialiasing runs, under the name that a camera gives it in `antialiasing`. |

Each answer is a table with two fields, as `effect:support()` returns it. The `state` is `'supported'`, `'fallback'` where views draw something close in its place, or `'unsupported'` where they leave it out. The `reason` is a sentence that says what the device lacks, and an empty string for `'supported'`.

The kinds of `features` are `colorFormat`, `environment`, `reflectionProbes`, `lightProbeGrids`, `lightProbeGridRays`, `samples`, `sampleResolve`, `transparency`, `transmission`, `transmissionBlur`, `stencil`, `splats`, `outlines`, `autoExposure`, `shadows`, `shadowAtlas`, `shadowEdges`, `shadowFilter`, `shadowTransmittance`, `screenShadows`, `caustics`, `anchors`, `sceneDepth`, `variableRateShading`, `volumetricFog`, `fogVolumes`, `pathTracing` and `volumetricClouds`. The [performance guide](../3d/performance.md#what-a-device-draws-with-less) explains each one. The answers hold for cameras that name no color format and no count of samples.

The effects and the antialiasings are the ones of the renderer and the ones that the app and its plugins added, while they are connected.

```lua
local graphics3d = require('haylen.graphics3d')

local capabilities = graphics3d.capabilities()
if capabilities.antialiasings.temporal.state == 'supported' then
    self.camera.antialiasing = 'temporal'
else
    self.camera.antialiasing = 'fxaa'
end

for kind, support in pairs(capabilities.features) do
    if support.state ~= 'supported' then
        print(kind, support.state, support.reason)
    end
end
```

#### graphics3d.addEffect(name, effect, options)

Offers the effect, an `AmbientOcclusion3D`, `ContactShadows3D`, `ScreenReflections3D`, `ScreenGlobalIllumination3D`, `VoxelGlobalIllumination3D` or an [`EffectMaterial3D`](#effectmaterial3d) of a shader of the app, to the cameras of 3D views under the name and returns the `Connection` that removes it. Another value raises an argument error that names an effect of 3D views. The effect leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the effect ends with. |

An empty name raises `An effect of 3D views needs a name.`, a name that a connected effect holds raises `Another effect of 3D views already has the name "<name>". Give the effect another name.`, and an unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local soft = graphics3d.newAmbientOcclusion({radius = 1.5, intensity = 0.6})
local connection = graphics3d.addEffect('softOcclusion', soft, {owner = self})
camera.effects = {'softOcclusion'}
```

### Passes

A pass draws the mesh instances whose `layers` share a bit with its layers once more with its material, at its point of the frame, as the [rendering guide](../3d/rendering.md#passes) explains.

#### graphics3d.addPass(name, pass, options)

Adds the pass to every 3D view under the name and returns the `Connection` that removes it, while a blocked connection keeps the views from drawing it. The pass leaves with its owner, and without one it takes the default owner of the code that adds it.

| Field of the pass | Type | Default | Meaning |
| --- | --- | --- | --- |
| `material` | `Material3D` | required | The material that each submesh of the instances draws with. |
| `point` | string | `'surfaces'` | Where the pass draws: `'surfaces'`, among the surfaces of the view in the queue that the alpha mode of its material picks, or `'overlay'`, over every surface of the view without a test of depth. |
| `layers` | integer | required | The layers of the instances that the pass draws, as bits. |
| `tags` | list of strings | `{}` | The tags of the materials whose submeshes the pass draws, such as `{'water'}`, or none for every submesh of the instances of its layers. |

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the pass ends with. |

An empty name raises `A pass of 3D views needs a name.`, a `material` that is not a material raises `The option "material" of the pass "<name>" is not a material. Make materials with "graphics3d.newMaterial".`, no layer raises `The pass of 3D views "<name>" needs at least one layer of the mesh instances it draws.`, an empty tag raises `A tag of the pass of 3D views "<name>" must hold a name, such as "water".`, a name that a connected pass holds raises `Another pass of 3D views already has the name "<name>". Give the pass another name.`, and an unknown field or option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local shell = graphics3d.newMaterial({model = 'unlit', baseColor = m.color(1, 0.8, 0.2, 0.5), alphaMode = 'blend'})
local connection = graphics3d.addPass('selection', {material = shell, layers = 8}, {owner = self})
crate.layers = 1 | 8
```

### Debug drawings

A debug drawing shows lines, boxes, spheres, arrows and labels in meters over every 3D view while its drawing is on, such as the navigation mesh of `navigation3d` and the bodies of `physics3d`, as the [rendering guide](../3d/rendering.md#debug-drawings) explains. The drawings of 3D join the drawings of [`haylen.debug`](debug.md#drawings), so `debug.setDrawing`, the key of the drawings and the console turn them on and off by name.

#### graphics3d.addDebugDrawer(name, fn, options)

Adds the function as a drawer of the drawing of the name and returns the `Connection` that removes it, while a blocked connection keeps it from drawing. While the drawing is on, the renderer calls `fn(draw)` once for each 3D view of the frame with the `DebugDraw3D` of that view. The drawer leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the drawer ends with. |

An empty name raises `A debug drawing of 3D views needs a name, such as "navigation3d".`, and an unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')
local debugging = require('haylen.debug')
local m = require('haylen.math')

graphics3d.addDebugDrawer('targets', function(draw)
    for _, target in ipairs(targets) do
        draw:sphere(target.position, target.radius, m.color(1, 0.8, 0.2, 1))
        draw:arrow(target.position, target.position + target.velocity, m.color(0.2, 0.8, 1, 1), {depthTest = false})
        draw:text(target.position + m.vec3(0, target.radius, 0), target.name, m.color(1, 1, 1, 1))
    end
end, {owner = self})
debugging.setDrawing('targets', true)
```

#### graphics3d.addPickSource(name, source, options)

Adds a source of picks, which tells the inspector where the instances that the script drives stand and moves them, and returns the `Connection` that removes it, while a blocked connection keeps the inspector from asking it. The [gizmo guide](../3d/gizmos.md#places-that-a-script-or-a-plugin-keeps) explains when an app needs one. The sources answer in the order of their names, and the first one that places an instance has it. They run only in development, while the inspector picks or shows a selection. The source leaves with its owner, and without one it takes the default owner of the code that adds it.

| Field of the source | Type | Default | Meaning |
| --- | --- | --- | --- |
| `place` | function | required | The function `place(instance)`, which returns a table with where the `MeshInstance3D` stands, or `nil` for an instance that the source does not drive. |
| `move` | function | none | The function `move(instance, transform)`, which takes the `Mat4` that a drag of the gizmo left, in the space of the parent. Without it the gizmo offers no drag, and the inspector says why. |

| Field of the table of `place` | Type | Default | Meaning |
| --- | --- | --- | --- |
| `transform` | `Mat4` | required | Where the instance stands in the space of its parent. |
| `parent` | `Mat4` | the space of the world | The matrix of the space that holds the instance. |

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the source ends with. |

An empty name raises `A source of picks of 3D views needs a name.`, a name that a connected source holds raises `Another source of picks of 3D views already has the name "<name>". Give the source of picks another name.`, a source without `place` raises `The source of picks "<name>" needs a function in "place", which tells where an instance stands.`, and an unknown field or option raises `Unknown option "<key>".` A `place` that returns something else fails the frame with `The function "place" of the source of picks "<name>" must return a table with the "transform" of the instance, or nil for an instance that it does not place.`, a table without a `transform` with `The table that "place" of the source of picks "<name>" returns needs a "transform", the matrix of the instance in the space of its parent.`, and a matrix that projects with `The source of picks "<name>" must place an instance by affine matrices, whose last row is 0, 0, 0 and 1. Give the identity matrix as the parent of an instance in the space of the world.`

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

graphics3d.addPickSource('boats', {
    place = function(instance)
        return instance == boat.instance and {transform = m.compose(boat.position, boat.rotation)} or nil
    end,
    move = function(_, transform)
        boat.position = transform:column(4):xyz()
    end,
}, {owner = self})
```

#### graphics3d.debugDraw

The [`DebugDraw3D`](#debugdraw3d) that code fills at any moment, in an update, a callback or the drawing of a scene, instead of in a drawer. Its lines and labels show in every 3D view of the next frame that ends, whichever drawings are on, and leave after that frame or once the seconds of their option `duration` are over, which count real time and also run while the app is paused.

```lua
local hit = world:raycast(m.ray3d(muzzle, aim))
if hit then
    graphics3d.debugDraw:arrow(muzzle, hit.point, m.color(1, 0.3, 0.2, 1), {duration = 2})
    graphics3d.debugDraw:text(hit.point, string.format('%.1f m', hit.distance), m.color(1, 1, 1, 1), {duration = 2})
end
```

### Tone mappings

A tone mapping takes the light of a view to the colors of the screen in the output color space of its camera, as the [post-processing guide](../3d/post-processing.md#tone-mappings-of-an-app) explains. The renderer offers `'agx'`, `'aces'`, `'reinhard'`, `'cineon'`, `'neutral'` and `'none'`, and an app or a plugin adds its own from a shader source that includes `haylen/3d/output3d.glsl`.

#### graphics3d.addToneMapping(name, shader, options)

Offers the tone mapping of the `Shader`, which the tooling compiled from a source that includes `haylen/3d/output3d.glsl`, to the cameras of 3D views under the name, and returns the `Connection` that removes it. The tone mapping leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the tone mapping ends with. |

An empty name raises `A tone mapping of 3D views needs a name.`, a name that a connected tone mapping holds, such as `'agx'`, raises `Another tone mapping of 3D views already has the name "<name>". Give the tone mapping another name.`, a shader that is no tone mapping raises `The shader of the tone mapping of 3D views "<name>" holds no variant of one program with the features of a color table, an automatic exposure, added light, a layer of a pair of eyes and the light of surfaces without tone mapping. Compile a source that includes "haylen/3d/output3d.glsl", which makes the thirty-two variants of a tone mapping.`, and an unknown option raises `Unknown option "<key>".`

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local connection = graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'), {owner = self})
camera.post = {toneMapping = 'soft', toneSettings = m.vec4(1.5, 0, 0, 0)}
```

### Antialiasing

An antialiasing smooths the edges of a view after its samples resolve, before its light reaches its destination, as the [rendering guide](../3d/rendering.md#antialiasing) explains. The renderer offers `'temporal'`, which gathers samples over frames, `'fxaa'`, which smooths the edges of one frame, and `'smaa'`, which turns the stairs of one frame back into lines, each with its default options. Every antialiasing has the method `antialiasing:support()`, which returns how it runs on this device as `effect:support()` does.

#### graphics3d.addAntialiasing(name, antialiasing, options)

Offers the antialiasing, a `TemporalAntialiasing3D`, an `Fxaa3D`, a `Smaa3D` or an [`AntialiasingMaterial3D`](#antialiasingmaterial3d) of a shader of the app, to the cameras of 3D views under the name and returns the `Connection` that removes it. Another value raises an argument error that names an antialiasing of 3D views. The antialiasing leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the antialiasing ends with. |

An empty name raises `An antialiasing of 3D views needs a name.`, a name that a connected antialiasing holds, such as `'temporal'`, raises `Another antialiasing of 3D views already has the name "<name>". Give the antialiasing another name.`, and an unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local steady = graphics3d.newTemporalAntialiasing({feedback = 0.95})
graphics3d.addAntialiasing('steady', steady, {owner = self})
camera.antialiasing = 'steady'
```

### Effects of the lens

An effect of the lens runs on the light of a view after its antialiasing and after its automatic exposure measured it, and an effect of the scene, the light shafts, before its antialiasing, each in the order that the `effects` of the [`post`](#the-post-chain) of its camera name it, with the settings that the camera gives it there or its own options, as the [post-processing guide](../3d/post-processing.md#effects-of-the-lens) explains. The [post materials](#postmaterial3d) of the app run at the stage that each names, those of the display and the output after the tone mapping. The renderer offers `'bloom'`, `'lensFlares'`, `'lightShafts'`, `'depthOfField'`, `'motionBlur'`, `'radialBlur'`, `'lens'`, `'flashReduction'` and `'colorVision'` with their default options, the last two at the stage of the display. Every effect of the lens has the method `effect:support()`, which returns how it runs on this device as `effect:support()` of the effects of the screen does.

#### graphics3d.addPostEffect(name, effect, options)

Offers the effect, a `Bloom3D`, a `LensFlares3D`, a `LightShafts3D`, a `Lens3D`, a `DepthOfField3D`, a `MotionBlur3D`, a `RadialBlur3D`, a `ColorVision3D`, a `FlashReduction3D`, one of the stylized effects from `EdgeLines3D` to `Afterimage3D`, a `PostMaterial3D` or an effect of a plugin, to the cameras of 3D views under the name and returns the `Connection` that removes it. Another value raises an argument error that names an effect of the lens of 3D views. The effect leaves with its owner, and without one it takes the default owner of the code that adds it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the default owner | The owner that the effect ends with. |

An empty name raises `An effect of the lens of 3D views needs a name.`, a name that a connected effect of the lens holds, such as `'bloom'`, raises `Another effect of the lens of 3D views already has the name "<name>". Give the effect of the lens another name.`, and an unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local soft = graphics3d.newBloom({intensity = 0.08})
graphics3d.addPostEffect('softGlow', soft, {owner = self})
camera.post = {effects = {'softGlow'}}
```

## Camera3D

A point of view in the world, which looks along its negative `z` axis with `y` up. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | `Vec3` | `(0, 0, 0)` | Where the camera stands, in meters. What draws or looks through a camera whose position is not finite raises `The position of a camera must hold finite numbers.` |
| `rotation` | `Quat` | identity | How the camera turns, whatever the length of the quaternion. What draws or looks through a camera whose rotation is of length 0 or not finite raises `The rotation of a camera must be a finite quaternion longer than 0.` |
| `projection` | string | `'perspective'` | `'perspective'`, `'orthographic'`, `'frustum'` or `'screen'`, which looks through the `screen` from the `position` and faces it, whatever the `rotation`. |
| `fieldOfView` | number | `math.pi / 3` | The angle a perspective spans along `fovAxis`, in radians, above 0 and below pi. |
| `fovAxis` | string | `'vertical'` | `'vertical'` or `'horizontal'`, the axis that keeps the field of view, the orthographic size and the sensor while the aspect changes. |
| `orthographicSize` | number | `10` | The meters an orthographic view spans along `fovAxis`, above 0. |
| `edges` | table | `left` and `bottom` of `-math.pi / 4`, `right` and `top` of `math.pi / 4` | The angles `left`, `right`, `bottom` and `top` of a frustum, from the direction the camera looks along. A table that leaves an edge out keeps its angle. |
| `nearPlane` | number | `0.1` | The distance in meters of the nearest things the camera draws. |
| `farPlane` | number | `1000` | The distance in meters of the farthest things the camera draws, which a perspective may take as `math.huge` unless `logarithmicDepth` is `true`. |
| `logarithmicDepth` | boolean | `false` | Whether the depth of the view grows with the logarithm of the distance from `nearPlane` to a finite `farPlane`, as the [guide](../3d/cameras.md#depth) explains. An `orthographic` camera keeps the depth of its projection, which already runs evenly along the distance, and takes any planes. A view with a far plane that does not lie past a near plane above 0 raises `A camera with logarithmic depth needs a near plane above 0 meters and a finite far plane past it, where its view ends.`, and one with an `obliquePlane` raises `A camera with logarithmic depth cannot take an oblique plane, since logarithmic depth replaces the depth that the oblique plane clips with.` |
| `physical` | table or `nil` | `nil` | A physical camera with `focalLength`, `sensor`, `aperture`, `shutterTime` and `iso`, whose defaults and meaning the [guide](../3d/cameras.md#physical-cameras) lists, and which gives the field of view and the exposure. `nil` takes `fieldOfView` and `exposure` back. |
| `exposure` | number | `1` | The factor that light takes on its way to the screen without a physical camera, above 0. |
| `autoExposure` | table or `nil` | `nil` | The automatic exposure of the view, with `minStops`, `-4`, and `maxStops`, `4`, the range around `exposure` that it stays in, `compensation`, `0`, the stops it adds to middle gray, and `speedUp`, `3`, and `speedDown`, `1`, the stops each second it moves toward a brighter and a darker image, as [automatic exposure](../3d/post-processing.md#automatic-exposure) describes. A table takes the defaults for what it leaves out, and `nil` turns it off. |
| `post` | table | no effects of the lens, `'agx'` and no grading | The post chain of the view, from its light to the colors it writes: the effects of the lens that it runs, its tone mapping and the grading of its colors, as [the post chain](#the-post-chain) lists. It reads and writes as one table, so a change of one key writes the whole table back, and a table takes the defaults for what it leaves out, while `nil` takes them all back. |
| `obliquePlane` | `Plane3D` or `nil` | `nil` | A plane of the world that replaces the near plane, which faces away from the camera. A view that ends before the plane shows only its background. |
| `clipPlanes` | list of [`Plane3D`](math.md#plane3d) | `{}` | The planes of the world that cut everything the camera sees, at most 8 with those of the material of a surface, as the [guide](../3d/cameras.md#clip-planes) explains. A list that the property gives is a copy, so a change takes effect once the list is set again. A longer list raises `At most 8 clip planes cut a surface, not <count>.` |
| `clipMode` | string | `'union'` | How the planes of the list cut: `'union'` cuts a point behind any of them, `'intersection'` only a point behind all of them. |
| `viewport` | `Rect2D` | `{x = 0, y = 0, width = 1, height = 1}` | The part of the destination the view covers, from 0 to 1 on each axis. It may reach past the edges, and the view then draws only the part inside the destination. |
| `scissor` | `Rect2D` or `nil` | `nil` | The part of the destination outside which the view draws nothing, the viewport when `nil`. It may reach past the edges too. |
| `layers` | integer | `0xFFFFFFFF` | The layers the camera sees, as bits. |
| `clear` | string | `'color'` | `'color'`, `'image'`, `'environment'`, `'depth'` or `'none'`, what the view holds before it draws, as the [guide](../3d/cameras.md#what-a-view-clears) explains. A camera that clears to `'image'` without a background image raises `A camera that clears to an image needs a background image. Set the image of its background, or clear to a color.` when it draws, and one that clears to `'environment'` without an environment of its own or of its world raises `A 3D camera that clears to the environment needs an environment, of its own or of the world it draws. Give the camera or the world an environment, or clear to a color.` |
| `clearColor` | `Color` | black | The color that `'color'`, `'image'` and `'environment'` clear to. A color that is not finite raises `The "clearColor" of a camera must be a color of finite numbers.` when the camera draws. |
| `background` | table | no image, `fit` of `'cover'` and `intensity` of `1` | The background image that `'image'` shows behind the surfaces of the view: `image`, a flat texture, `fit`, `'stretch'`, `'cover'` or `'contain'`, `intensity`, the factor of its light, 0 or more, `transform`, a `Mat3` that takes the texture coordinates of the fitted image to those that it is read at, the identity by default, `depth`, a flat texture of the distances in meters of what the image shows, which the view writes into its depth before its surfaces, and `depthTransform`, a `Mat3` that takes the texture coordinates of the view to those that the depth is read at, the identity by default, `projection`, `'flat'` for an image fitted to the view, or `'equirect360'` and `'equirect180'` for a panorama of the whole turn or of the half turn in front around the view, `'flat'` by default, `layout`, `'mono'`, `'sideBySide'` or `'topAndBottom'`, how a stereo image gives each eye its half, `'mono'` by default, and `rotation`, the turn of a panorama around the up axis in radians, counter-clockwise seen from above, `0` by default, as the [guide](../3d/cameras.md#panoramas-around-the-view) explains. A table takes the defaults for what it leaves out, and `nil` takes them all back. An image of another kind raises `The background image of a camera must be a flat texture, not one of the kind "<kind>".`, a depth of another kind raises `The depth of the background of a camera must be a flat texture, not one of the kind "<kind>".`, an image or a depth in a format that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter) raises `The background image of a camera is filtered, and this device samples the format "<format>" only without filtering. ...` or the same sentence about `The depth of the background of a camera`, another intensity raises `The intensity of the background of a camera must be a finite number of at least 0.`, a transform whose last row is not 0, 0, 1 raises `The transforms of the background of a camera must be 2D affine transforms of finite numbers, whose last row is 0, 0, 1.`, a rotation that is not a finite number raises `The rotation of the background of a camera must be a finite number of radians.`, and a panorama with a depth raises `A panorama in the background of a camera takes no depth, which only a flat image of the view takes. Take the depth away, or make the background flat.` A camera with logarithmic depth that draws a background with a depth raises `A camera with logarithmic depth takes no depth of its background. Turn its logarithmic depth off, or take the depth of its background away.`, and one with an oblique plane raises `A camera with an oblique plane takes no depth of its background, since the oblique plane bends the depth that the distances of the background turn into. Take the oblique plane or the depth of its background away.` |
| `environment` | [`Environment3D`](lighting3d.md#environment3d) or `nil` | `nil` | The environment of the view, which wins over the environment of the world it draws, as the [environment guide](../3d/environment.md) explains. |
| `fog` | [`Fog3D`](lighting3d.md#fog3d) or `nil` | `nil` | The fog of the view, which wins over the fog of the world it draws, as the [fog guide](../3d/fog.md#a-fog-of-one-camera) explains. |
| `occlusionCulling` | boolean | `true` | Whether the view skips the instances and the copies that lie behind [occluders](../3d/performance.md#occluders) and large opaque surfaces, whose image is the same without it. |
| `lodFadeDuration` | number | `0.25` | The seconds in which an instance goes from one [level of detail](../3d/performance.md#how-a-level-changes) to another, or `0` to change it at once. A value that is no finite number of 0 or more raises `The seconds in which the levels of detail of a camera change must be a finite number of 0 or more.`. |
| `depthPrepass` | boolean | `false` | Whether the view draws the depth of its opaque surfaces before it lights them, as the [rendering guide](../3d/rendering.md#depth-prepass) explains. |
| `transparency` | string | `'sorted'` | How the view draws its blended surfaces that write no depth: `'sorted'` from back to front, or `'weighted'` in any order, mixed by their alpha and their distance, as the [materials guide](../3d/materials.md#weighted-transparency) explains. |
| `debugView` | string | `'none'` | What the view shows in place of the light of its surfaces, one of the names of [`graphics3d.setDebugView`](#graphics3dsetdebugviewname), or `'none'` for the debug view of every camera. |
| `jitter` | `Vec2` | `(0, 0)` | The offset of the view in pixels, right and down, to which an antialiasing that gathers samples over frames adds its own. A view that draws with a jitter that is not finite raises `The jitter of a camera must hold finite numbers of pixels.` |
| `antialiasing` | string or `nil` | `nil` | The name of the antialiasing that smooths the edges of the view after its samples resolve: `'temporal'`, `'fxaa'`, `'smaa'` or one that [`graphics3d.addAntialiasing`](#graphics3daddantialiasingname-antialiasing-options) added, as the [rendering guide](../3d/rendering.md#antialiasing) explains, or `nil` for none. A name that no antialiasing holds raises `No antialiasing of 3D views has the name "<name>". Add the antialiasing with "addAntialiasing" before a camera names it.` when the camera draws. |
| `samples` | integer or `nil` | `nil` | The samples of each pixel of the view, 1, 2, 4 or 8, which smooth the edges of surfaces, or `nil` for those of the [quality](#graphics3dquality) of the moment, which the camera follows when the quality changes. A quality that leaves the count to the device gives 4 where the device draws 4, and 1 under an `antialiasing` that gathers samples over frames, such as `'temporal'`. A count past the most that the device draws takes the most. Another count raises `The samples of a camera must be 1, 2, 4 or 8.`. |
| `resolutionScale` | number | `1` | How many pixels the view draws against the pixels of its area, from 0.25 to 4: above 1 it averages them down as supersampling does, and below 1 it enlarges them by the `upscaling`, as the [rendering guide](../3d/rendering.md#resolution-scale) explains. Another value raises `The resolution scale of a camera must be a number from 0.25 to 4.`, and a view that the scale takes past the largest image of the device raises `A 3D view of <width> by <height> pixels at the resolution scale <scale> draws <width> by <height> pixels, more than this device holds in an image, <size> pixels on a side. Lower the resolution scale of the camera.` when it draws. |
| `renderHeight` | integer or `nil` | `nil` | The height in pixels that the view draws whatever the size of its area, in place of the `resolutionScale`, with the width at the same scale, such as `180` for [pixel art in 3D](../3d/rendering.md#pixel-art-in-3d). A value below 1 raises `The render height of a camera must be a whole number of pixels of 1 or more.` |
| `dynamicResolution` | boolean or `nil` | `nil` | Whether the view follows the scale of the [adaptive quality](../3d/rendering.md#adaptive-quality), or `nil` for a view on the screen alone. A view with a `renderHeight` never follows it. |
| `upscaling` | string | `'linear'` | How a view that draws fewer pixels than its area comes to the size of its area: `'linear'` stretches it, `'sharp'` rebuilds its edges and sharpens it, `'temporal'` gathers its detail over the frames through the antialiasing of the camera, and `'nearest'` shows each pixel as a square, as the [rendering guide](../3d/rendering.md#upscaling) compares. A view of a camera with `'temporal'` and no `antialiasing` raises `The upscaling "temporal" of a 3D camera gathers the samples of its antialiasing, and the camera names none. Set its "antialiasing" to "temporal", or name another upscaling.`, and one whose antialiasing does not upscale raises `The antialiasing "<name>" does not take a 3D view to the size of its area, which the upscaling "temporal" of its camera asks for. Name an antialiasing that does, such as "temporal", or another upscaling.` |
| `sharpness` | number | `0.5` | How much contrast of fine detail the upscalings `'sharp'` and `'temporal'` bring back, from 0 to 1. Another value raises `The sharpness of a camera must be a number from 0 to 1.` |
| `variableRateShading` | boolean | `false` | Whether the opaque lit surfaces shade once for two or four pixels in the tiles where nobody sees it, as the [variable rate shading](../3d/rendering.md#variable-rate-shading) describes. A device without it shades every pixel. |
| `shadingRateContrast` | number | `0.05` | The largest share of the light between two neighbor pixels that one shading may lose with `variableRateShading`, from 0 to 1. Another value raises `The contrast of the shading rates of a camera must be a number from 0 to 1.` |
| `pathTracing` | table or `nil` | `nil` | The [path tracing](../3d/path-tracing.md) of the views of the camera, with `samples`, `512`, `bounces`, `8`, `denoise`, `true`, and `frameTime`, `0.033` seconds, or `nil` for views that draw their surfaces. A table takes the defaults for what it leaves out, and reading the property returns a copy. Samples outside 1 to 65536 raise `The samples of the path tracing of a camera must be a whole number from 1 to 65536.`, bounces outside 1 to 32 raise `The bounces of the path tracing of a camera must be a whole number from 1 to 32.`, a frame time that is not above 0 raises `The frame time of the path tracing of a camera must be a finite number of seconds above 0, such as 0.033.`, and an unknown key raises `Unknown option "<key>".`. |
| `colorFormat` | string or `nil` | `nil` | The format of the image that the view draws its light into: `'rgba16Float'`, half floats with alpha, `'rg11B10Float'`, packed floats without alpha at half the memory, so the view covers what lies under it, or `'rgba8Srgb'`, 8 bits that keep the light compressed as `x / (1 + x)`, where opaque surfaces take the colors of floats while translucent surfaces and the edges that samples smooth mix the compressed light, so a translucent surface over bright light comes out darker, as the [rendering guide](../3d/rendering.md#color-formats) measures. `nil` takes the format of [`graphics3d.colorFormat`](#graphics3dcolorformat). Another format raises `A camera draws its light into "rgba16Float", "rg11B10Float" or "rgba8Srgb", not into "<format>".`, and a format the device does not draw, blend and filter raises `This device draws no 3D views into "<format>". Leave the color format of the camera unset for the format the device draws, "<format>".` when the camera draws. |
| `outputColorSpace` | string | `'srgb'` | The colors that the view writes into its destination: `'srgb'`, `'displayP3'` with the wider primaries of Display P3 and the curve of sRGB, or `'linear'` without the curve, as the [rendering guide](../3d/rendering.md#output-color-space) explains. |
| `screen` | table | a screen of 1.6 by 0.9 meters around the origin that faces positive `z` | The corners `lowerLeft`, `lowerRight` and `upperLeft` of the rectangle of a `'screen'` projection, in meters. A table that leaves a corner out keeps its place. Corners that do not form a rectangle raise `The corners of the screen of a camera must be finite points of a rectangle, the lower right and the upper left apart from the lower left at a right angle.` |
| `effects` | table | `{}` | The names of the effects of the screen that the view runs on its surfaces, in order, such as `'ambientOcclusion'`, as the [post-processing guide](../3d/post-processing.md#effects-of-the-screen) explains. A name that no effect holds raises `No effect of 3D views has the name "<name>". Add the effect with "addEffect" before a camera names it.` when the camera draws, and a camera with effects and an `obliquePlane` raises `A camera with effects cannot take an oblique plane, since the oblique plane bends the depth that the effects read the distance of each surface from.` |
| `parameters` | table | `{}` | The parameters of the views of the camera, a table of values for each collection by its name, such as `{reveal = {reveal_sphere = {0, 1, 0, 2}}}`, which the blocks `view_<collection>` of shaders read, as the [surface shaders guide](../3d/surfaces.md#parameters-that-materials-share) explains. Setting it replaces every collection, while [`camera:updateParameters`](#cameraupdateparametersname-values) changes one. |
| `stereo` | table or `nil` | `nil` | The eyes of a stereo camera, `eyeSeparation`, `0.064`, and `convergence`, `2`, in meters, the `layout` that `graphics3d.render` lays them out by on the display, `'sideBySide'`, `'topAndBottom'`, `'anaglyph'`, `'parallaxBarrier'`, `'interlacedLines'` or `'lenses'`, `'sideBySide'` by default, and `swapEyes`, `false`, which gives the right eye the place of the left one, whose meaning the [guide](../3d/cameras.md#stereo) explains. The layout `'lenses'` reads the table `lenses` of a [phone viewer](../3d/cameras.md#phone-viewers): `displayWidth`, `0.14`, `separation`, `0.064`, `height`, `0`, and `displayDistance`, `0.039`, in meters, `fieldOfView`, 100 degrees in radians, `distortion`, `m.vec2(0.34, 0.55)`, and `aberration`, `m.vec2(0, 0)`, with another key raising `Unknown option "<key>".`. A table that leaves a field out takes its default, and `nil` makes the camera see with one eye. A value that is not above 0 raises `The eye separation and the convergence of a stereo camera must be finite numbers of meters above 0.` |
| `stereoEye` | string | `'left'` | The eye, `'left'` or `'right'`, that a camera without `stereo` sees for, which picks the half of a stereo image of its background and of the materials it draws, such as the camera of the right eye of a headset, as the [guide](../3d/cameras.md#panoramas-around-the-view) explains. A stereo camera gives each of its views the eye that the view shows. |

These properties are read-only:

| Property | Type | Meaning |
| --- | --- | --- |
| `forward` | `Vec3` | The direction the camera looks along. |
| `right` | `Vec3` | The right axis of the camera. |
| `up` | `Vec3` | The up axis of the camera. |
| `worldMatrix` | `Mat4` | The placement of the camera in the world. |
| `viewMatrix` | `Mat4` | The matrix that takes the world into the space of the camera. |

A value that a check refuses raises its sentence:

- `The field of view of a camera must be an angle above 0 and below pi radians.`
- `The orthographic size of a camera must be a finite number of meters above 0.`
- `The exposure of a camera must be a finite number above 0.`
- `The viewport and the scissor of a camera must be rectangles of finite numbers with a width and a height above 0.`
- `The focal length, the sensor, the aperture, the shutter time and the ISO of a physical camera must be finite numbers above 0.`
- `The white point of a camera must be a finite number of 1 or more.`
- `The stops of the automatic exposure of a camera must be finite numbers, with the least at most the most.`
- `The speeds of the automatic exposure of a camera must be finite numbers of stops each second above 0.`
- `The temperature of the grading of a camera must be from 1667 to 25000 kelvin.`
- `The tint of the grading of a camera must be from -1 to 1, and its hue a finite number of radians.`
- `The saturation and the brightness of the grading of a camera must be finite numbers of 0 or more, and its contrast a finite number above 0.`
- `The lift of the grading of a camera must be finite, its gamma above 0 and its gain 0 or more on each channel.`
- `The strength of the color table of the grading of a camera must be from 0 to 1.`
- `The color table of the grading of a camera must be a volume texture with as many slices as its side, as the asset "colorLut" makes it.`
- `The color table of the grading of a camera is filtered, and this device samples the format "<format>" only without filtering. ...`, for a texture that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter).

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local left = graphics3d.newCamera({viewport = {x = 0, y = 0, width = 0.5, height = 1}})
local right = graphics3d.newCamera({viewport = {x = 0.5, y = 0, width = 0.5, height = 1}, clearColor = m.color(0.1, 0.1, 0.2)})
```

The methods that take a point of the screen work in a destination, which is the visible design area of the screen unless the call names a `Rect2D` as its last argument, such as `{x = 0, y = 0, width = 512, height = 512}` for the pixels of a render target.

### The post chain

The table of the `post` of a camera has these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `effects` | table | `{}` | The names of the effects of the lens that the view runs on its light, the effects of the scene before its antialiasing, those of the lens after it and those of the display and the output after its tone mapping, each in order, such as the built-in `'bloom'`, `'lensFlares'`, `'lightShafts'`, `'depthOfField'`, `'motionBlur'`, `'radialBlur'`, `'lens'`, `'flashReduction'` and `'colorVision'`, as the [post-processing guide](../3d/post-processing.md#effects-of-the-lens) explains. A name that no effect of the lens holds raises `No effect of the lens of 3D views has the name "<name>". Add the effect with "addPostEffect" before a camera names it.` when the camera draws. |
| `toneMapping` | string | `'agx'` | The name of the tone mapping that takes the light of the view to the colors of the screen: `'agx'`, `'aces'`, `'reinhard'`, `'cineon'`, `'neutral'` or `'none'`, which keeps exact colors and clips the light at 1 unless the view writes `linear` colors, as the [post-processing guide](../3d/post-processing.md#tone-mapping) explains, or one that [`graphics3d.addToneMapping`](#graphics3daddtonemappingname-shader-options) added. |
| `toneSettings` | `Vec4` | `(0, 0, 0, 0)` | Four numbers that the tone mapping of the view reads as `tone_settings`, such as the settings of a tone mapping of the app. |
| `agxLook` | string | `'base'` | The look of `'agx'`: `'base'`, `'punchy'` with more contrast and saturation, or `'golden'` with warm highlights and calmer colors. |
| `whitePoint` | number | `4` | The light that `'reinhard'` takes to white, 1 or more. |
| `grading` | table | changes nothing | The grading of the colors of the view, with `temperature`, `tint`, `hue`, `saturation`, `contrast`, `brightness`, `lift`, `gamma`, `gain`, `lut`, a color table of the asset type `colorLut`, and `lutStrength`, as [color grading](../3d/post-processing.md#color-grading) describes. A table takes the defaults for what it leaves out, and `nil` takes them all back. |
| the name of an effect | table | the own options of the effect | The settings that the camera gives an effect that `effects` names, which the effect draws the views of this camera with in place of its own options, so cameras share one effect with settings of their own. The keys are the options of the class of the effect, such as those of [`graphics3d.newBloom`](#graphics3dnewbloomoptions) for `'bloom'`, and a table takes the defaults of those options for what it leaves out. The keys of a [`PostMaterial3D`](#postmaterial3d) are the uniforms and textures of its shader, and a table takes the values of the material for what it leaves out. The effect reads them when the table is set, so a key it does not take raises `Unknown option "<key>".` and a value it refuses raises `The settings of the effect "<name>" in "post" are refused.` with the sentence of the effect. The key `mask` holds the [mask](#masks-of-the-post-chain) of the pixels the effect changes, and a table with a mask alone leaves the effect with its own options. |

An effect name that is a key of the post chain itself raises `The effect "<name>" has the name of a key of "post". Add the effect with "addPostEffect" under another name.`, a table under a name that `effects` does not name raises `The settings "<name>" of "post" are for an effect that "effects" does not name. Name the effect in "effects" to give it settings.`, another unknown key raises `Unknown option "<key>".`, and settings for a name that no effect of the lens holds raise `No effect of the lens of 3D views has the name "<name>". Add the effect with "addPostEffect" before a camera gives it settings.` An effect of a plugin takes its settings from Lua once its plugin adds its class with `lua::PostEffects3D::add`, as [effects of the lens of plugins](../3d/post-processing.md#effects-of-the-lens-of-plugins) describes, and settings for one whose plugin gave them no Lua table raise `The effect of the lens "<name>" takes no settings from Lua, since its plugin gives them no Lua table.`

```lua
local graphics3d = require('haylen.graphics3d')

local hero = graphics3d.newCamera({post = {effects = {'bloom'}, bloom = {intensity = 0.2, threshold = 1}, toneMapping = 'aces'}})
local map = graphics3d.newCamera({post = {effects = {'bloom'}, toneMapping = 'none'}})

local post = hero.post
post.agxLook = 'punchy'
post.toneMapping = 'agx'
hero.post = post
```

### Masks of the post chain

The table of an effect in the `post` of a camera takes `mask`, so the effect changes only some pixels, such as a glow on the lamps alone or a blur on everything but the hero. A pixel belongs to the mask when its nearest opaque or masked surface is an instance whose `layers` share a bit with the layers of the mask and, when the mask names a `stencil`, whose `stencil` equals it. The edges of the mask keep the antialiasing of the view, and the effect mixes its result with what it read by the mask, so the pixels outside it keep their light or colors. Effects that name the same layers and stencil share one mask. The [post-processing guide](../3d/post-processing.md#masks-of-effects) explains how a view draws them.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `layers` | integer | every layer | The layers of the instances that the mask covers, as bits. |
| `stencil` | integer | none | The stencil, from 0 to 255, that the instances of the mask must hold, or none to take any stencil. |
| `invert` | boolean | `false` | Whether the effect changes the pixels that the mask leaves out instead of those it covers. |

A mask that is not a table raises `The mask of the effect "<name>" in "post" must be a table with "layers", "stencil" and "invert".`, and an unknown key raises `Unknown option "<key>".`. A device that samples no depth image of 3D views runs no masked effect, and the log says so once for each effect.

```lua
local graphics3d = require('haylen.graphics3d')

local lamp = world:add({mesh = lampMesh, materials = {glass}, layers = 2, stencil = 1})
graphics3d.addPostEffect('glow', graphics3d.newBloom({intensity = 0.4}), {owner = self})
camera.post = {effects = {'glow'}, glow = {mask = {layers = 2, stencil = 1}}}
```

### graphics3d.newCamera(options)

Returns a new [`Camera3D`](#camera3d), which starts from the camera of the `graphics3d` section of `haylen.json` with the antialiasing and the resolution scale of the [quality](#graphics3dquality) of the moment, as the [rendering guide](../3d/rendering.md#the-camera-of-the-app) explains. The table `options` is optional and takes every property of a camera, with its checks, and `target`, a point that the camera turns to look at once it stands at its `position`. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), target = m.vec3(0, 1, 0), fieldOfView = math.rad(50)})
print(camera.projection) -- perspective
```

### camera:lookAt(target, up)

Turns the camera to look at the `Vec3` `target`, with its up axis as close to `up`, `m.up()` by default, as it can. A target at the position of the camera raises `A camera cannot look at its own position, so the point it looks at must lie apart from it.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(4, 3, 4)})
camera:lookAt(m.vec3(0, 0, 0))
```

### camera:shiftOrigin(offset)

Moves the position of the camera, its oblique plane, its clip planes and the screen of a `'screen'` projection to an origin moved by `offset`, a [`DVec3`](math.md#dvec3), so the camera shows what it showed. A camera that the app places itself moves this way in a listener of [`originShifted`](events.md#3d-nodes). The camera of a `camera3d` component follows its node.

```lua
events.on('originShifted', function(event)
    self.camera:shiftOrigin(event.offset)
end, {owner = self})
```

### camera:updateParameters(name, values)

Updates the parameters of the views of the camera of the collection `name`, which the uniform blocks `view_<name>` of shaders read, with the values of [`graphics3d.setParameters`](#graphics3dsetparametersname-values). The uniforms that `values` leaves out keep their values. The property `parameters` of the camera holds every collection.

```lua
camera:updateParameters('reveal', {reveal_sphere = {player.x, player.y + 1, player.z, 2}})
print(camera.parameters.reveal.reveal_sphere[4]) -- 2
```

### camera:removeParameters(name)

Takes a collection of the camera away, so the blocks that read it hold zeros, and returns whether it was there.

```lua
print(camera:removeParameters('reveal')) -- true
```

### camera:cut()

Starts the history of the views of the camera over in the next frame they draw, as after a cut to another shot, so temporal antialiasing and the effects of the screen take nothing from the frames before. A change of the size of a view starts its history over by itself.

```lua
camera.position = m.vec3(0, 20, 0)
camera:lookAt(m.vec3(0, 0, 0))
camera:cut()
```

### camera:pathTracingProgress(world)

Returns how far the image that a camera with `pathTracing` shows of the render world `world` is, or `nil` for a camera without it. The table holds the `state`, the `samples` that every pixel holds, the `total` that the image gathers and, for a view that cannot trace, the `reason` as a sentence. The `state` is `'preparing'` until the image starts, also as soon as the world or the camera changed and before a frame draws the change, `'tracing'` while it gathers and smooths its paths, `'done'` once it is finished and `'unsupported'` for a device or a camera that cannot trace, as the [path tracing guide](../3d/path-tracing.md#how-the-image-gathers) explains.

```lua
camera.pathTracing = {samples = 1024}

local progress = camera:pathTracingProgress(world)
print(progress.state, progress.samples / progress.total)
```

### camera:project(point, destination)

Returns three numbers: the `x` and `y` where the `Vec3` `point` lands in the destination, and its distance in meters in front of the camera, which is negative behind it. A point level with a camera that is not orthographic, at a distance of 0, lands at no finite place, so check the distance before you draw at the point.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
local x, y, depth = camera:project(m.vec3(0, 1, 0))
```

### camera:unproject(x, y, depth, destination)

Returns the `Vec3` of the world that lands on `x` and `y` of the destination at `depth` meters in front of the camera.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
local point = camera:unproject(100, 80, 10)
```

### camera:ray(x, y, destination)

Returns the [`Ray3D`](math.md#ray3d) that the camera sees through `x` and `y` of the destination, from the near plane and without an end.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 5, 10), target = m.vec3(0, 0, 0)})
local ray = camera:ray(input.mousePosition())
```

### camera:frustum(rect, destination)

Returns the [`Frustum3D`](math.md#frustum3d) that the camera sees through the `Rect2D` `rect` of the destination, such as the rectangle that a person drags around what to select, which [`world:queryFrustum`](#worldqueryfrustumfrustum-options) takes. A rectangle without area raises `The rectangle that a camera looks through needs a width and a height above 0.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 5, 10), target = m.vec3(0, 0, 0)})
local left = camera:frustum(m.rect2d(0, 0, 400, 600), m.rect2d(0, 0, 800, 600))
print(left:contains(m.vec3(-1, 0, 0))) -- true
```

### camera:viewArea(destination)

Returns the `Rect2D` of the destination that the viewport of the camera covers, in the units of the destination.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({viewport = {x = 0.5, y = 0, width = 0.5, height = 1}})
print(camera:viewArea({x = 0, y = 0, width = 800, height = 600}).x) -- 400.0
```

### camera:projectionMatrix(width, height)

Returns the `Mat4` projection of a view of `width` by `height` pixels, with the oblique plane and the jitter, in the range and direction of depth of the GPU device that draws the app, as the [depth section](../3d/cameras.md#depth) of the guide describes. A camera in front of its oblique plane raises `An oblique near plane must face away from the camera, so the camera must lie behind the plane.`, and a view that ends before the plane raises `An oblique near plane must cross the view before its far end.`

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera()
local projection = camera:projectionMatrix(1920, 1080)
```

### camera:verticalFieldOfView(aspect)

Returns the angle in radians that a perspective spans from its bottom to its top in a view of the `aspect`, the width over the height, from its field of view or its physical camera.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({fovAxis = 'horizontal', fieldOfView = math.rad(90)})
print(camera:verticalFieldOfView(16 / 9))
```

### camera:appliedExposure()

Returns the exposure that light takes on its way to the screen: the one of the physical camera when the camera has one, and `exposure` otherwise.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera()
camera.physical = {}
print(camera:appliedExposure())
```

### camera:ev100()

Returns the exposure value at ISO 100 of the physical camera, from its aperture, shutter time and sensitivity, or `nil` for a camera without one. A scene under the sun reads about 15, and a room lit by lamps about 7, so an app compares the light of the camera with the light of its scene.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera()
camera.physical = {aperture = 2.8, shutterTime = 1 / 60, iso = 800}
print(camera:ev100())
```

### camera:audioListener()

Returns the listener of audio that hears from the camera, as the table that [`audio.setListener`](audio.md#audiosetlistenerlistener) takes: at the `position` of the camera, with its `forward` and its `up`, so the voices of the world sound where the view shows them. Its `velocity` is zero, so an app that wants the Doppler effect to hear the camera move sets the velocity itself.

```lua
local audio = require('haylen.audio')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics3d.newCamera({position = {0, 1.7, 4}})
    end,
    update = function(self, dt)
        audio.setListener(self.camera:audioListener())
    end,
})
```

### camera:eyePosition(eye)

Returns the position of the eye, `'left'` or `'right'`, of a stereo camera as a `Vec3`: half the `eyeSeparation` to its side along the right axis of the camera. A camera without `stereo` raises `The camera has no stereo. Give it the eye separation and the convergence of its "stereo" first.`, and an orthographic one raises `A stereo camera needs a perspective, a frustum or a screen projection, since an orthographic view shows no depth to the eyes.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), stereo = {}})
print(camera:eyePosition('left').x) -- -0.032
```

### camera:eyeViewMatrix(eye)

Returns the `Mat4` that takes the world into the space of the eye, `'left'` or `'right'`, of a stereo camera, with the errors of `camera:eyePosition`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), stereo = {}})
print(camera:eyeViewMatrix('right'):translation())
```

### camera:eyeProjectionMatrix(eye, width, height)

Returns the projection of the eye, `'left'` or `'right'`, of a stereo camera for a view of `width` by `height` pixels, with the range and direction of depth of the GPU device that draws the app, shifted so the views of the two eyes meet at the `convergence` distance, or at the screen of a `'screen'` projection, with the errors of `camera:eyePosition`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), stereo = {convergence = 3}})
local projection = camera:eyeProjectionMatrix('left', 960, 1080)
```

## CameraControl3D

A control that moves its camera at each [`control:update`](#controlupdatedt-input), made by [`graphics3d.newOrbitControl`](#graphics3dneworbitcontrolcamera-options), [`graphics3d.newFlyControl`](#graphics3dnewflycontrolcamera-options), [`graphics3d.newFollowControl`](#graphics3dnewfollowcontrolcamera-options), [`graphics3d.newRailControl`](#graphics3dnewrailcontrolcamera-rail-options) or, for the kinds of plugins, [`graphics3d.newCameraControl`](#graphics3dnewcameracontrolname-camera-options). A control starts where its camera is when it is made. Its properties read, and `target`, `follow`, `targetBounds`, `distance` and `position` also write:

| Property | Type | Meaning |
| --- | --- | --- |
| `camera` | `Camera3D` | The camera it moves, which it keeps alive. |
| `target` | `Vec3` or `nil` | The point that an orbit control turns around, that a follow control follows and that a rail control follows and looks at, or that the kind of a plugin takes for its own use, or `nil` for a rail control or a control of a plugin without one. An orbit control eases toward a new target. A fly control raises `A fly control has no "target". Use an orbit, follow or rail control to look at a point.` |
| `follow` | table, userdata or `nil` | An object with a `worldPosition`, such as a [node](nodes3d.md), whose position becomes the target at each update, or `nil` to follow nothing. Setting it on a fly control raises `A fly control follows nothing. Use an orbit, follow or rail control to follow an object.` |
| `targetBounds` | `Box3D` or `nil` | The box that the target of an orbit control never leaves, or `nil` for a target that goes anywhere. New bounds take the target inside at once. Another control raises `Only orbit controls have "targetBounds".` |
| `distance` | number | The meters from the target of an orbit control, which it eases toward within its limits, or the meters along the rail of a rail control, which follow its target while it has one and which a closed rail wraps and an open rail keeps within its ends. Another control raises `Only orbit and rail controls have a "distance". A follow control has "armLength".` |
| `armLength` | number | The length that the arm of a follow control reached in the last update, shorter than its distance while its probe hits something. Another control raises `Only follow controls have an "armLength".` |
| `position` | `Vec3` | The place that a fly control moves its camera from, without the bob of a walk, which the app sets to put the control on its character. A shake or a transition of the camera never changes it. A position that is not finite raises `The position of a fly control must be finite.`, and another control raises `Only fly controls have a "position".` |
| `speed` | number | The meters per second of a fly control, which the zoom raises and lowers. Another control raises `Only fly controls have a "speed".` |

A target that is not finite raises the sentence of its control, such as `The target of an orbit control must be finite.`, and a distance that is not finite raises `The distance of an orbit control must be finite.` or `The distance along the rail of a rail control must be finite.`

The property `view` holds the option `view` of the table below. Every constructor also takes the options that say how the control reads the devices:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gamepad` | integer | `1` | The gamepad that steers, counted from 1. Another value raises `The option "gamepad" of a camera control counts the gamepads from 1.` |
| `rotateWithoutButton` | boolean | `false` | Whether the mouse rotates without a button, as while the app holds the pointer for a look in the first person. |
| `stickSpeed` | number | `600` | The points of the screen each second that a stick held all the way rotates by. |
| `triggerZoom` | number | `4` | The steps of zoom each second of a trigger held all the way. |
| `view` | `Rect2D` or `nil` | `nil` | The rectangle of the view in points of the screen, which sends the zoom of the wheel and of a pinch toward the pointer or the middle of the fingers. Without it, the zoom goes toward the target. The property `view` reads and changes it, such as when the window resizes. |

### control:update(dt, input)

Moves the camera over the `dt` seconds of the frame, after the control takes the `worldPosition` of the object it follows as its target. Without `input`, the control reads the devices of the engine: a left drag, one finger or, with `rotateWithoutButton`, the mouse alone rotates, a right or middle drag or two fingers pan, the wheel, a pinch and the triggers zoom, the keys W, A, S and D, the arrows, Q and E, the left stick, the pad of a gamepad and the arrows of a TV remote move, the right stick rotates, the keys Z and C and the shoulder buttons roll, and Shift or the left stick pressed goes faster. A pointer that the UI holds moves no control. The table `input` replaces the devices with the input of the app, such as one that its action map gathers:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `rotate` | `Vec2` | `(0, 0)` | The rotation in points of the screen, as a pointer drags it. |
| `pan` | `Vec2` | `(0, 0)` | The pan in points of the screen. |
| `zoom` | number | `0` | The steps of zoom, positive toward the target. |
| `move` | `Vec3` | `(0, 0, 0)` | The move along the right, up and back axes of the camera, from -1 to 1 each. |
| `roll` | number | `0` | The roll to the right of the camera, from -1 to 1, which only the mode `'free'` of a fly control and the kinds of plugins take. |
| `focus` | `Vec2` or `nil` | `nil` | The point of the view that the zoom of an orbit control goes toward, from `(0, 0)` at its top-left to `(1, 1)` at its bottom-right, or `nil` for the target. |
| `aspect` | number | `1` | The width of the view divided by its height, which the `focus` needs. |
| `fast` | boolean | `false` | Whether the control goes faster. |
| `reducedMotion` | boolean | the setting of the system | Whether the control leaves out the motion that the person did not ask for, such as the bob of a walk. |

An unknown field raises `Unknown option "<key>".` A `dt` below 0 or that is not finite raises `The time of an update of a camera control must be a finite number of seconds of 0 or more.`, a turn, a pan, a zoom, a move or a roll that is not finite raises `The rotation, the pan, the zoom, the move and the roll that a camera control takes must be finite.`, and a `focus` beside an `aspect` that is no finite number above 0 raises `The focus of the zoom of a camera control must be finite, with the aspect of the view, a finite number above 0.`, each before the control moves.

```lua
local m = require('haylen.math')

-- Flies forward at the fast speed while turning a little to the right.
fly:update(dt, {rotate = m.vec2(4, 0), move = m.vec3(0, 0, -1), fast = true})
```

### control:attach()

Takes the camera as it is as the start of the control, such as after the app placed the camera in code, so the next update goes on from there.

```lua
camera.position = m.vec3(0, 10, 10)
camera:lookAt(m.vec3(0, 0, 0))
orbit:attach()
```

### control:shiftOrigin(offset)

Moves the points that the control keeps, such as its target, its position, its bounds and its rail, and its camera to an origin moved by `offset`, a [`DVec3`](math.md#dvec3), as in a listener of [`originShifted`](events.md#3d-nodes). The control moves its camera too, so the app does not call `camera:shiftOrigin` as well.

```lua
events.on('originShifted', function(event)
    self.orbit:shiftOrigin(event.offset)
end, {owner = self})
```

### control:lookFrom(direction)

Eases an orbit control to the side of its target that the `Vec3` `direction` points to, looking back at the target, such as along an axis that a [view gizmo](#viewgizmo3d) picks, within the pitch limits of the orbit. A direction straight up or down keeps the turn around the vertical. A direction that is not finite or has a length of 0 raises `The direction that an orbit control looks from must be finite with a length above 0.`, and another control raises `Only an orbit control looks from a side of its target. Use "graphics3d.newOrbitControl" to turn a camera to an axis.`

```lua
-- Looks at the target from the front, along positive z.
orbit:lookFrom(m.vec3(0, 0, 1))
```

### control:frame(box, aspect, options)

Eases an orbit control to frame the `Box3D` `box` in a view of the `aspect`, its width divided by its height, with the turn that the control eases to. The `options` are the `area` and the `padding` of [`graphics3d.framing`](#graphics3dframingcamera-box-aspect-options), which raises the same sentences, and an unknown option raises `Unknown option "<key>".` An orthographic camera spans what the box needs and moves its target off the box, so the box lies in the area until the person turns. For the other projections, while the area is a part of the view, the camera looks through the edges of a frustum projection, and framing the whole view gives it its perspective again once it arrives. The distance and the target stay within the limits of the control. Another control raises `Only an orbit control slides to frame a box. Use "graphics3d.framing" to place the camera of another control.`

```lua
-- Slides the product into the right two thirds of a view, beside a panel.
orbit:frame(m.box3d({-1, 0, -1}, {1, 1.2, 1}), 16 / 9, {area = {x = 1 / 3, y = 0, width = 2 / 3, height = 1}})
```

### graphics3d.newOrbitControl(camera, options)

Returns a [`CameraControl3D`](#cameracontrol3d) that turns the `Camera3D` around a target at a distance, with the options below and those that read the devices. It takes the distance of the camera from the target and the turn of the camera as its start, within its limits, so the camera should look at the target when the control is made. An unknown option raises `Unknown option "<key>".`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'orbit'` | `'orbit'` keeps the camera upright between its pitch limits, `'arcball'` turns it freely around the target, `'trackball'` turns it freely and keeps turning after a flick until its inertia runs out, and `'map'` drags the target over the ground with a drag and turns with the pan. |
| `target` | `Vec3` | `(0, 0, 0)` | The point the camera turns around, in meters. |
| `targetBounds` | `Box3D` or `nil` | `nil` | The box that the target never leaves, such as the stage of a scene that a pan must not lose. A target set, panned, moved or followed outside it stays at its nearest point inside. |
| `follow` | table, userdata or `nil` | `nil` | An object with a `worldPosition` whose position becomes the target at each update. |
| `distance` | number | the distance of the camera | The meters from the target that the control eases the camera to. Without it, the control keeps the distance of the camera from the target. |
| `minDistance` | number | `0.1` | The least distance in meters. |
| `maxDistance` | number | `1000` | The most distance in meters. |
| `minPitch` | number | `-1.5` | The lowest pitch in radians of `'orbit'` and `'map'`, at least `-math.pi / 2`. |
| `maxPitch` | number | `1.5` | The highest pitch in radians of `'orbit'` and `'map'`, at most `math.pi / 2`. |
| `rotateSpeed` | number | `0.005` | The radians that a point of rotation turns. |
| `panSpeed` | number | `0.002` | The share of the distance that a point of pan moves the target. |
| `moveSpeed` | number | `1` | The share of the distance that a second of a move key moves the target. |
| `zoomSpeed` | number | `0.1` | The share of the distance that a step of zoom takes, from 0, which holds the zoom still, to below 1. |
| `fastFactor` | number | `3` | How many times faster the fast input pans and moves. |
| `smoothing` | number | `0.08` | The seconds over which the camera eases toward its goal, `0` for none. |
| `inertia` | number | `0.6` | The seconds over which a flick of `'trackball'` slows down. |

These raise their sentences:

- `The target of an orbit control must be finite.`
- `The target bounds of an orbit control must be a box whose corners are finite, with its least corner at most its most along each axis.`
- `The distances of an orbit control must be finite numbers above 0, with the least at most the most.`
- `The pitch limits of an orbit control must lie within a right angle up and down, with the least at most the most.`
- `The <name> of a camera control must be a finite number of 0 or more.`, for the other speeds, the `fastFactor`, the `smoothing` and the `inertia`.
- `The zoom speed of an orbit or a follow control must be a share of the distance from 0 to below 1.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 30, 30), target = m.vec3(0, 0, 0)})
local map = graphics3d.newOrbitControl(camera, {mode = 'map', minDistance = 10, maxDistance = 80, minPitch = -1.4, maxPitch = -0.4})
```

### graphics3d.newFlyControl(camera, options)

Returns a [`CameraControl3D`](#cameracontrol3d) that flies the `Camera3D` where it looks, with the options below and those that read the devices. It starts at the place and the turn of the camera. An unknown option raises `Unknown option "<key>".`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'fly'` | `'fly'` moves where the camera looks and climbs with the up keys, and `'firstPerson'` walks over the ground at the height of the camera, where only the look turns up and down. `'free'` turns and climbs along the axes of the camera itself, past straight up, and rolls. |
| `speed` | number | `5` | The meters per second of a move. |
| `fastFactor` | number | `3` | How many times faster the fast input moves. |
| `rotateSpeed` | number | `0.004` | The radians that a point of rotation turns. |
| `rollSpeed` | number | `1.5` | The radians each second that `'free'` rolls by. |
| `minPitch` | number | `-1.5` | The lowest pitch in radians, at least `-math.pi / 2`, which `'free'` leaves out as it does the highest. |
| `maxPitch` | number | `1.5` | The highest pitch in radians, at most `math.pi / 2`. |
| `zoomSpeed` | number | `0.1` | The share of the speed that a step of zoom adds or takes away. |
| `smoothing` | number | `0.05` | The seconds over which the speed and the look ease toward their goals. |
| `bobHeight` | number | `0` | The meters that the head of `'firstPerson'` rises and falls by in each step, in full from a pace of one step a second. |
| `bobSway` | number | `0` | The meters that the head of `'firstPerson'` sways to each side over two steps. |
| `stepLength` | number | `0.75` | The meters of ground that a step covers. |

Pitch limits out of range or out of order raise `The pitch limits of a fly control must lie within a right angle up and down, with the least at most the most.`, a speed, factor, smoothing or bob below 0 raises `The <name> of a camera control must be a finite number of 0 or more.`, and a step without a length raises `The step length of a fly control must be a finite number of meters above 0.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.7, 0)})
local walk = graphics3d.newFlyControl(camera, {mode = 'firstPerson', speed = 3, rotateWithoutButton = true})
```

### graphics3d.newFollowControl(camera, options)

Returns a [`CameraControl3D`](#cameracontrol3d) that follows a target from behind on a spring arm around a pivot above it, with the options below and those that read the devices. It takes the turn of the camera as its start. An unknown option raises `Unknown option "<key>".`, and a probe that is not a function raises an argument error.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `target` | `Vec3` | `(0, 0, 0)` | The point it follows, in meters. |
| `follow` | table, userdata or `nil` | `nil` | An object with a `worldPosition` whose position becomes the target at each update, such as the node of the player. |
| `pivot` | `Vec3` | `(0, 1.6, 0)` | The offset from the target of the point the arm turns around. |
| `distance` | number | `4` | The length of the arm in meters, which the zoom changes. |
| `minDistance` | number | `0.5` | The shortest arm in meters. |
| `maxDistance` | number | `12` | The longest arm in meters. |
| `minPitch` | number | `-1.2` | The lowest pitch in radians, at least `-math.pi / 2`. |
| `maxPitch` | number | `1.2` | The highest pitch in radians, at most `math.pi / 2`. |
| `rotateSpeed` | number | `0.005` | The radians that a point of rotation turns. |
| `zoomSpeed` | number | `0.1` | The share of the length that a step of zoom takes, from 0, which holds the zoom still, to below 1. |
| `margin` | number | `0.2` | The meters that the arm keeps from what the probe hits. |
| `followSmoothing` | number | `0.12` | The seconds over which the pivot follows the target. |
| `turnSmoothing` | number | `0.05` | The seconds over which the arm turns. |
| `armSmoothing` | number | `0.3` | The seconds over which the arm grows back after a hit, while it shortens at once. |
| `probe` | function or `nil` | `nil` | A function that takes the [`Ray3D`](math.md#ray3d) from the pivot toward the camera and returns the distance at which it hits something, or `nil` for a clear arm, such as a ray cast of the physics of the app. It runs only inside `update`. |

These raise their sentences:

- `The target and the pivot of a follow control must be finite.`
- `The distances of a follow control must be finite numbers above 0, with the least at most the most.`
- `The pitch limits of a follow control must lie within a right angle up and down, with the least at most the most.`
- `The <name> of a camera control must be a finite number of 0 or more.`, for the `rotateSpeed`, the `margin` and the smoothing.
- `The zoom speed of an orbit or a follow control must be a share of the distance from 0 to below 1.`

```lua
local graphics3d = require('haylen.graphics3d')

local chase = graphics3d.newFollowControl(camera, {follow = player, distance = 5, probe = function(ray)
    local hit = physics:raycast(ray)
    return hit and hit.distance
end})
```

### graphics3d.newRailControl(camera, rail, options)

Returns a [`CameraControl3D`](#cameracontrol3d) that moves the `Camera3D` along the [`Spline3D`](math.md#spline3d) `rail`, in meters, with the options below and those that read the devices. With a target, the camera stays at the point of the rail closest to it and looks at it. Without one, the move keys drive the camera along the rail and it looks along the rail. An unknown option raises `Unknown option "<key>".`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `distance` | number | `0` | The meters along the rail where the camera starts. |
| `speed` | number | `2` | The meters per second that the move keys drive the camera along the rail. |
| `target` | `Vec3` or `nil` | `nil` | The point that the camera follows and looks at. |
| `follow` | table, userdata or `nil` | `nil` | An object with a `worldPosition` whose position becomes the target at each update, such as a car that the camera watches from the track. |
| `smoothing` | number | `0.15` | The seconds over which the camera eases toward its place and its look. |

A rail without length raises `The rail of a rail control needs a length above 0.`, a distance or a target that is not finite raises `The distance along the rail of a rail control must be finite.` or `The target of a rail control must be finite.`, and a speed or smoothing below 0 raises `The <name> of a camera control must be a finite number of 0 or more.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local track = m.spline3d({{-10, 2, 5}, {0, 3, 8}, {10, 2, 5}})
local dolly = graphics3d.newRailControl(camera, track)
dolly.follow = runner
```

### graphics3d.newCameraControl(name, camera, options)

Returns a [`CameraControl3D`](#cameracontrol3d) of the kind that a plugin added under the `name`, as [controls of plugins](../3d/cameras.md#controls-of-plugins) explains, for the `Camera3D`. The options `target` and `follow`, those that read the devices and the settings of the kind share the table `options`, and the documentation of the plugin lists its settings. Settings reach the plugin as JSON, so a string that is not UTF-8, a number that is not finite, such as `0 / 0`, or a function raises a sentence that names the option. Settings that the kind refuses raise its own sentence, and a name that no plugin added raises `No camera control is named "<name>". Add the plugin that provides it to the app.`

```lua
local graphics3d = require('haylen.graphics3d')

local dolly = graphics3d.newCameraControl('film-set.Dolly', camera, {follow = actor, height = 1.2})
```

## CameraShake3D

A shake that turns and moves a camera by its trauma, a number from 0 to 1 that hits add and that fades over time, through smooth noise whose strength is the square of the trauma, so small hits shake a little and many hits shake hard. Its property `trauma` reads and writes, and a value past 0 to 1 keeps to that range. A trauma that is not finite raises `The trauma of a camera shake must be finite.`

### graphics3d.newCameraShake(options)

Returns a new `CameraShake3D`. An unknown option raises `Unknown option "<key>".`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maxAngles` | `Vec3` | `(0.08, 0.08, 0.12)` | The most radians of yaw, pitch and roll at a trauma of 1. |
| `maxOffset` | `Vec3` | `(0.15, 0.15, 0)` | The most meters of move along the right, up and back axes of the camera at a trauma of 1. |
| `decay` | number | `1` | The trauma that a second takes away. |
| `frequency` | number | `18` | The waves of the noise each second. |
| `seed` | integer | `1` | The seed of the noise. |

Limits below 0 raise `The limits of a camera shake must be finite numbers of 0 or more.`, and a decay or frequency below 0 raises `The decay and the frequency of a camera shake must be finite numbers of 0 or more.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local shake = graphics3d.newCameraShake({maxAngles = m.vec3(0.05, 0.05, 0.1)})
```

### shake:addTrauma(amount)

Adds the `amount` to the trauma, which stays from 0 to 1. An amount that is not finite raises `The trauma that a camera shake takes must be finite.`

```lua
shake:addTrauma(0.4)
```

### shake:apply(camera, dt, options)

Moves the time of the shake on by `dt` seconds, fades the trauma and turns and moves the `Camera3D` by its shake. Call it once a frame after the control placed the camera, so the shake never adds up. The option `reducedMotion` fades the trauma and leaves the camera where it is, and takes the setting of the system when it is missing. A `dt` below 0 or that is not finite raises `The time of an update of a camera shake must be a finite number of seconds of 0 or more.`

```lua
orbit:update(dt)
shake:apply(camera, dt)
```

## CameraTransition3D

A blend of a camera from where it was when the transition started into where its control places it, over a time and an easing, so a switch between controls glides instead of jumping. It blends the position, the turn, the `fieldOfView`, the `orthographicSize`, the `exposure` and the `physical` camera, as the [guide](../3d/cameras.md#transitions) explains. Its properties read: `progress`, from 0 to 1, and `finished`, whether the time of the transition has passed.

### graphics3d.newCameraTransition(camera, options)

Returns a new `CameraTransition3D` that starts from the position, the turn, the lens and the exposure of the `Camera3D` as they are. An unknown option raises `Unknown option "<key>".`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `duration` | number | `0.6` | The seconds that the transition takes, above 0. Another value raises `The duration of a camera transition must be a finite number above 0.` |
| `ease` | string | `'sineInOut'` | The name of the [easing](math.md#easing) of the blend. |

```lua
local graphics3d = require('haylen.graphics3d')

local glide = graphics3d.newCameraTransition(camera, {duration = 0.8})
camera:lookAt(picked)
local orbit = graphics3d.newOrbitControl(camera, {target = picked})
```

### transition:apply(camera, dt)

Moves the time of the transition on by `dt` seconds and blends the `Camera3D` from the start of the transition into the place its control gave it in this frame. Call it after the control placed the camera. The lens and the exposure go to what the camera held before the transition wrote them, so set them once, and a value that you change later becomes the new goal. A `dt` below 0 or that is not finite raises `The time of an update of a camera transition must be a finite number of seconds of 0 or more.`

```lua
orbit:update(dt)
if glide and not glide.finished then
    glide:apply(camera, dt)
end
```

### transition:shiftOrigin(offset)

Moves the place that the transition starts from to an origin moved by `offset`, a [`DVec3`](math.md#dvec3), beside the control and its camera, as in a listener of [`originShifted`](events.md#3d-nodes).

```lua
events.on('originShifted', function(event)
    orbit:shiftOrigin(event.offset)
    glide:shiftOrigin(event.offset)
end, {owner = self})
```

## Mesh3D

A mesh on the GPU. Its properties read, and `drawRange` also writes:

| Property | Type | Meaning |
| --- | --- | --- |
| `vertexCount` | integer | The count of its vertices. |
| `indexCount` | integer | The count of its indices, with those of its levels of detail. |
| `indexType` | string | `'uint16'` or `'uint32'`. |
| `layout` | string | `'interleaved'` or `'separatePositions'`. |
| `dynamic` | boolean | Whether it takes new vertices and indices. |
| `written` | boolean | Whether compute programs write its vertices. |
| `vertexBuffers` | list of [`Buffer`](graphics.md#buffer) | The buffers with its vertices, one for the layout `'interleaved'` and two for `'separatePositions'`, or those of its pool. |
| `drawArguments` | [`Buffer`](graphics.md#buffer) | The five 32-bit integers that draw a mesh made with `written`, whose first one counts the indices that the draw takes, or `nil` for another mesh and for one with levels of detail or several submeshes. |
| `pickable` | boolean | Whether it keeps its triangles on the CPU for [`mesh:raycast`](#meshraycastray) and [`world:raycast`](#worldraycastray-options). |
| `keepData` | boolean | Whether it keeps its data on the CPU for [`mesh:data`](#meshdata). |
| `shadowVolume` | boolean | Whether it keeps the shadow volume that lights of the shadow method `'volume'` extrude. |
| `pool` | [`MeshPool3D`](#meshpool3d) or `nil` | The pool whose buffers hold it. |
| `attributes` | list of strings | The attributes it has on the GPU, such as `{'position', 'normal', 'uv0'}`. |
| `submeshes` | list of tables | Its submeshes, with `firstIndex`, `indexCount` and `material`. |
| `lods` | list of tables | Its levels of detail after the first, with `screenSize`, `submeshes` and `error`, which is `0` for a level that changes by its `screenSize`. |
| `box` | `Box3D` | The box around its vertices. |
| `sphere` | `Sphere3D` | The sphere around its vertices. |
| `jointCount` | integer | The joints of its skin, one more than the last joint that a vertex names, or `0` without a skin. |
| `influenceCount` | integer | The joints that bend each vertex, `4` or `8`, or `0` without a skin. |
| `morphTargetCount` | integer | The count of its morph targets. |
| `streamed` | boolean | Whether the mesh [streams its levels of detail](../3d/models.md#streaming-a-model), as those of a model loaded with the option `stream` do. |
| `loadedLevel` | integer | The finest level that the GPU holds, `0` for the mesh itself and `n` for the item `n` of `lods`. It is `0` for a mesh that does not stream. |
| `drawRange` | table or `nil` | The indices it draws of every submesh, `firstIndex`, counted from 1, and `indexCount`, or `nil` for all of them. A range past the indices or of triangles that are not whole raises `The draw range of a mesh must take whole triangles within its <count> indices.` A streamed mesh takes none, since its triangles come and go. |

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local strip = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0), m.vec3(1, 1, 0)}, indices = {1, 2, 3, 3, 2, 4}})
strip.drawRange = {firstIndex = 1, indexCount = 3}
```

### graphics3d.newMesh(options)

Returns a new [`Mesh3D`](#mesh3d) on the GPU from the table `options`, or from a [`MeshData3D`](#meshdata3d) followed by an optional table of the keys `dynamic`, `written`, `motion`, `bounds`, `pickable`, `keepData`, `keepContent`, `shadowVolume`, `contour`, `layout`, `indexType`, `pool`, `label`, `drawRange`, `skinWeights` and `morphTargets`, such as `graphics3d.newMesh(graphics3d.primitives.sphere(), {pickable = true})`. An unknown key raises `Unknown option "<key>".`

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `positions` | list of `Vec3` or bytes | none | The positions of the vertices, which every mesh needs. Bytes hold three 32-bit floats for each vertex, and a [`FloatBuffer`](collections.md#floatbuffer) passes as bytes, such as the triangles of a collision shape or the grid of the sea. |
| `normals` | list of `Vec3` or bytes | none | The normals of the vertices. |
| `tangents` | list of `Vec4` or bytes | none | The tangents of the vertices with the handedness of the bitangent in `w`. |
| `uv0` | list of `Vec2` or bytes | none | The first texture coordinates. |
| `uv1` | list of `Vec2` or bytes | none | The second texture coordinates. |
| `colors` | list of `Color` or bytes | none | The linear colors of the vertices, four 32-bit floats each in bytes. |
| `barycentrics` | list of `Vec3` or bytes | none | The barycentric coordinates of the vertices in their triangles, as `meshTools.addBarycentrics` gives them, three 32-bit floats each in bytes, which take 4 bytes for each vertex on the GPU. An app that leaves `wireframes` out of its [features of 3D](../3d/rendering.md#features-of-3d) keeps them for no mesh. |
| `joints` | list of lists | none | The four joints of the skin that bend each vertex, whole numbers from 0 to 65535 counted from 0 as model files count them, which `weights` must come with. |
| `weights` | list of `Vec4` | none | The weights of the four joints of each vertex, which the mesh scales to add up to one. |
| `vertices` | table | none | Interleaved bytes of vertices: `data`, the bytes, `stride`, the bytes from one vertex to the next, and `attributes`, the offset in bytes of each attribute in a vertex by its name, `position`, `normal`, `tangent`, `uv0`, `uv1`, `color`, `joints` or `weights`, or a table of its `offset`, `0`, and its `format`, `'full'`, for [quantized vertices](../3d/meshes.md#quantized-vertices), such as `{offset = 12, format = 'octahedral'}`. |
| `indices` | list of integers or bytes | none | The three vertices of each triangle. A list counts the vertices from 1, and bytes count them from 0 in integers of the size of `indexType`, 32 bits when it is not set. Without indices the triangles take the vertices three by three. |
| `indexType` | string | by the vertex count | `'uint16'` or `'uint32'`, the size of the indices on the GPU and of bytes of indices. Without it, the GPU takes 16 bits for up to 65536 vertices and 32 bits for more. |
| `submeshes` | list of tables | one over every index | Ranges of triangles, each with `firstIndex`, counted from 1, `indexCount` and `material`, the material slot counted from 1. |
| `lods` | list of tables | none | The levels of detail after the first, each with `screenSize`, the share of the narrower side of the view below which it draws, and its `submeshes`, which only the last level may leave empty to draw nothing. A level with an `error` above 0, how far its surface lies from that of the mesh as a share of the diameter of the sphere around it, changes by the [pixels of the view](../3d/performance.md#draw-distances-and-levels-of-detail) instead. |
| `removeDegenerateTriangles` | boolean | `false` | Takes out the triangles that repeat a vertex or whose corners lie on one line. |
| `generateNormals` | number | none | Generates the normals with this smoothing angle in radians, from 0 to pi. |
| `generateTangents` | boolean | `false` | Generates the tangents in the MikkTSpace convention, from the normals and `uv0`. |
| `dynamic` | boolean | `false` | Whether the mesh takes new vertices and indices after it is made. |
| `written` | boolean | `false` | Whether compute programs write the vertices of a dynamic mesh, whose `vertexBuffers` then bind as storage buffers, as the [meshes guide](../3d/meshes.md#vertices-that-the-gpu-writes) shows. It needs `bounds` and takes no `pool`, `pickable` or `keepData`. |
| `motion` | boolean | `false` | Whether each update of a dynamic mesh tells the views how far its vertices moved, so temporal antialiasing, motion blur and the other effects that follow the motion of surfaces follow a mesh that bends, as the [meshes guide](../3d/meshes.md#motion-of-the-vertices) explains. It costs nothing until a view follows the motion. It needs the feature of 3D `morphTargets` and takes no `pool`. |
| `bounds` | [`Box3D`](math.md#box3d) | the box around the positions | The box around the vertices, which decides whether a view and its shadows draw the mesh. A mesh with `written` needs it, since only the GPU knows its vertices. |
| `pickable` | boolean | `false` | Whether the mesh keeps its positions, normals, first texture coordinates, indices, skin and morph targets on the CPU with a tree of the triangles of its first level, which picking casts rays against. A dynamic mesh builds the tree again at the first pick after an update. |
| `keepData` | boolean | `false` | Whether the mesh keeps its data on the CPU for [`mesh:data`](#meshdata) and for the export of its nodes, which costs about as much memory as the mesh takes on the GPU. The updates of a dynamic mesh change that data too. |
| `keepContent` | boolean | `true` | Whether the engine keeps a compressed copy of the bytes of the mesh, which brings it back after the [GPU lost it](../graphics/rhi.md#the-app-goes-on). Without it, the mesh draws nothing from then on, and the app makes it again when [`graphicsRestored`](graphics.md#events) comes. A dynamic mesh always comes back. |
| `shadowVolume` | boolean | `false` | Whether the mesh keeps the shadow volume that the lights of the shadow method `'volume'` extrude from its first level, as the [lighting guide](../3d/lighting.md#shadow-volumes) explains. A dynamic, skinned or morphed mesh raises `A dynamic, skinned or morphed mesh keeps no shadow volume, since its vertices move after it is made. Make it without the option "shadowVolume".`, and a mesh that is not closed raises a sentence that starts with `A mesh that keeps a shadow volume must`. |
| `contour` | boolean | `true` | Whether a mesh with hard edges or without normals keeps joined normals for the [contours](../3d/materials.md#contours) of its materials, 8 bytes for each vertex. `false` spares them for a mesh that shows no contour, and an app that leaves `contours` out of its [features of 3D](../3d/rendering.md#features-of-3d) keeps them for no mesh. A dynamic mesh keeps none. A pool holds those of its meshes beside their vertices. |
| `layout` | string | `'interleaved'` | `'interleaved'` or `'separatePositions'`, how the vertex buffers hold the attributes. |
| `pool` | [`MeshPool3D`](#meshpool3d) | none | The pool that the mesh takes its place in, instead of buffers of its own. The pool gives the mesh its layout and indices of 32 bits, so `indexType` then only names the size of bytes of indices. The mesh holds the attributes of the pool and no other, and no skin or morph targets. |
| `drawRange` | table | none | The indices that the mesh draws, as `mesh.drawRange` takes them. |
| `label` | string | none | The name of the buffers in the tools that capture frames of the GPU. |
| `skinWeights` | [`SkinWeights3D`](animation3d.md#skinweights3d) | none | The skin of a mesh without `joints` and `weights`, of 4 or 8 influences for each vertex of the table or the data, such as the skin of a glTF file. The vertices that `generateNormals` and `generateTangents` split keep it. |
| `morphTargets` | [`MorphTargets3D`](animation3d.md#morphtargets3d) | none | The morph targets of a mesh whose data holds none, for the vertices of the table or the data, such as the targets of a glTF file. The vertices that `generateNormals` and `generateTangents` split keep them. |

A mesh that a check refuses raises the sentence that names the mistake, such as `A mesh needs the positions of its vertices.`, `The index at place 7 of a mesh names a vertex past the last of its 4 vertices.` or `A mesh draws triangles, so it takes its indices three by three, but it has 5.`, and the other sentences of the [checks of a mesh](../3d/meshes.md#the-checks-of-a-mesh). A list of indices with a 0 raises `A list of the indices of a mesh counts its vertices from 1.`

A mesh with a skin or morph targets, as the [meshes guide](../3d/meshes.md#skinned-and-morphed-meshes) explains, raises these sentences for what it cannot take:

- `The joints of vertex <vertex> of a mesh are four whole numbers from 0 to 65535, the joints of its skin counted from 0.`
- `The weights of vertex <vertex> of the mesh add up to 0, so its joints move it nowhere. Give every vertex of a mesh with joints weights that add up to more than 0.`
- `The data of the mesh holds joints and weights of its own, so its options take no skin weights.`
- `The data of the mesh holds morph targets of its own, so its options take no morph targets.`
- `The skin weights hold <count> vertices, while the mesh has <count>.`
- `The morph targets move a mesh of <count> vertices, while the mesh has <count>.`
- `The option "<key>" must be skin weights of "haylen.animation3d".`, and the same with morph targets.
- `A dynamic mesh takes no skin and no morph targets, since its updates would move its vertices away from them. Make the mesh without the option "dynamic".`
- `This device samples no images of four floats, which hold the skin and the morph targets of a mesh, so it draws no skinned or morphed meshes of 3D.`
- `The skin and the morph targets of the mesh take <rows> rows of 1024 texels, past the <rows> rows of the images of this device. Split the mesh into smaller meshes.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local quad = graphics3d.newMesh({
    positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(1, 1, 0), m.vec3(0, 1, 0)},
    uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(1, 0), m.vec2(0, 0)},
    indices = {1, 2, 3, 1, 3, 4},
    generateNormals = math.pi,
    generateTangents = true,
})
print(quad.indexType) -- uint16
```

### graphics3d.newMeshAsync(options)

Returns a promise of a new [`Mesh3D`](#mesh3d), made from the same arguments as [`graphics3d.newMesh`](#graphics3dnewmeshoptions). The steps that clean and complete the data of a table, `removeDegenerateTriangles`, `generateNormals` and `generateTangents`, and the checks of the data run on the workers, and only the buffers reach the GPU on the frame thread, so a large mesh that generates its normals and tangents holds no frame. The call copies what it takes, so the app may change its tables and its `MeshData3D` while the work runs. Data that a check refuses rejects the promise with the sentence that `newMesh` raises. The table of the mesh, or the table of options after a `MeshData3D`, also takes the two keys of the call, and the call gives up when the one it names ends first. Its promise then rejects with the code `cancelled` and the message `The call "graphics3d.newMeshAsync" was cancelled.`, which never stops the app.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

async.spawn(function()
    local rock = graphics3d.newMeshAsync(graphics3d.primitives.sphere({radius = 2}), {pickable = true}):await()
    print(rock.vertexCount)
end)
```

### mesh:updateVertices(options)

Writes the attributes of a range of the vertices of a dynamic mesh. The table `options` takes the attributes and `vertices` as `newMesh` does, with every attribute of the mesh and no other, and `first`, the first vertex it writes, counted from 1. A mesh that is not dynamic raises `Only a dynamic mesh takes new vertices. Make the mesh with "dynamic" set to true.`, and vertices past the end of the mesh raise `An update of <count> vertices from the vertex <first> reaches past the <count> vertices of the mesh.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local wave = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true})
wave:updateVertices({positions = {m.vec3(0, 1.5, 0)}, first = 3})
```

### mesh:updateIndices(indices, first)

Writes indices of a dynamic mesh from the index at `first`, counted from 1, `1` by default. The indices come as `newMesh` takes them, and bytes in the size of the indices of the mesh. An index that names a vertex past the last one raises `The index at place <place> of an update of a mesh names a vertex past the last of its <count> vertices.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local mesh = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}, dynamic = true})
mesh:updateIndices({1, 3, 2})
```

### mesh:markWritten()

Tells the renderer that a dispatch of this frame writes the vertices of a mesh made with `written`, so its shadows and the views that keep their image draw it again. Another mesh raises `No compute program writes the vertices of the mesh. Make the mesh with "written" set to true.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local cloth = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true, written = true, bounds = m.box3d({-1, -1, -1}, {2, 2, 1})})
cloth:markWritten()
```

### mesh:beginMotion()

Returns the storage [`Texture`](graphics.md#texture) that a dispatch of this frame writes the motion of the vertices of a mesh made with `written` and `motion` into, with the block `haylen_motion3d` of the shader library, or `nil` while no view follows the motion, so the app then dispatches a program that writes none. Call it in each frame that writes the vertices. Another mesh raises `No compute program writes the motion of the vertices of the mesh. Make the mesh with "written" and "motion" set to true.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local cloth = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true, written = true, motion = true, bounds = m.box3d({-1, -1, -1}, {2, 2, 1})})
local motion = cloth:beginMotion()
print(motion == nil)
```

### mesh:clearMotion()

Forgets how far the vertices of the mesh moved in this frame, for a mesh that jumps to another shape, so no effect takes the jump for motion. Call it after the update that jumps. It does nothing for a mesh made without `motion`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local mesh = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true, motion = true})
mesh:updateVertices({positions = {m.vec3(5, 0, 0), m.vec3(6, 0, 0), m.vec3(5, 1, 0)}})
mesh:clearMotion()
```

### mesh:setBounds(box)

Gives the mesh the `Box3D` around its vertices, and the sphere around that box, such as after an update moved its vertices out of the bounds it had. The instances of the mesh take it when the next frame draws their world. A box that is not finite or whose largest corner lies below its smallest corner raises `The bounds of a mesh must be a finite box whose largest corner lies on no axis below its smallest corner.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local mesh = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true})
mesh:setBounds(m.box3d({-1, -1, -1}, {2, 2, 1}))
```

### mesh:data()

Returns a new [`MeshData3D`](#meshdata3d) with the vertices, triangles, submeshes, levels of detail and morph targets of the mesh as they are now, which the app may change without changing the mesh, and the [`SkinWeights3D`](animation3d.md#skinweights3d) that the mesh took beside its data, or `nil`. A mesh made without `keepData` raises `The mesh keeps no data on the CPU. Make it, or load its model, with the option "keepData" to read its data.`

```lua
local graphics3d = require('haylen.graphics3d')

local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 1}), {keepData = true})
local copy = graphics3d.newMesh(ball:data(), {dynamic = true})
print(copy.vertexCount == ball.vertexCount)
```

### mesh:raycast(ray)

Casts the [`Ray3D`](math.md#ray3d) `ray`, in the space of the mesh, against the triangles of its first level, and returns a table of the nearest hit, or `nil` when the ray meets none within its length. A mesh made without `pickable` raises `The mesh is not pickable. Make it with the option "pickable" to cast rays against it.` The table holds these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `submesh` | integer | The submesh of the triangle, counted from 1. |
| `triangle` | integer | The triangle among the indices, counted from 1, whose corners are the indices `3 * triangle - 2` to `3 * triangle`. |
| `point` | `Vec3` | Where the ray meets the triangle. |
| `normal` | `Vec3` | The normal of the face, turned toward the ray. |
| `smoothNormal` | `Vec3` | The normal of the vertices blended at the point, or `(0, 0, 0)` for a mesh without normals. |
| `uv` | `Vec2` | The first texture coordinates at the point, or `(0, 0)` for a mesh without them. |
| `front` | boolean | Whether the ray meets the front face of the triangle. |
| `distance` | number | The distance from the origin of the ray to the point. |

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 1}), {pickable = true})
local hit = ball:raycast(m.ray3d({0, 0, 5}, {0, 0, -1}))
print(hit.front, hit.distance) -- true, about 4 meters
```

### mesh:raycastAll(ray)

Casts the ray as [`mesh:raycast`](#meshraycastray) does, with the same errors, and returns the list of every triangle that it meets, from the start of the ray, each a table with the same fields. The list is empty where the ray meets nothing. A ray through the edge of two triangles meets both.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local box = graphics3d.newMesh(graphics3d.primitives.box(), {pickable = true})
local hits = box:raycastAll(m.ray3d({0.1, 0.2, 5}, {0, 0, -1}))
print(#hits, hits[1].front, hits[2].front) -- 2 true false
```

### mesh:repeatSize(material, set)

Returns how many meters one repeat of the texture coordinates covers on the triangles of the material slot `material`, counted from 1, within which nine tenths of their area stay. The `set` is the set of texture coordinates, `0` by default or `1`. The renderer picks the levels of a [streamed texture](../graphics/rendering.md#streaming-the-levels-of-a-texture) by it, and a script multiplies it by the pixels that a meter covers on the screen to ask for them ahead with [`texture:requestLevels`](graphics.md#texturerequestlevelspixels). It is `math.huge` where the triangles show one point of a texture, for a slot or a set that the mesh lacks and for a dynamic mesh. Another set raises `A mesh has the sets of texture coordinates 0 and 1.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local wall = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(4, 4)}))
print(wall:repeatSize(1)) -- about 4 meters
```

### mesh:requestLevel(level)

Asks for the level `level` of a [streamed mesh](../3d/models.md#streaming-a-model), `0` for the finest, which arrives in a later frame while the budget of [`graphics.setStreaming`](graphics.md#graphicssetstreamingoptions) has room for it. The renderer asks for the level of every instance that a view shows by itself, so an app asks only for what no view shows yet, in every frame until the property `loadedLevel` reaches it. The finest level that a frame asks for counts, and a mesh that does not stream takes nothing.

```lua
local assets = require('haylen.assets')

local statue = assets.load('models/statue.glb', nil, {stream = true})
local museum = {}

function museum:update()
    statue.meshes[1]:requestLevel(0)
end
```

## MeshData3D

A mesh on the CPU: the vertices and triangles of a mesh in meters, which code reads and changes while nothing of it lives on the GPU, such as the result of a [primitive](#primitives) or of a [mesh tool](#mesh-tools). [`graphics3d.newMesh`](#graphics3dnewmeshoptions) takes it to the GPU as often as the app likes, and the meshes it makes keep nothing of it. The [meshes guide](../3d/meshes.md#meshes-on-the-cpu) explains when to work on the CPU. Its properties read:

| Property | Type | Meaning |
| --- | --- | --- |
| `vertexCount` | integer | The count of its vertices. |
| `indexCount` | integer | The count of the corners of its triangles, the count of its vertices when it has no indices. |
| `morphTargetCount` | integer | The count of its morph targets. |
| `submeshes` | list of tables | Its submeshes, with `firstIndex`, counted from 1, `indexCount` and `material`, one over every index when it names none. |
| `lods` | list of tables | Its levels of detail after the first, with `screenSize`, `submeshes` and `error`, which is `0` for a level that changes by its `screenSize`. |
| `box` | `Box3D` | The box around its positions. |
| `sphere` | `Sphere3D` | The sphere around its positions. |

### graphics3d.newMeshData(options)

Returns a new [`MeshData3D`](#meshdata3d) from the table `options`, which takes the attributes, `joints`, `weights`, `vertices`, `indices`, `indexType`, `submeshes`, `lods`, `removeDegenerateTriangles`, `generateNormals` and `generateTangents` as [`graphics3d.newMesh`](#graphics3dnewmeshoptions) takes them, with the same checks. Here `indexType` only says the size of bytes of indices. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local triangle = graphics3d.newMeshData({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, generateNormals = math.pi})
print(triangle.vertexCount, triangle:has('normal')) -- 3 true
```

### data:attribute(name)

Returns the values of the attribute `name` as a list with one value for each vertex, or `nil` for an attribute the data does not have. The names are `'position'` and `'normal'`, with a `Vec3` for each vertex, `'tangent'` and `'weights'`, with a `Vec4`, `'uv0'` and `'uv1'`, with a `Vec2`, `'color'`, with a `Color`, `'barycentric'`, with a `Vec3`, and `'joints'`, with a list of the four joints of the skin of the vertex, which count from 0 as model files count them.

```lua
local graphics3d = require('haylen.graphics3d')

local ball = graphics3d.primitives.sphere()
for _, normal in ipairs(ball:attribute('normal')) do
    assert(math.abs(normal:length() - 1) < 1e-4)
end
```

### data:values(name)

Returns the numbers of the attribute `name` as a new [`FloatBuffer`](collections.md#floatbuffer), one vertex after another, or `nil` for an attribute the data does not have. A vertex takes 3 numbers for a position and a normal, 2 for texture coordinates and 4 for a tangent, a color, the joints and the weights. The buffer holds the values that the attribute has, even while their count differs from `data.vertexCount`, such as after new positions. It is the fast way to read a large mesh, and [`data:setAttribute`](#datasetattributename-values) takes the buffer back.

```lua
local graphics3d = require('haylen.graphics3d')

local heights = graphics3d.primitives.plane():values('position')
print(#heights) -- 12
```

### data:setAttribute(name, values)

Gives the data the values of the attribute `name`, a list as [`data:attribute`](#dataattributename) returns it, a [`FloatBuffer`](collections.md#floatbuffer) as [`data:values`](#datavaluesname) returns it or bytes of 32-bit floats, or removes the attribute with `nil`. The box and the sphere of the data stay as they were, so call [`data:recomputeBounds`](#datarecomputebounds) after new positions. A buffer whose numbers do not fill whole vertices raises `The attribute "<name>" of a mesh takes <count> numbers for each vertex, but <count> numbers make no whole vertices.`, joints past the range of a skin raise `The joints of a mesh go from 0 to 65535.`, and [`graphics3d.newMesh`](#graphics3dnewmeshoptions) checks that every attribute has a value for each vertex.

```lua
local graphics3d = require('haylen.graphics3d')

local hill = graphics3d.primitives.plane({widthSegments = 64, depthSegments = 64, tangents = false})
local numbers = hill:values('position')
for place = 1, #numbers, 3 do
    numbers[place + 1] = math.sin(numbers[place] * 6) * 0.1
end
hill:setAttribute('position', numbers)
hill:generateNormals()
hill:recomputeBounds()
```

### data:has(name)

Returns whether the data has the attribute `name`, one of the names of [`data:attribute`](#dataattributename).

```lua
local graphics3d = require('haylen.graphics3d')

print(graphics3d.primitives.plane({tangents = false}):has('tangent')) -- false
```

### data:indices()

Returns the corners of the triangles as a list of vertices counted from 1, the vertices in order when the data has no indices.

```lua
local graphics3d = require('haylen.graphics3d')

print(#graphics3d.primitives.quad():indices()) -- 6
```

### data:indexView()

Returns the corners of the triangles as a new [data view](bridge.md#data-views) of integers of 32 bits that count the vertices from 0, as native code and files write them, the vertices in order when the data has no indices.

```lua
local graphics3d = require('haylen.graphics3d')

print(graphics3d.primitives.quad():indexView().size) -- 24
```

### data:setIndices(indices, indexType)

Gives the data its triangles, as the option `indices` of [`graphics3d.newMesh`](#graphics3dnewmeshoptions) takes them: a list that counts the vertices from 1, or bytes that count them from 0 in integers of the size of `indexType`, `'uint32'` by default or `'uint16'`. A list with a 0 raises `A list of the indices of a mesh counts its vertices from 1.`

```lua
local graphics3d = require('haylen.graphics3d')

local quad = graphics3d.primitives.quad()
quad:setIndices({1, 2, 3})
print(quad.indexCount) -- 3
```

### data:copy()

Returns a new `MeshData3D` with the same vertices, triangles and bounds, which changes apart from the data it came from.

```lua
local graphics3d = require('haylen.graphics3d')

local original = graphics3d.primitives.icosphere()
local edited = original:copy()
```

### data:generateNormals(angle)

Generates the normals of the data with the smoothing angle `angle` in radians, from 0 to pi, `math.pi` by default, as the option `generateNormals` of `graphics3d.newMesh` does, and drops its tangents, which follow the normals. A vertex that splits keeps its number, and its new vertices come after the last one.

```lua
local graphics3d = require('haylen.graphics3d')

local gem = graphics3d.primitives.icosahedron({subdivisions = 1})
gem:generateNormals(0)
```

### data:displace(image, options)

Moves each vertex of the data along its normal by the red of the [`Image`](graphics.md#image) `image` at its texture coordinates, read between the four nearest pixels and repeated past the edges, as the [meshes guide](../3d/meshes.md#displacement) explains. The vertices at one position move together, so the edges where vertices split stay closed, and the normals and tangents go, since the faces turn. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `scale` | number | `0.1` | The meters that white moves a vertex. |
| `midlevel` | number | `0` | The height from 0 to 1 that leaves a vertex in place, so `0.5` moves darker vertices inward. |
| `texCoord` | integer | `0` | The set of texture coordinates that reads the image, `0` or `1`. |

Data without normals or that set of texture coordinates raises `A displacement moves the vertices along their normals by the texture coordinates <set>, which the mesh lacks. Give the mesh normals and those texture coordinates.`, another set raises `A displacement reads the texture coordinates 0 or 1.`, an image without pixels raises `A displacement reads a height image with pixels.`, a scale or a midlevel that is not finite raises `The scale and the midlevel of a displacement must be finite numbers.`, and an unknown key raises `Unknown option "<key>".`

```lua
local ground = graphics3d.primitives.plane({size = m.vec2(40, 40), widthSegments = 128, depthSegments = 128})
ground:displace(heights, {scale = 6, midlevel = 0.5})
ground:generateNormals(math.pi)
```

### data:generateTangents()

Generates the tangents of the data in the MikkTSpace convention from its positions, normals and first texture coordinates, as the option `generateTangents` of `graphics3d.newMesh` does.

```lua
local graphics3d = require('haylen.graphics3d')

local plane = graphics3d.primitives.plane({tangents = false})
plane:generateTangents()
```

### data:removeDegenerateTriangles()

Takes out the triangles that repeat a vertex or whose corners lie on one line, keeps the order of the others, and returns how many it took out. Data that loses its last triangle becomes empty, with a `vertexCount` of 0.

```lua
local graphics3d = require('haylen.graphics3d')

local merged = graphics3d.meshTools.merge({graphics3d.primitives.box(), graphics3d.primitives.box()})
print(merged:removeDegenerateTriangles()) -- 0
```

### data:recomputeBounds()

Computes the box and the sphere of the data again from its positions, such as after a stroke of sculpting moved them.

```lua
graphics3d.meshTools.sculpt(terrain, {brush = 'inflate', center = m.vec3(0, 0, 0), radius = 2})
terrain:recomputeBounds()
```

## MeshPool3D

A pool of meshes that lie in the same vertex and index buffers, so the renderer draws the ones that share a material together, as [many different meshes](../3d/meshes.md#many-different-meshes) explains. A mesh takes its place with the option `pool` of [`graphics3d.newMesh`](#graphics3dnewmeshoptions) and gives it back once nothing holds the mesh. Two handles of one pool are equal. Its properties read:

| Property | Type | Meaning |
| --- | --- | --- |
| `attributes` | list of strings | The attributes that every mesh of the pool holds. |
| `layout` | string | `'interleaved'` or `'separatePositions'`. |
| `meshCount` | integer | The meshes that lie in the pool. |
| `vertexCount` | integer | The vertices that they take. |
| `indexCount` | integer | The indices that they take. |
| `vertexCapacity` | integer | The vertices that its buffers have room for. |
| `indexCapacity` | integer | The indices that its buffers have room for. |

### graphics3d.newMeshPool(options)

Returns a new [`MeshPool3D`](#meshpool3d). The table of options is optional, and an unknown key raises `Unknown option "<key>".`

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `attributes` | list of strings | `{'position', 'normal', 'tangent', 'uv0'}` | The attributes that every mesh of the pool holds, of `position`, `normal`, `tangent`, `uv0`, `uv1` and `color`. |
| `layout` | string | `'interleaved'` | `'interleaved'` or `'separatePositions'`, how the vertex buffers hold the attributes. |
| `vertices` | integer | `65536` | The vertices that the pool has room for at first. |
| `indices` | integer | `262144` | The indices that the pool has room for at first. |
| `label` | string | none | The name of the buffers in the tools that capture frames of the GPU. |

A mesh that lies in the pool holds exactly these attributes. The default ones are what every primitive makes. For smaller vertices, leave `'tangent'` out of `attributes` and make the primitives with `tangents = false`, since only normal maps, anisotropy and hair read the tangents. A pool that is full copies its buffers into larger ones on the GPU, so the two sizes are no limits. A pool made with the room that its meshes need never copies.

```lua
local graphics3d = require('haylen.graphics3d')
local primitives = graphics3d.primitives

local props = graphics3d.newMeshPool({vertices = 20000, indices = 60000})
local crate = graphics3d.newMesh(primitives.box(), {pool = props})
local barrel = graphics3d.newMesh(primitives.cylinder(), {pool = props})
print(props.meshCount) -- 2
```

## SculptUndo3D

What a stroke of `meshTools.sculpt` changed in one [`MeshData3D`](#meshdata3d), which `meshTools.undo` takes to put the vertices back. Its read-only property `vertexCount` reads the count of the vertices the stroke moved.

```lua
local undo = tools.sculpt(clay, {brush = 'inflate', center = m.vec3(0, 0, 0.5), radius = 0.2})
if undo.vertexCount > 0 then
    tools.undo(clay, undo)
end
```

## Model3D

A model of a glTF file, whose meshes, materials and textures are on the GPU, with the nodes of its scene, its skeleton and its clips, which the [models guide](../3d/models.md) explains. The asset `model3d` of [`haylen.assets`](assets.md) loads the `.glb` and `.gltf` files of the package as models, and every load of one file shares one model, so `==` is `true` for two handles of one model. A model never changes. Its read-only properties:

| Property | Type | Meaning |
| --- | --- | --- |
| `file` | string | The file that the model came from, or the `name` that `newModel` or `newModelAsync` gave it. |
| `meshes` | list of [`Mesh3D`](#mesh3d) | The meshes of the file, in its order, each `false` for a mesh without triangles, such as a mesh of gaussian splats alone. |
| `splats` | list of [`Splats3D`](#splats3d) | The cloud of the gaussian splats of `KHR_gaussian_splatting` of each mesh of the file, in its order, each `false` for a mesh without splats. |
| `pointClouds` | list of [`PointCloudData3D`](#pointclouddata3d) | The points of `HAYLEN_point_octree` of each mesh of the file, in its order, each `false` for a mesh without such a cloud. |
| `materials` | list of [`Material3D`](#material3d) | The materials of the file, in its order. |
| `materialNames` | list of strings | The names of the `materials`, in the same order. A material without a name takes the name `material` with its place in the file, counted from 0, such as `material 2`. Two materials may share one name, as glTF allows. |
| `skeleton` | [`Skeleton3D`](animation3d.md#skeleton3d) or `nil` | The one skeleton of every skin of the file, with the joints and the nodes above them as its bones, or `nil` for a file without skins. |
| `clips` | list of [`Clip3D`](animation3d.md#clip3d) | The clips of the animations of the file, each named after its animation, or `animation` with its place in the file for an animation without a name or with the name of one before it, such as `animation 2`. |
| `skippedPrimitives` | integer | The primitives of points and lines of the file that the model does not draw, which are those of a mesh with a skin, morph targets, levels of detail or copies. The points of gaussian splats do not count. |
| `skippedChannels` | integer | The channels of the animations of the file that the clips of the model do not play, such as a pointer of `KHR_animation_pointer` to the aspect ratio of a camera or to a property of an extension that Haylen does not read. |
| `environment` | [`Environment3D`](lighting3d.md#environment3d) or `nil` | The environment of the image-based light of `EXT_lights_image_based` that the scene of the file shows, with a sky of the faces of its reflection and ambient harmonics, which a world or a camera takes, or `nil` for a file without one. |
| `metadata` | table or `nil` | The packet of metadata of `KHR_xmp_json_ld` that the asset of the file names, such as its title, author and license under the keys of JSON-LD like `dc:title` and `xmpRights:UsageTerms`, or `nil` for a file without one. |
| `scenes` | list of strings | The names of the scenes of the file, in its order, one of which `model:instantiate` places. A scene without a name, or with the name of one before it, takes the name `scene` with its place in the file, such as `scene 2`, and a file without scenes has the one scene `scene 0` of all its nodes. |
| `scene` | string | The name of the scene that the file shows, which `model:instantiate` places by default. |
| `materialVariants` | list of strings | The names of the variants of the materials of the file, which `KHR_materials_variants` gives, such as the colors that a product comes in, empty for a file without them. |
| `behaviors` | list of strings | The names of the behavior graphs of `KHR_interactivity` of the file, in its order, empty for a file without them. A graph without a name, or with the name of one before it, takes the name `graph` with its place in the file, such as `graph 1`. |
| `behavior` | string or `nil` | The name of the graph that every copy of the model runs at first, the one that the file names or its first one, or `nil` for a file without graphs. |

The properties `skeleton` and `clips` of a model with a skeleton or animations raise `The model "<file>" has a skeleton or animations, which play through an animator of the plugin "haylen.animation3d". Keep that plugin in the "engine" section of "haylen.json".` in an app that leaves out that plugin, as `model:instantiate` does.

```lua
local assets = require('haylen.assets')

local hero = assets.load('characters/hero.glb')
print(hero.file, #hero.meshes, hero.skeleton.boneCount, hero.clips[1].name)
```

### graphics3d.setMaterialVariant(root, name)

Shows the copy of a model whose root [`Node3D`](nodes3d.md#node3d) `model:instantiate` returned with the materials of the variant `name` of its `materialVariants`, or with the materials of the file for `nil`, from the next frame. A material that the app gave a mesh of the copy with [`graphics3d.setMesh`](#graphics3dsetmeshcomponent-mesh-materials) stays, and the copy keeps its variant when hot reload reads the file again and the file still has it. A node that is no root of a copy raises `The node is not the root of a copy of a model that lives. Pass the node that "instantiate" returned.`, and a name that the file lacks raises `The model "<file>" has no variant "<name>" of its materials. Pick one of the names of its "materialVariants".`.

```lua
local chair = assets.load('models/chair.glb')
local placed = chair:instantiate(tree)
graphics3d.setMaterialVariant(placed, chair.materialVariants[2])
```

### graphics3d.materialVariant(root)

Returns the name of the variant of the materials that the copy of a model with the root `root` shows, or `nil` for the materials of the file. A node that is no root of a copy raises as `setMaterialVariant` does.

### graphics3d.modelVideos(root)

Returns the list of the [`Video`](video.md#video) values of `KHR_texture_video` that the copy of a model with the root `root` plays in its materials, in the order of the textures of the file, or an empty list for a model without videos. Every copy of one model shares its videos, so a change reaches all of them. The videos start muted, and the app gives them their sound. A node that is no root of a copy raises as `setMaterialVariant` does.

```lua
local screen = assets.load('models/television.glb'):instantiate(tree)
for _, clip in ipairs(graphics3d.modelVideos(screen)) do
    clip.muted = false
    clip:play()
end
```

### graphics3d.modelSounds(root)

Returns the [`ModelSounds3D`](#modelsounds3d) of the copy of a model with the root `root`, the sounds of `KHR_audio_emitter` that the copy plays, or `nil` for a model without sounds. Every copy has sounds of its own. A node that is no root of a copy raises as `setMaterialVariant` does.

```lua
local radio = assets.load('models/radio.glb'):instantiate(tree)
graphics3d.modelSounds(radio):play('Song')
```

### graphics3d.newModel(options)

Returns a new `Model3D` of meshes and materials that the app made, with one scene of its nodes, which [`model:instantiate`](#modelinstantiateparent-properties) places like those of a file. The model has no skeleton, clips or lights.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | `'model'` | The name that messages and the property `file` give the model. |
| `nodes` | list of tables | required | The nodes, each after its parent. |

Each node is a table with these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | its place | The name of the node. A node without a name, or with a name that another node has too, takes the name `/nodes/` with its place counted from 0, such as `/nodes/2`, as the nodes of a file do. |
| `parent` | integer | none | The place in `nodes` of the node that holds this one, counted from 1, which stands before it. A node without one stands at the root. |
| `position` | `Vec3` | `(0, 0, 0)` | The position in its parent, in meters. |
| `rotation` | `Quat` | none | The rotation in its parent. |
| `scale` | `Vec3` | `(1, 1, 1)` | The scale in its parent. |
| `mesh` | [`Mesh3D`](#mesh3d) | none | The mesh that the node draws. A node without one only holds others. |
| `materials` | list of [`Material3D`](#material3d) | none | The material of each slot of the mesh, one at least. The last one draws the slots past the list. |

A parent that does not stand before its node raises `The "parent" of the item <place> of "nodes" of a model must be the place of an item before it, counted from 1.`, and a mesh without a material, or materials without a mesh, raise `The node "<name>" of the model "<name>" needs a mesh with one material at least, or neither of them.`.

```lua
local fence = graphics3d.newModel({
    name = 'fence',
    nodes = {
        {name = 'post', mesh = post, materials = {wood}},
        {name = 'gate', parent = 1, position = m.vec3(1, 0, 0), mesh = gate, materials = {wood}},
    },
})
fence:instantiate(tree)
```

### graphics3d.newModelAsync(bytes, options)

Returns a promise of a new `Model3D` of the bytes of a GLB file, or of a `.gltf` file whose buffers and images are all `data:` URIs, in a string or a data view. The bytes are read, checked and decoded on the workers, and only the buffers and textures reach the GPU on the frame thread. The call copies the bytes, so the app may change them while the work runs. A file that does not read rejects the promise with the sentence of its problem, as a load of the asset does. The call gives up when its owner or its cancellation ends first, and its promise then rejects with the code `cancelled` and the message `The call "graphics3d.newModelAsync" was cancelled.`, which never stops the app.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | `'model.glb'` | The name of the file that messages and the property `file` give the model. |
| `keepData` | boolean | `false` | Whether the meshes of the model keep their data on the CPU, as the option of [`graphics3d.newMesh`](#graphics3dnewmeshoptions) does. |
| `barycentrics` | boolean | `false` | Whether the meshes of the model take the coordinates of [`meshTools.addBarycentrics`](#mesh-tools), which the [wireframes](../3d/materials.md#wireframes) of materials read. |
| `edgeAngle` | number | `0` | The angle in radians between two faces below which their edge draws no line, as the option of `meshTools.addBarycentrics`. |
| `mergeStatic` | boolean | `false` | Whether the meshes that never move join into few meshes, one draw each, as the [models guide](../3d/models.md#loading-a-model) explains. |
| `proceduralSize` | integer | `1024` | The texels along each side of one repeat of the textures that the [procedural graphs](../3d/models.md#procedural-textures-of-gltf) of the file paint, from 16 to 2048. Any other number rejects the promise with `The procedural size of a model must be a whole number from 16 to 2048, but it is <number>.`. |
| `anisotropy` | integer | the `maxAnisotropy` of the device | The most samples of [anisotropic filtering](graphics.md#graphicsnewtexturewidth-height-options) of the textures of the model that their samplers blend and that have mipmaps, from 1. Another number rejects the promise with `The texture option "anisotropy" takes from 1 to <most> samples on this device, not <anisotropy>.`. |
| `limits` | table | the defaults of the reader | The most that the file may ask the call to hold, with the keys of the [limits of `haylen.gltf`](gltf.md#limits). A file past one rejects the promise with the sentence that names the limit. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

async.spawn(function()
    local chair = graphics3d.newModelAsync(bytes, {name = 'chair.glb', owner = self}):await()
    chair:instantiate(tree)
end)
```

### graphics3d.encodeModelAsync(nodes, options)

Returns a promise of a GLB file, a string of bytes, that holds the [`Node3D`](nodes3d.md#node3d) `nodes`, or the list of nodes `nodes`, with everything below them as they are now, as the [models guide](../3d/models.md#writing-nodes-into-a-glb-file) describes. The workers encode the file over the frames that follow, and the nodes may change once the call returns. What glTF does not hold stays out of the file, with one line in the log for each kind of it.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `images` | string | `'png'` | The files that hold the images of the materials. `'png'` keeps every pixel, `'jpeg'` takes less room for photos and keeps PNG for an image with alpha and for the images of [baked light](../3d/lightmaps.md), and `'ktx2'` keeps the pixels with their mip levels, which Haylen reads and few other programs do. |
| `quality` | integer | `90` | The quality of `'jpeg'` images, from `1` to `100`. |
| `animations` | boolean | `true` | Whether the file holds the clips of the animators among the nodes. |
| `quantize` | boolean | `false` | Whether the vertices keep their normals, tangents, texture coordinates, colors and weights in fewer bits, which `KHR_mesh_quantization` lets a file do. Positions keep their exact numbers. |
| `compress` | string | `'none'` | How the vertices, the triangles and the keys lie in the file. `'meshopt'` compresses them without a loss through `KHR_meshopt_compression`. `'draco'` compresses the vertices and the triangles through `KHR_draco_mesh_compression`, in steps too small to see, and needs the plugin [`haylen.gltf.draco`](../core/plugins.md#optional-built-in-plugins), which is off by default. A program must know the extension to open the file. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

These calls raise an error:

| Call | Message |
| --- | --- |
| An empty list | `The export of a model takes at least one node. Pass the node whose tree the file holds.` |
| A node that is gone | `The export of a model takes nodes that live, and one of the nodes is gone. Pass nodes that the tree still holds.` |
| A mesh made without `keepData` | `The mesh of the node "<path>" keeps no triangles in memory, which the export of a model writes. Make the mesh with the option "keepData", or load its model with it.` |
| `compress = 'draco'` in an app without the plugin | `The value "draco" of the option "compress" needs the plugin "haylen.gltf.draco", which is off by default. Add it to "engine.add" in "haylen.json" to use it.` |

The promise rejects with `A string that is not valid UTF-8 cannot be converted to JSON.` for a node, a clip or a material whose name is not valid UTF-8, and with `A number that is not finite cannot be converted to JSON.` for a value such as a position that holds NaN.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

async.spawn(function()
    local file = graphics3d.encodeModelAsync({chair, table}, {animations = false, owner = self}):await()
    print('The file has ' .. #file .. ' bytes.')
end)
```

### graphics3d.writeModelAsync(nodes, path, options)

Writes the file of [`graphics3d.encodeModelAsync`](#graphics3dencodemodelasyncnodes-options) into the [user storage](storage.md) under `path`, such as `exports/room.glb`, and returns a promise of `true` once it is on the disk. It takes the same options and raises the same errors, and a write that fails rejects the promise.

```lua
graphics3d.writeModelAsync(room, 'exports/room.glb', {images = 'jpeg', quality = 85})
```

### model:findMaterial(name)

Returns the place in `materials` of the material `name`, counted from 1, or `nil` when the file has no material of that name. Two materials of one name are valid glTF, and the function gives the first one in the order of the file.

```lua
local tower = assets.load('models/tower.glb')
local windows = tower.materials[tower:findMaterial('Windows')]
```

### model:meshMaterials(mesh, variant)

Returns a new list of the [`Material3D`](#material3d) of each material slot of a mesh, which [`graphics3d.setMesh`](#graphics3dsetmeshcomponent-mesh-materials) takes. The integer `mesh` is the place of the mesh in `meshes`, counted from 1, and the optional string `variant` picks one of the `materialVariants` instead of the materials of the file. A slot without a material holds the default material of glTF. Another mesh raises `The model "<file>" has no mesh <mesh>. Pass the place of one of its <count> "meshes", counted from 1.`, and another variant raises `The model "<file>" has no variant "<name>" of its materials. Pick one of the names of its "materialVariants".`.

### model:findMaterialSlot(mesh, name)

Returns the first slot of the mesh `mesh` whose material in the file is named `name`, a place in the list of `model:meshMaterials(mesh)`, or `nil` when no slot of the mesh has it. A mesh of several primitives has one slot for each, so two of its slots may hold one material or two of one name. The function gives the first of them. Another mesh raises as `model:meshMaterials` does.

```lua
local car = assets.load('models/car.glb')
local copy = car:instantiate(tree)
local slots = car:meshMaterials(1)
slots[car:findMaterialSlot(1, 'Door')] = graphics3d.newMaterial({baseColor = '#C0392B', roughness = 0.3})
graphics3d.setMesh(copy:find('Body'):component('mesh3d'), car.meshes[1], slots)
```

### model:instantiate(parent, properties)

Builds the nodes of the model under the [`Node3D`](nodes3d.md#node3d) `parent`, or at the root of the [tree](nodes3d.md#nodes3dtreeworld) that `parent` names, and returns the root node of the model. The optional table `properties` takes the keys of [`tree:add`](nodes3d.md#treeaddproperties) without `data`, `components` and `children` for the root, and another key raises `Unknown option "<key>".`, whose name is the file name of the model by default. The key `scene` names one of the `scenes` of the model to place in place of the `scene` that the file shows, and a name that the file lacks raises `The model "<file>" has no scene "<name>". Pick one of the names of its "scenes".`. The nodes of the scene sit under the root with their names, transforms and `extras`, each mesh of a node shows through a `mesh3d` component, and a model with a skeleton or animations gives its root an `animator3d` component of [`haylen.animation3d`](animation3d.md) with its skeleton and clips, as the [models guide](../3d/models.md#placing-a-model-in-a-tree) explains.

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
local ship = assets.load('models/ship.glb'):instantiate(tree, {name = 'ship', position = m.vec3(0, 0, -10)})
print(ship:find('Mast').worldPosition)
```

## ModelSounds3D

The sounds of one copy of a model, which [`graphics3d.modelSounds`](#graphics3dmodelsoundsroot) returns, as the [models guide](../3d/models.md#sounds-of-gltf) explains. A source takes the name that the file gives it. A source without a name, or whose name an earlier source has, takes its place in the file, counted from zero, such as `source 2`. A name that the file lacks raises `The model has no audio source "<name>". Pick one of the names of its "sources".`. A change of a source is heard up to 0.2 seconds later, and a change after the copy left the tree changes nothing.

### ModelSounds3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `sources` | list of strings | read | The names of the sources in the order of the file. |
| `volume` | number | read and write | The volume of everything that the copy sounds, 0 or more and 1 at first. |
| `bus` | string | read and write | The bus of the mixer that the copy plays through, `'sfx'` at first. Each sound finds the bus by its name as it starts, so a name that the mixer lacks raises `The audio bus "<name>" of the sounds of a model does not exist. Add the bus first or name another one.`, and so does a sound that starts after [`audio.removeBus`](audio.md#audioremovebusname) took the bus away. |

### sounds:play(source)

Plays a source from its start, or lets it go on when it is paused.

### sounds:pause(source)

Pauses a source that plays, which `sounds:play` lets go on from the same place.

### sounds:stop(source)

Stops a source.

### sounds:state(source)

Returns what a source does: `'stopped'`, `'playing'`, `'paused'`, or `'finished'` once it came to its end by itself.

### sounds:gain(source)

Returns the gain of a source, which starts at the one of the file.

### sounds:setGain(source, gain)

Sets the gain of a source to a number of 0 or more. A negative or infinite gain raises an error.

```lua
local sounds = graphics3d.modelSounds(car)
sounds:setGain('Engine', 0.4 + 0.6 * throttle)
if sounds:state('Horn') ~= 'playing' then
    sounds:play('Horn')
end
```

## ModelAtlas3D

An atlas draws models of 3D as pictures for the sprites of a game of 2D, as the [guide of model atlases](../3d/model-atlases.md) explains. It ends with its owner, by `atlas:destroy()` or once neither the atlas nor a model of it is in use, and every other call then raises `The model atlas is destroyed, so it draws no models.`

### graphics3d.newModelAtlas(options)

Returns a new `ModelAtlas3D`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `unitsPerMeter` | number | `100` | How many units of the design one meter of a model spans along the view, above 0. |
| `pitch` | number | a twelfth of a turn, 30 degrees | The angle in radians that the camera looks down by, from 0 at the side of the models to a quarter turn right over them. |
| `yaw` | number | `0` | The angle in radians that the camera stands around the models from their front, which faces positive `z`. |
| `resolution` | number | `1` | The pixels of a picture for each pixel of the screen that its sprite covers at its size, above 0. |
| `pageSize` | integer | `1024` | The pixels on each side of a page, which grows for a model that needs more. |
| `shadows` | boolean | `false` | Whether the sun casts the shadow of each model on the model itself, for which the pictures lie farther apart in the pages, as the [guide](../3d/model-atlases.md#shadows-of-a-model-on-itself) explains. |
| `samples` | integer | of the app | The samples of each pixel that smooth the edges, as those of a [camera](#camera3d). |
| `toneMapping` | string | of the app | The name of the tone mapping, as that of a [camera](#camera3d). |
| `exposure` | number | of the app | The exposure, above 0, as that of a [camera](#camera3d). |
| `owner` | value | the default owner | The scene, autoload or other owner whose end destroys the atlas. |

The samples, the tone mapping and the exposure start from those of the [`graphics3d` section](../3d/rendering.md#the-camera-of-the-app) of `haylen.json`.

### ModelAtlas3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `sun` | [LightInstance3D](#lightinstance3d) | read | The directional light that the atlas starts with, whose own properties change. |
| `ambient` | [LightInstance3D](#lightinstance3d) | read | The hemisphere light that the atlas starts with, whose own properties change. |
| `renderWorld` | [RenderWorld3D](#renderworld3d) | read | The world of the models, whose lights and environment light every picture. An instance that the app adds to it shows in no picture. |
| `paused` | boolean | read and write | Whether the clips and behaviors of the models hold still. |
| `castingShadows` | boolean | read | Whether the sun casts the shadows that the option `shadows` asks for. It is `false` without the option, while the sun shines nearly across the view and while the room for the shadow of a model is larger than the device draws, which the log says once. |
| `modelCount` | integer | read | The models that the atlas holds. |
| `pageCount` | integer | read | The pages that the atlas draws into. |
| `options` | table | read | A new table with the options that the atlas was made with, besides the `owner`. |

### atlas:addModel(model, options)

Adds a copy of a [`Model3D`](#model3d) and returns its [`AtlasModel3D`](#atlasmodel3d). The copy stays until `model:remove()`, whether the app keeps the value or not. The lights that the model brings are left out with a line in the log, and its sounds start with a volume of 0.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width` | number | whole through every clip | The width of the picture in units of the design, above 0. |
| `height` | number | whole through every clip | The height of the picture in units of the design, above 0. |
| `scale` | number | `1` | How much larger than its file the model stands, above 0. |

```lua
local atlas = graphics3d.newModelAtlas({unitsPerMeter = 90, pitch = math.rad(35), owner = self})
local hero = atlas:addModel(assets.load('models/hero.glb'))
```

### atlas:destroy()

Lets the models and the pages go. A second call does nothing.

## AtlasModel3D

A model of a [`ModelAtlas3D`](#modelatlas3d), which `atlas:addModel` returns and which keeps its atlas. After `model:remove()`, every property but `removed` raises `The model was removed from its atlas.`

### AtlasModel3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `node` | `Node3D` of [`haylen.nodes3d`](nodes3d.md) | read | The root of the copy of the model, which plays, turns and changes like that of any other copy. |
| `texture` | `Texture` of [`haylen.graphics`](graphics.md) | read | The page that holds the picture, with its colors multiplied by their alpha. It may change from frame to frame. |
| `sprite` | table | read | The options of [`graphics2d.draw`](graphics2d.md#graphics2ddrawtexture-x-y-options) for the picture: `source`, `width`, `height`, `pivotX`, `pivotY` and `blend`. Every read returns the same table with the values of now. |
| `removed` | boolean | read | Whether the model left the atlas. |

The `width` and the `height` of the sprite are those of the options in whole pixels of the page. The pivot is the origin of the model, and the `source` is a transparent part of the page until the model drew once.

```lua
graphics2d.draw(hero.texture, x, y, hero.sprite)
```

### model:remove()

Takes the model out of the atlas, which gives its room to the next one. A second call does nothing.

## Behavior3D

The behavior graph of `KHR_interactivity` that one copy of a model runs, which the [behaviors guide](../3d/behaviors.md) explains. The function `model:instantiate` gives the root of every copy of a model with graphs a component of the type `behavior3d`, whose properties `graph` and `paused` are the ones of this object. Its properties:

| Property | Type | Meaning |
| --- | --- | --- |
| `component` | [`Component`](nodes.md#component) | The component `behavior3d` of the copy. Read-only. |
| `model` | [`Model3D`](#model3d) | The model of the copy. Read-only. |
| `graph` | string | The name of the graph that runs, one of the `behaviors` of the model. Another name starts that graph in the next update, on the copy as it is. A name that the file lacks raises `The model "<file>" has no behavior graph "<name>". Pick one of the names of its "behaviors".`. |
| `paused` | boolean | Whether the graph stands still with everything that it moves. |
| `problem` | string or `nil` | The sentence that says why the graph does not run, or `nil` while it runs. Read-only. |
| `time` | number | The seconds that the graph ran. Read-only. |
| `events` | list of tables | The events of the graph that have an id, each `{id, sockets}`, whose `sockets` list its values as `{id, type}`. Read-only. |
| `variables` | list of tables | The variables of the graph, each `{name, type}`. Read-only. |

The types of the values are the ones of the extension, and each one crosses as a value of Lua:

| Type | Value in Lua |
| --- | --- |
| `bool` | A boolean. |
| `int` | A whole number of 32 bits. |
| `float` | A number. |
| `float2`, `float3` | A [`Vec2`](math.md#vec2) or a [`Vec3`](math.md#vec3). |
| `float4` | A [`Vec4`](math.md#vec4). The functions that take one also take a [`Quat`](math.md#quat) or a [`Color`](math.md#color). |
| `float2x2` | A list of the four numbers of a matrix, one column after another. |
| `float3x3`, `float4x4` | A [`Mat3`](math.md#mat3) or a [`Mat4`](math.md#mat4). |
| `ref` | The pointer of an object of the file as a string, such as `/nodes/3`, or `nil` for none. |

A value of another type raises a sentence that names the value and what it needs, such as `The variable "speed" needs a number.`. Every method raises a sentence once the node of the copy is gone.

### graphics3d.behavior(component)

Returns the `Behavior3D` of a [`Component`](nodes.md#component) of the type `behavior3d`. A component of another type raises `A behavior handle needs a "behavior3d" component.`.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local root = assets.load('models/house.glb'):instantiate(tree)
local behavior = graphics3d.behavior(root:component('behavior3d'))
behavior:emit('door:open', {height = 2.5})
```

### graphics3d.selectNode(world, ray, options)

Casts a [`Ray3D`](math.md#ray3d) into a [`RenderWorld3D`](#renderworld3d) and hands the press to the graph of the copy whose node it reaches first. The ray passes nodes that `KHR_node_selectability` makes not selectable and stops at whatever else the world shows, such as a wall in front of the copy. A mesh that is hidden or that only casts its shadow stops no ray. Returns `{root, node, point, distance}`, with the root of the copy, the node that the ray hit, the point of the hit in the world and its distance, or `nil` when no graph took the press. The options:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `controller` | integer | `0` | The number of the pointer that presses, such as a finger or a hand, which the graph reads. |
| `layers` | integer | every layer | The mask of the layers whose meshes the ray hits. |

```lua
if input.mousePressed('left') then
    local hit = graphics3d.selectNode(world, camera:ray(input.mousePosition()))
    print(hit and hit.node.name)
end
```

### graphics3d.hoverNode(world, ray, options)

Tells the graphs which node lies under a pointer, with the options and the result of [`graphics3d.selectNode`](#graphics3dselectnodeworld-ray-options), where nodes that `KHR_node_hoverability` makes not hoverable let the ray pass. Call it in every frame, and with `nil` in place of the ray once the pointer leaves the view. The graphs hear only when the pointer enters or leaves a node.

### behavior:emit(id, values)

Sends the event `id` to the graph for its next update. The optional table `values` gives the values of the event by the ids of its sockets, and a value that it leaves out takes the one of the file. An unknown event raises `The behavior graph has no event "<id>". Pick the "id" of one of the "events" of the behavior.`, and an unknown value raises `The event "<id>" has no value "<value>". Name its values by the "id" of its "sockets".`. The events of a graph that rests, paused or on a node that is off, wait for its next update, and past 16384 of them the call raises `The behavior graph cannot take the event "<id>", since <count> events wait for its next update already. A graph takes no update while its behavior is paused or its node is off, so send it events only while it runs.`.

### behavior:on(id, listener, options)

Calls `listener` with a table of the values of every event `id` that the graph sends, by the ids of its sockets, after the update that sent it. Returns a [`Connection`](events.md#connection), and the option `owner` ends it with its owner. An unknown event raises the error of `behavior:emit`.

```lua
behavior:on('door:opened', function(event)
    print('The door opened by', event.height, 'meters')
end, {owner = self})
```

### behavior:variable(name)

Returns the value of a variable of the graph. A name that the graph lacks raises a sentence that names it.

### behavior:setVariable(name, value)

Sets a variable of the graph and ends the motion that the graph started on it.

### behavior:property(pointer)

Returns a property of the objects of the file as this copy shows it, by its pointer, as the [behaviors guide](../3d/behaviors.md#objects-of-the-model) lists them. A pointer that names nothing raises a sentence that names it.

### behavior:setProperty(pointer, value)

Sets a property of the objects of the file in this copy alone. A property that only reads raises a sentence that says so, and a value that the property never takes leaves it as it is.

```lua
local m = require('haylen.math')

behavior:setProperty('/nodes/3/translation', m.vec3(0, 2, 0))
print(behavior:property('/nodes/3/translation'))
```

### behavior:restart()

Runs the graph again from its start in the next update, on the copy as it is, with its variables at their first values.

### behavior:select(node, options)

Hands the graph a press on a [`Node3D`](nodes3d.md#node3d) of the copy without a ray, and returns whether the node takes it. The options are `controller`, the number of the pointer, and the [`Vec3`](math.md#vec3) values `point` and `origin`, the place of the press and the start of its ray in the world.

### behavior:hover(node, options)

Tells the graph that a pointer lies over a node of the copy, or over none for `nil`, with the options of [`behavior:select`](#behaviorselectnode-options), and returns whether the node takes it.

## Pointer3D

The pointers over a node with a [`pointer3d`](#the-pointer-component) component, which the [guide of pointers over nodes](../3d/pointer.md) explains. Every method and property but `component` raises a sentence once the node or its component is gone.

| Property | Type | Meaning |
| --- | --- | --- |
| `component` | [`Component`](nodes.md#component) | The component `pointer3d`. Read-only. |
| `hovered` | boolean | Whether the mouse, a pen that hovers or an aim is over it. Read-only. |
| `pressed` | boolean | Whether a pointer presses it. Read-only. |
| `dragging` | boolean | Whether a pointer drags it. Read-only. |

### graphics3d.pointer(component)

Returns the `Pointer3D` of a [`Component`](nodes.md#component) of the type `pointer3d`. A component of another type raises `A pointer handle needs a "pointer3d" component.`.

```lua
local graphics3d = require('haylen.graphics3d')

local pointer = graphics3d.pointer(lever:addComponent('pointer3d'))
pointer:on('click', function(event) print(event.node.name) end, {owner = self})
```

### pointer:on(event, listener, options)

Calls the listener with one table for every event of the name and returns a [`Connection`](events.md#connection), which ends with the `owner` of the options. An unknown name raises an error that ends with `(unknown value '<name>')`.

| Event | When |
| --- | --- |
| `'enter'`, `'move'`, `'leave'` | A pointer that hovers comes over the component, meets another point or node of it, or goes away. |
| `'press'`, `'release'` | A pointer presses it and lets go, wherever it is by then. |
| `'click'` | A press and its release both met the component, without a drag, a pinch or a long press between them. |
| `'longPress'` | A press rested for the time of the long press of the [gestures](input.md#gestures). No click follows it. |
| `'dragStart'`, `'drag'`, `'dragEnd'` | A press travelled past the slop on a component whose `drag` is not `'none'`, went on, and ended. |
| `'pinchStart'`, `'pinch'`, `'pinchEnd'` | Two fingers pressed a component whose `pinch` is `true`, moved, and one of them lifted. |

| Field | Type | Meaning |
| --- | --- | --- |
| `device` | string | `'mouse'`, `'touch'` or `'pen'`. |
| `id` | integer | The number of the pointer among those of its device. |
| `button` | string | The mouse button of a press. |
| `modifiers` | table | The modifier keys held, the booleans `shift`, `control`, `alt` and `super`. |
| `ray` | [`Ray3D`](math.md#ray3d) | The ray of the pointer in the world. |
| `node` | `Node3D` | The node that the pointer hovers over or clicked, or the one that the press started on for every other event of the press. |
| `point` | `Vec3` | The point of the world that the event is about: the last one that the ray met, the grabbed point where a drag took it, or the middle of the fingers of a pinch. |
| `clicks` | integer | For a click, how many followed each other quickly, 1 for a single one, and 0 for other events. |
| `cancelled` | boolean | Whether a release, a drag or a pinch ended without the person letting go, such as by `pointer:cancel()` or a node that went off. |
| `travel`, `delta` | `Vec3` | The meters that a drag or the middle of a pinch moved since it started and since the last event. |
| `scale` | number | How far the fingers of a pinch are apart, as a share of where they started, always above 0, and 1 for other events. Fingers that meet in one point keep the last `scale` and `rotation`. |
| `rotation` | number | How far the fingers of a pinch turned, in radians, counter-clockwise as the person sees them. |
| `copy`, `submesh`, `triangle`, `distance`, `normal`, `smoothNormal`, `uv`, `front`, `cap` | as in [`world:raycast`](#worldraycastray-options) | What the ray met of the component, or `nil` where it meets it no more and for a long press, a pinch and the starts and ends of drags. |

A listener may remove the node, cancel the pointer or cast another one.

### pointer:cancel()

Ends every press, drag and pinch on the component as cancelled, and puts a node that a drag moved back where the drag took it. The pointers do nothing more there until they press again.

```lua
if input.pressed('cancel') and pointer.dragging then
    pointer:cancel()
end
```

## Visibility3D

What the screen shows of a node with a [`visibility3d`](#the-visibility-component) component, which the [guide](../3d/paths.md#knowing-what-the-screen-shows) explains. Every member but `component` raises a sentence once the node or its component is gone.

| Property | Type | Meaning |
| --- | --- | --- |
| `component` | [`Component`](nodes.md#component) | The component `visibility3d`. Read-only. |
| `onScreen` | boolean | Whether the last frame that drew saw the box. Read-only. |

### graphics3d.visibility(component)

Returns the `Visibility3D` of a [`Component`](nodes.md#component) of the type `visibility3d`. A component of another type raises `The visibility of a node needs a component of the type "visibility3d".`.

```lua
local graphics3d = require('haylen.graphics3d')

local visibility = graphics3d.visibility(coin:addComponent('visibility3d'))
print(visibility.onScreen)
```

### visibility:on(event, listener, options)

Calls the listener without arguments at the start of the frame after the one that changed what the screen shows, and returns a [`Connection`](events.md#connection), which ends with the `owner` of the options. The event `'enter'` comes when the box comes on the screen and `'exit'` when it leaves. Another event raises `The visibility of a node has no event "<event>". Listen to "enter" or "exit".`.

```lua
visibility:on('enter', function() coin:addTag('shining') end, {owner = self})
visibility:on('exit', function() coin:removeTag('shining') end, {owner = self})
```

## BehaviorCall3D

One run of a node whose operation a script added, which the function `run` of the operation receives. It works only until `run` returns, and later calls raise a sentence. Its read-only properties:

| Property | Type | Meaning |
| --- | --- | --- |
| `entry` | string or `nil` | The flow of `entries` that reached the node, or `nil` for a node that only computes and for one that its `trigger` runs. |
| `step` | integer | The number that `call:resume` gave, or `0` for a run that a flow began. |
| `time` | number | The seconds that the graph ran. |
| `configuration` | table | The configuration of the node in the file, each value a list. |
| `behavior` | [`Behavior3D`](#behavior3d) | The behavior of the copy that runs the node. |

### graphics3d.addBehaviorOperation(extension, name, definition, options)

Adds the operation `name`, such as `spawner/spawn`, that the glTF extension `extension` defines, and returns a [`Connection`](events.md#connection) that takes it out. The option `owner` ends it with its owner. Graphs that start later run it, and the nodes of an operation that left do nothing. The table `definition` holds:

| Key | Type | Meaning |
| --- | --- | --- |
| `run` | function | Runs a node with a `BehaviorCall3D`. Required. |
| `inputs`, `outputs` | list of tables | The values that the node reads and writes, each `{id, type}` with a type of [`Behavior3D`](#behavior3d). They must be the ones that the file declares. |
| `entries` | list of strings | The flows that reach the node. An operation without entries and without a trigger only computes its outputs, when another node reads them. |
| `flows` | list of strings | The flows that leave the node. |
| `sockets` | function | Takes the place of the four lists for an operation whose sockets depend on the node. It gets the configuration of the node and a table of the types of its inputs by id, and returns a table with the four lists, or `nil` for a node that then does nothing. |
| `state` | integer | How many whole numbers each node of each copy keeps between its runs, `0` by default. |
| `trigger` | string | `none`, the default, `start`, which runs the node when the graph starts, or `tick`, which runs it in every update. |

```lua
graphics3d.addBehaviorOperation('VENDOR_dice', 'dice/roll', {
    inputs = {{id = 'sides', type = 'int'}},
    outputs = {{id = 'value', type = 'int'}},
    entries = {'in'},
    flows = {'out'},
    run = function(call)
        call:setOutput('value', math.random(call:input('sides')))
        call:follow('out')
    end,
}, {owner = self})
```

An operation without `run` raises `The behavior operation "<name>" needs a function in "run", which runs its nodes.`, and a second operation of one extension with one name raises a sentence that names both.

### call:input(id)

Returns the value of an input, as it was before the run began.

### call:setOutput(id, value)

Sets the value of an output, which the nodes after this one read.

### call:follow(flow)

Runs the nodes that a flow of `flows` leads to, before the node goes on. A flow that leads nowhere does nothing.

### call:resume(step)

Runs this node again with the `step`, a whole number of 1 or more, once everything that it started in this update is done, as a loop does for its next turn.

### call:delay(flow, seconds)

Follows a flow after some seconds. Returns `false` and does nothing for seconds that are negative or not finite, and once too many delays of the graph wait.

### call:cancelDelays()

Forgets the delays that this node started and that still wait.

### call:state(index)

Returns the number that the node keeps at the place `index`, which counts from 1. A new graph starts each one at 0.

### call:setState(index, value)

Sets the whole number that the node keeps at the place `index`.

### call:property(pointer)

Returns a property of the copy, as [`behavior:property`](#behaviorpropertypointer) does.

### call:setProperty(pointer, value)

Sets a property of the copy, as [`behavior:setProperty`](#behaviorsetpropertypointer-value) does. A node without entries and without a trigger only computes, so this method, `call:follow`, `call:resume`, `call:delay` and `call:cancelDelays` raise a sentence there.

## VertexAnimation3D

The clips of a mesh as frames in a texture, which the vertex stage plays, so thousands of instances of the mesh each play a clip at their own time without a skeleton, as the [guide of crowds](../3d/surfaces.md#crowds) explains. The asset `vertexAnimation3d` of [`haylen.assets`](assets.md) loads the `.vertexanimation` files of the package, and `graphics3d.newVertexAnimation` makes one from data. Two handles of one animation are `==`. Its read-only properties:

| Property | Type | Meaning |
| --- | --- | --- |
| `mesh` | [`Mesh3D`](#mesh3d) | The mesh that every instance shows, whose bounds hold every frame of every clip. |
| `texture` | [`Texture`](graphics.md#texture) | The texture of the frames, which `animation:writeTo` gives a material. |
| `clips` | list of tables | The clips in their order, as the [`clips`](#vertexanimationdata3d) of its data. |
| `materials` | list | The place of the material of each slot of the mesh among the materials of its model, counted from 1, or `false` for a slot without one. |

### graphics3d.newVertexAnimation(data, name)

Returns a new `VertexAnimation3D` of a [`VertexAnimationData3D`](#vertexanimationdata3d), with its mesh and its texture on the GPU. The optional string `name` labels both in the captures of the GPU. Frames that need more rows of texels than the textures of the device hold raise `The frames of a vertex animation need a texture of <count> rows, but this device holds at most <count>. Bake fewer clips, a lower rate or a mesh with fewer vertices.`

### animation:customData(playback)

Returns the `Vec4` that an instance takes as its [`customData`](#meshinstance3d) to play a clip. Its first number is the seconds that the clip runs ahead of the time of the world, its second the speed and its third the place of the clip, counted from 0. The fourth is 0 and belongs to the app. The table `playback` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `clip` | string | required | The name of the clip. |
| `speed` | number | `1` | How fast the clip plays, backward below 0 and still at 0. |
| `time` | number | `0` | The seconds of the clip where the instance starts. |
| `worldTime` | number | `0` | The `time` of the [render world](#renderworld3d) at the moment the instance starts, so the clip starts at `time` now. Without it, `time` is where the clip stands when the time of the world is 0. |

A table without a clip raises `An instance of a vertex animation needs the name of the "clip" that it plays.`, another clip `The vertex animation has no clip named "<name>".` and numbers that are not finite `A vertex animation plays at a finite speed, from a finite time.`

```lua
fan.customData = animation:customData({clip = 'Cheer', speed = 1.1, worldTime = world.time})
```

### animation:newMaterial(source)

Returns a new material of the surface `'vertexAnimation'` of [`graphics3d.surfaceShader`](#graphics3dsurfaceshadername) that plays the animation and looks like the material `source`, or like a new white one without it: its base color with its texture, its roughness, its metallic share, the light it gives off, its alpha and how it draws. It reads no other texture of the source and lights every lit model as `'lit'`.

### animation:newMaterials(materials)

Returns the list of the materials of every slot of the mesh, each made as `animation:newMaterial` does from the list `materials` of the model that the animation was baked from, such as the `materials` of its [`Model3D`](#model3d). A slot without a material takes the default material of glTF, so an empty list serves a model without materials. A list that lacks the material of a slot raises `The vertex animation draws with the material <place> of its model, but the list holds <count>. Give it the materials of the model that it was baked from.`

```lua
local fan = assets.load('crowds/fan.vertexanimation')
local materials = fan:newMaterials(assets.load('models/fan.glb').materials)
world:add({mesh = fan.mesh, materials = materials, customData = fan:customData({clip = 'Idle', worldTime = world.time})})
```

### animation:writeTo(material)

Writes the clips and the texture of the frames into a material whose surface shader includes `haylen/3d/vertexanimation3d.glsl`, so a shader of the app draws the crowd. A material of another shader raises `Only a material whose surface shader pastes the block "haylen_vertex_animation3d" takes a vertex animation. Take the surface "vertexAnimation" of "graphics3d.surfaceShader", or include "haylen/3d/vertexanimation3d.glsl" in the shader.`

## VertexAnimationData3D

The frames of the clips of a mesh on the CPU: the place, the normal and the tangent of every vertex at each frame. A place takes 16 bits along each axis of the box around every frame, and a direction 8 bits for each of its two numbers. Its read-only properties:

| Property | Type | Meaning |
| --- | --- | --- |
| `mesh` | [`MeshData3D`](#meshdata3d) | The mesh at the first frame of the first clip, whose box and sphere hold every frame. |
| `clips` | list of tables | The clips in their order, each with its `name`, its `duration` in seconds, its `framesPerSecond`, its `frameCount` and `loop`, `false` for a clip that holds its last frame. |
| `materials` | list | The place of the material of each slot of the mesh among the materials of its model, counted from 1, or `false` for a slot without one. |
| `box` | `Box3D` | The box around every frame of every clip. |
| `byteSize` | integer | The bytes of the frames, which their texture takes on the GPU besides the buffers of the mesh. |

### graphics3d.newVertexAnimationData(options)

Returns a new `VertexAnimationData3D` of frames that the app gives, such as those of a cloth or a wave that a simulation made. The table `options` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mesh` | [`MeshData3D`](#meshdata3d) | required | The mesh with the triangles, the submeshes, the levels of detail, the texture coordinates and the colors. Its skin and its morph targets stay out. |
| `clips` | list of tables | required | The clips, 1 to 64, each with its `name`, the list `frames` of `MeshData3D`, whose vertices stand in the order of the mesh with the normals and the tangents that the mesh has, `framesPerSecond`, `30`, and `loop`, `true`. The last frame of a clip that loops blends into its first one, so the clip leaves out the frame that repeats the first. |
| `materials` | list | `false` for each slot | The place of the material of each slot of the mesh among the materials of a model, counted from 1, or `false` for a slot without one. |

```lua
local flat = graphics3d.primitives.plane({size = m.vec2(2, 2), widthSegments = 16, depthSegments = 16})
local raised = graphics3d.meshTools.merge({{mesh = flat, transform = m.compose({0, 0.2, 0})}})
local lift = graphics3d.newVertexAnimationData({mesh = flat, clips = {{name = 'Lift', framesPerSecond = 2, frames = {flat, raised}}}})
```

### graphics3d.newVertexAnimationDataAsync(options)

Returns a promise of what `graphics3d.newVertexAnimationData` returns, packed on a worker, for the frames of a large mesh. The table also takes `owner` and `cancel`, which give the call up as [`graphics3d.newModelAsync`](#graphics3dnewmodelasyncbytes-options) does.

### graphics3d.bakeVertexAnimationAsync(bytes, options)

Returns a promise of the `VertexAnimationData3D` of a glTF model, whose bytes are a string or a data view of a GLB file or of a `.gltf` file whose buffers are all `data:` URIs. The meshes of the model join into one, which its skeleton, its morph targets and its nodes move at each frame of the clips. The bake runs on a worker and takes long for many frames, so an app bakes what it ships with [`haylen app bake vertex-animation`](../reference/commands.md#app-bake-vertex-animation). The table `options` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | `'model.glb'` | The name of the file that messages give the model. |
| `node` | string | the whole model | The name of the node whose meshes bake with those under it, with the place of that node at rest as the origin. |
| `clips` | list of strings | every clip | The names of the clips to bake, in the order they get. |
| `heldClips` | list of strings | none | The names of the clips that hold their last frame instead of looping. |
| `framesPerSecond` | number | `30` | The frames of each second of a clip. |
| `tangents` | boolean | `false` | Whether to bake the tangents, which a surface that reads normal maps needs. |
| `lods` | table | none | The options of [`meshTools.generateLods`](#mesh-tools), for levels of detail that move with every frame. A model without normals is flat shaded, so its triangles keep corners of their own and it gets no levels. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first. |

```lua
async.spawn(function()
    local data = graphics3d.bakeVertexAnimationAsync(assets.bytes('models/fan.glb'), {name = 'fan.glb', clips = {'Idle', 'Cheer'}, framesPerSecond = 15, owner = self}):await()
    self.fan = graphics3d.newVertexAnimation(data, 'fan')
end)
```

### graphics3d.decodeVertexAnimation(bytes, name)

Returns the `VertexAnimationData3D` of the bytes of a `.vertexanimation` file, in a string or a data view, which `data:encode` or `haylen app bake vertex-animation` wrote. The optional string `name` is the name of the file in the message of a file that is damaged.

### data:encode()

Returns the bytes of a `.vertexanimation` file with the animation, as a string, which the app keeps or ships and `graphics3d.decodeVertexAnimation` reads.

### data:sample(clip, seconds, vertex)

Returns a table with the `position`, and the `normal` and the `tangent` where the mesh has them, of a vertex, counted from 1, at the seconds of the clip of the name, as the vertex stage moves it: wrapped for a clip that loops and held at the ends of another. An app reads there where a hand is that holds a flag. A vertex that the mesh lacks raises `The vertex animation has <count> vertices, counted from 1, and none at the place <vertex>.`

```lua
local hand = data:sample('Cheer', 0.5, 812).position
```

## Splats3D

A cloud of gaussian splats on the GPU, such as a capture of a real place, which draws each splat as the soft ellipse that its gaussian covers on the screen, blended from the farthest to the nearest in the color space of the cloud, in the color of its spherical harmonics toward the eye, as the [rendering guide](../3d/rendering.md#gaussian-splats) explains. The clouds of a glTF file of `KHR_gaussian_splatting` come in the `splats` of its [model](#model3d), a file of compressed splats of the format SPZ loads as the asset type [`splats3d`](assets.md), and `graphics3d.newSplats` makes one from numbers. Two handles of one cloud are `==`. Its read-only properties:

| Property | Type | Meaning |
| --- | --- | --- |
| `count` | integer | The splats of the cloud. |
| `degree` | integer | The degree of the spherical harmonics of its colors, from 0 to 4. |
| `colorSpace` | string | The color space of its colors, `'srgb'` for display sRGB or `'linear'`. |
| `bounds` | `Box3D` | The box around every splat out to three standard deviations, in meters in the space of the cloud. |
| `mesh` | [`Mesh3D`](#mesh3d) | A mesh that stands for the cloud in the instance that draws it, with the bounds of the cloud and no triangle that shows. |
| `material` | [`Material3D`](#material3d) | The material that stands for the cloud in the instance that draws it, unlit and blended, since the cloud colors its splats itself. Its `fog` tells whether the [fog](../3d/fog.md) of the view lies in front of the splats. |

### graphics3d.newSplats(splats, options)

Returns a new `Splats3D` from the table `splats`: the `positions` of the centers in meters as a list of `Vec3`, the `rotations` of the ellipsoids as a list of `Quat`, the `scales`, the standard deviations of each gaussian along its axes in meters, as a list of `Vec3`, the `opacities` from 0 to 1 as a list of numbers, the `degree` of the spherical harmonics, `0` by default, the `harmonics`, `(degree + 1)²` coefficients for each splat one after another as a list of `Vec3`, the coefficient of degree 0 first in the order of `KHR_gaussian_splatting`, and the `colorSpace`, `'srgb'` by default or `'linear'`. Each list may also be the bytes of its floats one after another, 3 for a `Vec3`, 4 for a `Quat` and 1 for a number, as a file holds them. The color of a splat toward the eye is the sum of its harmonics plus one half. The table `options` takes the `label` of its images, `splats` by default. An unknown key raises `Unknown option "<key>".`

The splats raise the sentence of the first check they fail: `A cloud of splats holds no splats. Give it at least one position.`, `A cloud of splats holds <count> splats, past the 16777216 of one cloud. Split it into smaller clouds.`, `A cloud of splats needs a rotation, a scale and an opacity for each of its positions.`, `The degree of the spherical harmonics of a cloud of splats must lie between 0 and 4.`, `A cloud of splats of degree <degree> needs <count> coefficients of its spherical harmonics for each splat.`, `The splat <number> of <count> of a cloud holds a value that is not finite.`, `The rotation of the splat <number> of <count> of a cloud has a length of 0, which turns it no way. Give it a unit quaternion.`, `The scale of the splat <number> of <count> of a cloud is below 0 along an axis. Give each splat the standard deviations of its gaussian, which are 0 or more.`, `The opacity of the splat <number> of <count> of a cloud lies outside 0 to 1.` and `A coefficient of the spherical harmonics of a cloud of splats is not finite.`, and bytes that hold no whole number of values raise `The bytes of "<field>" hold <count> floats for each splat, and <count> bytes are no whole number of splats.`. A device that samples no images of floats raises `This device samples no images of floats or of half floats, which hold the splats of a cloud, so it draws no gaussian splats.`, and a cloud past the images of the device `The cloud holds <count> splats, past the <count> that the images of this device hold for a cloud of its degree. Split the cloud into smaller clouds.`. The messages count the splats from 1.

A load of a `splats3d` asset raises `The splats of "<file>" are damaged or in a version of SPZ that Haylen does not read. Export them again from the tool that made them.` for a file that is no whole file of SPZ and `The splats of "<file>" are <count>, past the 16777216 of one cloud. Split them into smaller files.` for one with too many splats.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local cloud = graphics3d.newSplats({
    positions = {m.vec3(0, 1, 0), m.vec3(0.3, 1.2, 0)},
    rotations = {m.quat(0, 0, 0, 1), m.quat(0, 0, 0, 1)},
    scales = {m.vec3(0.1, 0.1, 0.02), m.vec3(0.05, 0.2, 0.05)},
    opacities = {0.9, 0.6},
    harmonics = {m.vec3(1.2, 0.2, -0.4), m.vec3(-0.3, 0.8, 0.1)},
})
local world = graphics3d.renderWorld(scene.world(self))
local instance = world:add({mesh = cloud.mesh, materials = {cloud.material}})
instance.splats = cloud
```

## Material3D

How a surface of a mesh draws. Every handle of one material is the same material, so a change through one handle shows through every instance that draws with it from the next frame, and `==` is `true` for two handles of one material. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `model` | string | `'lit'` | How light reaches the surface: `'lit'` by the metallic and roughness model of glTF, `'unlit'` the color as it is, `'lambert'` and `'blinnPhong'` the cheap matte and shiny models, `'toon'`, `'hair'`, `'shadowOnly'` only the shadows that fall on it, and `'matcap'`, `'normal'`, `'depth'` and `'distance'` a value in place of the lights, as the [materials guide](../3d/materials.md#models-of-a-material) explains. The model `'shadowOnly'` takes the alpha mode `'blend'`, `'matcap'` needs `matcapTexture`, and a material with a shader takes only `'lit'` and `'unlit'`. |
| `toonBands` | number | `3` | The number of flat bands of light of the model `'toon'`, 1 or more. Another value raises `The toon bands of a material must be a finite number of 1 or more.` |
| `toonSoftness` | number | `0.05` | The share of a band that the edges between the bands soften over, from 0 to 1. Another value raises `The toon softness of a material must lie from 0 to 1.` |
| `hairShift` | number | `0.1` | How far the two highlights of the model `'hair'` move apart along the normal, from -1 to 1. Another value raises `The hair shift of a material must lie from -1 to 1.` |
| `matcapTexture` | `Texture` or `nil` | `nil` | The picture of a lit ball that fills its image, which the model `'matcap'` shows. |
| `rangeStart`, `rangeEnd` | number | `0`, `10` | The meters up to which the models `'depth'` and `'distance'` show white and from which they show black. A start past the end turns the shades around, and equal, negative or not finite values raise `The start and the end of the range of a material must be two different finite numbers of meters of 0 or more.` |
| `environmentMapping` | string | `'none'` | The sky that a surface of the models `'unlit'`, `'lambert'` and `'blinnPhong'` shows: `'none'`, its `'reflection'` or its `'refraction'` by `ior`, blurred by `roughness`, as the [materials guide](../3d/materials.md#environment-mapping) explains. |
| `environmentBlend` | string | `'multiply'` | How that sky joins the color: `'multiply'`, `'mix'` or `'add'`. |
| `environmentStrength` | number | `1` | How much of that sky joins the color, from 0 to 1. Another value raises `The environment strength of a material must lie from 0 to 1.` |
| `baseColor` | `Color` | white | The color of the surface in sRGB, multiplied by the texture and the colors of the vertices. |
| `baseColorTexture` | `Texture` or `nil` | `nil` | The flat texture of the color, which `uv0` of the mesh reads, as every texture of a material does. A texture of another kind raises `The base color texture of a material must be a flat texture, not one of the kind "<kind>".`, the depth texture of a render target raises `The base color texture of a material must hold colors, not the depth of a render target.`, one in a format that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter) raises `The base color texture of a material is filtered, and this device samples the format "<format>" only without filtering. ...`, and so does every other texture with its own name. |
| `metallic` | number | `0` | From 0 for a dielectric, whose base color is the color it scatters, to 1 for a metal, whose base color tints its reflections. Another value raises `The metallic share of a material must lie from 0 to 1.` |
| `roughness` | number | `0.5` | From 0 for a mirror to 1 for a matte surface. Another value raises `The roughness of a material must lie from 0 to 1.` |
| `metallicRoughnessTexture` | `Texture` or `nil` | `nil` | The linear texture whose blue channel scales `metallic` and whose green channel scales `roughness`. This texture, the normal texture and the occlusion texture hold values, so a texture of another `colorSpace` raises `The metallic and roughness texture of a material holds values, not colors, so it takes a texture of the color space "linear", such as one loaded with the option colorSpace = "linear", not one of "<space>".`, and so do the other two with their own names. |
| `normalTexture` | `Texture` or `nil` | `nil` | The linear texture of normals in the space of the tangents of the surface. |
| `normalScale` | number | `1` | How far the normal texture tilts the surface, any finite number. Another value raises `The normal scale of a material must be a finite number.` |
| `occlusionTexture` | `Texture` or `nil` | `nil` | The linear texture whose red channel darkens the light of the ambient and hemisphere lights. |
| `occlusionStrength` | number | `1` | How much the occlusion texture darkens, from 0 to 1. Another value raises `The occlusion strength of a material must lie from 0 to 1.` |
| `emissiveColor` | `Color` | black | The color the surface gives off in sRGB, whatever lights it. A color that is not finite raises `The "emissiveColor" of a material must be a color of finite numbers.` |
| `emissiveTexture` | `Texture` or `nil` | `nil` | The sRGB texture that multiplies `emissiveColor`. |
| `emissiveStrength` | number | `1` | The light the surface gives off for a white emissive color, in candela per square meter, 0 or more. Another value raises `The emissive strength of a material must be a finite number of 0 or more.` |
| `baseColorTransform`, `metallicRoughnessTransform`, `normalTransform`, `occlusionTransform`, `emissiveTransform` | table | `{}` | How each texture reads the texture coordinates of the mesh, `{texCoord, offset, rotation, scale}`: the set of texture coordinates `0` or `1`, `0` by default, the `offset` and the `scale` as `Vec2` values with the `rotation` in radians that the texture transform of glTF gives, as the [materials guide](../3d/materials.md#how-surfaces-reflect-light) explains. Other texture coordinates raise `A texture or a map of a material reads the texture coordinates 0 or 1.`, a transform that is not finite raises `The offset, rotation and scale of a texture or a map of a material must be finite numbers.`, and a texture that reads the coordinates `1` on a mesh without `uv1` fails at its first draw with `A texture or a map of a material reads the second texture coordinates, which the mesh it draws lacks. Give the mesh second texture coordinates, or set the "texCoord" of its transform to 0.` |
| `imageLayout` | string | `'mono'` | How the textures of the material hold a stereo image: `'mono'`, one image for both eyes, or `'sideBySide'` and `'topAndBottom'`, the image of the left eye in the left or upper half and that of the right eye in the other, so the camera of each eye reads its half through the coordinates that the transform of each texture gives, such as a video of 180 or 360 degrees on the inside of a sphere, as the [guide](../3d/cameras.md#panoramas-around-the-view) explains. |
| `alphaMode` | string | `'opaque'` | `'opaque'` ignores the alpha, `'mask'` draws only where the alpha reaches `alphaCutoff`, `'hashed'` draws each point where the alpha reaches a threshold of noise, and `'blend'` draws over what lies behind, sorted from back to front. The [materials guide](../3d/materials.md#transparency) compares them. |
| `alphaCutoff` | number | `0.5` | The alpha from which a masked surface draws. A cutoff above 1 hides the whole surface. A value below 0 or one that is not finite raises `The alpha cutoff of a material must be a finite number of 0 or more.` |
| `depthWrite` | string | `'auto'` | Whether the surface writes its depth: `'auto'` for every surface but a blended one, `'always'`, `'never'`, or `'prepass'` for a blended surface that draws its depth first and its color only on its nearest layer, as the [materials guide](../3d/materials.md#depth-of-transparent-surfaces) explains. |
| `fadeStart`, `fadeEnd` | number | `0` | The distances from the camera in meters over which the standard surface fades out, whole at `fadeStart` and gone at `fadeEnd`, so a start below the end fades it as it goes away and a start past the end as it comes near, as the [materials guide](../3d/materials.md#distance-fade) explains. Equal distances keep it whole. A distance below 0 or not finite raises `The fade distances of a material must be finite numbers of meters of 0 or more.`, a fade of an alpha mode other than `'hashed'` and `'blend'` raises `A material that fades with the distance takes the alpha mode "hashed" or "blend", which draw the alpha that the fade lowers.`, and a fade of a material with a shader raises `Only the standard surface fades with the distance, so a material with a shader of its own reads the distance in its shader. Set its fade distances equal, or leave out its shader.` |
| `transmission` | number | `0` | The share of the light behind a lit surface that passes through it, from 0 to 1, tinted by the base color, as the [materials guide](../3d/materials.md#transmission-and-refraction) explains. Another value raises `The transmission of a material must lie from 0 to 1.`, a transmission above 0 on a model besides `'lit'`, `'toon'` and `'hair'` raises `A material of the model "<model>" lets no light through, so its transmission must be 0. Give it the model "lit", "toon" or "hair", or set its transmission to 0.` The surface takes any alpha mode, and light passes through the points that a mask or hashed alpha leaves. |
| `ior` | number | `1.5` | The index of refraction, which bends the light that passes through and sets how much a dielectric reflects. A value below 1 raises `The index of refraction of a material must be a finite number of 1 or more.` |
| `refraction` | string | `'thin'` | The shape of the volume that the light crosses behind a transmissive surface: `'thin'` for a wall with no depth, which lets the light through straight, `'sphere'` for a round body as wide as `thickness`, which turns what lies behind over like a lens, and `'planar'` for a slab as deep as `thickness`, which shifts it to the side, as the [materials guide](../3d/materials.md#transmission-and-refraction) explains. |
| `thickness` | number | `0` | The depth in meters of the volume behind each point of a transmissive surface, along the scale of its instance, which a `'sphere'` or `'planar'` refraction crosses, and 0 for a thin wall whatever the refraction. The light behind a surface with `subsurface` crosses at least this thickness. A value below 0 raises `The thickness of a material must be a finite number of 0 or more.` |
| `attenuationColor` | `Color` | white | The color that light takes after it crosses `attenuationDistance` meters of the volume. A color that is not finite raises `The "attenuationColor" of a material must be a color of finite numbers.` |
| `attenuationDistance` | number | `math.huge` | The meters after which light inside the volume takes the attenuation color. A value that is not above 0 raises `The attenuation distance of a material must be above 0, or infinite for light that keeps its color.` |
| `dispersion` | number | `0` | How far the index of refraction of a transmissive volume spreads over the colors, 20 over the Abbe number of the glass, so the view behind the edges of a gem splits into colors, as the [materials guide](../3d/materials.md#layers-of-materials) explains. A value below 0 raises `The dispersion of a material must be a finite number of 0 or more.` |
| `caustics` | boolean | `false` | Whether a transmissive volume focuses the light it lets through into caustics on what lies behind it, as a glass ball or a lens does, on the modern tier, as the [lighting guide](../3d/lighting.md#caustics) explains. A volume of the refraction `'thin'` or a `thickness` of 0 focuses nothing. |
| `specular` | number | `1` | The strength of the reflection of a dielectric, from 0 to 1, by the specular layer of glTF. |
| `specularColor` | `Color` | white | The tint in sRGB of the reflection of a dielectric at the angle it faces the light. |
| `clearcoat` | number | `0` | The share of a clear varnish over the surface, from 0 to 1, as car paint and lacquered wood have. |
| `clearcoatRoughness` | number | `0` | The roughness of the clear coat, from 0 to 1. |
| `clearcoatNormalScale` | number | `1` | How far the normal map of the clear coat tilts it, any finite number. |
| `sheenColor` | `Color` | black | The color in sRGB of the glow of the fibers of cloth at grazing angles, as velvet and satin show, and black for none. |
| `sheenRoughness` | number | `0` | The roughness of the sheen, from 0 to 1. |
| `iridescence` | number | `0` | The share of the thin film that tints the reflection, from 0 to 1, as a soap bubble or an oil slick does. |
| `iridescenceIor` | number | `1.3` | The index of refraction of the thin film, 1 or more. A value below 1 raises `The index of refraction of the thin film of a material must be a finite number of 1 or more.` |
| `iridescenceThicknessMinimum` | number | `100` | The thinnest film in nanometers, which the thickness map picks at 0. |
| `iridescenceThicknessMaximum` | number | `400` | The thickest film in nanometers, which the thickness map picks at 1 and a material without the map takes. A thickness below 0 raises `The thicknesses of the thin film of a material must be finite numbers of nanometers of 0 or more.` |
| `anisotropy` | number | `0` | How far the highlight stretches along the tangents of the mesh, from 0 to 1, as brushed metal and hair show. |
| `anisotropyRotation` | number | `0` | The turn in radians of the direction of the stretch from the tangents. |
| `diffuseTransmission` | number | `0` | The share of the light that reaches the back of a thin surface and passes through as a diffuse glow, from 0 to 1, as a leaf, paper or a lampshade lets it. |
| `diffuseTransmissionColor` | `Color` | white | The color in sRGB of the light that passes from behind. |
| `transmissionScatter` | number | `0` | The share of `transmission` that scatters into diffuse light instead of passing straight, from 0 to 1, as frosted glass, paper and a thin sheet of wax show, which the [materials guide](../3d/materials.md#layers-of-materials) explains. |
| `transmissionScatterColor` | `Color` | white | The color in sRGB of the scattered light. |
| `transmissionScatterAnisotropy` | number | `0` | Where the scattered light goes, from -1 for light that goes back toward the light, so the surface looks opaque, through 0 for half each way to 1 for light that goes through the surface, without either end. Another value raises `The transmission scatter anisotropy of a material must lie between -1 and 1, without either end.` |
| `flakes` | number | `0` | The share of flakes of metal in the base, from 0 to 1, which sparkle near the eye and blend into a metal of their share far away, as metallic paint does. |
| `flakeDensity` | number | `500` | The cells of the grid of flakes for each unit of the texture coordinates, above 0. Another value raises `The flake density of a material must be a finite number of cells above 0 for each unit of its texture coordinates.` |
| `flakeTilt` | number | `0.3` | How far the normal of each flake tilts, from 0 to 1. |
| `flakeRoughness` | number | `0.2` | The roughness of each flake, from 0 to 1. |
| `flakeColor` | `Color` | white | The color of the flakes in sRGB. |
| `retroreflection` | number | `0` | The share of the reflection of the base that goes back toward the light it comes from instead of mirroring it, from 0 to 1, as road signs, safety vests and the eyes of a cat show. |
| `subsurface` | number | `0` | The share of the diffuse light that scatters under the surface, from 0 to 1, as skin, wax, marble and leaves let it, which the [materials guide](../3d/materials.md#layers-of-materials) explains. |
| `subsurfaceColor` | `Color` | white | The color in sRGB that the light under the surface takes, times the base color. |
| `subsurfaceRadius` | number | `0.01` | How far in meters the light wanders under the surface before it leaves, above 0. Another value raises `The subsurface radius of a material must be a finite number of meters above 0.` |
| `subsurfaceRadiusScale` | `Color` | red `1`, green `0.5`, blue `0.25` | The linear scale of the radius for each color, so red light wanders farthest under skin. |
| `subsurfaceAnisotropy` | number | `0` | How the light that passes through the surface turns, from -1 for light that turns back to 1 for light that goes on, without either end. Another value raises `The subsurface anisotropy of a material must lie between -1 and 1, without either end.` |
| `projection` | string | `'uv'` | How the five textures read the surface: `'uv'` along the texture coordinates of the mesh, `'world'` projected on the three planes that face the axes of the world and `'object'` on those that face the axes of the mesh, blended by how squarely the surface faces each plane, as the [materials guide](../3d/materials.md#textures-along-the-world) explains. A projection draws on any mesh, and on a mesh without texture coordinates it reads the textures along the projection alone. |
| `projectionScale` | number | `1` | The repeats of a texture in each meter of a projection, above 0. Another value raises `The projection scale of a material must be a finite number of repeats above 0 for each meter.` |
| `projectionSharpness` | number | `4` | How narrow the blend between the planes of a projection is, from 1 for a soft blend upward. Another value raises `The projection sharpness of a material must be a finite number of 1 or more.` |
| `stochasticTiling` | boolean | `false` | Whether each texture reads three times, shifted at random over a grid of triangles, so a texture that repeats over a large surface shows no grid. Without a projection it reads the texture coordinates, so a mesh without them fails at its first draw with `A material that tiles its textures at random along their texture coordinates draws on a mesh with texture coordinates, which the mesh it draws lacks. Give the mesh texture coordinates, or project the textures of the material along the world or the mesh with its "projection".` A projection or stochastic tiling on a material with a shader raises `Only the standard surface projects its textures and tiles them at random, so a material with a shader of its own reads its textures in its shader. Set its projection to "uv" and turn off its stochastic tiling, or leave out its shader.` |
| `heightScale` | number | `0.05` | How deep the relief of `heightMap` reaches where the map is black, in units of the texture coordinates, 0 or more, as the [materials guide](../3d/materials.md#relief-details-and-baked-light) explains. Another value raises `The height scale of a material must be a finite number of 0 or more, in units of its texture coordinates.` |
| `normalSpace` | string | `'tangent'` | The space of the normals of `normalTexture`: `'tangent'` relative to the surface, or `'object'` along the axes of the mesh, which needs no tangents, ignores `normalScale` and turns with the mesh, as the [materials guide](../3d/materials.md#normals-in-the-space-of-the-mesh) explains. The object space with a projection raises `A normal texture of the space "object" holds the normals of one mesh along its texture coordinates, which no projection reads. Set the projection of the material to "uv", or its normal space to "tangent".` |
| `bumpScale` | number | `0.01` | How far the full range of `bumpMap` rises, in meters of the mesh, any finite number, where a negative one turns bumps into dents. Another value raises `The bump scale, the displacement scale and the displacement bias of a material must be finite numbers of meters.` |
| `displacementScale`, `displacementBias` | number | `0.1`, `0` | How far `displacementMap` moves a vertex along its normal in meters of the mesh, its red times the scale plus the bias, any finite numbers, as the [materials guide](../3d/materials.md#displaced-surfaces) explains. Another value raises the same error as `bumpScale`. A mesh without normals fails at its first draw with `The displacement map of a material moves the vertices of the mesh it draws along their normals, which the mesh lacks. Give the mesh normals, or leave the displacement map out of the material.` |
| `detailNormalScale` | number | `1` | How far the normals of `detailNormalMap` tilt the surface, any finite number. Another value raises `The detail normal scale of a material must be a finite number.` |
| `lightMapRange` | number | `8` | The brightest light that `lightMap` holds, which its colors times the fourth power of its alpha scale, above 0. Another value raises `The light map range of a material must be a finite number above 0.` |
| `lightMapMaxLod` | number | `1000` | The smallest mip level that `lightMap` reads, 0 for the full image, 1 for half of its size and so on, and every level by default. An image that holds the [parts of many copies](../3d/lightmaps.md#one-material-for-many-copies) takes a low one, so far copies never blend with their neighbors. Another value raises `The highest level of detail of the light map of a material must be a finite number of 0 or more.` |
| `lightMapBicubic` | boolean | `false` | Whether `lightMap`, `lightMapDirection` and `shadowMask` blend their texels by a cubic curve, which hides the steps of large texels up close and takes four reads of each. |
| `mapTexture` | `Texture` or `nil` | `nil` | The texture array of the color space `'linear'` that holds every map of the material, one layer each, such as one of [`graphics3d.newMapTexture`](#graphics3dnewmaptextureimages). Its maps read the texture coordinates of the mesh, so a mesh without them fails at its first draw with `The maps and the flakes of a material read the texture coordinates of the mesh it draws, which the mesh lacks. Give the mesh texture coordinates, or leave the map texture and the flakes out of the material.` Another texture raises `The map texture of a material must be a texture array of the color space "linear", which holds every map of the material as values, such as one made with "graphics3d.newMapTexture".` |
| `clearcoatMap`, `clearcoatRoughnessMap`, `clearcoatNormalMap`, `sheenColorMap`, `sheenRoughnessMap`, `specularMap`, `specularColorMap`, `iridescenceMap`, `iridescenceThicknessMap`, `anisotropyMap`, `diffuseTransmissionMap`, `diffuseTransmissionColorMap`, `subsurfaceMap`, `subsurfaceColorMap`, `alphaMap`, `heightMap`, `bumpMap`, `displacementMap`, `detailColorMap`, `detailNormalMap`, `lightMap`, `transmissionMap`, `thicknessMap`, `retroreflectionMap`, `toonRampMap`, `transmissionScatterMap`, `transmissionScatterColorMap`, `lightMapDirection`, `shadowMask` | table or `nil` | `nil` | A map of a layer, `{layer, texCoord, offset, rotation, scale, wrapU, wrapV}`: the `layer` of `mapTexture` from 1, the fields of a texture transform as the transforms of the textures take them, and its wraps `'clamp'`, `'repeat'` or `'mirror'`, `'repeat'` by default. Each map scales its value by the channel that glTF names, or the red of `subsurfaceMap` and the colors of `subsurfaceColorMap`, as the [materials guide](../3d/materials.md#layers-of-materials) lists, and the red of `alphaMap` scales the alpha, the red of `heightMap` raises the relief, the red of `bumpMap` tilts the normals, the red of `displacementMap` moves the vertices, the colors of `detailColorMap` and `detailNormalMap` add details the colors and alpha of `lightMap` hold baked light, the colors of `lightMapDirection` hold where that light comes from and the channels of `shadowMask` the baked shadows of [mixed lights](../3d/lightmaps.md#mixed-lights), as the [materials guide](../3d/materials.md#relief-details-and-baked-light) explains, while the colors of `toonRampMap` give the shades of the model `'toon'`, the red of `transmissionMap` scales `transmission`, the green of `thicknessMap` scales `thickness`, the red of `retroreflectionMap` scales `retroreflection`, the alpha of `transmissionScatterMap` scales `transmissionScatter` and the colors of `transmissionScatterColorMap` tint `transmissionScatterColor`, as the glTF extensions of transmission, volume and retroreflection give them. A map without a layer raises `A map of a material names its "layer", a layer of its map texture counted from 1, or is nil for no map.`, a layer that the texture lacks raises `A map of a material names a layer that its map texture of <count> layers lacks. Give the material a map texture with that layer, or leave the map out.`, the wrap `'border'` raises `A map of a material wraps with "clamp", "repeat" or "mirror", not with "border".`, and a `lightMapDirection` or a `shadowMask` without a `lightMap` raises `The light map direction and the shadow mask of a material go with its light map. Give the material a light map, or leave them out.` |
| `reflectionEnvironment` | `Environment3D` or `nil` | `nil` | The environment whose sky the surface reflects in place of the environment of its view, also behind a transmissive surface, while its ambient light stays that of the view, as the [environment guide](../3d/environment.md#the-reflection-environment-of-a-material) explains. The environment mapping of the material shows it too. A model that shows no sky raises `A material of the model "<model>" reflects no sky, so it takes no reflection environment. Give it an environment mapping, make it lit, or leave out its reflection environment.` |
| `doubleSided` | boolean | `false` | Whether the back faces draw too. A blended surface draws its back faces before its front faces. |
| `singlePass` | boolean | `false` | Whether a double-sided blended surface draws both of its faces in one draw, as [Two-sided transparency](../3d/materials.md#two-sided-transparency) explains. |
| `shadowFaces` | string | `'auto'` | The faces that cast shadows: `'auto'` for the faces the surface draws, `'front'`, `'back'` or `'both'`, as the [lighting guide](../3d/lighting.md#shadow-casting) explains. |
| `clipPlanes` | list of [`Plane3D`](math.md#plane3d) | `{}` | The planes of the world that cut the surface, at most 8 with those of the camera, as the [materials guide](../3d/materials.md#cutting-surfaces-with-planes) explains. A list that the property gives is a copy, so a change takes effect once the list is set again. A longer list raises `At most 8 clip planes cut a surface, not <count>.` |
| `clipMode` | string | `'union'` | How the planes of the list cut: `'union'` cuts a point behind any of them, `'intersection'` only a point behind all of them. |
| `clipShadows` | boolean | `false` | Whether the planes cut the shadow of the surface too, as the [lighting guide](../3d/lighting.md#shadow-casting) explains. |
| `clipCap` | boolean, `Material3D` or `nil` | `nil` | What closes the cuts through the surface, of the planes of the camera and of its clip groups too: `nil` the `cap` of the nearest [clip group](#clipgroup3d) that has one, unless `depthWrite` is `'never'`, `false` nothing, `true` this material and a material that one, as the [materials guide](../3d/materials.md#caps) explains. A material that is not opaque or tone mapped, that never writes its depth or that has transmission or an overlay raises `A cap closes a cut with a solid face, so its material needs the alpha mode "opaque", tone mapping and its depth, and no transmission and no overlay. Give the cap such a material with "clipCap", or set "clipCap" to false.`, one with a stencil, shells or a displacement map raises `A cap is one flat face that the renderer finds with the stencil, so its material takes no stencil, no shells and no displacement map. Give the cap another material with "clipCap", or set "clipCap" to false.`, and one whose own `clipCap` is another material raises `The material of a cap closes its own cuts with another material. Set "clipCap" of the material of the cap to true or false.` |
| `overlay` | boolean | `false` | Whether the surface draws in the overlay queue, after every other surface and over whatever lies in front of it, as the [rendering guide](../3d/rendering.md#the-order-of-the-draws) explains. |
| `toneMapped` | boolean | `true` | Whether the light of the surface takes the exposure, the grading and the tone mapping of its view. A surface without them draws after every other surface into a layer that the output lays over the toned image, so an unlit color shows as it is written, as the [post-processing guide](../3d/post-processing.md#surfaces-without-tone-mapping) explains. A transmission above 0 raises `A material without tone mapping draws after the light of its view, so no light passes through it. Turn on its tone mapping, or set its transmission to 0.` |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of the surface, with no effect while `toneMapped` is `false`. |
| `blend` | string | `'normal'` | How a blended surface lays its light over what lies behind it: `'normal'`, over it by its alpha, `'additive'`, added to it, as fire and sparks do, `'subtractive'`, taken away from it, `'multiply'`, multiplied with it where its alpha covers it, as a stain or a tinted film does, `'premultiplied'`, over it with light that is already multiplied by its alpha, as clear glass with bright highlights is, or `'custom'`, by `blendEquation`, as the [rendering guide](../3d/rendering.md#render-state) explains. A blend other than `'normal'` for a surface whose `alphaMode` is not `'blend'` raises `Only a blended surface lays its light over what lies behind it, so a material with a blend other than "normal" takes the alpha mode "blend".` |
| `blendEquation` | table | over by the alpha | The equation of the blend `'custom'`, `{colorOperation, sourceColor, destinationColor, alphaOperation, sourceAlpha, destinationAlpha}`, whose operations are `'add'`, `'subtract'`, `'reverseSubtract'`, `'minimum'` and `'maximum'` and whose factors are `'zero'`, `'one'`, `'sourceColor'`, `'oneMinusSourceColor'`, `'sourceAlpha'`, `'oneMinusSourceAlpha'`, `'destinationColor'`, `'oneMinusDestinationColor'`, `'destinationAlpha'`, `'oneMinusDestinationAlpha'` and `'sourceAlphaSaturated'`, on the light of the surface multiplied by its alpha. The factors `'blendColor'` and `'oneMinusBlendColor'` raise `A material holds no blend color, so its blend equation takes no factor "blendColor" or "oneMinusBlendColor".` |
| `depthTest` | string | `'nearer'` | Which depth of the view lets a point of the surface draw: `'nearer'`, where the point lies nearer than what the view holds, `'nearerOrEqual'`, `'equal'`, `'farther'`, `'fartherOrEqual'`, `'notEqual'`, `'always'` or `'never'`, in every pass of the view that draws the surface, its depth prepass included. |
| `depthBias`, `depthBiasSlope` | number | `0` | How far the surface moves toward the camera, in the smallest steps of depth of the view and in a share of its slope, so a decal, a road or a coat that lies on another surface wins over it without fighting. A value that is not finite raises `The depth bias and the depth bias slope of a material must be finite numbers.` |
| `colorWrite` | table | every channel | The channels of the image of the view that the surface writes, `{red, green, blue, alpha}`, each a boolean, so a surface that writes none still hides what lies behind it with its depth, as an invisible wall that keeps the water out of a boat does. |
| `stencil` | table or `nil` | `nil` | The stencil that the surface tests and writes in its views, `{compare, fail, depthFail, pass, reference, readMask, writeMask, backFaces}`, or `nil` for a surface that leaves it alone, as the [rendering guide](../3d/rendering.md#stencil) explains. The `compare` is `'never'`, `'less'`, `'equal'`, `'lessEqual'`, `'greater'`, `'notEqual'`, `'greaterEqual'` or `'always'`, the default, with the reference on the left. The operations `fail`, `depthFail` and `pass` are `'keep'`, the default, `'zero'`, `'replace'`, `'incrementClamp'`, `'decrementClamp'`, `'invert'`, `'incrementWrap'` or `'decrementWrap'`. The `reference`, `0`, the `readMask`, `255`, and the `writeMask`, `255`, are whole numbers from 0 to 255. The `backFaces` are a table with a `compare`, `fail`, `depthFail` and `pass` of the back faces, which test and write as the front ones without it. Reading it gives a table with every field, and writing one replaces it whole. |
| `renderOrder` | integer | `0` | The order of the surface among the surfaces of its queue, from `-128` to `127`, which draw from the lowest and then as their queue sorts them, so a road draws after the ground it lies on. A value outside that range raises `The render order of a material must be a whole number from -128 to 127.` |
| `tags` | list of strings | `{}` | The names that the passes of [`graphics3d.addPass`](#graphics3daddpassname-pass-options) pick the surfaces they draw by, such as `{'water'}`. An empty name raises `A tag of a material must hold a name, such as "water".` |
| `flatShading` | boolean | `false` | Whether a lit surface shows each face with the normal of its plane, as a low polygon model or a cut gem does, whatever normals its mesh holds. |
| `dither` | boolean | `false` | Whether the light of the surface takes a noise of one step of a byte, which hides the bands of a smooth gradient, such as a sky dome or a soft glow. A raw shader with `flatShading` or `dither` raises `The raw shader "<name>" writes its color as it is, so it shades no faces flat and dithers nothing. Set the "flatShading" and "dither" of its material to false.` |
| `reactive` | boolean | `true` | Whether a blended surface writes its alpha into the reactive mask of the views whose antialiasing reads it, such as an upscaler of a plugin, which then trusts the history of the pixels it covers less, so smoke, sparks and glass that move apart from the surfaces behind them leave no trails, as the [graphics guide](../3d/rendering.md#the-frame-data-of-upscalers) explains. A blended surface that moves with what lies behind it, such as a decal, turns it off. |
| `shader` | `Shader` or `nil` | `nil` | A surface shader, which gives each point its color, alpha, normal and the rest of the model of glTF in place of the standard surface and may move each vertex, as the [surface shaders guide](../3d/surfaces.md) explains, or a raw shader, which writes its own vertex and fragment stages and draws its color as it is, as the [raw shaders guide](../3d/raw-shaders.md) explains. The options above keep the model, the alpha mode, the depth write, the faces, the overlay queue and a transmission above 0, while the factors and textures of the standard surface stay unread. A shader that is neither raises `The shader "<name>" is neither a surface shader nor a raw shader of 3D. Compile it from a source that includes "haylen/3d/surface3d.glsl" and declares no program of its own, or that includes "haylen/3d/raw3d.glsl" and declares the program "raw3d".`, a raw shader of a material whose `model` is `'lit'` raises `The raw shader "<name>" draws its color as it is, without the lights of its world. Set the "model" of its material to "unlit".`, one with a `softDistance` above 0 raises `The raw shader "<name>" reads no depth of its view, so it does not fade softly. Set the "softDistance" of its material to 0.`, and a shader compiled with another version of the shader library fails at its first draw with `The shader "<name>" was compiled with another version of the shader library. Run the app with "haylen app run", which compiles its shaders again.` |
| `shells` | integer | `1` | The copies of its mesh that a surface shader with the feature `shells`, such as the fur of [`graphics3d.surfaceShader`](#graphics3dsurfaceshadername), draws from the skin outward in one draw, from 1 to 64, as the [surface shaders guide](../3d/surfaces.md#shells) explains. Another count raises `The shells of a material must be a whole number from 1 to 64.`, and more than one on a material of another shader raises `Only a material whose surface shader draws in shells, such as the fur of "graphics3d.surfaceShader", takes more than one shell. Give it such a shader, or set its shells to 1.` |
| `contourWidth` | number | `0` | The width of the line that the back faces of the mesh draw around the surface and along the edges of its parts that stand before others, in `contourUnit`, and 0 for no line, as the [materials guide](../3d/materials.md#contours) explains. An opaque, masked or hashed standard surface takes one. Another number raises `The contour width of a material must be a finite number of 0 or more.` |
| `contourUnit` | string | `'meters'` | What the width counts: `'meters'` of the mesh, scaled with its instance, so the line thins with the distance, or `'points'` of the screen, so it keeps one width at every distance. |
| `contourColor` | `Color` | black | The color of the line, sRGB, which no light and no tint of an instance changes. |
| `wireframeWidth` | number | `0` | The width in points of the screen of the lines along the edges of the triangles of the mesh, and 0 for no lines, as the [materials guide](../3d/materials.md#wireframes) explains. A standard surface without a displacement map takes them, on a mesh with barycentric coordinates. Another number raises `The wireframe width of a material must be a finite number of 0 or more.` |
| `wireframeColor` | `Color` | black | The color of the lines, sRGB, which no light and no tint of an instance changes, blended by its alpha. |
| `wireframeOnly` | boolean | `false` | Whether the lines draw alone, from both sides, without the surface and its shadow. |
| `softDistance` | number | `0` | The meters over which a blended surface of a surface shader fades where it meets the opaque surfaces behind it, as soft particles do, and 0 for a hard edge. A soft surface makes its view draw a G-buffer. A value below 0 raises `The soft distance of a material must be a finite number of meters of 0 or more.`, and one on a material without a surface shader or with transmission raises `Only a material with a surface shader and without transmission fades softly, so give it a shader, such as the particles of "graphics3d.surfaceShader", or set its soft distance to 0.` |

A base color that is not finite raises a sentence that names its option, such as `The "baseColor" of a material must be a color of finite numbers.`, a share of a layer outside 0 to 1 raises a sentence such as `The clear coat of a material must lie from 0 to 1.`, and a clear coat normal scale or an anisotropy rotation that is not finite raises `The clear coat normal scale and the anisotropy rotation of a material must be finite numbers.`

```lua
local graphics3d = require('haylen.graphics3d')

local glass = graphics3d.newMaterial()
glass.alphaMode = 'blend'
glass.baseColor = {r = 0.8, g = 0.9, b = 1, a = 0.3}
glass.roughness = 0.05
```

### graphics3d.newMaterial(options)

Returns a new [`Material3D`](#material3d). The table `options` is optional and takes every property of a material, with its checks, and two more keys. The key `preset` names a [ready material](../3d/materials.md#ready-materials) whose options, surface shader and values the material starts from: `'brick'`, `'checker'`, `'colorMap'`, `'cut'`, `'dissolve'`, `'flakedPaint'`, `'foliage'`, `'frostedGlass'`, `'hologram'`, `'ice'`, `'lava'`, `'marble'`, `'seeThrough'`, `'shield'`, `'silhouette'`, `'water'`, `'wet'` or `'wood'`. The key `values` is a table of the uniforms and textures of the surface shader by name, with the values and the errors of [`material:set`](#materialsetname-value). A `preset` next to a `shader` raises `A material takes a "preset" or a "shader", not both, since a preset brings the surface shader that it needs.` The shader of a preset reads its color, texture, roughness, metallic share and light from its values, so `baseColor`, `baseColorTexture`, `metallic`, `roughness`, `metallicRoughnessTexture`, `emissiveColor`, `emissiveTexture` or `emissiveStrength` next to such a preset raises a sentence that names the value, such as `The preset "brick" takes its color from "surface_color" in "values", not from "baseColor".`, or `The preset "water" never reads "metallic", so leave it out.` where the shader has none. An unknown key raises `Unknown option "<key>".` A `.material3d` file holds the same options outside the code, and [`assets.load`](assets.md#assetsloadpath-type-options) makes its material, as [material files](../3d/materials.md#material-files) describe.

```lua
local graphics3d = require('haylen.graphics3d')

local leaves = graphics3d.newMaterial({baseColor = {r = 0.4, g = 0.7, b = 0.3, a = 1}, alphaMode = 'mask', doubleSided = true})
print(leaves.alphaCutoff) -- 0.5

local paper = graphics3d.newMaterial({preset = 'dissolve', values = {dissolve_amount = 0.3}})
```

### graphics3d.newMapTexture(images)

Returns a new `Texture`, the texture array that holds the maps of a material, from the list `images` of [`Image`](graphics.md#image) values, one for each layer in order, so the first image is the layer 1 of the maps. Every layer takes the widest width and the tallest height of the images, and a smaller image stretches with bilinear filtering, as the maps of one model often come at several sizes. The texture keeps the values of the images as they are, with the color space `'linear'`, the linear filter and mipmaps, and the maps of colors in it hold sRGB, which the surface decodes. A list without images raises `A map texture needs at least one image, one for each map of its material.`, an image without pixels raises `An image of a map texture is empty. Give each layer an image of at least one pixel.`, and an item that is no image raises `Item <index> of the images of a map texture is not an image. Make images with "graphics.decodeImage" or "graphics.newImage".`

```lua
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local layers = graphics3d.newMapTexture({graphics.decodeImage(coatBytes), graphics.decodeImage(sheenBytes)})
local paint = graphics3d.newMaterial({clearcoat = 1, mapTexture = layers, clearcoatMap = {layer = 1}, sheenColor = {r = 1, g = 1, b = 1, a = 1}, sheenColorMap = {layer = 2, scale = m.vec2(4, 4)}})
```

### material:set(name, value)

Sets a uniform or a texture of the surface shader or the raw shader of the material by its name in the source. A number fills a `float` or an `int`, a `Vec2` or a `Vec3` fills a `vec2` or a `vec3`, or an `ivec2` or an `ivec3` with whole numbers, a `Vec4` fills a `vec4` or an `ivec4`, a table with the fields of a vector fills the same as the vector, a `Color` fills a `vec3` with its red, green and blue or a `vec4` with all four, a `Mat4` fills a `mat4`, and a list of numbers fills an array or any uniform at once, a matrix by columns. A texture, or `nil` to take it away, fills a texture, and a flat texture that the material lacks reads as white. The values reach the GPU with the next frame.

A material without a surface shader raises `The material has no surface shader, so it has no uniforms or textures of its own. Give it a shader with the option "shader".`, an unknown name raises `The shader "<shader>" has no uniform named "<name>".`, a value of the wrong size raises `The uniform "<name>" is <shape> "<type>", which takes <count> numbers, not <count>.`, numbers that are not finite raise `The uniform "<name>" takes finite numbers.`, a number that no integer of 32 bits holds raises `The uniform "<name>" takes whole numbers from -2147483648 to 2147483647.` for a uniform of integers, and a texture of another kind than the source declares raises `The texture "<name>" of the shader "<shader>" takes a texture of the kind "<kind>", not one of "<kind>".`

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local lava = graphics3d.newMaterial({shader = assets.shader('shaders/lava.shader')})
lava:set('lava_hot', {r = 4, g = 1.2, b = 0.2, a = 1})
lava:set('lava_flow', {0.02, 0.01, 0, 0})
lava:set('lava_noise', assets.texture('textures/noise.png', {colorSpace = 'linear'}))
```

### material:get(name)

Returns the value of a uniform of the surface shader or the raw shader, which until it is set is zero or, for the `'water'` and `'foliage'` surfaces of the engine, the value of their preset: a number for a `float` or an `int`, a `Vec2` for a `vec2` or an `ivec2`, a `Vec3` for a `vec3` or an `ivec3`, a `Color` for a `vec4` and a list of numbers for an `ivec4`, an array or a `mat4`. A texture returns the texture set, or `nil`. It raises as `set` does for a material without a shader or an unknown name.

```lua
local hot = lava:get('lava_hot')
print(hot.r) -- 4
```

## MaterialGraph3D

The graph of a material that a tool builds, whose [guide](../3d/material-graphs.md) explains nodes, links and outputs. The names of its parameters, functions, subgraphs and their values need letters, digits and single underscores, start with a letter and do not start with `haylen_`, `graph_` or `gl_`. The types of values are `'float'`, `'vec2'`, `'vec3'` and `'vec4'`, and a parameter is also `'texture'`.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `features` | table or nil | Read and write | The [features of 3D](../3d/material-graphs.md#the-features-of-a-graph) that the material draws with, a list of the names of `graphics3d.features` of `haylen.json`, such as `{'shadows', 'skinning'}`. A `nil`, the default, takes every feature that the app keeps. A name that is no feature of 3D, or a name given twice, raises a sentence that names it. |
| `text` | string | Read | The text of the `.materialgraph` file, the same for the same graph in whatever order its parts came. |

### graphics3d.newMaterialGraph(text)

Returns a new `MaterialGraph3D`, empty or read from the `text` of a `.materialgraph` file. A text that is no graph raises a sentence that starts with `The material graph "newMaterialGraph"` and says what it needs.

```lua
local graphics3d = require('haylen.graphics3d')

local graph = graphics3d.newMaterialGraph()
graph:addParameter('glow', {type = 'float', range = {0, 10}})
local rim = graph:addNode('fresnel', {inputs = {power = 3}})
local light = graph:addNode('multiply', {inputs = {a = {node = rim}, b = {parameter = 'glow'}}})
graph:addNode('surface', {id = 'out', inputs = {emission = {node = light, channels = 'xxx'}}})
print(graph.text)
```

### graph:addParameter(name, options)

Adds a value that the app sets with [`material:set`](#materialsetname-value), or puts it in the place of the parameter of that name. The options describe it for the editors of materials:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'float'` | The type of the value. |
| `color` | boolean | `false` | Whether a `'vec3'` or a `'vec4'` is a color. |
| `range` | table | `nil` | The smallest and the largest value that an editor offers, as `{min, max}`. |
| `unit` | string | `nil` | The unit of the number, such as `'m'`. |
| `group` | string | `nil` | The group that an editor shows the parameter in. |

### graph:addNode(type, options)

Adds a node and returns its id. The `type` is a kind of node of the compiler, the name of a function or the name of a subgraph:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `id` | string | The type and a number, such as `'multiply2'` | The name of the node in the links. |
| `inputs` | table | `{}` | The inputs by name, each a value as [`graph:setInput`](#graphsetinputid-input-value-options) takes it. |
| `texture` | string | `nil` | The parameter that a node of a texture reads. |
| `steps` | integer | `nil` | The steps of a node that marches. |
| `name` | string | `nil` | The input of the subgraph that a node of the type `'input'` gives. |
| `subgraph` | string | `nil` | The subgraph that holds the node, in place of the graph. |

### graph:setInput(id, input, value, options)

Sets an input of the node `id`. The `value` is a number, a `Vec2`, a `Vec3`, a `Vec4`, a list of 2 to 4 numbers or a link, a table with either the `node` or the `parameter` that the value comes from, the `output` it reads of a node of several outputs and the `channels` it picks, such as `'rgb'`. A `nil` gives the input its default again. The options take the `subgraph` that holds the node.

### graph:removeNode(id, options)

Removes the node with every link that reads it. The options take the `subgraph` that holds the node.

### graph:addFunction(name, options)

Adds a function that nodes call by its name, or puts it in the place of the function of that name. The options take the `inputs`, a table of types by name, the type that it `returns`, `'float'` by default, and the `code` of its body in the Haylen shader language.

```lua
graph:addFunction('stripes', {inputs = {x = 'float'}, returns = 'float', code = 'return step(0.5, fract(x * 8.0));'})
```

### graph:addSubgraph(name, options)

Adds an empty group of nodes that a node uses as one, whose options take the types of its `inputs` and `outputs` by name. The nodes join it with the option `subgraph` of `graph:addNode`, one of the type `'input'` for each input and one of the type `'return'` with an input for each output.

### graph:removeParameter(name)

Removes the parameter. The links that read it stay, and `graph:problems` names them.

### graph:removeFunction(name)

Removes the function.

### graph:removeSubgraph(name)

Removes the subgraph with its nodes.

### graph:document()

Returns a copy of the graph as the table of its file, with `features`, `parameters`, `nodes`, `functions` and `subgraphs`.

### graph:problems()

Returns the list of the mistakes that need no compiler: a link to a node or a parameter that the graph lacks, a texture that no parameter gives, wrong channels, nodes that form a cycle and a graph without exactly one output. Each one is a table with its `message`, the `node` it belongs to and the `subgraph` of that node, without the keys that do not apply. The types of the nodes and the sizes of their values are checked by the compiler.

### graph:saveAsync(path, options)

Saves the graph into the content of the app under the `path`, such as `'shaders/lava.materialgraph'`, through the development server, and returns a promise of `true` once the graph compiled and its package reached the app. The options take an `owner` and a `cancel`. The promise rejects with one of these codes:

| Code | Cause |
| --- | --- |
| `unsupported` | The app runs without a development server, as every app that ships does. |
| `shaderFailed` | The graph is saved and does not compile. The `data` holds the `path` and the `line` of the mistake. |
| `failed` | The server did not write the file, or it is out of reach, such as after `haylen app run` ended. |

A path outside `shaders/` or without the extension raises `A material graph saves under a path of the content such as "shaders/lava.materialgraph", not "<path>".`, and a graph with problems raises the first one.

## RenderWorld3D

What the 3D renderer draws: mesh instances placed in the world in meters, the lights that light them, the decals that lie on them, the reflection probes that they mirror, the grids of light probes that hold the light around them and the volumes of fog that lie in front of them. The renderer keeps the data of each instance on the GPU and sends only what changed since the frame before. Its properties `size`, the count of its instances, `lightCount`, the count of its lights, `decalCount`, the count of its decals, `reflectionProbeCount`, the count of its reflection probes, `lightProbeGridCount`, the count of its grids of light probes, `fogVolumeCount`, the count of its volumes of fog, `occluderCount`, the count of its occluders, `lodGroupCount`, the count of its groups of levels of detail, and `clipGroupCount`, the count of its clip groups, read. The property `origin`, a [`DVec3`](math.md#dvec3), reads the place in the world that the zero of its positions stands for, which is the [origin](nodes3d.md#treeorigin) of the tree of 3D nodes of its scene. Everything in the render world moves with it. These properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `time` | number | `0` | The time of the world in seconds, which surface shaders read to move grass, waves and particles, and which every frame that draws the world moves by the time of the frame times `timeScale`, as the [surface shaders guide](../3d/surfaces.md#the-time-of-a-world) explains. A time that is not finite raises `The time of a render world must be a finite number of seconds.` |
| `timeScale` | number | `1` | How fast the time of the world moves, 0 to hold it still. A scale below 0 or not finite raises `The time scale of a render world must be a finite number of 0 or more.` |
| `environment` | [`Environment3D`](lighting3d.md#environment3d) or `nil` | `nil` | The sky around the world, which gives its surfaces their ambient light and reflections and the views that clear to `'environment'` their background, unless a camera has an environment of its own, as the [environment guide](../3d/environment.md) explains. |
| `environmentRotation` | `Quat` | identity | A rotation that turns the environment of the world after its own `rotation`, so worlds that share an environment turn it apart, which an [`environment3d` component](#the-environment-component) sets from the rotation of its node. A quaternion that is not of length one raises `The environment rotation of a render world must be a quaternion of length one.` |
| `fog` | [`Fog3D`](lighting3d.md#fog3d) or `nil` | `nil` | The fog between the eye and the surfaces and the background of every view of the world, unless a camera has one of its own, as the [fog guide](../3d/fog.md) explains. |

### graphics3d.renderWorld(world)

Returns the [`RenderWorld3D`](#renderworld3d) of the [`World`](nodes.md#world) `world`, which the world makes empty the first time it is asked for and keeps until it ends, so every call returns the same object. The `mesh3d` components of the 3D tree of the world show their meshes in it, and a view draws it through [`graphics3d.render`](#graphics3drenderworld-camera-options) or a camera. A destroyed world raises the sentence of [`World`](nodes.md#world).

```lua
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
print(world.size, world.lightCount) -- 0 0
```

### world:add(options)

Adds a [`MeshInstance3D`](#meshinstance3d) and returns it. An emitter, a system or a trail of [`haylen.particles3d`](particles3d.md) in place of the table joins the world as a part, which it returns, and shows until `world:remove` takes it out. The table `options` takes every property of an instance, and `mesh` and `materials` are required. An unknown key raises `Unknown option "<key>".`, a missing mesh raises `A mesh instance needs a mesh.`, an empty list of materials raises `A mesh instance needs at least one material.`, an item that is not a material raises `The item <item> of "materials" is not a material. Make materials with "graphics3d.newMaterial".`, a transform that is not finite raises `The transform of a mesh instance must hold finite numbers.`, custom data that is not finite raises `The custom data of a mesh instance must hold finite numbers.`, draw distances out of order raise `The draw distances of a mesh instance must be numbers of 0 or more, the least finite and at most the most.`, a bias that is not above 0 raises `The bias of the levels of detail of a mesh instance must be a finite number above 0.`, and an outline raises `The colors of the outline of a mesh instance must have channels from 0 to 1.`, `The width of the outline of a mesh instance must be a number of points above 0 and at most 32.`, `The glow of the outline of a mesh instance must be a number of points from 0 to 48.`, `The pulse of the outline of a mesh instance must be from 0 to 3 times a second.` or `The hidden opacity of the outline of a mesh instance must be a number from 0 to 1, the share of the outline that shows where the instance lies behind other surfaces.` for a value it cannot draw. A view raises `A 3D view draws at most 16 different outlines in a frame, and its mesh instances ask for more. Give more of them the same outline, with the same colors, width, hidden opacity, glow and pulse.` when its instances ask for more.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local crate = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}, transform = m.compose({0, 0, -5})})
print(world:contains(crate)) -- true
```

### world:addSprite(options)

Adds a [`Sprite3D`](#sprite3d) and returns it. The table `options` takes every property of a sprite besides `clipGroup` and the read-only ones, and `texture` is required. An unknown key raises `Unknown option "<key>".`, and a value that no sprite takes raises one of the errors of [Sprite3D](#sprite3d).

```lua
local pine = world:addSprite({texture = assets.texture('trees/pine.png'), pivot = m.vec2(0.5, 1), billboard = 'cylindrical', transform = m.compose({4, 0, -3})})
```

### world:addText(options)

Adds a [`Text3D`](#text3d) and returns it. The table `options` takes every property of a text besides `clipGroup` and the read-only ones, and `style`, its [text style](graphics2d.md#text-style). An unknown key raises `Unknown option "<key>".`, a value that no text takes raises one of the errors of [Text3D](#text3d), and an app without the plugin `haylen.text` raises `Text in the world needs the plugin "haylen.text". Take it out of "engine.remove" in "haylen.json" to use it.`.

```lua
local sign = world:addText({text = 'Harbor', style = {size = 40, color = '#FFFFE9A8'}, transform = m.compose({0, 2.3, 0})})
```

### world:addLines(options)

Adds [`Lines3D`](#lines3d) and returns them. The table `options` takes every property of lines besides `clipGroup` and the read-only ones, the options of [`lines:setData`](#linessetdatadata) and `data`, other `Lines3D` whose points these share. An unknown key raises `Unknown option "<key>".`, `data` together with any option of `lines:setData` raises `Lines with "data" share everything about the points of others, so they take no "<option>" of their own.`, and a value that no lines take raises one of the errors of [Lines3D](#lines3d).

```lua
local orbit = world:addLines({points = circle, closed = true, width = 1.5, dashes = {6, 4}})
local farther = world:addLines({data = orbit, width = 1.5, transform = m.compose({0, 0, 0}, nil, {2, 2, 2})})
```

### world:addPoints(options)

Adds [`Points3D`](#points3d) and returns them. The table `options` takes every property of points besides `clipGroup` and the read-only ones, the options of [`points:setData`](#pointssetdatadata) and `data`, other `Points3D` whose points these share. An unknown key raises `Unknown option "<key>".`, `data` together with any option of `points:setData` raises `Points with "data" share everything about the points of others, so they take no "<option>" of their own.`, and a value that no points take raises one of the errors of [Points3D](#points3d).

```lua
local stars = world:addPoints({points = positions, sizes = sizes, color = {r = 1, g = 0.95, b = 0.8, a = 1}})
```

### world:addPointCloud(options)

Adds a [`PointCloud3D`](#pointcloud3d) and returns it. The table `options` takes every property of a cloud besides `clipGroup` and `valid`, and `data` is required. An unknown key raises `Unknown option "<key>".`, a table without `data` raises `A point cloud needs its points in "data", which "graphics3d.newPointCloudData" makes and the clouds of a model hold.`, and a value that no cloud takes raises one of the errors of [PointCloud3D](#pointcloud3d).

```lua
local scan = world:addPointCloud({data = data, pixelSpacing = 1.5, transform = m.compose({0, 0, -20})})
```

### world:addGuiPanel(options)

Adds a [`GuiPanel3D`](#guipanel3d) and returns it. The table `options` is optional and takes every property of a panel besides `clipGroup` and the read-only ones, and `owner`, whose end closes the surface of the panel, or the default owner without one. An unknown key raises `Unknown option "<key>".`, a value that no panel takes raises one of the errors of [GuiPanel3D](#guipanel3d), and an app without the plugin `haylen.ui` raises `A panel of GUIs in the world needs the plugin "haylen.ui". Take it out of "engine.remove" in "haylen.json" to use it.`.

```lua
local menu = world:addGuiPanel({size = m.vec2(1.2, 0.8), curveRadius = 1.5, transform = m.compose({0, 1.5, -1.5}), owner = self})
ui.mount(ui.button{text = 'Start'}, {surface = menu.surface})
```

### world:addCaptions(options)

Adds a set of captions, [`Captions3D`](#captions3d), and returns it. The table `options` is optional and takes every property of the captions and `owner`, whose end ends them, or the default owner without one. An unknown key raises `Unknown option "<key>".`, a value that no captions take raises one of the errors of [Captions3D](#captions3d), and an app without the plugin `haylen.ui` raises `The captions of a world need the plugin "haylen.ui". Take it out of "engine.remove" in "haylen.json" to use them.`.

```lua
local captions = world:addCaptions({owner = self})
captions:show('Mind the step.', {speaker = 'Guide'})
```

### world:addWater(options)

Adds water that moves the surfaces of its material, a [`Water3D`](#water3d), and returns it. The table `options` takes the `material` and every property of the water besides `detailHeight` and `valid`. The option `material` is required. The option `waves` and the option `spectrum` exclude each other. An unknown key raises `Unknown option "<key>".`, and a value that no water takes raises one of the errors of [Water3D](#water3d).

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local surface = graphics3d.newMaterial({preset = 'water'})
local grid = graphics3d.newMesh(graphics3d.primitives.plane({size = m.vec2(200, 200), widthSegments = 100, depthSegments = 100}))
world:add({mesh = grid, materials = {surface}, castsShadows = false})
local sea = world:addWater({material = surface, spectrum = {direction = {1, 0.4}, windSpeed = 9}})
```

### world:addVolume(options)

Adds a [`Volume3D`](#volume3d) and returns it. The table `options` takes the `data`, which is required, and every property of the volume besides `clipGroup` and `valid`. A table without `data` raises `A volume needs its values in "data", which "graphics3d.newVolumeData" makes and the asset type "volume3d" loads.`, an unknown key raises `Unknown option "<key>".`, and a value that no volume takes raises one of the errors of [Volume3D](#volume3d).

```lua
local heat = world:addVolume({data = data, lit = false, density = 20, transform = m.compose({0, 1, 0})})
```

### world:remove(instance)

Removes an instance or a part of the world, which is a [`Sprite3D`](#sprite3d), [`Text3D`](#text3d), [`Lines3D`](#lines3d), [`Points3D`](#points3d), [`Volume3D`](#volume3d), [`PointCloud3D`](#pointcloud3d), [`GuiPanel3D`](#guipanel3d), [`Captions3D`](#captions3d), [`Water3D`](#water3d) or what [`haylen.particles3d`](particles3d.md) makes. A part of another world raises `This part belongs to another render world. Remove it from the world that you added it to.`. The instance then reads `valid` as `false`, and its other properties raise `The mesh instance is not in this render world, since it was removed or belongs to another world.` An instance of another world raises `This mesh instance belongs to another render world.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local spark = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
world:remove(spark)
print(spark.valid) -- false
```

### world:teleport(instance, transform)

Moves an instance of the world to the `Mat4` `transform` without motion, as a jump to another place, so temporal antialiasing and the effects of the screen take it as new where it lands instead of smearing it from where it was. A teleport to the transform that the instance holds changes nothing. Setting `transform` moves the instance with motion. An instance of another world raises `This mesh instance belongs to another render world.`, and a transform that is not finite raises `The transform of a mesh instance must hold finite numbers.`

```lua
world:teleport(player, m.compose({0, 0, 40}))
```

### world:raycast(ray, options)

Casts the [`Ray3D`](math.md#ray3d) `ray`, in the world, against the instances whose meshes are `pickable`, and returns a table of the nearest hit within the length of the ray, or `nil`. The ray first meets the sphere around each instance, which turns most of them away, and then the triangles of the first level of its mesh, in each copy of the batch of a batched instance, as [picking](../3d/render-worlds.md#picking) explains. A skinned or morphed instance meets the ray in its pose. The ray passes what the [clip planes](../3d/materials.md#cutting-surfaces-with-planes) of the materials and of the clip groups cut away, and ends at a cap where the body is solid behind it. The sprites and texts whose `pickable` is `true` meet it on their rectangle, and such lines and points within their width and the thresholds past it. The ray passes an instance or a copy that its transform squashes flat, such as one that grows from a scale of 0 along an axis. The instances of meshes that are not pickable stay out.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `layers` | integer | `0xFFFFFFFF` | The layers whose instances the ray reaches, those that share a bit with the `layers` of the instance. |
| `hidden` | boolean | `false` | Whether the ray reaches the instances whose `visible` is `false`, those that are `shadowOnly` and the hidden copies of a batch. |
| `camera` | `Camera3D` | none | The camera that the person looks through, by which the sprites and texts that face the camera turn and those with `screenSize` take their size. Without it they face the start of the ray, and the ray passes those with `screenSize`. The ray also passes what the `clipPlanes` of the camera cut away. |
| `viewSize` | `Vec2` | the view of `camera` over the visible part of the screen | The size in points of the screen of the view that `camera` draws, for a view that covers another place, such as an image of a GUI. |
| `threshold` | number | `0` | The meters past the edge of a line of [`Lines3D`](#lines3d) or a point of [`Points3D`](#points3d) or [`PointCloud3D`](#pointcloud3d) within which the ray still meets it. |
| `screenThreshold` | number | `0` | The same distance in points of the screen, which stays the same at any distance and density, for a tap or a click. It needs `camera`. |

The table holds `instance`, the [`MeshInstance3D`](#meshinstance3d) that the ray hits, `copy`, the copy of its batch that the ray hits, counted from 1, and 1 for an instance without a batch, and the fields of [`mesh:raycast`](#meshraycastray) in the world: `submesh`, `triangle`, `point`, `normal`, `smoothNormal`, `uv`, `front` and `distance`, the meters along the ray. The field `cap` tells whether the ray ended at the [cap](../3d/materials.md#caps) that closes the cut of a clip plane, which has no `triangle`: its `submesh` is the first one that the cap closes, its normals point at the side that is cut away, and its `uv` is the place in the pattern of the cap. The field `part` holds the [`Sprite3D`](#sprite3d), [`Text3D`](#text3d), [`Lines3D`](#lines3d), [`Points3D`](#points3d), [`Volume3D`](#volume3d), [`PointCloud3D`](#pointcloud3d), [`GuiPanel3D`](#guipanel3d) or [`Captions3D`](#captions3d) that shows the instance, and is absent for every other instance. For lines and points, `triangle` is the number of the point that the segment starts at or that the ray met, counted from 1, in the order of its octree for a [`PointCloud3D`](#pointcloud3d), and `uv.x` how far along the segment the ray met it, from 0 to 1. The `uv` of a sprite is the place in its texture, and that of a text the place in its block, from `(0, 0)` at the top left to `(1, 1)` at the bottom right. An unknown option raises `Unknown option "<key>".`

```lua
local input = require('haylen.input')

local hit = world:raycast(camera:ray(input.mousePosition()), {layers = 1})
if hit then
    hit.instance.tint = {r = 1, g = 0.8, b = 0.3, a = 1}
end
```

### world:raycastAll(ray, options)

Casts the ray as [`world:raycast`](#worldraycastray-options) does, with the same options and errors, and returns the list of the nearest hit of every instance that the ray meets, and of every copy of a batch, from the start of the ray. The list is empty where the ray meets nothing.

```lua
for _, hit in ipairs(world:raycastAll(camera:ray(input.mousePosition()))) do
    print(hit.instance, hit.distance)
end
```

### world:queryFrustum(frustum, options)

Returns the list of what the [`Frustum3D`](math.md#frustum3d) `frustum` reaches, in no order: every instance that a ray of [`world:raycast`](#worldraycastray-options) could meet, and every copy of a batch. It tells by the triangles of the first level of each mesh in the pose of its instance, so a frustum that reaches only an empty corner of the bounds of an instance leaves it out. The function [`camera:frustum`](#camerafrustumrect-destination) makes the frustum of a rectangle of the screen, and [`tree:pickRect`](nodes3d.md#treepickrectcamera-rect-options) selects the nodes of a tree in one call.

The options are those of [`world:raycast`](#worldraycastray-options) without its thresholds, and two booleans that are `false` by default. With `whole` the list holds only what lies inside the frustum with every triangle, and with `inverted` it holds what a ray could meet and the frustum leaves out instead, such as everything that does not lie inside as a whole with both. A sprite or a text that turns toward the camera or keeps its size on the screen joins the list only with the option `camera`. Each entry is a table with `instance`, the [`MeshInstance3D`](#meshinstance3d), `copy`, the copy of its batch counted from 1, and `part`, as in a hit of a ray.

```lua
local m = require('haylen.math')

local dragged = m.rect2d(200, 100, 300, 240)
for _, found in ipairs(world:queryFrustum(camera:frustum(dragged), {camera = camera, whole = true})) do
    found.instance.tint = {r = 1, g = 0.8, b = 0.3, a = 1}
end
```

### world:point(ray, kind, options)

Hands a pointer that an aim casts along the [`Ray3D`](math.md#ray3d) `ray` to the first pickable thing that the ray meets, and returns whether a [`GuiPanel3D`](#guipanel3d) or a node with a [`pointer3d`](#the-pointer-component) component took it, as [pointing at a panel](../3d/world-guis.md#pointing-at-a-panel) and the guide of [pointers over nodes](../3d/pointer.md#other-aims) explain. The mouse, fingers and pens of the screen reach both by themselves, and so do the rays of [`XrControllers3D`](#xrcontrollers3d), so this function serves every other aim, such as the middle of the view while the mouse is locked. The `kind` is `'down'`, `'move'`, `'up'`, `'cancel'`, `'wheel'`, `'enter'` or `'leave'`, where `'leave'` tells that the aim is gone. What took a `'down'` hears every later event of that pointer until its `'up'` or `'cancel'`, wherever the ray goes.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `id` | integer | `0` | The number of the pointer among those of its device, so several aims press at once. |
| `device` | string | `'mouse'` | What the panel or the node takes it for: `'mouse'`, `'touch'` or `'pen'`. A `'touch'` and a `'pen'` scroll by dragging. |
| `button` | string | `'left'` | The mouse button that goes down or up. A press ends with the `'up'` of its own button. |
| `scrollX`, `scrollY` | number | `0` | The steps of a wheel, positive for scrolling up and to the left. |
| `layers` | integer | every layer | The layers whose instances the ray reaches, as in [`world:raycast`](#worldraycastray-options). |
| `hidden` | boolean | `false` | Whether the ray reaches what does not show, as in [`world:raycast`](#worldraycastray-options). |
| `camera`, `viewSize` | `Camera3D`, `Vec2` | none | The camera that the person looks through and the size of its view, as in [`world:raycast`](#worldraycastray-options). |

An unknown option raises `Unknown option "<key>".`.

```lua
local aim = camera:ray(960, 540)
if input.mousePressed('left') and not world:point(aim, 'down') then
    self:shoot(aim)
end
```

### world:contains(instance)

Returns whether the mesh instance, or the [`Sprite3D`](#sprite3d), [`Text3D`](#text3d), [`Lines3D`](#lines3d), [`Points3D`](#points3d), [`Volume3D`](#volume3d), [`PointCloud3D`](#pointcloud3d), [`GuiPanel3D`](#guipanel3d) or [`Captions3D`](#captions3d), is in this world.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local firstWorld = nodes.newWorld()
local secondWorld = nodes.newWorld()
local first = graphics3d.renderWorld(firstWorld)
local second = graphics3d.renderWorld(secondWorld)
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local rock = first:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
print(first:contains(rock), second:contains(rock)) -- true false
```

### world:newInstanceList(instances)

Returns a new [`InstanceList3D`](#instancelist3d) of the world, filled with the mesh instances of the Lua array `instances` in order, or empty without it. The calls `world:setTransforms` and `world:writeTransforms` take such a list.

```lua
local rocks = world:newInstanceList()
rocks:add(world:add({mesh = mesh, materials = {material}}))
```

### world:setTransforms(instances, buffer, first)

Places many instances in one call from a `FloatBuffer` of [`haylen.collections`](collections.md), 16 floats for each instance of the [`InstanceList3D`](#instancelist3d) `instances` from the position `first`, `1` by default, which hold its matrix by columns. Nothing moves when an instance or a matrix is refused. A list of another world raises `This list of mesh instances belongs to another render world.`, and an instance of the list that the world removed raises its error. A buffer too short raises `Placing the mesh instances needs 16 floats for each one, <count> in all, and the buffer holds <count> from the first position.`

```lua
local m = require('haylen.math')
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local material = graphics3d.newMaterial()
local trees = world:newInstanceList()
local buffer = collections.newFloatBuffer(16 * 100)
for index = 1, 100 do
    trees:add(world:add({mesh = mesh, materials = {material}}))
    local base = (index - 1) * 16
    buffer[base + 1], buffer[base + 6], buffer[base + 11], buffer[base + 16] = 1, 1, 1, 1
    buffer[base + 13] = index * 2
end
world:setTransforms(trees, buffer)
```

### world:writeTransforms(instances, buffer, first, options)

Places many instances in one call from a `FloatBuffer`, 7 floats for each instance of the [`InstanceList3D`](#instancelist3d) `instances` from the position `first`, `1` by default: the `x`, `y` and `z` of its position and the `x`, `y`, `z` and `w` of its rotation, the layout of [`world:readTransforms`](physics3d.md#worldreadtransformsbodies-buffer-first-options) of 3D physics and of `tree:readTransforms` of 3D nodes. Each instance takes the position and the normalized rotation and keeps its scale, the one of the last matrix that `world:add`, its `transform`, [`world:setTransforms`](#worldsettransformsinstances-buffer-first) or `world:teleport` gave it, mirrored or flat on an axis alike. The option `scale`, `1` by default, places the transforms of a world built at another scale than meters, such as a physics world in centimeters with `scale = 0.01`: it multiplies the positions and the scale that each instance keeps, so the bodies and their meshes grow or shrink together. An instance whose transform stays the same is no change, and an instance that takes the same seven floats as in the call before is skipped without building its matrix, so the bodies at rest cost almost nothing on the CPU and nothing on the GPU. Nothing moves when an instance or a transform is refused. A buffer too short raises `Placing the mesh instances needs 7 floats for each one, <count> in all, and the buffer holds <count> from the first position.`, a position that is not finite or a rotation of length 0 raises `Placing mesh instances takes finite positions and rotations that are not zero.`, an instance whose last matrix held a shear raises `A mesh instance was placed by a matrix with a shear, which a position and a rotation cannot keep, so place it by its matrix instead.`, and a `scale` that is not a finite number above 0 raises `The scale of placed mesh instances must be a finite number above 0.`

```lua
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local mesh = graphics3d.newMesh({positions = physics3d.newBox({1, 1, 1}):triangles(), generateNormals = math.rad(30)})
local material = graphics3d.newMaterial()
local physics = physics3d.world(nodesWorld, {interpolate = true})
local crates, meshes = physics:newBodyList(), world:newInstanceList()
for index = 1, 100 do
    crates:add(physics:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, index * 1.5, 0}}))
    meshes:add(world:add({mesh = mesh, materials = {material}}))
end
local places = collections.newFloatBuffer(7 * 100)

physics:readTransforms(crates, places, 1, {interpolated = true})
world:writeTransforms(meshes, places)
```

### world:setBatch(instance, copies, lists)

Draws the mesh of the instance once for each copy in one draw call, as grass, trees, crowds and particles do, as the [surface shaders guide](../3d/surfaces.md#batches) explains. The `FloatBuffer` `copies` holds the matrix of each copy, 16 floats by columns, in the space of the instance, so its `transform` moves the whole batch. The copies of a skinned or morphed mesh take the palette and the `morphWeights` of the instance, so they all show its pose. An empty buffer draws nothing until the next batch. A buffer of matrices that is no whole number of copies raises `A batch takes 16 floats for each copy, and <count> floats are no whole number of copies.`, more than 65536 copies raise `A batch holds at most 65536 copies, not <count>.`, and numbers that are not finite raise `The copies of a batch must hold finite numbers.` A batch that raises an error leaves the instance as it was.

The optional table `lists` gives each copy more than its matrix, each list a `FloatBuffer` with the numbers of every copy one after another. An unknown name raises `Unknown option "<key>".`

| List | Floats of a copy | Meaning |
| --- | --- | --- |
| `tints` | 4 | A color in sRGB, which multiplies the `tint` of the instance. |
| `customData` | 4 | The [custom data](../3d/surfaces.md#custom-data-of-instances) of the copy, in place of that of the instance. |
| `attributes` | 4 for each attribute | Up to 8 [attributes](../3d/surfaces.md#attributes-of-instances), the same count for every copy, in place of those of the instance. |
| `lightMapPlaces` | 4 | The [part of the light map](../3d/lightmaps.md#one-material-for-many-copies) of the copy, its corner and its size, in place of that of the instance. |
| `visible` | 1 | `0` for a copy that draws nothing, casts no shadow and stops no ray, and any other number for one that shows. |

Tints, custom data and places of light maps of another count raise `A batch takes 4 floats of <list> for each copy or none, <count> floats against <count> copies.`, and a list `visible` of another count raises `A batch takes the visibility of every copy or of none, <count> against <count> copies.` Attributes that are no whole number of vectors raise `An attribute of a copy takes 4 floats, and <count> floats are no whole number of attributes.`, those that do not divide among the copies raise `A batch takes the same count of attributes for every copy, and <count> attributes do not divide among <count> copies.`, and too many raise `A copy of a batch takes at most 8 attributes, not <count>.`

```lua
local collections = require('haylen.collections')

local copies = collections.newFloatBuffer(16 * 3)
for copy = 0, 2 do
    for axis = 0, 3 do
        copies[copy * 16 + axis * 5 + 1] = 1
    end
    copies[copy * 16 + 13] = copy * 2
end
local tints = collections.newFloatBuffer(4 * 3, 1)
local visible = collections.newFloatBuffer(3, 1)
visible[2] = 0
world:setBatch(rocks, copies, {tints = tints, visible = visible})
print(rocks.batchSize) -- 3
```

### world:setBatch(instance, records, options)

Draws the copies that a [compute program](graphics.md#computeprogram) writes, so a batch of a million copies moves without a number of them in Lua, as the [surface shaders guide](../3d/surfaces.md#batches-written-by-compute-programs) explains. The [`Buffer`](graphics.md#buffer) `records` has the usages `storage` and `vertex` and 144 bytes for each copy, which the block `haylen_copies3d` of the shader library writes. Each record holds the place of its copy in the world, so the `transform` of the instance moves nothing. Call it in each frame that writes the records, since the call tells the shadows and the effects of the view that the copies moved. Rays, picks and frustum queries pass through the copies, which only the GPU knows.

The box moves with the [origin](nodes3d.md#treeorigin) of the world, and the records lie on the GPU, so in the frame in which the origin moves the program writes the `model` and the `previous` of every record around the new origin, with the `offset` of [`originShifted`](events.md#3d-nodes). A device whose `compute` of [`graphics.capabilities()`](graphics.md#graphicscapabilities) is `false` runs no program that writes records, so the app draws a [batch of float copies](#worldsetbatchinstance-copies-lists) there. Where the graphics API has no storage buffers, making the buffer raises `The graphics API "<api>" has no storage buffers.`

| Option | Type | Meaning |
| --- | --- | --- |
| `count` | integer | How many records draw from the first one on, at most 16777216. A record of zeros draws nothing, so the count may be an upper bound. |
| `bounds` | `Box3D` | The box in the world that holds every copy, by which a view leaves the batch out. |

Options without one of the two raise `The written copies of a batch need a "count" and the "bounds" that hold them.`, a buffer of other usages raises `The records of the copies of a batch need a buffer of the usages "storage" and "vertex", which a compute program writes and the batch draws.`, a count beyond the buffer raises `The records of <count> copies take <size> bytes, and their buffer holds <size>.`, more copies than a batch draws raise `A batch of written copies draws at most 16777216 copies, not <count>.`, a box whose corners are not finite or out of order raises `The box of the written copies of a batch needs finite corners, the lowest first.`, and an instance whose `lightMapPlace` is a part of its light map raises `The copies that a compute program writes take no part of a light map. Give their instance the light map place of the whole image, or hand the copies as floats with a place for each.`, since the records hold no place in a light map.

```lua
local graphics = require('haylen.graphics')
local m = require('haylen.math')

local records = graphics.newBuffer(144 * 100000, {usage = {'storage', 'vertex'}, update = 'dynamic'})
world:setBatch(sparks, records, {count = 100000, bounds = m.box3d(m.vec3(-20, 0, -20), m.vec3(20, 10, 20))})
```

### world:clearBatch(instance)

Draws the instance once again at its own transform.

```lua
world:clearBatch(rocks)
print(rocks.batched) -- false
```

### world:addLight(options)

Adds a [`LightInstance3D`](#lightinstance3d) and returns it. The table `options` is optional and takes every property of a light, with its checks. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local sun = world:addLight({intensity = 3, direction = m.vec3(-1, -2, -1)})
local lamp = world:addLight({type = 'point', color = {r = 1, g = 0.7, b = 0.4, a = 1}, intensity = 20, position = m.vec3(0, 2, 0), range = 6})
print(world.lightCount) -- 2
```

### world:removeLight(light)

Removes a light of the world. The light then reads `valid` as `false`, and its other properties raise `The light is not in this render world, since it was removed or belongs to another world.` A light of another world raises `This light belongs to another render world.`

```lua
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local flash = world:addLight({type = 'ambient', intensity = 10})
world:removeLight(flash)
print(flash.valid) -- false
```

### world:containsLight(light)

Returns whether the light is in this world.

```lua
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local firstWorld = nodes.newWorld()
local secondWorld = nodes.newWorld()
local first = graphics3d.renderWorld(firstWorld)
local second = graphics3d.renderWorld(secondWorld)
local sun = first:addLight()
print(first:containsLight(sun), second:containsLight(sun)) -- true false
```

### world:addDecal(options)

Adds a [`DecalInstance3D`](#decalinstance3d), a picture that the world projects onto the lit surfaces inside a box, as the [decals guide](../3d/decals.md) explains, and returns it. The table `options` is optional and takes every property of a decal, with its checks. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local mark = world:addDecal({position = m.vec3(0, 0, 2), rotation = m.fromAxisAngle(m.right(), -math.pi / 2), size = m.vec3(0.5, 0.5, 0.2), color = {r = 0.9, g = 0.2, b = 0.1, a = 0.8}})
print(world.decalCount) -- 1
```

### world:removeDecal(decal)

Removes a decal of the world. The decal then reads `valid` as `false`, and its other properties raise `The decal is not in this render world, since it was removed or belongs to another world.` A decal of another world raises `This decal belongs to another render world.`

```lua
world:removeDecal(mark)
print(mark.valid) -- false
```

### world:addReflectionProbe(options)

Adds a [`ReflectionProbeInstance3D`](#reflectionprobeinstance3d), whose light the surfaces inside its box mirror in front of the environment, as the [reflection probes guide](../3d/reflection-probes.md) explains, and returns it. The renderer captures it once a view sees its box. The table `options` is optional and takes every property of a probe, with its checks. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local kitchen = world:addReflectionProbe({position = m.vec3(0, 1.5, 0), size = m.vec3(6, 3, 4), resolution = 256})
print(world.reflectionProbeCount) -- 1
```

### world:removeReflectionProbe(probe)

Removes a reflection probe of the world. The probe then reads `valid` as `false`, and its other properties raise `The reflection probe is not in this render world, since it was removed or belongs to another world.` A probe of another world raises `This reflection probe belongs to another render world.`

```lua
world:removeReflectionProbe(kitchen)
print(kitchen.valid) -- false
```

### world:addLightProbeGrid(options)

Adds a [`LightProbeGridInstance3D`](#lightprobegridinstance3d), whose light the surfaces inside its box take instead of the ambient light of the world, as the [light probes guide](../3d/light-probes.md) explains, and returns it. The renderer captures it once a view sees its box. The table `options` is optional and takes every property of a grid, with its checks. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local hall = world:addLightProbeGrid({position = m.vec3(0, 1.5, 0), size = m.vec3(9.6, 2.8, 5.6), counts = {7, 3, 5}})
print(world.lightProbeGridCount) -- 1
```

### world:sampleLightProbes(point, options)

Returns the light that the grids of light probes give the `point`, a `Vec3` in meters, as the [light probes guide](../3d/light-probes.md#the-light-at-a-point) explains. The option `layers` names the layers of what reads the light, every layer by default, and a grid counts when its `layers` share a bit with them. An unknown key raises `Unknown option "<key>".`, and a point that is not finite raises `The point at which light probes are read must hold finite numbers.`. The answer is a table:

| Field | Type | Meaning |
| --- | --- | --- |
| `light` | [`LightHarmonics3D`](lighting3d.md#lightharmonics3d) | The light of the baked grids from every side along the axes of the world, each times its share. |
| `share` | number | The part of the light around the point that the grids take, from 0 to 1. |
| `complete` | boolean | Whether every grid that reaches the point gave its light. It is `false` for a grid that the renderer captures or that follows its world with rays, whose light stays on the GPU. |

```lua
local seen = world:sampleLightProbes(m.vec3(0, 1, 0))
print(seen.share, seen.light:illuminance(m.vec3(0, 1, 0)).x)
```

### world:removeLightProbeGrid(grid)

Removes a grid of light probes of the world. The grid then reads `valid` as `false`, and its other properties raise `The grid of light probes is not in this render world, since it was removed or belongs to another world.` A grid of another world raises `This grid of light probes belongs to another render world.`

```lua
world:removeLightProbeGrid(hall)
print(hall.valid) -- false
```

### world:addFogVolume(options)

Adds a [`FogVolumeInstance3D`](#fogvolumeinstance3d), a volume of smoke, steam, dust or mist with a place and a size, as the [fog guide](../3d/fog.md#volumes-of-fog) explains, and returns it. The table `options` is optional and takes every property of a volume, with its checks. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local dust = world:addFogVolume({position = m.vec3(0, 1.5, 0), size = m.vec3(8, 3, 8), density = 0.05, scattering = 1})
print(world.fogVolumeCount) -- 1
```

### world:removeFogVolume(volume)

Removes a volume of fog of the world. The volume then reads `valid` as `false`, and its other properties raise `The volume of fog is not in this render world, since it was removed or belongs to another world.` A volume of another world raises `This volume of fog belongs to another render world.`

```lua
world:removeFogVolume(dust)
print(dust.valid) -- false
```

### world:addOccluder(options)

Adds an [`OccluderInstance3D`](#occluderinstance3d), a rectangle or a mesh that hides from the cameras the instances wholly behind it, as the [performance guide](../3d/performance.md#occluders) explains, and returns it. The table `options` takes `transform`, `size`, `mesh` and `layers`, the properties of an occluder with their checks. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local wall = world:addOccluder({transform = m.compose({0, 2, -10}), size = m.vec2(20, 4)})
```

### world:removeOccluder(occluder)

Removes an occluder of the world. The occluder then reads `valid` as `false`, and its other properties raise `The occluder is not in this render world, since it was removed or belongs to another world.` An occluder of another world raises `This occluder belongs to another render world.`

```lua
world:removeOccluder(wall)
print(wall.valid) -- false
```

### world:containsOccluder(occluder)

Returns whether the occluder is in this world.

```lua
print(world:containsOccluder(wall))
```

### world:addLodGroup(options)

Adds a [`LodGroup3D`](#lodgroup3d), which shows its members of one level of detail at a time, as [groups of levels](../3d/performance.md#groups-of-levels) explains, and returns it. The table `options` takes `screenSizes`, `lodBias`, `minLodLevel`, `bounds`, `lodGroup` and `lodGroupLevel`, the properties of a group with their checks. An unknown key raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local block = world:addLodGroup({screenSizes = {0.3}})
world:add({mesh = houseMesh, materials = {brick}, lodGroup = block})
world:add({mesh = blockMesh, materials = {brick}, lodGroup = block, lodGroupLevel = 1})
```

### world:removeLodGroup(group)

Removes a group of the world. Its members stay and show on their own. The group then reads `valid` as `false`, and its other properties raise `The group of levels of detail is not in this render world, since it was removed or belongs to another world.` A group of another world raises `This group of levels of detail belongs to another render world.`

```lua
world:removeLodGroup(block)
print(block.valid) -- false
```

### world:containsLodGroup(group)

Returns whether the group is in this world.

```lua
print(world:containsLodGroup(block))
```

### world:addClipGroup(options)

Adds a [`ClipGroup3D`](#clipgroup3d), whose planes cut everything that joins it, as [clip groups](../3d/materials.md#clip-groups) explains, and returns it. The table `options` takes `planes`, `mode`, `shadows`, `cap`, `frame` and `parent`, the properties of a group with their checks. An unknown key raises `Unknown option "<key>".`

```lua
local m = require('haylen.math')

local section = world:addClipGroup({planes = {m.plane3d(m.vec3(-1, 0, 0), 0)}, shadows = true})
world:add({mesh = blockMesh, materials = {steel}, clipGroup = section})
```

### world:removeClipGroup(group)

Removes a clip group of the world. What it cut shows whole again, besides the planes of its material and of the camera, and a group inside it stays without a `parent`. The group then reads `valid` as `false`, and its other properties raise `The render world holds no such clip group.` A group of another world raises `This clip group belongs to another render world.`

```lua
world:removeClipGroup(section)
print(section.valid) -- false
```

### world:containsClipGroup(group)

Returns whether the clip group is in this world.

```lua
print(world:containsClipGroup(section))
```

### world:findClipGroup(node)

Returns the [`ClipGroup3D`](#clipgroup3d) of the nearest [`clipGroup3d` component](#the-clip-group-component) at a [`Node3D`](nodes3d.md#node3d) or above it, or `nil` for a node without one and for a node of a tree that shows in another world. The component writes the properties of its group, so an app changes them through the component.

```lua
-- The spark that the app adds by itself is cut with the model that it flies out of.
world:add({mesh = spark, materials = {glow}, clipGroup = world:findClipGroup(model)})
```

### world:requestSceneDepth()

Asks for the depth of what the world shows and returns the one that the last frame drew, or `nil` when there is none yet. The compute programs of an app read it to simulate with what the person sees, as the [particles that collide with the depth of the view](../3d/particles.md#the-depth-of-the-view) do. The first view on the screen that draws the world draws the depth, or its first view when none shows on the screen. A call asks for one frame, so call it in every frame that needs the depth.

| Field | Type | Meaning |
| --- | --- | --- |
| `texture` | `Texture` | How far each pixel of the view lies along its camera, in meters, in the format `'r32Float'`, and 0 where no surface drew. Only opaque and masked surfaces are in it. A compute program reads it without filtering. |
| `eye` | [`Vec3`](math.md) | Where the camera stood in the world. |
| `right`, `up`, `back` | [`Vec3`](math.md) | The axes of the camera in the world. The camera looks against `back`. |
| `projection` | [`Vec4`](math.md) | The scales of the projection along x and y, then its shifts of x and y by the depth. |
| `offsets` | [`Vec4`](math.md) | The offsets of the projection along x and y, then the two numbers that give the w of clip space: `z` times the depth of a point plus `w`. |

The function returns `nil` on a device whose `sceneDepth` of [`graphics3d.capabilities()`](#graphics3dcapabilities) is not supported, and the depth needs the feature `screenEffects` of `graphics3d.features` in `haylen.json`, as the [rendering guide](../3d/rendering.md#features-of-3d) explains. The block `haylen_view3d` of the shader library `haylen/3d/view3d.glsl` holds `haylen_view_pixel` and `haylen_view_point`, which turn a point into its pixel and a pixel with its distance back into a point.

```lua
local seen = world:requestSceneDepth()
if seen then
    print(seen.texture.width, seen.texture.height, seen.eye.y)
end
```

## InstanceList3D

An `InstanceList3D`, named `haylen.InstanceList3D` in messages, is an ordered list of mesh instances of one render world, which [`world:newInstanceList`](#worldnewinstancelistinstances) makes. The engine reads it in place, so `world:setTransforms` and `world:writeTransforms` walk no Lua table and a frame that places thousands of instances runs no Lua for each one. A list reads like a Lua array, and `ipairs` walks it.

| Member | Meaning |
| --- | --- |
| `list[index]` | The instance at the position, or `nil` past the ends. |
| `#list` | The number of instances. |
| `list[index] = instance` | Replaces the instance at the position, or adds one at `#list + 1`. |
| `list:add(instance)` | Adds the instance after the last one. |
| `list:remove(index)` | Takes the instance at the position out, or the last one without a position, moves the later ones down and returns it. |
| `list:clear()` | Takes every instance out. |

- An instance of another world raises `This mesh instance belongs to another render world.`.
- An instance that the world removed stays in the list until the app takes it out, and the calls that read the list raise their error for it.
- A position outside `1` to `#list + 1` raises `The list holds <count> values, so a value goes at a position from 1 to <count + 1>.`, and `nil` raises `A list holds no nil. Take a value out with "remove".`.
- A position that `remove` does not hold raises `The list holds <count> values, so it has no position <index> to remove.`, and an empty list raises `The list is empty, so it has nothing to remove.`.

```lua
local toys = world:newInstanceList()
for index = 1, 100 do
    toys:add(world:add({mesh = mesh, materials = {material}}))
end
world:remove(toys:remove()) -- Takes the last toy out of the list and the world.
```

## MeshInstance3D

A mesh placed in a render world, which keeps its world alive. Its properties read and write the world, and `bounds`, `lodLevel`, `batched`, `batchSize` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mesh` | `Mesh3D` | required | The mesh it draws. |
| `materials` | list of `Material3D` | required | The material of each submesh slot of the mesh, and the last one for the slots past the list. |
| `transform` | `Mat4` | identity | Its world matrix. |
| `tint` | `Color` | white | The color that multiplies its materials. A color that is not finite raises `The "tint" of a mesh instance must be a color of finite numbers.` |
| `customData` | `Vec4` | zero | Four numbers of the app that the vertex stage of its surface and raw shaders reads, such as a random seed or the damage of a part, which the copies of its batch share unless the batch gives each one its own, as [custom data of instances](../3d/surfaces.md#custom-data-of-instances) explains. |
| `attributes` | list of `Vec4` | empty | Up to 8 more vectors that its surface and raw shaders read with `haylen_instance_attribute`, as [attributes of instances](../3d/surfaces.md#attributes-of-instances) explains. A longer list raises `A mesh instance takes at most 8 attributes, not <count>.`, and numbers that are not finite raise `The attributes of a mesh instance must hold finite numbers.` The property returns a new list, so a changed one is set again. |
| `lightMapPlace` | `Vec4` | `Vec4(0, 0, 1, 1)` | The part of the light map of its material that holds its light, the corner and the size of the part in shares of the image, as [one material for many copies](../3d/lightmaps.md#one-material-for-many-copies) explains. A size of 0 says that the image holds no light of the instance, which then takes the ambient light. A size below 0 or a number that is not finite raises `The place of a mesh instance in its light map takes finite numbers and a size of 0 or more.` |
| `layers` | integer | every layer | The layers whose cameras see it, those that share a bit with the `layers` of the camera. |
| `stencil` | integer | `0` | A value from 0 to 255 that the [masks of the post chain](#masks-of-the-post-chain) of a camera compare. |
| `castsShadows` | boolean | `true` | Whether it casts the shadows of the lights that cast them, lighter and tinted for a blended or transmissive material, as the [lighting guide](../3d/lighting.md#shadows-of-transparent-surfaces) explains. |
| `receivesShadows` | boolean | `true` | Whether the shadows of the lights fall on it. An instance without them reads no shadow map, as the [lighting guide](../3d/lighting.md#shadow-casting) explains. |
| `shadowOnly` | boolean | `false` | Whether it draws in no view and still casts its shadows, as a stand-in that casts the shadow of a detailed shape does, which rays reach only as they reach a hidden instance, as the [lighting guide](../3d/lighting.md#shadow-casting) explains. |
| `visible` | boolean | `true` | Whether it draws. |
| `awaitingPipelines` | boolean | | Whether the instance waits for its programs to compile while the view on the screen draws the rest of the world: one that joined stays out of every pass until then, and one that took another `mesh` or other `materials`, or whose material changed into one with other programs, goes on with what it showed, as [what comes to a view on the screen](../3d/performance.md#what-comes-to-a-view-on-the-screen) explains. Read only. |
| `minDistance` | number | `0` | The distance from the camera in meters, from the center of its `bounds`, under which it does not draw. |
| `maxDistance` | number | `math.huge` | The distance from the camera in meters, from the center of its `bounds`, past which it does not draw. |
| `lodBias` | number | `1` | The factor of the share of the view that it covers when the renderer picks its level of detail, above 0, so a bias above 1 keeps the finer levels longer, as [levels of detail](../3d/performance.md#draw-distances-and-levels-of-detail) explains. |
| `sortPoint` | `Vec3` or `nil` | `nil` | The place in its own space whose distance from the camera orders its [blended surfaces](../3d/rendering.md) among those of other instances, instead of the center of its `bounds`. A place that is not finite raises `The sort point of a mesh instance needs finite numbers.` |
| `culled` | boolean | `true` | Whether cameras skip it once its `bounds` lie out of their sight or behind an [occluder](../3d/performance.md#occluders). An instance whose shader draws it away from its bounds, such as a sign that keeps its size on the screen at any distance, turns it off. |
| `dualQuaternions` | boolean | `false` | Whether the skin of its mesh bends it by dual quaternions instead of matrices, which keeps the volume of twisted joints and holds no scale of the joints, as [skinned and morphed instances](../3d/render-worlds.md#skinned-and-morphed-instances) explains. |
| `outline` | table or `nil` | `nil` | The [outline](../3d/rendering.md#outlines) around its silhouette in every view that sees it: `true` for the defaults, or a table of `color`, white by default, `width` in points of the screen, `2` by default, above 0 and at most 32, `hiddenOpacity`, the share of its alpha where the instance lies behind other surfaces, `0.35` by default, `hiddenColor`, the color of that part, `nil` by default for the color of the part in sight, `glow`, how far a glow fades out past the line in points, `0` by default and at most 48, and `pulse`, how many times in a second its light goes down and up again, `0` by default and at most 3. It reads as that table or `nil`, and `false` or `nil` removes it. |
| `lodLevel` | integer | | The level of detail that it drew with last, `0` for the mesh itself and `n` for the item `n` of the `lods` of its mesh. A [batch](../3d/performance.md#levels-of-a-batch) reads the finest level of its copies. |
| `lodGroup` | [`LodGroup3D`](#lodgroup3d) or `nil` | `nil` | The group that it is a member of, which draws it only while the group shows its level. A group of another world raises `This group of levels of detail belongs to another render world.` |
| `lodGroupLevel` | integer | `0` | The level of its group that it shows at, `0` for the closest one. It keeps its level when it goes to another group, and `nil` as its `lodGroup` puts it back to `0`. A level that its group lacks raises `The group of levels of detail has the levels 0 to <last>, one after the first for each of its screen sizes, but the level <level> was asked for.`, and a level without a group raises `A level in a group of levels of detail needs the group that holds it.` |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut it. A group of another world raises `This clip group belongs to another render world.` |
| `bounds` | `Sphere3D` | | The sphere around it in the world, which culling reads, around every copy of its batch, and which follows the pose of a skinned or morphed mesh. |
| `batched` | boolean | | Whether it draws the copies of a batch of [`world:setBatch`](#worldsetbatchinstance-copies-lists). |
| `splats` | [`Splats3D`](#splats3d) or `nil` | `nil` | The cloud of gaussian splats that it draws in place of its mesh, which takes the mesh and the material of the cloud, while the renderer orders the splats for each view that draws it. It casts no shadow, whatever `castsShadows` says, and a new `mesh` ends the cloud. An instance with a batch raises `A mesh instance with a batch draws no cloud of splats. Draw the cloud with an instance of its own.`, and one with an outline `A mesh instance with an outline draws no cloud of splats, since its splats cover no surface whose edge the outline follows. Take the outline away first.`. An instance that draws a cloud takes no `materials`, which raise `A mesh instance that draws a cloud of splats takes no materials, since the cloud colors its splats itself. Give the instance a mesh first.`. |
| `batchSize` | integer | | The copies of its batch, the hidden ones too, or the `count` of the records that a compute program writes. |
| `morphWeights` | list of numbers | every weight `0` | The weight of each morph target of its mesh, which may lie below 0 or above 1, as [`instance:writeMorphWeights`](#instancewritemorphweightsbuffer-first) takes them from a buffer. |
| `valid` | boolean | | Whether it is still in its world. |

Two handles of one instance of one world are `==`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local marker = world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
marker.transform = m.compose({0, 2, 0})
marker.tint = {r = 1, g = 0.2, b = 0.2, a = 1}
print(marker.bounds.center.y) -- 2.5, the middle of the mesh moved 2 meters up
```

### instance:setPose(skin, pose)

Bends an instance of a skinned mesh by the palette of a `Pose3D` of a [`Skin3D`](animation3d.md#skin3d) as of the last `pose:computeModelMatrices()`, as the [render worlds guide](../3d/render-worlds.md#skinned-and-morphed-instances) explains. The skin has at least the joints of the mesh, whose vertices take its first joints. A mesh without a skin raises `The mesh of the instance has no skin, so it takes no palette.`, and a skin of fewer joints `The mesh of the instance takes a palette of at least <count> matrices, one for each joint up to the last that its vertices name, while <count> were given.`

### instance:setPalette(buffer, first)

Bends an instance of a skinned mesh by the rows of a palette in a `FloatBuffer` of [`haylen.collections`](collections.md) from the position `first`, `1` by default: 12 floats for each joint of its mesh, the first three rows of its matrix, as [`skin:palette`](animation3d.md#skinpalettepose-buffer-first) and [`batch:readPalettes`](animation3d.md#batchreadpalettesbuffer-first) write them. A buffer too short raises `The rows of the palette of the mesh instance take <count> values, while the buffer holds <count> from its first one.`, and values that are not finite raise `The palette of a mesh instance must hold finite numbers.`

### instance:readPalette(buffer, first)

Writes the rows of the palette of the instance into a `FloatBuffer` from the position `first`, `1` by default, 12 floats for each joint of its mesh, and the identity of each joint until it is posed.

### instance:writeMorphWeights(buffer, first)

Moves an instance of a mesh with morph targets by their weights in a `FloatBuffer` from the position `first`, `1` by default, one for each target. A mesh without morph targets raises `The mesh of the instance has no morph targets, so it takes no morph weights.`, a buffer too short `The morph weights of the mesh instance take <count> values, while the buffer holds <count> from its first one.`, a list of `morphWeights` of another count `The mesh of the instance takes one morph weight for each of its <count> targets, while <count> were given.` and weights that are not finite `The morph weights of a mesh instance must be finite numbers.`

```lua
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')

local pose = animation3d.newPose(skeleton)
pose:computeModelMatrices()
figure:setPose(skin, pose)
local palette = collections.newFloatBuffer(12 * mesh.jointCount)
figure:readPalette(palette)
figure:setPalette(palette)
figure.morphWeights = {0.25, 1}
```

## Sprite3D

A picture in the world, a texture or a frame of a sprite sheet on a flat quad, which [`world:addSprite`](#worldaddspriteoptions) adds to a render world and which keeps its world alive, as the [billboards guide](../3d/billboards.md) explains. Its properties read and write the sprite, and `worldSize` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `texture` | `Texture` | required | The picture. Another kind of texture than a flat one raises `A sprite of 3D needs a flat texture.`. |
| `frame` | table or `Rect2D` | all of the texture | The part of the texture that shows: a `Rect2D` in its pixels, or a table with `source`, and `offset`, `originalSize` and `pivot` in pixels for a trimmed frame, as [`animation:frameData`](animation2d.md#animframedataindex) returns it, whose other keys the sprite leaves out. It reads as such a table. The `pivot` of a frame takes the place of that of the sprite and mirrors with the flips. |
| `size` | `Vec2` | zero | The size of the picture in pixels, which stretches it, and its own along a side of 0. |
| `pivot` | `Vec2` | `(0.5, 0.5)` | The point of the picture that lies at the origin of the transform, from the top left at 0 to the bottom right at 1. |
| `rotation` | number | `0` | The turn around the pivot in radians, counter-clockwise as the viewer sees it. |
| `flipHorizontal` | boolean | `false` | Whether the picture mirrors from left to right. |
| `flipVertical` | boolean | `false` | Whether the picture mirrors from top to bottom. |
| `alphaMode` | string | `'blend'` | How its alpha draws, as the `alphaMode` of a [`Material3D`](#material3d). |
| `alphaCutoff` | number | `0.5` | The least alpha that shows with the alpha mode `'mask'`. |
| `color` | `Color` | white | The color that multiplies the picture. |
| `transform` | `Mat4` | identity | Its world matrix. |
| `billboard` | string | `'none'` | How it turns toward the camera: `'none'`, `'spherical'` or `'cylindrical'`. |
| `screenSize` | boolean | `false` | Whether a pixel covers a point of the screen at any distance. |
| `pixelsPerMeter` | number | `100` | The pixels in one meter. |
| `depthTest` | boolean | `true` | Whether what stands in front hides it. |
| `lit` | boolean | `false` | Whether the lights of the world reach it. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach its colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of it, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet its rectangle. |
| `renderOrder` | integer | `0` | Its order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see it. |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut it. |
| `castsShadows` | boolean | `false` | Whether it casts shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on it while it is `lit`. |
| `visible` | boolean | `true` | Whether it shows. |
| `worldSize` | `Vec2` | | The width and the height of the picture in meters before its transform, or in points of the screen with `screenSize`. |
| `valid` | boolean | | Whether it is still in its world. |

Two values of one sprite are `==`. A value that a property refuses leaves the sprite as it was. A `frame` of another type raises `The "frame" of a sprite of 3D is a rectangle of its texture or a table with "source", such as a frame of "animation:frameData".`, a source outside the texture raises `The source of the frame of a sprite of 3D must lie inside its texture.`, and the other numbers raise `The offset of the frame of a sprite of 3D must be finite, and its original size and the size of the sprite must be finite numbers of 0 or more.`, `The pivot and the rotation of a sprite of 3D must be finite numbers.`, `The alpha cutoff of a sprite of 3D must be from 0 to 1.`, `The pixels per meter of a sprite or a text of 3D must be a finite number above 0.` and `The "color" of a sprite of 3D must be a color of finite numbers.`.

```lua
local coin = world:addSprite({texture = coins, frame = m.rect2d(0, 0, 64, 64), pixelsPerMeter = 128, billboard = 'spherical'})
coin.frame = m.rect2d(64, 0, 64, 64)
print(coin.worldSize) -- Vec2(0.5, 0.5)
```

## Text3D

Text in the world, which [`world:addText`](#worldaddtextoptions) adds to a render world and which keeps its world alive, as the [billboards guide](../3d/billboards.md#text-in-the-world) explains. Its properties read and write the text, and `worldSize` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `text` | string | `''` | The text. |
| `font` | `Font`, `FontFamily` or `nil` | `nil` | What draws the text, and the family `default` for `nil`. A `Font` draws only what it holds, with no letter from the fonts of the system. It reads as a `FontFamily`. |
| `richText` | [`RichText`](text.md#richtext) or `nil` | `nil` | A rich text that shows in place of the text, its font and its style. |
| `path` | [`TextPath3D`](#textpath3d) or `nil` | `nil` | The curve that the text follows, in the space of its transform. The text takes a copy, and a read returns a copy. |
| `anchor` | `Vec2` | `(0.5, 0.5)` | The point of the block of the text that lies at the origin of the transform, from the top left at 0 to the bottom right at 1. A text along a path has no use for it. |
| `color` | `Color` | white | The color that multiplies every color of the text. |
| `transform` | `Mat4` | identity | Its world matrix. |
| `billboard` | string | `'none'` | How it turns toward the camera: `'none'`, `'spherical'` or `'cylindrical'`. |
| `screenSize` | boolean | `false` | Whether a pixel covers a point of the screen at any distance. |
| `pixelsPerMeter` | number | `100` | The pixels in one meter. |
| `depthTest` | boolean | `true` | Whether what stands in front hides it. |
| `lit` | boolean | `false` | Whether the lights of the world reach it. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach its colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of it, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet its block, or its letters along a `path`. |
| `renderOrder` | integer | `0` | Its order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see it. |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut it. |
| `castsShadows` | boolean | `false` | Whether it casts shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on it while it is `lit`. |
| `visible` | boolean | `true` | Whether it shows. |
| `followsTextScale` | boolean | `true` | Whether a text with `screenSize` grows with the text size of the system. |
| `followsContrast` | boolean | `true` | Whether its letters take an outline of black or white that stands out from their color while the system asks for more contrast. |
| `worldSize` | `Vec2` | | The width and the height of the block of the text in meters before its transform, or in points of the screen with `screenSize`. |
| `valid` | boolean | | Whether it is still in its world. |

Two values of one text are `==`. A value that a property refuses leaves the text as it was: an anchor that is not finite raises `The anchor of a text of 3D must be finite.`, a color that is not finite `The "color" of a text of 3D must be a color of finite numbers.`, and a path together with a `billboard` mode or a `screenSize` raises `A text along a path stays on its curve, so it faces no camera and keeps no size on the screen.`.

### text:setStyle(style)

Gives the text the [text style](graphics2d.md#text-style) `style` in place of all of the style it has, with its `colors`. Every length of the style is in pixels. A style with an `anchor`, a `rotation`, a `scale` or a `pixelSnap` raises `The style of a text of 3D takes no anchor, rotation, scale or pixel snap. Use the anchor and the transform of the text instead.`, and a color of the style that is not finite raises a sentence that names it, such as `The "outlineColor" of the style of a text of 3D must be a color of finite numbers.`.

```lua
local score = world:addText({text = '0', style = {size = 48}, transform = m.compose({0, 3, 0})})
score.text = '100'
score:setStyle({size = 64, color = '#FFFFC93C', outlineWidth = 4, outlineColor = '#FF241733'})
```

## Lines3D

Lines in the world that face the camera, which [`world:addLines`](#worldaddlinesoptions) adds to a render world and which keep their world alive, as the [lines and points guide](../3d/lines-and-points.md) explains. Their properties read and write the lines, and `pointCount` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width` | number | `2` | The width in points of the screen, or in meters without `screenSize`. |
| `join` | string | `'round'` | How two segments join: `'miter'`, `'round'` or `'bevel'`. |
| `cap` | string | `'butt'` | How a line ends: `'butt'`, `'round'` or `'square'`. |
| `miterLimit` | number | `4` | How far a corner of `'miter'` reaches at most, in halves of the width, before it is cut off. |
| `dashes` | list of numbers | none | The lengths of the dashes and the gaps in turn, in the unit of the width, up to 8 of them, or 3 for an odd count, which repeats twice. |
| `dashOffset` | number | `0` | How far into the dashes each line starts. |
| `color` | Color | white | The color that multiplies the colors of the points. |
| `transform` | `Mat4` | identity | Their world matrix. |
| `screenSize` | boolean | `true` | Whether the width and the dashes are in points of the screen, the same at any distance, and in meters otherwise. |
| `depthTest` | boolean | `true` | Whether what stands in front hides them. |
| `lit` | boolean | `false` | Whether the lights of the world shade each line as a tube. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach their colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of them, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet them. |
| `renderOrder` | integer | `0` | Their order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see them. |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut them. |
| `castsShadows` | boolean | `false` | Whether they cast shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on them while they are `lit`. |
| `visible` | boolean | `true` | Whether they show. |
| `pointCount` | integer | | How many points they hold. |
| `valid` | boolean | | Whether they are still in their world. |

Two values of the same lines are `==`. A value that a property refuses leaves the lines as they were and raises one of these sentences:

- `The width of the lines of 3D must be a finite number of 0 or more.`
- `The miter limit of the lines of 3D must be a finite number of 1 or more.`
- `The dashes of the lines of 3D are at most 8 lengths, or 3 for an odd count, which repeats twice.`
- `The dashes of the lines of 3D must be finite numbers of 0 or more, at least one of them above 0, and their offset a finite number.`
- `The dash offset of the lines of 3D must be a finite number.`
- `The "color" of the lines of 3D must be a color of finite numbers.`
- `The render order of lines or points of 3D must be from <least> to <most>.`

```lua
local fence = world:addLines({points = corners, closed = true, join = 'miter'})
fence.width = 4
fence.dashes = {10, 6}
```

### lines:setData(data)

Gives the lines the points of the table `data` in place of all that they hold. The lines then keep a mesh of their own, which later calls write into, so lines that move in every frame take no new memory once they have grown.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | list of `Vec3` or [`FloatBuffer`](collections.md#floatbuffer) | none | The points in meters. |
| `colors` | list of `Color` or [`FloatBuffer`](collections.md#floatbuffer) | none | One color for each point, which `color` multiplies and which blends along each segment. |
| `widths` | list of numbers or [`FloatBuffer`](collections.md#floatbuffer) | none | One width for each point, which takes the place of `width` and blends along each segment. |
| `starts` | list of integers | none | The places of the first points of the lines, counted from 1, for points that hold several lines. |
| `closed` | boolean | `false` | Whether the last point of each line joins its first. |
| `segments` | boolean | `false` | Whether each pair of points is a line of its own. |
| `count` | integer | all | How many of the entries of `points` and of the other lists count, for a buffer with room for more. |

A float buffer holds 3 numbers for each point, 4 for each color and 1 for each width. These raise their sentences, and the lines stay as they were:

- `The positions of the lines of 3D must be finite.`
- `The "colors" of the lines of 3D must be colors of finite numbers.`
- `The widths of the lines of 3D must be finite numbers of 0 or more.`
- `The <list> of the lines of 3D are <count> for <count> positions. Give one for each point, or none.`
- `The "starts" of the lines of 3D count the points from 1.`
- `The "starts" of the lines of 3D must begin at the first point and rise from line to line within the points.`
- `The lines of 3D with "segments" join their points in pairs, so they take an even count of points and neither "closed" nor "starts".`
- `The list "<list>" holds <count> entries, which is fewer than the "count" of <count>.`
- `The float buffer of "<list>" holds <count> numbers, where each entry takes <count>. Give a buffer with every entry, and how many of them count as "count" when it holds room for more.`

```lua
fence:setData({points = {m.vec3(0, 0, 0), m.vec3(2, 0, 0), m.vec3(2, 0, 2)}, widths = {2, 6, 2}})
```

## Points3D

Points in the world that face the camera, which [`world:addPoints`](#worldaddpointsoptions) adds to a render world and which keep their world alive, as the [lines and points guide](../3d/lines-and-points.md#points) explains. Their properties read and write the points, and `pointCount` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | number | `4` | The whole width of a point in points of the screen, or in meters without `screenSize`. |
| `shape` | string | `'circle'` | The shape of the points, `'circle'` or `'square'`. |
| `texture` | `Texture` or `nil` | `nil` | The picture that covers the square around each point, cut by the shape. |
| `rotation` | number | `0` | The turn of every point in radians, counter-clockwise as the viewer sees it. |
| `color` | Color | white | The color that multiplies the texture and the colors of the points. |
| `transform` | `Mat4` | identity | Their world matrix. |
| `screenSize` | boolean | `true` | Whether the sizes are in points of the screen, the same at any distance, and in meters otherwise. |
| `depthTest` | boolean | `true` | Whether what stands in front hides them. |
| `lit` | boolean | `false` | Whether the lights of the world shade a round point as a ball. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach their colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of them, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet them. |
| `renderOrder` | integer | `0` | Their order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see them. |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut them. |
| `castsShadows` | boolean | `false` | Whether they cast shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on them while they are `lit`. |
| `visible` | boolean | `true` | Whether they show. |
| `pointCount` | integer | | How many points they hold. |
| `valid` | boolean | | Whether they are still in their world. |

Two values of the same points are `==`. A value that a property refuses leaves the points as they were and raises one of these sentences:

- `The size of the points of 3D must be a finite number of 0 or more.`
- `The "color" of the points of 3D must be a color of finite numbers.`
- `The rotation of the points of 3D must be a finite number.`
- `The points of 3D take a flat texture.`
- `The render order of lines or points of 3D must be from <least> to <most>.`

```lua
local cloud = world:addPoints({points = scan, size = 0.02, screenSize = false})
cloud.color = {r = 0.6, g = 0.9, b = 1, a = 1}
```

### points:setData(data)

Gives the points the data of the table `data` in place of all that they hold. The points then keep a mesh of their own, which later calls write into, so points that move in every frame take no new memory once they have grown.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | list of `Vec3` or [`FloatBuffer`](collections.md#floatbuffer) | none | The places of the points in meters. |
| `colors` | list of `Color` or [`FloatBuffer`](collections.md#floatbuffer) | none | One color for each point, which `color` multiplies. |
| `sizes` | list of numbers or [`FloatBuffer`](collections.md#floatbuffer) | none | One size for each point, which takes the place of `size`. |
| `rotations` | list of numbers or [`FloatBuffer`](collections.md#floatbuffer) | none | One turn for each point in radians, which joins `rotation`. |
| `count` | integer | all | How many of the entries of `points` and of the other lists count, for a buffer with room for more. |

A float buffer holds 3 numbers for each point, 4 for each color and 1 for each size and each turn. These raise their sentences, and the points stay as they were:

- `The positions of the points of 3D must be finite.`
- `The "colors" of the points of 3D must be colors of finite numbers.`
- `The sizes of the points of 3D must be finite numbers of 0 or more.`
- `The rotations of the points of 3D must be finite numbers.`
- `The <list> of the points of 3D are <count> for <count> positions. Give one for each point, or none.`
- The two sentences about `count` and float buffers of [`lines:setData`](#linessetdatadata).

```lua
cloud:setData({points = positions, colors = colors, count = 2000})
```

## Water3D

The water of a render world, which [`world:addWater`](#worldaddwateroptions) adds and which keeps its world alive, as the [surface shaders guide](../3d/surfaces.md#water) explains. It moves the surfaces that draw with its material and keeps the material up to date in every frame. A material belongs to one water and keeps what the water wrote last once `world:remove(water)` takes it out.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `material` | [`Material3D`](#material3d) | required | The material of the water surface shader that it moves. It only reads. |
| `waves` | list or [`GerstnerWaves3D`](math.md#gerstnerwaves3d) | none | Up to 16 waves, or the long waves of the `spectrum`. Writing takes the `spectrum` away. |
| `spectrum` | table, [`WaveSpectrum3D`](math.md#wavespectrum3d) or `nil` | `nil` | The sea of a wind, or the options of `m.waveSpectrum3d`. Writing `nil` leaves water without waves. |
| `time` | number or `nil` | `nil` | The time of the water in seconds, which its waves, ripples, foam, current, wake and caustics all follow, such as the `time` of the water of the physics, or `nil` for the time of the world. |
| `origin` | `DVec3` | `(0, 0, 0)` | Where the zero of the render world lies in the space of the waves, whose `x` and `z` count. It moves by itself with the origin of the tree of the world. The waves of a field of [`haylen.physics3d`](physics3d.md#forcefield3d) start at the middle of its box, so water that shows them takes the negative of the `position` of the field. |
| `pushers` | list | `{}` | What pushes the water, up to 8 tables `{center, radius, depth}` as listed below. |
| `exclusions` | list of [`Obb3D`](math.md#obb3d) | `{}` | Up to 8 boxes where the water never shows, such as those of `field:exclusionBoxes()`. |
| `detailSize` | integer | `256` | The texels along each of the three squares that hold the short waves of a wind, 64, 128 or 256, or 0 for the long waves alone. It only reads. |
| `foamLife` | number | `2` | The seconds after which the foam of a short wave that broke keeps about a third of itself. It only reads. |
| `flow` | table | `{}` | The current that carries the ripples, the foam and the wakes, a table `{velocity, map, columns, center, size}` as listed below. |
| `wakeSize` | integer | `512` | The texels along the square that holds the wakes, 128, 256 or 512, or 0 for water without wakes. It only reads. |
| `wakeArea` | number | `40` | The side of that square in meters. It only reads. |
| `wakeLife` | number | `6` | The seconds after which a wave and the foam of a wake keep about a third of themselves. It only reads. |
| `wakeCenter` | `Vec3` or `nil` | `nil` | The middle of the square of the wakes in the world, or `nil` for the camera of the first view of the world in each frame. |
| `level` | number | `0` | The height of the still water in the world in meters, which mirrors the world for planar reflections and under which the caustics and the view under water start. It moves by itself with the origin of the tree of the world. |
| `reflections` | string | `'sky'` | What the water mirrors besides the sky and the reflection probes: nothing with `'sky'`, the opaque surfaces of the view with `'screen'`, on a material with a `transmission` above 0, or the whole world with `'planar'`, drawn once more for each of up to 4 views. |
| `reflectionScale` | number | `0.5` | The size of the planar reflections against the view, from 0.1 to 1. It only reads. |
| `reflectionLayers` | integer | every layer | The bits of the layers that the planar reflections show. It only reads. |
| `caustics` | boolean | `false` | Whether the directional lights of the world draw a moving net of bright lines on what lies under the water. A world shows those of one water at a time. |
| `causticsSize` | integer | `256` | The texels along the square of that net, 128, 256 or 512. It only reads. |
| `causticsArea` | number | `6` | The side of the square in meters, after which the net repeats. It only reads. |
| `causticsDepth` | number | `2` | The depth in meters where the lines are sharpest. It only reads. |
| `underwater` | boolean | `true` | Whether a camera under the surface, over which the mesh of the water lies, sees through the water. |
| `detailHeight` | number | | The height in meters from trough to crest of the short waves that the water draws and that floating bodies do not follow, 0 for water without them. It only reads. |
| `valid` | boolean | | Whether the water is still in its world. |

A pusher takes these keys, and an unknown one raises `Unknown option "<key>".`:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `center` | `Vec3` | `{0, 0, 0}` | Where the pusher stands in the world, whose height the water ignores. |
| `radius` | number | `0.5` | Its radius in meters, above 0. |
| `depth` | number | `0.1` | How deep the water sinks under it in meters, 0 or more. |

A flow takes these keys, and an unknown one raises `Unknown option "<key>".`:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `velocity` | `Vec2` | `{0, 0}` | The current of all the water in meters per second along `x` and `z` of the world. |
| `map` | list of numbers or `FloatBuffer` | none | The velocity of each place, which adds to `velocity`, two numbers for each place, row by row from the corner at the lowest `x` and `z`. |
| `columns` | integer | `0` | The places in each row of the map, along `x`. |
| `center` | `Vec3` | `{0, 0, 0}` | The middle of the area of the map in the world, whose height the water ignores. |
| `size` | `Vec2` | `{0, 0}` | The size of that area in meters along `x` and `z`, above zero with a map. |

A list or a table that a property returns is a copy, so a change of it reaches the water once the app writes the list back. A value that a property or an option refuses leaves the water as it was and raises one of these sentences:

- `The water of a world needs its "material", whose surfaces it moves.`
- `The water of a world needs a material with the water surface shader of "graphics3d.surfaceShader", such as the one that "graphics3d.newMaterial" makes with the preset "water".`
- `The water of a world takes "waves" or a "spectrum", which brings waves of its own, not both.`
- `The water surface draws at most 16 waves, while the waves hold <count>.`
- `The time of the waves must be a finite number of seconds.`
- `The origin of the waves must be a finite place.`
- `The water surface takes at most 8 pushers, while the list holds <count>.`
- `A pusher of the water needs a finite center, a radius above 0 and a depth of 0 or more.`
- `The water surface cuts away at most 8 boxes, while the list holds <count>.`
- `A box that keeps the water out needs a finite center and rotation and half extents above zero.`
- `The "detailSize" of the water is 64, 128 or 256 texels, or 0 for water without short waves, not <size>.`
- `The "foamLife" of the water must be a finite number of seconds above 0.`
- `The "wakeSize" of the water is 128, 256 or 512 texels, or 0 for water without wakes, not <size>.`
- `The "wakeArea" of the water must be a finite number of meters above 0, and the "wakeLife" of seconds above 0.`
- `The "wakeCenter" of the water must be a finite place.`
- `The flow of the water needs a finite velocity, and a map holds finite velocities that fill rows of "columns" each over a finite "center" and a "size" above zero.`
- `The map of the flow of the water takes two numbers for each place, the velocity along "x" and "z".`
- `The map of the flow of the water holds <columns> by <rows> velocities, more than the <size> along a side that a texture of this device holds.`
- `The map of the flow of the water holds velocities of at most 65504 meters per second along each axis, not <speed>.`
- `The "level" of the water must be a finite height.`
- `The "reflectionScale" of the water must be a number from 0.1 to 1.`
- `The "causticsSize" of the water is 128, 256 or 512 texels, not <size>.`
- `The "causticsArea" and the "causticsDepth" of the water must be finite numbers of meters above 0.`

```lua
local sea = world:addWater({material = surface, waves = field.waves})

function Scene:update(dt)
    sea.time = field.time
    sea.exclusions = field:exclusionBoxes()
    sea.pushers = {{center = duck.position, radius = 0.4, depth = 0.05}}
end
```

### water:support()

Returns how the parts of the water that depend on the device or on its material run, a table with `detail`, the short waves of a wind, `wake`, the wakes of what pushes the water, `reflections`, what the property `reflections` asks for, `caustics`, the net of light on what lies under the water, and `underwater`, the view of a camera that dives. Each one holds the `state`, `'supported'`, `'fallback'`, or `'unsupported'` for reflections that show the sky alone, for caustics and for the view under water, and the `reason`, a sentence that says why the water draws without that part, or `''`.

```lua
local detail = sea:support().detail
if detail.state == 'fallback' then
    print(detail.reason)
end
```

## Volume3D

A box of values that rays march through, which [`world:addVolume`](#worldaddvolumeoptions) adds to a render world and which keeps its world alive, such as a scan or a fire, as the [volumes guide](../3d/volumes.md) explains. Its properties read and write the volume, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `data` | [`VolumeData3D`](#volumedata3d) | required | The values that it shows. Many volumes may show the same data. |
| `size` | `Vec3` or `nil` | `nil` | The sides of its box in meters before the transform. With `nil` every cell is a cube and the longest side is one meter, and the property then reads those sides. |
| `transfer` | list of tables | from clear to white | The points that turn a value into a color, each `{value, color}` with a `value` from 0 to 1, in order. The colors blend between two points, and an alpha of 0 hides a value. |
| `window` | list of two numbers | `{0, 1}` | The two values of the data that the points at 0 and at 1 of `transfer` stand for. |
| `density` | number | `10` | How much light a value with an alpha of 1 takes in each meter of the world. |
| `color` | Color | white | The color that multiplies the light of the volume, whose alpha multiplies the `density`. |
| `emission` | number | `0` | The light that each value adds in its own color. |
| `noise` | table | no noise | The [noise](#the-noise-of-a-volume) that eats into the values. |
| `crop` | `Box3D` | from `{0, 0, 0}` to `{1, 1, 1}` | The part of the box that shows, in shares of its sides. |
| `stepSize` | number | `1` | The size of a step of a ray in cells of the data. |
| `maxSteps` | integer | `512` | The most steps of a ray, from 1 to 1024. A box that needs more takes longer steps. |
| `lit` | boolean | `true` | Whether the lights of the world shine on it. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach its colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of it, with no effect while `toneMapped` is `false`. |
| `renderOrder` | integer | `0` | Its order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see it. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on it while it is `lit`. |
| `visible` | boolean | `true` | Whether it shows. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet it. |
| `transform` | `Mat4` | identity | Its world matrix, with the center of its box at the origin. |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut it. |
| `valid` | boolean | | Whether it is still in its world. |

Two values of the same volume are `==`. The property `transfer` returns a new list and `noise` a new table, so give them back to change them. A value that a property refuses leaves the volume as it was and raises one of these sentences:

- `The transfer function of a volume needs at least one point with a value and a color.`
- `The values of the points of a transfer function must run from 0 to 1 in their order.`
- `A color of a volume needs finite numbers of 0 or more and an alpha from 0 to 1.`
- `The window of a volume needs two finite values of its data, the second one above the first.`
- `The crop of a volume is a box inside the one from 0 to 1, in shares of the sides of the volume.`
- `The amount and the gain of the noise of a volume must be from 0 to 1.`
- `The noise of a volume needs a finite frequency above 0 and a finite speed.`
- `The noise of a volume has from 1 to 8 octaves.`
- `The density of a volume must be a finite number of 0 or more.`
- `The size of a volume must be three finite numbers of meters above 0. Leave it out for a longest side of one meter.`
- `The emission of a volume must be a finite number of 0 or more.`
- `A volume needs a step size above 0 and from 1 to 1024 steps at most.`
- `The render order of a volume must be from <least> to <most>.`
- `The volume has <width> by <height> by <depth> values, but this device holds at most <count> along each side. Make the volume of fewer values.`

```lua
local scan = world:addVolume({data = assets.load('scans/head.ktx2', 'volume3d'), size = {0.2, 0.25, 0.2}, window = {300, 1500}, density = 200})
scan.crop = m.box3d({0, 0, 0}, {0.5, 1, 1})
```

### The noise of a volume

The table `noise` takes these fields:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `amount` | number | `0` | The largest share of a value that the noise takes away, from 0 to 1. |
| `frequency` | number | `2` | The cells of the noise in each meter of the box. |
| `speed` | `Vec3` | `{0, 0, 0}` | How fast the noise drifts through the box, in meters per second of the time of the world. |
| `octaves` | integer | `3` | How many layers of finer noise join, from 1 to 8. |
| `gain` | number | `0.5` | The strength of each finer layer beside the one before, from 0 to 1. |
| `seed` | integer | `0` | Picks another noise, from 0 to 65535. |

### volume:support()

Returns a table that tells how the parts of a volume draw that no device draws as they are, with one entry for `castShadows` and one for `pathTracing`. Each entry holds a `state`, `'supported'`, `'fallback'` or `'unsupported'`, and the `reason`. A volume casts no shadow, and a view that traces paths draws it over the traced image.

```lua
print(scan:support().castShadows.reason)
```

## VolumeData3D

The values of a volume, one number for each cell of a grid in space, which any number of [`Volume3D`](#volume3d) show, as the [volumes guide](../3d/volumes.md#the-values) explains. The asset type `volume3d` of [`haylen.assets`](assets.md) loads it from a KTX2 file.

### graphics3d.newVolumeData(options)

Returns a new [`VolumeData3D`](#volumedata3d) from the table `options`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width`, `height`, `depth` | integer | required | How many values lie along `x`, `y` and `z`. |
| `values` | list of numbers or [`FloatBuffer`](collections.md#floatbuffer) | none | One number for each cell, along `x` first, then along `y` and then along `z`, kept as half floats. |
| `bytes` | string or `DataView` | none | One byte for each cell in the same order, which counts from 0 to 1. |

An unknown key raises `Unknown option "<key>".`, and these raise their sentences:

- `A volume needs either its "values", a list or a float buffer with one number for each cell, or its "bytes", a string or a data view with one byte for each cell.`
- `A volume needs from 1 to 65535 values along each side, not <width> by <height> by <depth>.`
- `A volume of <width> by <height> by <depth> takes <count> values, not <count>.`
- `The values of a volume must be finite numbers from -65504 to 65504.`

```lua
local data = graphics3d.newVolumeData({width = 2, height = 2, depth = 2, values = {0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 1}})
```

### graphics3d.newVolumeDataAsync(options, control)

Returns a promise of a new [`VolumeData3D`](#volumedata3d) from the options of [`graphics3d.newVolumeData`](#graphics3dnewvolumedataoptions). A worker thread prepares the values. The optional table `control` takes the `owner` whose end cancels the work and the `cancel` that ends it, as every asynchronous function of Haylen does.

```lua
local data = graphics3d.newVolumeDataAsync({width = 256, height = 256, depth = 256, bytes = scan}, {owner = self}):await()
```

### VolumeData3D properties

Every property only reads:

| Property | Type | Meaning |
| --- | --- | --- |
| `width`, `height`, `depth` | integer | How many values lie along each axis. |
| `format` | string | How the GPU keeps a value, `'byte'` or `'half'`. |
| `range` | list of two numbers | The lowest and the highest value, such as for a `window` that shows them all. |

### data:update(options)

Changes a box of the values, which every volume of the data shows in its next frame. The table `options` takes the new `values`, a list or a float buffer in the order of `graphics3d.newVolumeData`, the first cell of the box in `x`, `y` and `z`, which count from 0 and start at 0, and its `width`, `height` and `depth`, which reach the end of the data by default. A float buffer is read in place. The data stays as it was when a value or the box does not fit, which raises the sentences of `graphics3d.newVolumeData` or one of these:

- `The function "data:update" needs the new "values", a list or a float buffer with one number for each cell of the box.`
- `The box of values reaches past the volume, which has <width> by <height> by <depth> of them.`

```lua
data:update({x = 1, y = 1, z = 1, values = {0.5}})
```

### data:sample(place)

Returns the value at the `Vec3` `place` of the box, from 0 at its first corner to 1 at the opposite one along each axis, blended from the values around it. A place past the box takes the value of its edge.

```lua
local middle = data:sample({0.5, 0.5, 0.5})
```

## PointCloud3D

A cloud of any number of points that never change, such as the scan of a building, which draws only the points that its views can tell apart. The method [`world:addPointCloud`](#worldaddpointcloudoptions) adds it to a render world, and it keeps its world alive, as the [guide of large point clouds](../3d/point-clouds.md) explains. Its properties read and write, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `data` | [`PointCloudData3D`](#pointclouddata3d) | | The points of the cloud, which several clouds may show. |
| `pixelSpacing` | number | `2` | The widest gap between the points in pixels of the view, which the cloud goes below as long as it has points and [`graphics3d.maxPoints`](#graphics3dmaxpoints) allows. |
| `size` | number or `nil` | `nil` | The one width of every point, in meters, or in points of the screen with `screenSize`, or `nil` for points as wide as the gaps between them. |
| `shape` | string | `'circle'` | The shape of the points, `'circle'` or `'square'`. |
| `color` | Color | white | The color that multiplies the colors of the points. A point whose alpha times this one is below one half does not draw. |
| `transform` | `Mat4` | identity | The world matrix of the cloud. |
| `screenSize` | boolean | `false` | Whether `size` is in points of the screen, the same at any distance, and in meters otherwise. |
| `depthTest` | boolean | `true` | Whether what stands in front hides the points. |
| `lit` | boolean | `true` | Whether the lights of the world shade a cloud whose data has normals. A cloud without normals shows its colors as they are. |
| `toneMapped` | boolean | `true` | Whether the exposure and the tone mapping of the view reach the colors. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of the cloud, with no effect while `toneMapped` is `false`. |
| `pickable` | boolean | `false` | Whether the rays of [`world:raycast`](#worldraycastray-options) meet the points that the last frame drew. |
| `renderOrder` | integer | `0` | The order of the cloud among the other surfaces, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see the cloud. |
| `castsShadows` | boolean | `true` | Whether the cloud casts shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on the cloud while the lights shade it. |
| `visible` | boolean | `true` | Whether the cloud shows. |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut it. |
| `valid` | boolean | | Whether the cloud is still in its world. |

Two values of the same cloud are `==`. A value that a property refuses leaves the cloud as it was and raises one of these sentences:

- `The gap between the points of a point cloud must be a finite number of pixels above 0.`
- `The size of the points of a point cloud must be a finite number above 0. Leave it out for points as wide as the gaps between them.`
- `The "color" of a point cloud must be a color of finite numbers.`
- `The render order of lines or points of 3D must be from <least> to <most>.`

```lua
local survey = world:addPointCloud({data = data, size = 3, screenSize = true, shape = 'square'})
survey.color = {r = 0.6, g = 0.9, b = 1, a = 1}
```

## PointCloudData3D

The points of a large cloud, split into the cubes of an octree. Two values of the same points are `==`. Its properties only read:

| Property | Type | Meaning |
| --- | --- | --- |
| `pointCount` | integer | How many points the cloud keeps. |
| `nodeCount` | integer | How many cubes of the octree hold them. |
| `hasNormals` | boolean | Whether the points have normals, which the lights need. |
| `bounds` | [`Box3D`](math.md) | The cube around the cloud, in meters in its own space. |

### graphics3d.newPointCloudData(cloud)

Returns the points of the table `cloud` as a new `PointCloudData3D`. The call splits them at once, which takes about a second for a few million points, so a large cloud belongs in `graphics3d.newPointCloudDataAsync`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | list of `Vec3` or [`FloatBuffer`](collections.md#floatbuffer) | none | The places of the points in meters. |
| `colors` | list of `Color` or [`FloatBuffer`](collections.md#floatbuffer) | white | One color for each point. |
| `normals` | list of `Vec3` or [`FloatBuffer`](collections.md#floatbuffer) | none | One normal for each point, which turns the light on it. |
| `count` | integer | all | How many of the entries of each list count, for a buffer with room for more. |

An unknown key raises `Unknown option "<key>".`, and points that make no cloud raise one of these sentences:

- `A point cloud needs at least one point.`
- `A point cloud holds at most 134217728 points, and this one has <count>.`
- `The points of a point cloud must be finite numbers.`
- `The points of this cloud split into more than <count> parts, the most that one point cloud holds. Split the cloud into several clouds with fewer points.`
- `The "colors" of the point clouds of 3D must be colors of finite numbers.`
- `The colors of the point clouds of 3D are <count> for <count> positions. Give one for each point, or none.`
- `The normals of the point clouds of 3D are <count> for <count> positions. Give one for each point, or none.`

```lua
local data = graphics3d.newPointCloudData({points = {m.vec3(0, 0, 0), m.vec3(0, 1, 0)}})
```

### graphics3d.newPointCloudDataAsync(cloud, options)

Returns a promise of a new `PointCloudData3D` of the table `cloud`, which takes the options of `graphics3d.newPointCloudData` and raises its errors. The call copies the points, so the app may change its buffers at once, and a worker splits them. The table `options` is optional and takes the `owner` and the `cancel` of [`assets.loadAsync`](assets.md#assetsloadasyncpath-type-options). The promise of a call that gives up rejects with the code `cancelled` and the message `The call "graphics3d.newPointCloudDataAsync" was cancelled.`, which never stops the app.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

async.spawn(function()
    local data = graphics3d.newPointCloudDataAsync({points = positions, colors = colors}, {owner = self}):await()
    if data then
        world:addPointCloud({data = data})
    end
end)
```

## GuiPanel3D

A flat or curved panel of the world that shows GUIs, with its size in meters, which [`world:addGuiPanel`](#worldaddguipaneloptions) adds to a render world and which keeps its world alive, as the [guide of GUIs in the world](../3d/world-guis.md) explains. Its properties read and write the panel, and `surface`, `layer` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | `Vec2` | `(1.6, 0.9)` | Its width and height in meters, whose width runs along the arc of a curved panel. |
| `unitsPerMeter` | number | `400` | The units of the UI in one meter. |
| `curveRadius` | number | `0` | The radius of its curve in meters: 0 for a flat panel, above 0 for one that bends around the viewer and below 0 for one that bends away. |
| `resolution` | number | `0` | The pixels in a unit of the UI, or 0 for the pixels that the views of each frame show. |
| `maxSide` | integer | `2048` | The most pixels of the longest side of its image. |
| `clearColor` | `Color` | transparent | The color that its image clears to before the GUIs draw. |
| `color` | `Color` | white | The color that multiplies the panel. |
| `interactive` | boolean | `true` | Whether pointers and rays meet it. Without it, every ray of the world passes through. |
| `focusOnPress` | boolean | `true` | Whether a press that its GUIs take gives it the keys, which any other press gives back to the screen. |
| `decorative` | boolean | `false` | Whether screen readers leave it out. |
| `depthTest` | boolean | `true` | Whether what stands in front hides it. |
| `lit` | boolean | `false` | Whether the lights of the world reach it. |
| `toneMapped` | boolean | `false` | Whether the exposure and the tone mapping of the view reach its colors, which otherwise show as the theme gives them. |
| `fog` | boolean | `true` | Whether the [fog](../3d/fog.md) of the view lies in front of it, with no effect while `toneMapped` is `false`. |
| `renderOrder` | integer | `0` | Its order among the surfaces that blend, as that of a material. |
| `layers` | integer | every layer | The layers whose cameras see it. |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut it. |
| `castsShadows` | boolean | `false` | Whether it casts shadows. |
| `receivesShadows` | boolean | `true` | Whether shadows fall on it while it is `lit`. |
| `visible` | boolean | `true` | Whether it shows. |
| `transform` | `Mat4` | identity | Its world matrix, whose origin is the middle of the panel, which faces positive `z`. |
| `surface` | [`Surface`](ui.md#surface) | | Where its GUIs mount, with the option `surface` of [`ui.mount`](ui.md#uimounttree-options). The panel sets its size, its scale and whether it is visible. |
| `layer` | boolean | | Whether it shows as a composition layer of XR. |
| `valid` | boolean | | Whether it is still in its world. |

Two values of one panel are `==`. A value that a property refuses leaves the panel as it was. A size that is not above 0 raises `The size of a panel of the world must be two finite numbers of meters above 0.`, a curve that closes on itself raises `The radius of a panel of the world must be a finite number of meters, 0 for a flat panel, whose whole turn is at least as long as the width of the panel.`, and the other numbers raise `The units per meter of a panel of the world must be a finite number above 0.`, `The resolution of a panel of the world, the pixels in a unit of the UI, must be a finite number above 0, or 0 for the pixels that the views show.`, `The longest side of the image of a panel of the world must be from 1 to <count> pixels.`, `The render order of a panel of the world must be from <least> to <most>.` and, for a color that is not finite, a sentence that names it, such as `The "color" of a panel of the world must be a color of finite numbers.`.

```lua
local screen = world:addGuiPanel({size = m.vec2(0.8, 0.5), transform = m.compose({0, 1.4, -2})})
ui.mount(ui.label{text = 'Ready'}, {surface = screen.surface})
screen.color = m.color(1, 1, 1, 0.6)
```

### panel:worldPoint(point)

Returns the `Vec3` of the world where the `Vec2` `point` of the surface lies, in units of the UI from its top left corner, such as to start an effect at a button.

```lua
local bounds = gui:bounds('open')
self:sparkle(screen:worldPoint(m.vec2(bounds.x + bounds.width / 2, bounds.y + bounds.height / 2)))
```

### panel:findPoint(ray)

Returns the `Vec2` of the surface, in units of the UI, where the [`Ray3D`](math.md#ray3d) `ray` of the world meets the front of the panel within its length, or `nil`.

```lua
local at = screen:findPoint(camera:ray(input.mousePosition()))
```

### panel:screenPoint(point)

Returns the `Vec2` in design units where the topmost view of the last frame shows the `point` of the surface on the screen, or `nil` while no view on the screen shows it.

```lua
local corner = screen:screenPoint(m.vec2(0, 0))
```

### panel:updateLayer(session, camera)

Shows the panel as a [composition layer](../xr/rendering.md#composition-layers) of the [`XrSession`](xr.md#xrsession) `session`, over the world and as sharp as the headset can show, and returns whether it does. The app calls it in each frame with the [`Camera3D`](#camera3d) that places the space of the session, as [`controllers:update`](#controllersupdatesession-camera) takes it. The panel stays in the world where the runtime composes no layers and while the session does not run. Pointers reach it in both cases. A panel whose transform squashes it flat, such as one that opens from a scale of 0, is no layer until it has an area again. A panel with a `curveRadius` below 0 raises `A panel of the world that bends away from the viewer has no layer of XR. Give it a curve radius of 0 or above.`.

```lua
local sharp = menu:updateLayer(session, camera)
```

### panel:removeLayer()

Takes the panel from its layer back into the world.

```lua
menu:removeLayer()
```

## Captions3D

The captions of what is heard in a world, which [`world:addCaptions`](#worldaddcaptionsoptions) adds to a render world and which keep their world alive, as the [guide of GUIs in the world](../3d/world-guis.md#captions) explains. Their properties read and write them, and `count` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `placement` | string | `'head'` | Where they show: `'head'`, before the eyes of the person, or `'world'`, over the `point`. |
| `point` | `Vec3` | zero | The point of the world under the middle of their lower edge, for the placement `'world'`. |
| `distance` | number | `2` | How far from the person they lie, in meters, for the placement `'head'`. |
| `elevation` | number | `0.35` | How far under the middle of the sight their lower edge lies, in radians, for the placement `'head'`. A view too narrow to show it there lifts them. |
| `width` | number | `0.75` | The angle that they span at most, in radians. |
| `slack` | number | `0.25` | How far the head turns in a headset before they follow, in radians. |
| `followTime` | number | `0.4` | About how long they take to follow, in seconds. They follow at once for 0 and while the system asks for reduced motion. |
| `depthTest` | boolean | `false` | Whether things of the world in front of them hide them. |
| `layers` | integer | every layer | The layers whose cameras see them. |
| `clipGroup` | [`ClipGroup3D`](#clipgroup3d) or `nil` | `nil` | The [clip group](../3d/materials.md#clip-groups) whose planes cut them. |
| `visible` | boolean | `true` | Whether they show. |
| `count` | integer | | The captions whose time did not end. |
| `valid` | boolean | | Whether they are still in their world. |

Two values of one set of captions are `==`. A value that a property refuses leaves them as they were. The errors are `The point of the captions of a world must be of finite numbers.`, `The distance of the captions of a world must be a finite number of meters above 0.`, `The elevation of the captions of a world must be an angle within a quarter turn, in radians.`, `The width of the captions of a world must be an angle from 0.1 to 2 radians.` and `The slack and the time to follow of the captions of a world must be finite numbers of 0 or more.`.

### captions:show(text, options)

Shows a caption under those that show, and returns its number, which `captions:remove` takes. The `text` is a [text value](ui.md#value-types) of the UI, such as a string or a translation. At most three captions show at once, so the oldest one leaves for a fourth.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `speaker` | text | none | Who says it, which shows over the text. |
| `duration` | number | the time to read it | The seconds that it shows, or 0 until the app removes it. Without it, a caption shows for a second for each 15 characters, from 1.5 to 8 seconds. |

An empty text raises `A caption needs a text.`, a duration that is not a finite number of 0 or more raises `The duration of a caption must be a finite number of seconds of 0 or more.`, and captions whose owner ended raise `These captions of a world ended with their owner or with the app. Add new ones to the world.`.

```lua
captions:show('The tide is coming in.', {speaker = 'Fisher', duration = 4})
```

### captions:remove(caption)

Takes away the caption with the number `caption` before its time ends, and returns whether it still showed.

```lua
local waiting = captions:show('Waiting for the other players.', {duration = 0})
captions:remove(waiting)
```

### captions:clear()

Takes every caption away.

```lua
captions:clear()
```

## TextPath3D

A curve of the world that a [`Text3D`](#text3d) follows, as the [billboards guide](../3d/billboards.md#text-along-a-curve) explains.

### graphics3d.newTextPath(curve, options)

Returns a new path along `curve`, a [`Spline3D`](math.md#spline3d), a [`CurvePath3D`](math.md#curvepath3d) or a [`ParametricCurve3D`](math.md#parametriccurve3d) of `haylen.math`, in meters. Another value raises `A text path of 3D follows a curve of "haylen.math", such as one of "spline3d", "curvePath3d" or "helix".`, and an unknown option raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `up` | `Vec3` | `(0, 1, 0)` | The side that the normals of the curve turn toward, where the tops of the letters point. |
| `alignment` | string | `'start'` | Where the text sits: `'start'`, `'center'` or `'end'` of the curve. |
| `offset` | number | `0` | The meters that the text moves along the curve. |
| `distance` | number | `0` | The meters that the text lifts off the curve along its normals. |

```lua
local arch = graphics3d.newTextPath(m.spline3d({{-2, 0, 0}, {0, 1, 0}, {2, 0, 0}}), {alignment = 'center', distance = 0.05})
world:addText({text = 'Harbor', style = {size = 40}, path = arch})
```

### Text path properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `length` | number | read | The length of the curve in meters. |
| `closed` | boolean | read | Whether the curve closes, so the text goes on around. |
| `alignment` | string | read and write | Where the text sits: `'start'`, `'center'` or `'end'`. |
| `offset` | number | read and write | The meters that the text moves along the curve. A value that is not finite raises `The offset of the path of a text of 3D must be a finite number of meters.`. |
| `distance` | number | read and write | The meters that the text lifts off the curve. A value that is not finite raises `The distance of a text of 3D from its path must be a finite number of meters.`. |

### textPath:frame(distance)

Returns the frame of the curve at the distance in meters along it as `{position, tangent, normal, binormal}`, four `Vec3`. A closed curve goes around as often as the distance does, and an open one answers its first or last frame past its ends.

```lua
local middle = arch:frame(arch.length / 2)
world:add({mesh = lantern, materials = {glow}, transform = m.compose(middle.position)})
```

### textPath:textStart(width)

Returns the distance along the curve where a text as wide as `width` in meters starts, by the alignment and the offset of the path, so an app places its own things next to the text.

```lua
local start = arch:frame(arch:textStart(sign.worldSize.x))
```

## LightInstance3D

A light of a render world, which keeps its world alive and lights every lit surface of it. Its intensity is in physical units, whatever the exposure of the cameras, as the [lighting guide](../3d/lighting.md#the-lights-of-a-world) explains. Its properties read and write the world, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'directional'` | `'directional'`, `'point'`, `'spot'`, `'ambient'`, `'hemisphere'`, `'rectangle'` or `'disk'`, as the [lighting guide](../3d/lighting.md#the-lights-of-a-world) explains. |
| `color` | `Color` | white | The color of the light in sRGB, the color of the sky for a hemisphere light. |
| `groundColor` | `Color` | black | The color of the ground of a hemisphere light in sRGB, which lights the surfaces that face along its direction. |
| `temperature` | number | `6500` | The temperature in kelvin of the glowing body whose tint the `color` and the `groundColor` take, from the orange of a candle at about 1900 to the blue of a clear sky past 10000, without a change of the luminance, while 6500 leaves the colors as they are. A value outside 1000 to 40000 raises `The temperature of a light must run from 1000 to 40000 kelvin.` |
| `intensity` | number | `1` | How strongly the light shines, in the unit that `intensityUnit` names. A value below 0 takes light away, as the [lighting guide](../3d/lighting.md#lights-that-take-light-away) explains. A value that is not finite raises `The intensity of a light must be a finite number.` |
| `intensityUnit` | string | `'standard'` | The unit of `intensity`: `'standard'`, the unit of the type, which is lux for a directional, ambient or hemisphere light, candela for a point or spot light and nits for a rectangle or disk light, or `'lumens'`, the light that a point, spot, rectangle or disk light sends out in all, as the [lighting guide](../3d/lighting.md#lumens-and-temperature) explains. Lumens for another type raise `Only a point, spot, rectangle or disk light takes its intensity in lumens, since a directional, ambient or hemisphere light has no end.` |
| `standardIntensity` | number | | The intensity in the standard unit of the type of the light, whatever its `intensityUnit`. Read only. |
| `specular` | number | `1` | The factor of the highlights and reflections that the light gives, without a change of its diffuse light, 0 or more, and 0 for a light without highlights. Another value raises `The specular share of a light must be a finite number of 0 or more.` |
| `fogIntensity` | number | `1` | The factor of the light that a [volumetric fog](../3d/fog.md#shafts-shadows-and-lamps-in-the-fog) scatters of the light, from 0, which leaves the fog dark, to 100, without a change of the light that it gives surfaces. Another value raises `The fog intensity of a light must be a number from 0 to 100.` |
| `layers` | integer | every layer | The layers of the instances that the light lights, one bit for each of the 32 layers, as the [lighting guide](../3d/lighting.md#lights-of-some-layers) explains. The shadows of the light come from every instance that casts them. |
| `position` | `Vec3` | `(0, 0, 0)` | Where a point or spot light shines from and the center of a rectangle or disk light, in meters. A value that is not finite raises `The position of a light must hold finite numbers.` |
| `direction` | `Vec3` | `(0, -1, 0)` | Where the light travels, kept at a length of 1. A vector of length 0 raises `The direction of a light must be a finite vector longer than 0.` |
| `range` | number | `10` | The distance in meters at which a point, spot, rectangle or disk light fades to nothing, above 0. Another value raises `The range of a light must be a finite number of meters above 0.` |
| `maxDistance` | number | `math.huge` | The distance from the camera in meters past which a point, spot, rectangle or disk light shines no more, measured to its `position`, above 0. |
| `fadeDistance` | number | `1` | The meters before `maxDistance` over which the light fades away, 0 or more. Other distances raise `The largest distance of a light must be a number of meters above 0, and its fade a finite number of meters of 0 or more.` |
| `innerConeAngle` | number | `0` | The angle from the direction of a spot light, in radians, where its light starts to fade. |
| `castsShadows` | boolean | `false` | Whether a directional, spot or point light casts the shadows of the instances that cast them, as the [lighting guide](../3d/lighting.md#lights-that-cast-shadows) explains. A rectangle or disk light casts none and raises `A rectangle light casts no shadows, so it cannot ask to cast them.` or `A disk light casts no shadows, so it cannot ask to cast them.` A spot light whose `outerConeAngle` reaches `math.pi / 2` raises `The outer angle of a spot light that casts shadows must stay below a right angle, pi / 2 radians, since one shadow map covers its cone.` |
| `shadowMethod` | string | `'map'` | How the light casts its shadows: `'map'` through the shadow atlas, `'volume'` through the stencil volumes of the meshes that keep a shadow volume, or `'planar'` flattened onto its `shadowPlane`, as the [lighting guide](../3d/lighting.md#shadow-volumes) explains. Volumes and planar shadows need the features `shadows` and `screenEffects`. |
| `shadowPlane` | `Plane3D` | the plane `y = 0` facing up | The plane that the shadows of the method `'planar'` fall on, whose front side faces the light, as the [lighting guide](../3d/lighting.md#planar-shadows) explains. Its normal keeps a length of 1. A normal of length 0 or a value that is not finite raises `The shadow plane of a light must have a finite normal longer than 0 and a finite distance.` |
| `shadowMapSize` | integer or `nil` | `nil` | The texels on a side of the shadow maps, 256, 512, 1024 or 2048, each cascade of a directional light, the most that a spot light takes and twice the most that a face of a point light takes, or `nil` for those of the [quality](#graphics3dquality). Another size raises `The shadow maps of a light take a power of 2 from 256 to 2048 texels on a side.` |
| `shadowCascades` | integer or `nil` | `nil` | The cascades of the shadows of a directional light, from 1 to 4, or `nil` for those of the [quality](#graphics3dquality). Another count raises `The shadows of a light take from 1 to 4 cascades.` |
| `shadowDistance` | number or `nil` | `nil` | The distance from the camera in meters where the shadows of a directional light end, above 0, or `nil` for the one of the quality. Another value raises `The shadow distance of a light must be a finite number of meters above 0.` |
| `shadowCascadeSplit` | number | `0.75` | How the cascades share the shadow distance, from 0 for parts of the same length to 1 for parts that each grow by the same factor. A value outside 0 to 1 of this option, the blend or the fade raises `The cascade split, the cascade blend and the distance fade of the shadows of a light must run from 0 to 1.` |
| `shadowCascadeBlend` | number | `0.1` | The last share of each cascade that blends into the next one, from 0 to 1. |
| `shadowDistanceFade` | number | `0.1` | The last share of the shadow distance over which the shadows of a directional light fade out, from 0 to 1. |
| `shadowBias` | number | `1` | How far a point moves toward the light before it looks up its shadow, in texels, 0 or more. |
| `shadowNormalBias` | number | `1` | How far a point moves along the normal of its surface before it looks up its shadow, as a share of the reach of the filter of the shadows, which grows as the surface turns away from the light, 0 or more. A bias below 0 raises `The shadow biases of a light must be finite numbers of texels of 0 or more.` |
| `shadowFilter` | string or `nil` | `nil` | The filter of the shadows, `'pcf'`, `'pcss'`, `'vsm'` or `'evsm'`, or `nil` for the one of the quality, as the [lighting guide](../3d/lighting.md#shadow-filters) explains. The soft filters need the feature `softShadows`. |
| `sourceRadius` | number | `0.05` | The radius in meters of the source of a spot or point light, which sets how the penumbra of `'pcf'` and `'pcss'` widens away from where a caster meets a surface and how wide its highlight on a smooth surface is, 0 or more, and 0 for hard shadows and the sharpest highlight. Another value raises `The source radius of a light must be a finite number of meters of 0 or more.` |
| `sourceAngle` | number | `0.0093` | The angle in radians that the source of a directional light covers in the sky, which sets how the penumbra of `'pcf'` and `'pcss'` widens away from where a caster meets a surface and how wide its highlight on a smooth surface is, and 0 for hard shadows and the sharpest highlight. A value outside 0 to 0.5 raises `The source angle of a light must run from 0 to 0.5 radians.` |
| `skyBody` | string | `'auto'` | What a directional light is in the sky of a `'gradient'`, `'atmosphere'` or `'shader'` environment: `'sun'`, `'moon'`, `'none'`, or `'auto'` for the sun when no light names itself the sun and no other light of `'auto'` is brighter, as the [environment guide](../3d/environment.md#the-sun-and-the-moon) explains. |
| `shadowBlur` | number | `2` | The radius in texels of the blur of the moments of `'vsm'` and `'evsm'`. A value outside 0 to 8 raises `The shadow blur of a light must run from 0 to 8 texels.` |
| `shadowLeakReduction` | number | `1` | How strongly `'vsm'` and `'evsm'` cut the light that leaks into a shadow where casters stand over each other, as the [lighting guide](../3d/lighting.md#shadow-filters) explains. A value outside 0 to 3 raises `The shadow leak reduction of a light must run from 0 to 3.` |
| `shadowIntensity` | number | `1` | How much light the shadows of the light hold back, from 0 for none to 1 for all the light that a caster blocks, as the [lighting guide](../3d/lighting.md#shadow-intensity) shows. A value outside 0 to 1 raises `The shadow intensity of a light must run from 0 to 1.` |
| `shadowMask` | string | `'none'` | The channel of the `shadowMask` of the materials that holds the baked shadows of a directional, point or spot light, `'red'`, `'green'`, `'blue'` or `'alpha'`, or `'none'`. The light takes them past the end of its shadow maps, or everywhere without shadow maps, as the guide of [mixed lights](../3d/lightmaps.md#mixed-lights) explains. Another type of light raises `Only a directional, point or spot light takes its shadows from a shadow mask.`, and one that casts its shadows by another method `A light with a shadow mask casts its other shadows through shadow maps. Set its shadow method to "map", or its shadow mask to "none".` |
| `contactShadows` | boolean | `false` | Whether a directional, spot or point light takes the contact shadows of the views whose cameras name `contactShadows`, for the first three such lights of a view, as the [post-processing guide](../3d/post-processing.md#contact-shadows) explains. |
| `lensFlare` | boolean | `false` | Whether a directional, spot or point light shows the flare of a lens in the views whose cameras name `lensFlares`. |
| `lightShafts` | boolean | `false` | Whether a directional, spot or point light casts the shafts of light in the views whose cameras name `lightShafts`. |
| `outerConeAngle` | number | `math.pi / 4` | The angle from the direction of a spot light, in radians, where its light ends. Angles that do not run from 0 or more to a larger outer angle of at most `math.pi / 2` raise `The cone of a light must run from an inner angle of 0 or more to a larger outer angle of at most a right angle, pi / 2 radians.` |
| `size` | `Vec2` | `(1, 1)` | The width and the height of a rectangle light in meters, or of the ellipse of a disk light, or of a tile of the cookie of a directional light, above 0. Another value raises `The size of a light must be a finite width and height in meters above 0.` |
| `widthAxis` | `Vec3` | `(1, 0, 0)` | The direction that the width of a rectangle or disk light runs along, the direction of the horizontal angle 0 of the profile of a point light and the right side of a cookie, turned to cross its `direction` at a length of 1. A vector along the direction raises `The width axis of a rectangle light must be a finite vector that does not lie along its direction.`, `The width axis of a disk light must be a finite vector that does not lie along its direction.` for a disk light, `The width axis of a light with a profile must be a finite vector that does not lie along its direction.` for a light with a profile, or `The width axis of a light with a cookie must be a finite vector that does not lie along its direction.` for a light with a cookie. |
| `profile` | [`LightProfile3D`](lighting3d.md#lightprofile3d) or `nil` | `nil` | The profile that a point light shines by, so its `intensity` is the one of the brightest direction of the profile and every other direction takes its share of it, with the vertical angles of the profile from its `direction` and its horizontal angles from its `widthAxis`, as the [lighting guide](../3d/lighting.md#light-profiles) explains. Another type of light raises `Only a point light shines by a profile.`, and a profile past the 8 different profiles that the lights of one world shine by raises `The lights of a world shine by at most 8 different profiles.` |
| `cookie` | [`Texture`](graphics.md#texture) or `nil` | `nil` | The picture that a directional, point or spot light shines through, whose colors multiply its light, as the [lighting guide](../3d/lighting.md#light-cookies) explains. Setting `nil` takes it away. Another type of light raises `Only a directional, point or spot light shines through a cookie.`, and a texture that is no flat image `The cookie of a light must be a flat image.` |
| `visible` | boolean | `true` | Whether it lights its world. |
| `valid` | boolean | | Whether it is still in its world. |

A color that is not finite raises a sentence that names it, such as `The "color" of a light must be a color of finite numbers.` Two handles of one light of one world are `==`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local torch = world:addLight({type = 'spot', intensity = 200, position = m.vec3(0, 1.6, 0), direction = m.vec3(0, 0, -1), range = 15, innerConeAngle = 0.2, outerConeAngle = 0.35})
torch.position = m.vec3(2, 1.6, 0)
torch.visible = false
```

## DecalInstance3D

A decal of a render world, which keeps its world alive and lies on every lit surface that its box reaches, as the [decals guide](../3d/decals.md) explains. Its properties read and write the world, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | `Vec3` | `(0, 0, 0)` | The center of the box in meters. A value that is not finite raises `The position of a decal must hold finite numbers.` |
| `rotation` | `Quat` | identity | The turn of the box, whose width runs along its `x` axis and whose height along its `y` axis, and which projects along its negative `z` axis, kept at a length of 1. A quaternion of length 0 or that is not finite raises `The rotation of a decal must be a finite quaternion longer than 0.` |
| `size` | `Vec3` | `(1, 1, 1)` | The width, the height and the depth of the box in meters, above 0. Another value raises `The size of a decal must be a finite width, height and depth in meters above 0.` |
| `color` | `Color` | white | The color of the decal in sRGB, which multiplies its base color texture, and whose alpha times the alpha of the texture is the share by which the decal covers the surface. An alpha above 1 raises `The alpha of the color of a decal is the share by which it covers a surface, so it must run from 0 to 1.` |
| `baseColorTexture` | `Texture` or `nil` | `nil` | The colors of the decal in sRGB, whose alpha cuts its shape. |
| `coversColor` | boolean | `true` | Whether the decal covers the base color and the emission of the surface. One that covers no color changes only what its other properties name, inside the shape that its alpha cuts. |
| `normalTexture` | `Texture` or `nil` | `nil` | The normals of the decal, a normal texture as glTF holds them, loaded with `colorSpace = 'linear'`, or `nil` to keep those of the surface. |
| `normalScale` | number | `1` | How far the normals tilt. A value that is not finite raises `The normal scale of a decal must be a finite number.` |
| `ormTexture` | `Texture` or `nil` | `nil` | The occlusion in the red channel, the roughness in the green one and the metallic share in the blue one, loaded with `colorSpace = 'linear'`, which `roughness` and `metallic` multiply. |
| `metallic` | number or `nil` | `nil` | The metallic share, from 0 to 1. The value `nil` keeps the one of the surface, or takes that of the `ormTexture` as it is. |
| `roughness` | number or `nil` | `nil` | The roughness, from 0 to 1, with `nil` as in `metallic`. A share outside 0 to 1 raises `The metallic share and the roughness of a decal must run from 0 to 1.` |
| `emissiveColor` | `Color` | black | The color of the light that the decal gives off in sRGB, which multiplies its emissive texture. A color of a decal that is not finite raises a sentence that names it, such as `The "color" of a decal must be a color of finite numbers.`, and one below 0 raises `The colors of a decal must hold numbers of 0 or more.` |
| `emissiveStrength` | number | `1` | The factor of the emission, 0 or more. Another value raises `The emissive strength of a decal must be a finite number of 0 or more.` |
| `emissiveTexture` | `Texture` or `nil` | `nil` | The colors of the emission in sRGB. |
| `region` | `Rect2D` | `{x = 0, y = 0, width = 1, height = 1}` | The part of the textures that the box shows, in shares of their size from the top-left. A region without a width and a height above 0 raises `The region of a decal must have a finite place and a finite width and height above 0, in shares of its textures.` |
| `maxAngle` | number | `1.396` | The largest angle in radians between the normal of a surface and the direction that the decal comes from, 80 degrees by default, above 0 and at most pi. |
| `fadeAngle` | number | `0.349` | The radians before `maxAngle` over which the decal fades away, from 0 to `maxAngle`. Other angles raise `The largest angle of a decal must be above 0 and at most pi radians, and its fade from 0 to that angle.` |
| `maxDistance` | number | `math.huge` | The distance from the camera in meters past which the decal shows no more, above 0. |
| `fadeDistance` | number | `1` | The meters before `maxDistance` over which the decal fades away, 0 or more. Other distances raise `The largest distance of a decal must be a number of meters above 0, and its fade a finite number of meters of 0 or more.` |
| `layers` | integer | all | The layers of the instances that take the decal, as bits that it shares with the `layers` of an instance. |
| `order` | integer | `0` | Which decal lies on top where decals cross: the one of the higher order, and among decals of one order the one added last. |
| `visible` | boolean | `true` | Whether it shows. |
| `valid` | boolean | | Whether it is still in its world. |

A texture array, a cube or a volume raises `The textures of a decal must be flat images. Name the part of a sheet that a decal shows with its region.`, and one in a format that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter) raises `The texture of a decal is filtered, and this device samples the format "<format>" only without filtering. ...`. A frame whose decals and light cookies use more than 255 different textures fails with `The decals and the cookies of the lights around the cameras of a frame draw more than 255 different textures. Share the textures of the decals and the lights, or put several pictures in one image and name the part of each decal with its region.` Two handles of one decal of one world are `==`.

```lua
mark.color = {r = 0.2, g = 0.4, b = 0.9, a = 1}
mark.order = 2
mark.maxDistance = 30
```

## ReflectionProbeInstance3D

A reflection probe of a render world, which keeps its world alive and lets the surfaces inside its box mirror the place around them, as the [reflection probes guide](../3d/reflection-probes.md) explains. Its properties read and write the world, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | `Vec3` | `(0, 0, 0)` | The middle of the box in meters. |
| `rotation` | `Quat` | identity | The turn of the box, kept at a length of 1. A quaternion of length 0 or that is not finite raises `The rotation of a reflection probe must be a finite quaternion longer than 0.` |
| `size` | `Vec3` | `(10, 10, 10)` | The width, the height and the depth of the box in meters along its own axes, above 0. Another value raises `The size of a reflection probe must be a finite width, height and depth in meters above 0.` |
| `captureOffset` | `Vec3` | `(0, 0, 0)` | Where the capture stands from the middle of the box, along the axes of the box. A position or a capture offset that is not finite raises `The position and the capture offset of a reflection probe must hold finite numbers.` |
| `blendDistance` | number | `0.5` | The meters outside the faces of the box over which the share of the probe shrinks to nothing, 0 or more, where 0 ends the probe at its faces. Another value raises `The blend distance of a reflection probe must be a finite number of meters of 0 or more.` |
| `boxProjection` | boolean | `true` | Whether the reflections meet the walls of the box, so they stay where the walls stand as the camera moves. Without it the light of the probe lies far away, as that of a sky. |
| `intensity` | number | `1` | The scale of the light of the probe, 0 or more. Another value raises `The intensity of a reflection probe must be a finite number of 0 or more.` |
| `priority` | integer | `0` | Which probe gives its share first where the light of two meets: the one of the higher priority, and among probes of one priority the one with the smaller box. |
| `resolution` | integer | `128` | The side in pixels of the faces of the capture, a power of 2 from 16 to 512. Another value raises `The resolution of a reflection probe must be a power of 2 from 16 to 512.` |
| `update` | string | `'sky'` | When the probe captures the world again: `'sky'`, whenever the environment, its turn or the sun or the moon of the world changed, `'once'`, never by itself, `'interval'`, every `updateInterval` seconds while a view sees its box, or `'move'`, whenever the place of its capture changed. |
| `updateInterval` | number | `0` | The seconds from the start of a capture to the next one with `'interval'`, 0 or more, where 0 starts the next one as soon as the last one shows. Another value raises `The update interval of a reflection probe must be a finite number of seconds of 0 or more.` |
| `facesPerFrame` | integer or `nil` | `nil` | The faces of a capture that one frame draws, or `nil` for those of the [quality](#graphics3dquality). Until the app shows its first complete frame, a frame draws all six. A count outside 1 to 6 raises `A reflection probe draws from 1 to 6 faces of its capture in a frame.` |
| `layers` | integer | every layer | The layers of the instances that take the light of the probe, as bits. |
| `captureLayers` | integer | every layer | The layers of the instances that its captures draw, as bits. |
| `nearPlane` | number | `0.1` | The nearest distance in meters that a capture draws, above 0. |
| `farPlane` | number | `100` | The farthest distance in meters that a capture draws. Planes out of order raise `The near plane of a reflection probe must be above 0 meters and its far plane a finite distance beyond it.` |
| `clearColor` | `Color` | black | The color in sRGB behind the surfaces of a capture in a world without an environment. A color that is not finite raises `The "clearColor" of a reflection probe must be a color of finite numbers.` |
| `environment` | [`Environment3D`](lighting3d.md#environment3d) or `nil` | `nil` | The sky that the probe shows instead of a capture of the world. |
| `turnsEnvironment` | boolean | `false` | Whether that sky turns with the box, as [baked reflections](../3d/reflection-probes.md#baked-reflections) do. |
| `visible` | boolean | `true` | Whether the probe gives its light. |
| `valid` | boolean | | Whether it is still in its world. |

Two handles of one probe of one world are `==`.

```lua
local kitchen = world:addReflectionProbe({position = m.vec3(0, 1.5, 0), size = m.vec3(6, 3, 4)})
kitchen.intensity = 0.8
kitchen.update = 'move'
```

### probe:refresh()

Captures the world again, whatever the `update` of the probe is, such as after a door opened or the light of a room changed. The probe keeps its light until the new capture shows.

```lua
kitchen:refresh()
```

## LightProbeGridInstance3D

A grid of light probes of a render world, which keeps its world alive and gives the surfaces inside its box the light that the place around them throws back, as the [light probes guide](../3d/light-probes.md) explains. Its properties read and write the world, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | `Vec3` | `(0, 0, 0)` | The middle of the box in meters. A position that is not finite raises `The position of a grid of light probes must hold finite numbers.` |
| `rotation` | `Quat` | identity | The turn of the box, kept at a length of 1. A quaternion of length 0 or that is not finite raises `The rotation of a grid of light probes must be a finite quaternion longer than 0.` |
| `size` | `Vec3` | `(10, 4, 10)` | The width, the height and the depth of the box in meters along its own axes, above 0. The outer probes lie on its faces. Another value raises `The size of a grid of light probes must be a finite width, height and depth in meters above 0.` |
| `counts` | `Vec3` | `(6, 3, 6)` | The probes along the x, y and z axis of the box, whole numbers from 2 to 64 and at most 16384 in all. A grid with `probes` reads their counts. Other counts raise the errors of [`lighting3d.newLightProbes`](lighting3d.md#lighting3dnewlightprobesoptions). |
| `blendDistance` | number | `1` | The meters outside the faces of the box over which the share of the grid shrinks to nothing, 0 or more, where 0 ends the grid at its faces. |
| `normalBias` | number | `0.2` | How far from a surface along its normal it reads the light, in meters, 0 or more, so a wall takes the light of the room in front of it. Another value of either distance raises `The blend distance and the normal bias of a grid of light probes must be finite numbers of meters of 0 or more.` |
| `intensity` | number | `1` | The scale of the light of the grid, 0 or more. Another value raises `The intensity of a grid of light probes must be a finite number of 0 or more.` |
| `priority` | integer | `0` | Which grid gives its share first where the light of two meets: the one of the higher priority, and among grids of one priority the one with the smaller box. |
| `resolution` | integer | `32` | The side in pixels of the faces of the capture of a probe, a power of 2 from 8 to 64. Another value raises `The resolution of a grid of light probes must be a power of 2 from 8 to 64.` |
| `update` | string | `'once'` | When the grid gathers its light again: `'once'`, never by itself, `'interval'`, every `updateInterval` seconds while a view sees its box, `'move'`, whenever its place or its turn changed, or `'live'`, all the time by rays that [follow the world](../3d/light-probes.md#grids-that-follow-their-world), where a device that traces none captures by `updateInterval` until its world holds still. |
| `updateInterval` | number | `0` | The seconds from the start of a capture to the next one with `'interval'`, 0 or more, where 0 starts the next one as soon as the last one ends. Another value raises `The update interval of a grid of light probes must be a finite number of seconds of 0 or more.` |
| `probesPerFrame` | integer | `1` | The probes that one frame captures. Until the app shows its first complete frame, a frame captures 8. A count outside 1 to 8 raises `A grid of light probes captures from 1 to 8 probes in a frame.` |
| `bounces` | integer | `2` | How often a capture goes over the grid, where each pass after the first adds the light that comes around one more corner. A count outside 1 to 8 raises `The light of a grid of light probes takes from 1 to 8 bounces.` |
| `levels` | integer | `1` | The boxes of a `'live'` grid [around its position](../3d/light-probes.md#a-grid-around-the-player), each with the `counts` of the grid and twice as large as the one before it. A grid of more than one keeps the axes of the world and fades each level over its last cell instead of the `blendDistance`, and a view counts each level as a grid. Any other grid has its first level alone. A count outside 1 to 4 raises `A grid of light probes has from 1 to 4 levels.` |
| `raysPerProbe` | integer | `64` | The rays that each probe of a `'live'` grid sends each time that the rays go over the grid. A count outside 16 to 256 raises `Each probe of a grid of light probes sends from 16 to 256 rays.` |
| `hysteresis` | number | `0.9` | The share of its light that a probe of a `'live'` grid keeps from the pass before, so a higher one holds stiller and follows a change later. Another value raises `The hysteresis of a grid of light probes must be a number from 0 to 0.99.` |
| `layers` | integer | every layer | The layers of the instances that take the light of the grid, as bits. |
| `captureLayers` | integer | every layer | The layers of the instances that its captures draw and its rays meet, as bits. |
| `nearPlane` | number | `0.05` | The nearest distance in meters that a capture draws, above 0. |
| `farPlane` | number | `100` | The farthest distance in meters that a capture draws or a ray reaches. Planes out of order raise `The near plane of a grid of light probes must be above 0 meters and its far plane a finite distance beyond it.` |
| `clearColor` | `Color` | black | The color in sRGB behind the surfaces of a capture in a world without an environment. A color that is not finite raises `The "clearColor" of a grid of light probes must be a color of finite numbers.` |
| `probes` | [`LightProbes3D`](lighting3d.md#lightprobes3d) or `nil` | `nil` | The light that the grid shows instead of captures of the world. |
| `visible` | boolean | `true` | Whether the grid gives its light. |
| `valid` | boolean | | Whether it is still in its world. |

Two handles of one grid of one world are `==`.

```lua
local hall = world:addLightProbeGrid({position = m.vec3(0, 1.5, 0), size = m.vec3(9.6, 2.8, 5.6), counts = {7, 3, 5}})
hall.intensity = 1.2
hall.bounces = 3
```

### grid:refresh()

Gathers the light of the world again, whatever the `update` of the grid is, such as after a lamp went on. The grid keeps its light until the new one shows, and a grid with `probes` keeps theirs.

```lua
hall:refresh()
```

## FogVolumeInstance3D

A volume of fog of a render world, such as smoke, steam or dust, which keeps its world alive, as the [fog guide](../3d/fog.md#volumes-of-fog) explains. Its properties read and write the world, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | string | `'box'` | `'box'`, or `'ellipsoid'` for the ellipsoid that touches the faces of the box from inside. |
| `position` | `Vec3` | `(0, 0, 0)` | The middle of the volume in meters. A position that is not finite raises `The position of a volume of fog must hold finite numbers.` |
| `rotation` | `Quat` | identity | The turn of the volume, kept at a length of 1. A quaternion of length 0 or that is not finite raises `The rotation of a volume of fog must be a finite quaternion longer than 0.` |
| `size` | `Vec3` | `(4, 4, 4)` | The width, the height and the depth in meters along its own axes, above 0. Another value raises `The size of a volume of fog must be a finite width, height and depth in meters above 0.` |
| `density` | number | `0.2` | The share of the light that each meter takes away where the volume is whole, from 0 to 100. |
| `fadeDistance` | number | `1` | The meters from the faces inward over which the volume grows whole, 0 or more, at most to its middle. At 0 it ends at its faces. Another value raises `The fade distance of a volume of fog must be a finite number of meters of 0 or more.` |
| `color` | `Color` | `'#B8C4CF'` | The color in sRGB of the light that the volume gives by itself. |
| `intensity` | number | `1` | The scale of that light, 0 or more. Another number raises `The intensity of a volume of fog must be a finite number of 0 or more.`, and a color that is not finite raises `The "color" of a volume of fog must be a color of finite numbers.` |
| `environment` | number | `0` | The share of that light that comes from the environment around the volume, from 0 to 1. |
| `scattering` | number | `0` | The share of the light of the lights that shines through the volume, from 0 to 1. |
| `tint` | `Color` | white | The color in sRGB that it gives the light that it scatters. A color that is not finite raises `The "tint" of a volume of fog must be a color of finite numbers.` |
| `anisotropy` | number | `0` | Where that light goes: above 0 on along its way, below 0 back to the light, from -0.95 to 0.95. |
| `noise` | number | `0` | How much the density changes from place to place, from 0 for an even volume to 1 for one with holes. |
| `noiseSize` | number | `1` | The size of its puffs in meters, above 0. |
| `noiseVelocity` | `Vec3` | `(0, 0, 0)` | The meters per second that the puffs drift along the axes of the world. A wrong value of either raises `The noise size of a volume of fog must be a finite number of meters above 0, and its noise velocity must hold finite numbers.` |
| `layers` | integer | every layer | The cameras that see the volume, those whose `layers` share a bit with its own. |
| `visible` | boolean | `true` | Whether the volume shows. |
| `valid` | boolean | | Whether it is still in its world. |

A `density`, an `environment`, a `scattering`, an `anisotropy` or a `noise` out of its range raises a sentence with its name and its range, such as `The density of a volume of fog must be a number from 0 to 100.` Two handles of one volume of one world are `==`.

```lua
local smoke = world:addFogVolume({shape = 'ellipsoid', position = m.vec3(0, 6, 0), size = m.vec3(3, 5, 3), scattering = 0.4})
smoke.density = 0.5
smoke.noise = 0.8
```

## OccluderInstance3D

An occluder of a render world, which keeps its world alive. Its properties read and write the world, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `transform` | `Mat4` | identity | The world matrix of the occluder, which places its mesh or the plane of `x` and `y` that its rectangle lies on, centered on its origin. A matrix that is not finite raises `The transform of an occluder must hold finite numbers.` |
| `size` | `Vec2` | `(1, 1)` | The width along `x` and the height along `y` of the rectangle in meters, before the transform scales it, which a mesh leaves out of use. A side that is not a finite number above 0 raises `The size of an occluder must have finite sides above 0.` |
| `mesh` | [`OccluderMesh3D`](#occludermesh3d) or `nil` | `nil` | The shape that hides, or `nil` for the rectangle. |
| `layers` | integer | all | The layers of the cameras that it hides instances from, as bits that it shares with the `layers` of a camera. |
| `valid` | boolean | | Whether it is still in its world. |

Two handles of one occluder of one world are `==`.

```lua
local m = require('haylen.math')

wall.size = m.vec2(12, 4)
wall.transform = m.compose({0, 2, -14})
```

## OccluderMesh3D

The shape of an occluder: a few triangles that lie inside the mesh they stand for, so what they hide is hidden by the mesh too. It never changes, any number of occluders and worlds share one, and nothing of it lives on the GPU. Its properties read:

| Property | Type | Meaning |
| --- | --- | --- |
| `triangleCount` | integer | The count of its triangles. |
| `closed` | boolean | Whether the shape has no open edge, so it hides through the sides that face the camera alone, while an open one hides from both of its sides. |
| `sphere` | `Sphere3D` | The sphere around it. |

Two handles of one shape are `==`.

### graphics3d.newOccluderMesh(data, options)

Returns a new [`OccluderMesh3D`](#occludermesh3d) from the positions of the first level of detail of a [`MeshData3D`](#meshdata3d). The optional table `options` takes these keys, and an unknown key raises `Unknown option "<key>".`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `triangles` | integer | `128` | The count of triangles that the shape aims for, which it stays above where fewer would break the error. A count out of range raises `An occluder mesh aims for 1 to 16384 triangles, but <count> were asked for.` |
| `maxError` | number | `0.05` | The farthest that the simplification moves the surface of a solid, as a share of the longest side of the mesh. A larger error keeps fewer triangles and a smaller shape. A value out of range raises `The error of an occluder mesh must be a finite number of 0 or more.` |

The surface of a solid, a closed mesh whose triangles face out of it, moves inward by more than the simplification moved it. An open mesh and a room whose triangles face into it only join the triangles of their flat parts, those that lie in one plane within 0.0002 of the longest side of the mesh. A mesh without a triangle that has an area raises `An occluder needs a mesh with triangles that have an area.`, and one that keeps too many raises `An occluder takes at most 16384 triangles, but the mesh keeps <count> within its error. Give the occluder a larger error or a simpler mesh.`

```lua
local graphics3d = require('haylen.graphics3d')

local rock = graphics3d.primitives.icosphere({radius = 3, subdivisions = 4})
local shape = graphics3d.newOccluderMesh(rock, {triangles = 100})
print(shape.closed, shape.triangleCount <= 100) -- true true
world:addOccluder({mesh = shape})
```

## LodGroup3D

A group of levels of detail of a render world, which keeps its world alive and shows its members of one level at a time, as [groups of levels](../3d/performance.md#groups-of-levels) explains. The instances and the groups that name it in their `lodGroup` are its members. Its properties read and write the world, and `lodLevel` and `valid` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `screenSizes` | list of numbers | empty | The share of the narrower side of the view under which each level after the first shows, the largest first. A group without any has one level, which puts all its members at one level of the group around it. It reads as a new list, so a changed one is set again. Values out of order or out of range raise `The screen sizes of a group of levels of detail must run from below 1 to above 0, each below the one before it.`, and a list too short for its members raises `A group of levels of detail keeps a screen size for each level that has members, but <count> were given. Move the members of the later levels first.` |
| `lodBias` | number | `1` | The factor of the share of the view that the group covers, so a bias above 1 keeps the finer levels longer. A value that is not a finite number above 0 raises `The bias of a group of levels of detail must be a finite number above 0.` |
| `minLodLevel` | integer | `0` | The finest level that the group shows, however much of the view it covers, such as `1` while the parts of a place still [load](../3d/performance.md#a-place-that-loads-while-it-shows). A level that the group lacks raises `The finest level of a group of levels of detail runs from 0 to <last>, one after the first for each of its screen sizes, but <level> was given.` |
| `bounds` | `Sphere3D` | | The sphere in the world whose share of the view picks the level. A group that was given none reads the sphere around the members of the finest level that it shows and that has any, and `nil` goes back to it. A sphere without a finite center and a radius above 0 raises `The bounds of a group of levels of detail must be a sphere with a finite center and a radius above 0.` |
| `lodGroup` | `LodGroup3D` or `nil` | `nil` | The group that this one is a member of. A group inside itself raises `A group of levels of detail cannot be a member of itself or of a group inside it.`, and too many of them raise `At most 8 groups of levels of detail lie one inside another.` |
| `lodGroupLevel` | integer | `0` | The level of that group that this one shows at, with the errors of the property of an [instance](#meshinstance3d). |
| `lodLevel` | integer | | The level that the views drew last, `0` for the closest one. |
| `valid` | boolean | | Whether it is still in its world. |

Two handles of one group of one world are `==`.

```lua
block.lodBias = 1.5
print(#block.screenSizes, block.lodLevel) -- 1 0
```

## ClipGroup3D

A clip group of a render world, which keeps its world alive and cuts everything that names it in `clipGroup` by its planes, as [clip groups](../3d/materials.md#clip-groups) explains. The function [`world:addClipGroup`](#worldaddclipgroupoptions) makes one, and a [`clipGroup3d` component](#the-clip-group-component) makes one for a node. Its properties read and write the world, and `valid` only reads:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `planes` | list of [`Plane3D`](math.md#plane3d) | `{}` | The planes of the world that cut the members, at most 8 with those of the groups around the group, of the material and of the camera. A group without any cuts nothing. A list that the property gives is a copy, so a change takes effect once the list is set again. A longer list raises `At most 8 clip planes cut a surface, not <count>.`, and a plane without a direction raises `A clip plane needs a normal with a length of 1 and a finite distance.` |
| `mode` | string | `'union'` | How the planes of the list cut: `'union'` cuts a point behind any of them, `'intersection'` only a point behind all of them. |
| `shadows` | boolean | `false` | Whether the planes cut the shadows of the members too. |
| `cap` | `Material3D` or `nil` | `nil` | The material that closes the cuts through the members whose own materials leave `clipCap` out, as [caps](../3d/materials.md#caps) explain, with the errors of the `clipCap` of a [Material3D](#material3d). Without it the members take the cap of the nearest group around the group. |
| `frame` | [`Mat4`](math.md#mat4) | the identity | The placement that the pattern of the caps of its planes stands still in, such as the transform of a body that turns with its cut, as [caps](../3d/materials.md#caps) explain. It moves with the origin of the world, and its scale changes no pattern. A matrix that is not affine or scales an axis to zero raises `The frame of a clip group is a placement in the world, such as the transform of an instance, so it needs an affine matrix of finite numbers that scales no axis to zero.` |
| `parent` | `ClipGroup3D` or `nil` | `nil` | The group that this one lies in, whose planes cut its members too. A group inside itself raises `A clip group cannot lie inside itself.`, and a group of another world raises `This clip group belongs to another render world.` |
| `valid` | boolean | | Whether it is still in its world. |

Two handles of one group of one world are `==`.

```lua
local drawer = world:addClipGroup({parent = section, planes = {m.plane3d(m.vec3(0, -1, 0), -0.8)}})
print(drawer.parent == section, #drawer.planes) -- true 1
```

## Anchor3D

An anchor places a GUI of [`haylen.ui`](ui.md) over a point of a 3D world as a camera sees it, such as a name over a character, a note over a product or the marker of an objective, through [`gui:anchorTo`](ui.md#guianchortoanchor). It follows a fixed point, a node or a mesh instance, shrinks with the distance when it asks to, keeps to the edge of the view of its camera with an arrow once its point leaves the view, and hides or fades while the surfaces of the view cover it, as the [anchors guide](../3d/anchors.md) explains. Its properties read and write the anchor, and `camera` and `visibility` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `camera` | `Camera3D` | | The camera that sees the point, which the anchor keeps alive. |
| `target` | `Vec3`, `Node3D` or `MeshInstance3D` | | What the anchor follows: a fixed point in meters, a node by its world position while it is valid and shows, or a mesh instance by the origin of its transform while its world holds and shows it. A target that is gone or hidden hides the GUI. A point that is not finite raises `The point that a 3D anchor follows must be finite.` |
| `offset` | `Vec3` | `(0, 0, 0)` | The meters in the world from the target to the point, such as `m.vec3(0, 1.8, 0)` over the head of a character. |
| `leader` | boolean or table | `nil` | A line from the pivot of the GUI down to the target itself, under the `offset`, with a dot on the target, such as a callout that points at a part of a model. `true` takes the text color of the theme and a width of 1.5 UI units, and a table takes `color`, a `Color`, and `width` in UI units. The line shows while the target lies in front of the camera and the GUI stays by its point, and `false` or `nil` removes it. A width that is not a finite number above 0 raises `The width of the leader of a 3D anchor must be a finite number above 0.`, and a color that is not finite raises `The "leader.color" of a 3D anchor must be a color of finite numbers.` |
| `occlusion` | string | `'none'` | What the GUI does while surfaces cover the point: `'none'` shows it, `'hide'` hides it once more than half of the points around it are covered, and `'fade'` fades it by the share that the view still sees. Occlusion needs the feature `screenEffects` of `graphics3d.features` in `haylen.json`, as the [rendering guide](../3d/rendering.md#features-of-3d) explains. |
| `clampToScreen` | boolean | `false` | Whether the GUI keeps to the view of the camera within the safe area once its point leaves the view or goes behind the camera, sliding along the edge toward the point. |
| `arrow` | boolean | `true` | Whether a GUI that keeps to the edge shows an arrow toward its point in the accent color of the theme. |
| `pivot` | `Vec2` | `(0.5, 1)` | The point of the GUI that sits on the point of the anchor, as a share of its size from its top-left corner, so `(0.5, 1)` puts the middle of its bottom edge on it. An offset or a pivot that is not finite raises `The offset and the pivot of a 3D anchor must be finite.` |
| `scaleDistance` | number | `0` | The distance in meters at which the GUI keeps its size, so it shrinks farther away and grows nearer, or `0` for a GUI that never scales. Another value raises `The scale distance of a 3D anchor must be a finite number of meters of at least 0.` |
| `minScale` | number | `0.25` | The smallest scale of a GUI that scales with the distance. |
| `maxScale` | number | `1` | The largest scale of a GUI that scales with the distance. Scales out of order raise `The minimum and maximum scales of a 3D anchor must be finite numbers above 0, the minimum no larger than the maximum.` |
| `fadeTime` | number | `0.15` | The seconds that the opacity takes to follow the occlusion, which also covers the frames that the measure takes to come back from the GPU. |
| `occlusionRadius` | number | `4` | The radius in pixels of the patch around the point that the occlusion measures, so a thin post does not hide a whole label. A value below 0 raises `The fade time and the occlusion radius of a 3D anchor must be finite numbers of at least 0.` |
| `visibility` | number | `1` | The share from 0 to 1 of the patch around the point that the view saw in its last measure, where a part outside the view or behind the camera is unseen. Only an anchor whose `occlusion` is `'hide'` or `'fade'` is measured. |

The anchor takes the `viewport` of its camera as a part of the screen, as a camera that draws with [`graphics3d.render`](#graphics3drenderworld-camera-options) on a canvas of the screen covers it. An unknown option raises `Unknown option "<key>".`. A target of another type raises `bad argument #2 to 'newAnchor' (Vec3, Node3D or MeshInstance3D expected, got <type>)`. Two handles of one anchor are `==`.

### graphics3d.newAnchor(camera, target, options)

Returns a new anchor of the camera `camera` that follows `target`, with the properties of the table `options`, which takes every writable property but `target`. The 3D renderer measures the occlusion of every anchor while the anchor lives, in the first view of its camera of each frame where its point, the camera or the world changed.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local ui = require('haylen.ui')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local camera = graphics3d.newCamera({position = m.vec3(0, 3, 8)})
local hero = world:add({mesh = mesh, materials = {material}})
local name = ui.mount(ui.panel{padding = 8, ui.label{text = 'Ada'}})
name:anchorTo(graphics3d.newAnchor(camera, hero, {offset = m.vec3(0, 1.8, 0), occlusion = 'fade', scaleDistance = 6}))

local goal = graphics3d.newAnchor(camera, m.vec3(-20, 0, 15), {clampToScreen = true})
ui.mount(ui.label{text = 'Objective'}):anchorTo(goal)

local hinge = graphics3d.newAnchor(camera, m.vec3(0.4, 1, 0), {offset = m.vec3(0.3, 0.5, 0), leader = {width = 2}})
ui.mount(ui.label{text = 'Hinge'}):anchorTo(hinge)
```

## Gizmo3D

A transform gizmo that moves, rotates and scales a target with handles around it, drawn into a render world through the 3D renderer, as the [gizmos guide](../3d/gizmos.md) explains. It holds the `position`, `rotation` and `scale` of its target, which its handles change and the app copies to what it edits. Its properties read and write the gizmo, and `dragging`, `steering`, `held`, `hovered` and `focus` only read:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `world` | `RenderWorld3D` or `nil` | `nil` | The world that the gizmo draws into, which it keeps alive, or `nil` to draw nowhere. |
| `visible` | boolean | `true` | Whether the gizmo draws. A hidden gizmo keeps its target. |
| `layers` | integer | every layer | The layers of the meshes of the gizmo, so only the cameras that share them show it. |
| `position` | `Vec3` | `(0, 0, 0)` | The position of the target, in meters. |
| `rotation` | `Quat` | identity | The rotation of the target. |
| `scale` | `Vec3` | `(1, 1, 1)` | The scale of the target. A value that is not finite raises `The transform of a gizmo needs finite numbers.`, and a scale of 0 on an axis raises `The scale of the transform of a gizmo cannot be 0 on an axis.` |
| `modes` | list of strings | `{'move', 'rotate', 'scale'}` | The modes that the gizmo offers. A list that leaves out the mode that shows moves to the first mode of the list. An empty list raises `A gizmo needs at least one of the modes "move", "rotate" and "scale".` |
| `mode` | string | the first mode of `modes` | The mode whose handles show: `'move'`, `'rotate'` or `'scale'`. A mode that the gizmo does not offer raises `A gizmo shows only a mode that it offers.` |
| `space` | string | `'world'` | Whether the axes run along the world, `'world'`, or turn with the target, `'local'`. Scaling always runs along the axes of the target. |
| `moveAxes` | table | `{x = true, y = true, z = true}` | The axes that the move shows, whose arrows and the squares between them show while both of their axes do. |
| `rotateAxes` | table | `{x = true, y = true, z = true}` | The axes whose rings the rotation shows. |
| `scaleAxes` | table | `{x = true, y = true, z = true}` | The axes whose handles the scale shows. |
| `viewMove` | boolean | `true` | Whether the dot at the center moves the target across the view. |
| `viewRotate` | boolean | `true` | Whether the ring around the view turns the target around the line from the eye. |
| `uniformScale` | boolean | `true` | Whether the cube at the center scales the target on every axis at once. |
| `size` | number | `100` | The length of an arrow in units of the destination, which stays the same on the screen at any distance. |
| `hitRadius` | number | `8` | How far from a handle the mouse reaches it, in units of the destination. |
| `touchHitRadius` | number | `24` | How far from a handle a finger reaches it. The size, the reaches and `steerSpeed` must be finite numbers above 0, or they raise `The size, the reach of the handles and the speed of steering of a gizmo must be finite numbers above 0.` |
| `snap` | table | `{move = 0, rotate = 0, scale = 0}` | The steps of the snapping: the meters of the grid of a move, the radians of a turn and the share of a scale, `0` for each kind that does not snap. A step below 0 raises `The steps of the snapping of a gizmo must be finite numbers of 0 or more.` |
| `snapping` | boolean | `false` | Whether the handles snap. Either Control held, or the `snap` field of the input, turns it the other way. |
| `steerSpeed` | number | `300` | The units of the destination each second that the keys and a stick held all the way move a handle. |
| `dragging` | boolean | `false` | Whether a handle is held, by a press or by the keys and sticks. |
| `steering` | boolean | `false` | Whether the keys and sticks drag the held handle. |
| `held` | string or `nil` | `nil` | The name of the handle that is held, such as `'moveX'`. |
| `hovered` | string or `nil` | `nil` | The name of the handle under the pointer. |
| `focus` | string or `nil` | `nil` | The name of the handle that the keys and sticks picked, while it shows. |

The handles of the gizmo are named `moveX`, `moveY`, `moveZ`, `moveYZ`, `moveZX`, `moveXY`, `moveView`, `rotateX`, `rotateY`, `rotateZ`, `rotateView`, `scaleX`, `scaleY`, `scaleZ` and `scaleUniform`. Every function that takes a pointer takes either the two numbers `x` and `y` of a point of the destination or a `Ray3D` of the world, such as the ray of a controller, followed by an optional table with `touch`, whether it is a finger, which reaches farther, and `destination`, the `Rect2D` that the camera draws over, the visible area of the screen by default. An unknown option raises `Unknown option "<key>".`. Two handles of one gizmo are `==`.

### graphics3d.newGizmo(options)

Returns a new [`Gizmo3D`](#gizmo3d) with the properties of the table `options`, which takes every writable property.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local gizmo = graphics3d.newGizmo({world = world, modes = {'move', 'rotate'}, space = 'local', snap = {move = 0.25}, position = m.vec3(0, 1, 0)})
```

### gizmo:update(camera, dt, input, destination)

Follows the input of a frame of `dt` seconds through the `Camera3D` over the `Rect2D` `destination`, the visible area of the screen by default, places the meshes of the gizmo in its world and returns whether a handle changed the target. Without `input`, it reads the devices: the mouse or the first finger while the UI does not hold the pointer, W, E and R for the modes, T for the other space, Q for the next handle, either Control to snap the other way and the arrows to steer, and on the first gamepad the left stick and the pad to steer, the north button for the next mode and the west button for the next handle. The table `input` replaces the devices:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `pointer` | `Vec2` or `nil` | `nil` | Where the pointer is on the destination. |
| `ray` | `Ray3D` or `nil` | `nil` | The ray of a pointer of the world, such as a controller or a hand, which takes the place of `pointer`. |
| `down` | boolean | `false` | Whether the pointer is down. |
| `start` | `Vec2` or `nil` | `nil` | Where a press that began since the frame before went down. A press that ended again before the frame came has a `start` while `down` is `false`, and drags the handle there to `pointer`. |
| `touch` | boolean | `false` | Whether the pointer is a finger. |
| `reported` | boolean | `true` | Whether the pointer reported its place since the window last changed, as the field `reported` of a finger and [`input.mouseReported()`](input.md#inputmousereported) tell. A held handle waits while it is `false`. |
| `steer` | `Vec2` | `(0, 0)` | The direction from -1 to 1 on each axis that the keys and sticks steer the picked handle along on the screen. |
| `mode` | string or `nil` | `nil` | A mode that the person asks for. |
| `nextMode` | boolean | `false` | Whether the person asks for the next mode. |
| `toggleSpace` | boolean | `false` | Whether the person asks for the other space. |
| `nextHandle` | boolean | `false` | Whether the person picks the next handle. |
| `snap` | boolean | `false` | Whether the key that turns the snapping the other way is held. |

```lua
local changed = gizmo:update(camera, dt, {pointer = m.vec2(x, y), down = held, touch = true})
```

### gizmo:readInput(options)

Returns the input table that `gizmo:update` reads from the devices, so the app changes a part of it before it hands it over. The table `options` takes `gamepad`, the gamepad that steers, counted from 1 and `1` by default. Another value raises `The option "gamepad" of a gizmo counts the gamepads from 1.`

```lua
local input = require('haylen.input')
local m = require('haylen.math')

local frame = gizmo:readInput()
frame.steer = m.vec2(input.vector('steerGizmo'))
gizmo:update(camera, dt, frame)
```

### gizmo:draw(camera, destination)

Lays the gizmo out through the `Camera3D` over the `Rect2D` `destination` and places its meshes, without input, such as after the app moved the target or the camera.

```lua
gizmo.position = crate.position
gizmo:draw(camera)
```

### gizmo:hit(camera, x, y, options)

Returns the name of the handle within reach of the pointer, the nearest when several are, or `nil`.

```lua
if gizmo:hit(camera, x, y) then
    cursor = 'grab'
end
```

### gizmo:hover(camera, x, y, options)

Shows the handle under the pointer as hovered, or none when the pointer is left out.

```lua
gizmo:hover(camera, input.mousePosition())
```

### gizmo:press(camera, x, y, options)

Starts a drag of the handle within reach of a press, and returns whether one was, so a press elsewhere goes to the app.

```lua
local taken = gizmo:press(camera, camera:ray(x, y), {touch = true})
```

### gizmo:drag(camera, x, y, options)

Follows the drag of a press to the pointer, and returns whether the handle changed the target. Once the window changes, the target stays where it is until the pointer reports its place in it, and the drag starts again from there. The option `reported`, `true` by default, says whether the pointer reported the point since then, as the field `reported` of a finger and [`input.mouseReported()`](input.md#inputmousereported) tell. Without it, the gizmo sees only a destination of another size and waits for another point.

```lua
local x, y = input.mousePosition()
if gizmo:drag(camera, x, y, {reported = input.mouseReported()}) then
    crate.position = gizmo.position
end
```

### gizmo:release()

Ends the drag of a press or of the keys and sticks.

```lua
gizmo:release()
```

### gizmo:focusNext(camera, step, destination)

Picks the next handle that shows for the keys and sticks, or the one before it for a negative `step`, `1` by default.

```lua
gizmo:focusNext(camera, -1)
```

### gizmo:steer(camera, dx, dy, destination)

Moves the picked handle by `dx` and `dy` units of the destination, as a pointer would from its middle, starting a drag the first time, and returns whether the handle changed the target. The drag ends with [`gizmo:release()`](#gizmorelease).

```lua
gizmo:steer(camera, 0, -12)
```

### gizmo:nextMode()

Shows the handles of the next mode that the gizmo offers, after the last one around to the first.

```lua
gizmo:nextMode()
```

### gizmo:addPointHandle(options)

Adds a [`GizmoPointHandle`](#gizmopointhandle) that drags a point of the world next to the handles of the gizmo, and returns it. The table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | none | The name of the handle, which no other handle of the gizmo takes. An empty name raises `A point handle of a gizmo needs a name.`, and a name that another handle takes raises `Another handle of the gizmo takes the name "<name>". Give each handle a name of its own.` |
| `point` | `Vec3` | `(0, 0, 0)` | The point that the handle drags, in meters. |
| `anchor` | `Vec3` or `nil` | `nil` | The point that a line runs from to the handle, such as the light whose range it drags. |
| `constraint` | string | `'view'` | Where the point moves: `'view'` on the plane through it that faces the eye, `'axis'` along `direction` and `'plane'` on the plane through it whose normal is `direction`. |
| `direction` | `Vec3` | `(0, 1, 0)` | The axis or the normal of the constraint. A direction of length 0 raises `The direction of a point handle of a gizmo cannot have a length of 0.` |
| `color` | `Color` | the white of the handles of the view | The color of the dot and the line. A color that is not finite raises `The "color" of a point handle of a gizmo must be a color of finite numbers.` |
| `modes` | list of strings | every mode | The modes of the gizmo that the handle shows in. |
| `radius` | number | `7` | The radius of the dot in units of the destination. A value that is not a finite number above 0 raises `The radius of a point handle of a gizmo must be a finite number above 0.` |

```lua
local range = gizmo:addPointHandle({name = 'lightRange', point = m.vec3(0, 0, 4), anchor = m.vec3(0, 0, 0), constraint = 'axis', direction = m.vec3(0, 0, 1)})
```

### gizmo:addHandle(handler)

Adds a handle that the functions of the table `handler` answer, for a handle of any shape that a script draws and drags, and returns `handler`. The gizmo lays it out, reaches it and draws it like its own handles, as the [guide](../3d/gizmos.md#handles-of-plugins-and-apps) shows. Every function takes a [`GizmoContext`](#gizmocontext) first and runs inside the call of the gizmo that reached the handle, so an error in it raises from that call. The gizmo keeps `handler` with itself, so a handler that refers back to its gizmo keeps nothing alive. The table holds:

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the handle, which no other handle of the gizmo takes. A missing or empty name raises `A gizmo handler needs a "name" that no other handle of the gizmo takes.`, and a name that another handle takes raises `Another handle of the gizmo takes the name "<name>". Give each handle a name of its own.` |
| `modes` | list of strings | The modes of the gizmo that the handle shows in, every mode by default. |
| `distance(context, ray)` | function | Returns the distance in units of the destination from the `Ray3D` to what the handle shows, `0` where the ray goes through it, or `nil` where the view does not show it. The gizmo gives a press to the nearest handle within reach. A negative or infinite answer raises `The "distance" of the gizmo handle "<name>" must return a number of 0 or more, or nil.` |
| `drag(context, ray)` | function | Follows the drag to the `Ray3D` and returns `true` when what the handle changes changed. |
| `draw(context, state, opacity)` | function | Returns the list of pieces that the handle shows in its state, `'idle'`, `'hovered'`, `'held'` or `'dimmed'`, at the opacity from 0 to 1, or `nil`. A piece is a table with `shape`, `'line'`, `'cone'`, `'cube'`, `'sphere'`, `'ring'` or `'quad'`, the `Mat4` `transform` that places the unit shape in the world, the `Color` `color` and the `tube` of a ring, the radius of its tube as a share of its radius. The unit shapes are those that the guide lists. Another key of a piece raises `Unknown option "<key>".` |
| `opacity(context)` | function or `nil` | Returns how much the handle shows, from 0 to 1, where 0 hides it and takes it out of reach. Without it the handle shows fully in its modes. Another answer raises `The "opacity" of the gizmo handle "<name>" must return a number from 0 to 1.` |
| `grabPoint(context)` | function or `nil` | Returns the `Vec2` of the destination where the keys and the sticks grab the handle, or `nil`. Without it they skip the handle. |
| `begin(context, ray, steered)` | function or `nil` | Starts a drag with the `Ray3D`, `steered` being `true` when the keys and the sticks drive it. |
| `finish(context)` | function or `nil` | Ends the drag. A drag that waited for its pointer after the window changed also ends and begins again. Its context holds no view. The gizmo holds no handle anymore, so the function may change the gizmo or remove the handle. |

A handler without `distance`, `drag` or `draw` raises `The gizmo handler "<name>" needs the functions "distance", "drag" and "draw".`.

```lua
gizmo:addHandle({
    name = 'lampRange',
    distance = function(context, ray) return context:pointDistance(ray, lamp.tip) end,
    drag = function(context, ray) lamp.tip = context:cast(ray, m.up(), lamp.tip) or lamp.tip return true end,
    draw = function(context, state, opacity)
        local radius = 7 * context:unitLength(lamp.tip)
        return {{shape = 'sphere', transform = m.compose(lamp.tip, m.quat(), m.vec3(radius, radius, radius)), color = m.color(1, 0.84, 0.3, opacity)}}
    end,
})
```

### gizmo:removeHandle(handle)

Removes a handle that [`gizmo:addPointHandle`](#gizmoaddpointhandleoptions) or [`gizmo:addHandle`](#gizmoaddhandlehandler) added, given as the point handle or the handler table, ending its drag, and returns whether the gizmo had it.

```lua
gizmo:removeHandle(range)
```

## GizmoPointHandle

A handle that drags a point of the world, made by [`gizmo:addPointHandle`](#gizmoaddpointhandleoptions). The gizmo lays it out, reaches it and draws it like its own handles. Its properties read, and `point` and `anchor` also write, such as when what the app edits moves:

| Property | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the handle. |
| `point` | `Vec3` | The point, which a drag changes. A point that is not finite raises `The point of a point handle of a gizmo must be finite numbers.` |
| `anchor` | `Vec3` or `nil` | The point that its line runs from, or `nil` for no line. An anchor that is not finite raises `The anchor of a point handle of a gizmo must be finite numbers.` |

## GizmoContext

What a gizmo hands the functions of a handler that [`gizmo:addHandle`](#gizmoaddhandlehandler) added. It works only while the call of its handler runs, and any member read later raises `A gizmo context works only while the call of its handler runs. Read what the handler needs during that call.`. Its properties read:

| Property | Type | Meaning |
| --- | --- | --- |
| `mode` | string | The mode of the gizmo, `'move'`, `'rotate'` or `'scale'`. |
| `origin` | `Vec3` | The position of the gizmo. |
| `axes` | `Quat` | The turn of the axes of the handles, the rotation of the target in local space and no turn in world space. |
| `rotation` | `Quat` | The rotation of the target. |
| `size` | number | The length in meters of the size of the gizmo at its position. |
| `unit` | number | The length in meters of one unit of the destination at the position of the gizmo. |
| `moveStep`, `rotateStep`, `scaleStep` | number | The steps of the snapping in this call, `0` for each kind that does not snap now. |

Its methods measure with the view of the call, as the handles of the gizmo do. A method that needs the view, called from `finish`, raises `The gizmo handed this call of the handler no view.`.

| Method | Returns | Meaning |
| --- | --- | --- |
| `context:project(point)` | `Vec2` or `nil` | Where the `Vec3` lands in the destination, or `nil` behind the eye. |
| `context:ray(x, y)` | `Ray3D` | The ray that the view sees through a point of the destination. |
| `context:direction(point)` | `Vec3` | The direction from the eye toward the point. |
| `context:unitLength(point)` | number | The length in meters of one unit of the destination at the depth of the point, which keeps a piece the same size on the screen. |
| `context:pointDistance(ray, point)` | number or `nil` | The distance in units of the destination from the ray to the point. |
| `context:segmentDistance(ray, from, to)` | number or `nil` | The distance in units of the destination from the ray to the segment. |
| `context:ringDistance(ray, center, axis, radius)` | number or `nil` | The distance in units of the destination from the ray to the circle of the radius in meters around the axis. |
| `context:ringGrabPoint(center, axis, radius)` | `Vec2` or `nil` | The point of the circle that lies lowest on the screen, where the keys grab a ring. |
| `context:axisTravel(origin, axis, from, to)` | number or `nil` | The meters along the axis through the origin that a drag travels from the ray `from` to the ray `to`. |
| `context:planeTravel(origin, normal, from, to)` | `Vec3` or `nil` | The move on the plane of the normal through the origin that a drag travels between the rays. |
| `context:cast(ray, normal, through)` | `Vec3` or `nil` | Where the ray meets the plane of the normal through the point. |
| `context:axisOpacity(origin, axis, length)` | number | How much an axis of the length shows, from 0 to 1, fading as it points at the eye. |
| `context:planeOpacity(origin, first, second, length)` | number | How much the plane of two axes shows, from 0 to 1, fading as the view sees it from its edge. |
| `context:snap(value, step)` | number | The value rounded to the nearest multiple of the step, or the value itself for a step of 0. |

## ViewGizmo3D

The view gizmo in a corner of the view of a camera, which shows the axes of the world as the camera sees them: a ball on a short line for each axis in the colors of the transform gizmo, and a smaller, darker ball for each negative axis. A tap on a ball names its axis, which [`control:lookFrom`](#controllookfromdirection) turns an orbit to, as the [gizmos guide](../3d/gizmos.md#the-view-gizmo) explains. Its properties read and write it:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `corner` | string | `'topRight'` | The corner of the view: `'topLeft'`, `'topRight'`, `'bottomLeft'` or `'bottomRight'`. |
| `size` | number | `96` | The side of the square of the gizmo in units of the destination. A value that is not a finite number above 0 raises `The size of a view gizmo must be a finite number above 0.` |
| `margin` | number | `12` | The gap between the square and the edges of the view. |
| `touchReach` | number | `10` | How far around a ball a finger reaches it. A margin or a reach below 0 raises `The margin and the reach of a finger of a view gizmo must be finite numbers of 0 or more.` |

An unknown option raises `Unknown option "<key>".`

### graphics3d.newViewGizmo(options)

Returns a new [`ViewGizmo3D`](#viewgizmo3d) with the properties of the table `options`.

```lua
local axes = graphics3d.newViewGizmo({corner = 'bottomLeft', size = 120})
```

### axes:render(camera, destination)

Draws the gizmo over the corner of the view of the `Camera3D` over the `Rect2D` `destination`, the visible area of the screen by default, after the app rendered the view of the camera.

```lua
graphics3d.render(world, camera)
axes:render(camera)
```

### axes:axes(camera, destination)

Returns the balls as the view shows them, from the farthest to the nearest, each a table of its `direction` as a `Vec3`, its point `x` and `y` in the destination, its `depth` toward the eye from -1 to 1, its `radius` in units of the destination, its `color`, its `label`, such as `'x'` or `'-x'`, and whether it is `positive`, so the app writes the names of the axes with its own text.

```lua
for _, axis in ipairs(axes:axes(camera)) do
    if axis.positive then
        print(axis.label, axis.x, axis.y)
    end
end
```

### axes:pick(camera, x, y, options)

Returns the direction of the axis whose ball lies under the point `x` and `y`, the nearest ball when several do, or `nil`. The table `options` takes `touch`, for the wider reach of a finger, and `destination`.

```lua
local side = axes:pick(camera, x, y, {touch = true})
if side then
    orbit:lookFrom(side)
end
```

## DebugDraw3D

A debug drawing of 3D: the drawing of one view, which a drawer receives and which draws only during the call of its drawer, or [`graphics3d.debugDraw`](#graphics3ddebugdraw), which draws at any moment into every view. Every position is in meters in the world, and every shape draws as lines that keep their thickness in points of the screen at every distance. The drawing of a view outside the call of its drawer raises `The debug drawing of a view draws only during the call of its drawer. Draw in the function that "graphics3d.addDebugDrawer" calls, or into "graphics3d.debugDraw" anywhere else.`

Every method takes a last table of options, which every shape reads:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `thickness` | number | `2` | The thickness of the lines in points of the screen, above 0. |
| `depthTest` | boolean | `true` | Whether the surfaces in front of a line hide it. A line that tests its depth needs the depth of the surfaces, which the features `screenEffects` or `transmission` of `graphics3d.features` keep, and without them the lines draw over every surface, which the log says once. |
| `duration` | number | `0` | The seconds that the lines stay in `graphics3d.debugDraw`, where `0` shows them in one frame. The drawing of a view fills again in every frame and takes none. |

A duration in the drawing of a view raises `The option "duration" belongs to "graphics3d.debugDraw". A drawer draws its view again in every frame.`, and one below 0 raises `The option "duration" of a debug drawing of 3D must be a number of seconds from 0.` A thickness that is not above 0 raises `The option "thickness" of a debug drawing of 3D must be a number of points above 0.`, and an unknown option raises `Unknown option "<key>".`

| Method | Draws |
| --- | --- |
| `draw:line(from, to, color, options)` | A line between two points. |
| `draw:box(center, halfExtents, color, options)` | The twelve edges of a box, along the axes of the world unless the option `rotation`, a `Quat`, turns it, or the option `transform`, a `Mat4`, takes each of its corners, such as the box of a mesh through the transform of its instance. Both together raise `A box of a debug drawing of 3D takes the option "rotation" or the option "transform", not both. Turn the box in the matrix of "transform".` |
| `draw:sphere(center, radius, color, options)` | Three circles of a sphere around its axes. |
| `draw:circle(center, normal, radius, color, options)` | A circle in the plane that the normal faces. |
| `draw:capsule(from, to, radius, color, options)` | A capsule between the centers of its caps, with a circle at each cap, four sides and the half circles of the caps. |
| `draw:cylinder(from, to, radius, color, options)` | A cylinder between the centers of its ends, with a circle at each end and four sides. |
| `draw:arrow(from, to, color, options)` | A line with a head at its end. |
| `draw:cone(tip, direction, halfAngle, length, color, options)` | The cone of the directions within the half angle in radians around the direction, which the sphere of the length around the tip ends. |
| `draw:polyline(points, color, options)` | The lines from each point of a list to the next, and from the last to the first with the option `closed`. |
| `draw:axes(transform, length, options)` | The axes of a placement as three arrows of the length in meters: `x` red, `y` green and `z` blue. |
| `draw:grid(center, normal, size, color, options)` | A square grid of `size` meters on each side in the plane that the normal faces, whose option `divisions` counts the cells along each side, `10` by default. |
| `draw:polarGrid(center, normal, radius, color, options)` | Rings around the center split into sectors, whose options `rings` and `sectors` count them, `5` and `12` by default. |
| `draw:plane(center, normal, size, color, options)` | A part of a plane around a point of it: a square with its diagonals and an arrow along the normal. |
| `draw:text(position, text, color, options)` | A label of the text centered above the point, in a dark panel over every surface, which takes the option `size`, the size of the text in points of the screen, `14` by default and above 0, and `duration`, in place of `thickness` and `depthTest`. |

These methods draw the objects of 3D:

| Method | Draws |
| --- | --- |
| `draw:light(light, color, options)` | The reach of a [`LightInstance3D`](#lightinstance3d), as the drawing `lights3d` shows it. |
| `draw:camera(camera, color, options)` | The space that a [`Camera3D`](#camera3d) sees from its near plane to its far plane, or to the meters of the option `distance`, `100` by default, when that is nearer. The option `aspect` is the width of its view divided by its height, `16 / 9` by default. |
| `draw:bounds(target, color, options)` | The box of the mesh of a [`MeshInstance3D`](#meshinstance3d), or the sphere that holds a skinned or morphed mesh, a cloud of splats or a batch of copies, and for a [node](nodes.md) the box of [`graphics3d.bounds`](#graphics3dboundsnode). |
| `draw:skeleton(pose, transform, color, options)` | A line from each bone of a [`Pose3D`](animation3d.md#pose3d) to its parent with the axes of each bone, where the `Mat4` takes the skeleton into the world. The pose shows as of its last `computeModelMatrices`. The option `names` labels each bone. |
| `draw:path(clip, name, color, options)` | The way that a target of a [`Clip3D`](animation3d.md#clip3d) travels from its start to its end: the node of a track of the property `position`, or the bone of the skeleton in the option `skeleton`. The option `transform` takes the path into the world, and `points` counts its points, `64` by default. |
| `draw:normals(mesh, transform, length, color, options)` | A line along the normal of each vertex of a [`Mesh3D`](#mesh3d) made with `keepData`, of the length in meters. |
| `draw:tangents(mesh, transform, length, color, options)` | The same lines along the tangents of the mesh. |
| `draw:tree(structure, color, options)` | The boxes of the nodes of an octree, a BVH, an AABB tree or the BVH of a mesh of [`haylen.spatial3d`](spatial3d.md), fainter with each level. The option `maxDepth` ends it at a level below the root, which is `0`, and `transform` takes the boxes into the world, such as those of the BVH of a mesh. |

The counts of a grid, a polar grid and a path are whole numbers from 1, or from 2 for a path, to 10000, and another count raises `The option "<name>" of a debug drawing of 3D must be a whole number from <least> to 10000.` A mesh without the lines raises `The normals of a mesh draw from the data that it was made with. Make the mesh with the option "keepData".`, or `The mesh has no normals to draw. Give its data normals, such as with "generateNormals".`, and the tangents raise the same with their name.

The read-only property `draw.world` is the `RenderWorld3D` that the view shows, so a drawer draws only what belongs to it when an app shows several worlds, or `nil` once the world is gone and for `graphics3d.debugDraw`.

A label shows only in a view on the screen, where the renderer projects its point through the camera of the view, and a label behind the camera or outside the view shows nothing. Labels always draw over every surface, so a drawer that labels only what the camera sees tests it itself, such as with `world:raycast`. A size that is not above 0 raises `The option "size" of a label of a debug drawing of 3D must be a number of points above 0.`

The method `draw:shiftOrigin(offset)` moves the lines and labels to an origin moved by the `DVec3`, so what a duration keeps in `graphics3d.debugDraw` stays at its place as the origin of a [large world](../3d/world-cells.md) moves. An offset that is not finite raises `The offset of the origin of a debug drawing of 3D must be a vector of three finite numbers.`

A view draws at most a million lines and a million bytes of labels in a frame, leaves the rest out and says so once in the log. A line with an end that is not a finite number draws nothing.

## TemporalAntialiasing3D

A temporal antialiasing with options of its own, which offsets the samples of a view by a different share of a pixel in every frame and gathers them in a history that follows the motion of the surfaces. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `feedback` | number | `0.9` | The share of the history that each frame keeps while the view moves, from 0 up to 1, without 1. A larger share smooths more and takes longer to follow a change, while a still view gathers the plain average of 64 frames whatever the share. |
| `varianceClip` | number | `1.25` | How many spreads of the light around a pixel the history may stray from their mean, above 0. A larger value keeps more of the history and leaves more of a trail. |

A value that a check refuses raises its sentence:

- `The feedback of temporal antialiasing must be a number from 0 up to 1, without 1.`
- `The variance clip of temporal antialiasing must be a finite number above 0.`

### graphics3d.newTemporalAntialiasing(options)

Returns a new `TemporalAntialiasing3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local calm = graphics3d.newTemporalAntialiasing({feedback = 0.95, varianceClip = 1})
graphics3d.addAntialiasing('calm', calm)
camera.antialiasing = 'calm'
```

## Fxaa3D

A fast approximate antialiasing with options of its own, which finds the edges that one frame shows by the contrast of their brightness and smooths them. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `edgeThreshold` | number | `0.125` | The contrast, as a share of the brightest light around a pixel, under which the pixel holds no edge, from 0 to 1. |
| `edgeThresholdMin` | number | `0.0312` | The contrast under which dim pixels hold no edge, from 0 to 1. |
| `subpixel` | number | `0.75` | How much a pixel that differs from all its neighbors blends toward them, from 0 to 1. |

A value that a check refuses raises its sentence:

- `The edge thresholds of fast approximate antialiasing must be numbers from 0 to 1.`
- `The subpixel share of fast approximate antialiasing must be a number from 0 to 1.`

### graphics3d.newFxaa(options)

Returns a new `Fxaa3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local crisp = graphics3d.newFxaa({subpixel = 0.25})
graphics3d.addAntialiasing('crisp', crisp)
camera.antialiasing = 'crisp'
```

## Smaa3D

A subpixel morphological antialiasing with options of its own, which turns the stairs that the edges of one frame show back into the lines they came from, as the [rendering guide](../3d/rendering.md#antialiasing) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `threshold` | number | `0.1` | The change of brightness under which a pixel holds no edge, from 0 to 1. |
| `localContrast` | number | `2` | How many times a change around a pixel may be stronger than its own before its edge goes, 1 or more. |
| `searchSteps` | integer | `16` | The most pixels that the search follows an edge each way, from 1 to 64. |
| `cornerRounding` | number | `0.25` | The share of the blend that the sharp corner of a shape keeps, from 0 for square corners to 1 for corners rounded as any stair. |
| `diagonalSteps` | integer | `8` | The most pixels that the search follows a run of stairs one pixel long each way, as a line close to the diagonal draws, from 0 to 20, where 0 takes such a run as stairs of their own. |

A value that a check refuses raises its sentence:

- `The threshold and the corner rounding of subpixel morphological antialiasing must be numbers from 0 to 1.`
- `The local contrast of subpixel morphological antialiasing must be a finite number of at least 1.`
- `The search steps of subpixel morphological antialiasing must be from 1 to 64.`
- `The diagonal steps of subpixel morphological antialiasing must be from 0 to 20.`

### graphics3d.newSmaa(options)

Returns a new `Smaa3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local sharp = graphics3d.newSmaa({threshold = 0.05, cornerRounding = 0})
graphics3d.addAntialiasing('sharp', sharp)
camera.antialiasing = 'sharp'
```

## Bloom3D

A bloom with options of its own, the glow that bright light spreads around itself. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `intensity` | number | `0.04` | The share of the glow that the view adds to its light, 0 or more. |
| `threshold` | number | `0` | The light under which nothing glows, as a factor of white after the exposure, 0 or more. With 0 every light glows by the same small share. |
| `knee` | number | `0.5` | The share of the threshold over which the glow fades in, from 0 to 1. |
| `radius` | number | `1` | The spread of each step of the glow in pixels of its image, above 0. |
| `levels` | integer | `6` | The count of the images of the chain, each half the size of the one before, from 1 to 8. More levels spread the glow farther. |
| `dirt` | `Texture` or `nil` | `nil` | The flat image of the dirt of the lens, whose bright specks light up where the glow passes. |
| `dirtIntensity` | number | `0` | The share of the glow that the dirt adds, 0 or more. |

A value that a check refuses raises its sentence:

- `The intensity, the threshold and the dirt intensity of a bloom must be finite numbers of at least 0.`
- `The knee of a bloom must be a share from 0 to 1 of its threshold.`
- `The radius of a bloom must be a finite number of pixels above 0.`
- `The levels of a bloom must be from 1 to 8.`
- `The dirt of a bloom must be a flat texture, not one of the kind "<kind>".`
- `The dirt of a bloom is filtered, and this device samples the format "<format>" only without filtering. ...`, for a texture that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter).

### graphics3d.newBloom(options)

Returns a new `Bloom3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local dusty = graphics3d.newBloom({intensity = 0.06, dirt = assets.texture('images/lens-dirt.png'), dirtIntensity = 3})
graphics3d.addPostEffect('dusty', dusty)
camera.post = {effects = {'dusty'}}
```

## XrControllers3D

The controllers and the rays of the sources of input of an XR session in a render world. A controller that a hand holds shows a model of a controller made for Haylen at its grip, whose trigger, squeeze, thumbstick and buttons move and light up with their state, and the ray of every source runs from its aim into the pickable meshes of the world, which a beam shows up to the first mesh it meets, or up to its length, with a dot where it meets one. A tracked hand shows no model, and the gaze and a finger on a screen show only their dot. Its meshes are unlit, cast no shadow and are not pickable, so rays and raycasts never meet them, and they leave the world with the controllers. The [guide of the input of XR](../xr/input.md#controllers-and-rays) explains how an app points with them.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `models` | boolean | `true` | Whether controllers show their models, those of the runtime or the model of Haylen. |
| `beams` | boolean | `true` | Whether rays show their beams and their dots. |
| `rayLength` | number | `5` | How far a ray reaches, in meters. A value that is not a finite number above 0 raises `The rays of the controllers need a length in meters above 0.` |
| `rayLayers` | integer | every layer | The layers of the meshes that the rays meet. |
| `layers` | integer | every layer | The layers of the meshes of the controllers. |
| `color` | `Color` | `(0.16, 0.17, 0.2, 1)` | The color of the model of Haylen. A color of the controllers that is not finite raises a sentence that names it, such as `The "color" of the controllers of XR must be a color of finite numbers.` |
| `activeColor` | `Color` | `(0.33, 0.67, 1, 1)` | The color of a control that a finger presses or touches and of the dots. |
| `beamColor` | `Color` | `(1, 1, 1, 0.6)` | The color of the beams, whose alpha fades them. |
| `rays` | list of tables | | The rays of the last update, read-only, in the order of the sources of the session, each `{source, ray, hit}`: the number of its source of input, the `Ray3D` in the world up to its length, and what [`world:raycast`](#worldraycastray-options) reports for the first pickable mesh it meets, absent where it meets none. |

### graphics3d.newXrControllers(world, options)

Returns new [`XrControllers3D`](#xrcontrollers3d) that draw into the `RenderWorld3D` `world`. The table `options` takes every property but `rays`, and a property that changes later counts from the next update on. An unknown option raises `Unknown option "<key>".`

```lua
local controllers = graphics3d.newXrControllers(world, {rayLength = 8, rayLayers = 2})
```

### controllers:update(session, camera)

Places the models, the beams and the dots of the sources of the frame of the `Session` `session` through the `Camera3D` `camera`, which places the space of the session in the world as [`graphics3d.renderSession`](#graphics3drendersessionworld-session-camera-options) does, and casts their rays. The instances of a source that left leave the world, and every instance leaves while the session does not run. The app calls it in every frame before it draws the session. Before an app drops the controllers it updates them once more after the session ended, so a panel or a node that a ray still pointed at or pressed hears that the ray left. A running session gives the controllers the models of its runtime, which take the place of the model of Haylen for their hands once their files loaded, as the [guide of the input of XR](../xr/input.md#controllers-and-rays) explains.

```lua
controllers:update(session, camera)
for _, ray in ipairs(controllers.rays) do
    if ray.hit then
        self:markPoint(ray.source, ray.hit.point)
    end
end
graphics3d.renderSession(world, session, camera)
```

### controllers:on(event, fn, options)

Calls `fn(event)` with what the rays do in each update and returns a [`Connection`](signal.md#connection). The table `options` takes `owner`, whose end ends the listener. A listener runs inside `controllers:update`, whose caller hears its error, once the update placed every source, in the order of the sources and, for one source, the trigger before the squeeze. The rays point at the GUIs of the panels of the world by themselves: the trigger presses and a drag scrolls. A name that is no event raises the error of the enum.

| Event | When |
| --- | --- |
| `enter` | The ray starts to meet a pickable mesh. |
| `move` | The ray meets the same mesh at another point. |
| `leave` | The ray meets another mesh or none, or its source goes away. |
| `press` | The trigger or the squeeze of the source goes down, on the mesh that the ray meets then, or on none. |
| `release` | The button goes up, or its source goes away, which names the mesh of its press, so a GUI on a panel follows a press that slides off it. |

The table `event` holds `type`, the name of the event, `source`, the number of its source of input, `button`, `trigger` or `squeeze` for a press and a release, `ray`, the `Ray3D` of the update, `instance`, the `MeshInstance3D` that the event is about, absent for a press or a release on no mesh, and `hit`, what [`world:raycast`](#worldraycastray-options) reports where the ray meets that mesh, with its `uv`, absent for a leave and for a release away from the mesh. Its `taken` tells whether a [`GuiPanel3D`](#guipanel3d) under the ray took the event, so the app leaves a press that a button of a panel answers.

```lua
controllers:on('press', function(event)
    if event.instance and event.button == 'trigger' then
        self.held = event.instance
        self.grabbedAt = event.hit.point
    end
end, {owner = self})
```

## XrHands3D

The hands that an XR session tracks in a render world, a sphere of the radius of each joint of the hand skeleton of XR, or 8 millimeters where the runtime reports none, and a cylinder of half the radius of its thinner joint for each bone between two joints. The tips of the thumb and of the index finger take the active color as the hand pinches. A hand shows while it is tracked and the session runs. Its meshes are unlit, cast no shadow and are not pickable, so rays and raycasts never meet them, and they leave the world with the hands. The [guide of the input of XR](../xr/input.md#hands-planes-meshes-and-anchors) explains where hands come from.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `joints` | boolean | `true` | Whether the joints show. |
| `bones` | boolean | `true` | Whether the bones show. |
| `layers` | integer | every layer | The layers of the meshes of the hands. |
| `color` | `Color` | `(0.85, 0.87, 0.9, 1)` | The color of the hands. A color of the hands that is not finite raises a sentence that names it, such as `The "color" of the hands of XR must be a color of finite numbers.` |
| `activeColor` | `Color` | `(0.33, 0.67, 1, 1)` | The color that the tips of the thumb and the index finger take as the hand pinches. |

### graphics3d.newXrHands(world, options)

Returns new [`XrHands3D`](#xrhands3d) that draw into the `RenderWorld3D` `world`. The table `options` takes the properties, and a property that changes later counts from the next update on. An unknown option raises `Unknown option "<key>".`

```lua
local hands = graphics3d.newXrHands(world, {color = m.color(0.9, 0.8, 0.7)})
```

### hands:update(session, camera)

Places the joints and the bones of the hands of the frame of the `Session` `session` through the `Camera3D` `camera`, which places the space of the session in the world as [`graphics3d.renderSession`](#graphics3drendersessionworld-session-camera-options) does, and hides a hand that is not tracked, or both while the session does not run. The app calls it in every frame before it draws the session.

```lua
hands:update(session, camera)
graphics3d.renderSession(world, session, camera)
```

## LensFlares3D

Lens flares with options of their own, the glow, rings and spots that a bright light scatters inside a lens, for each light whose `lensFlare` is `true`. Their properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `intensity` | number | `1` | The share of the light that the flares add to the view, 0 or more. |
| `occlusionRadius` | number | `4` | The radius in pixels of the points around a light whose depth tells whether a surface hides it, 0 or more. |
| `elements` | table | six elements | The list of the elements of each flare, from 1 to 16 tables with the fields below. Reading it returns a new list. |

Each element is a table with these fields:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `distance` | number | `0` | Where the element lies on the line from the light through the middle of the view: 0 at the light, 1 at the middle and 2 at the mirror of the light. |
| `size` | number | `0.1` | The width of the element as a share of the height of the view, above 0. |
| `color` | `Color` | white | The sRGB color that the light of the flare takes. |
| `image` | `Texture` or `nil` | `nil` | The flat image of the element, or a soft disc without one. |

A value that a check refuses raises its sentence:

- `The intensity and the occlusion radius of lens flares must be finite numbers of at least 0.`
- `Lens flares take from 1 to 16 elements.`
- `Each element of lens flares must have a finite distance and a finite size above 0.`
- `The "color" of an element of lens flares must be a color of finite numbers.`
- `The image of an element of lens flares must be a flat texture, not one of the kind "<kind>".`
- `The image of an element of lens flares is filtered, and this device samples the format "<format>" only without filtering. ...`, for a texture that the device [does not filter](graphics.md#textures-that-the-device-does-not-filter).

### graphics3d.newLensFlares(options)

Returns new `LensFlares3D`, whose options are their properties. An unknown option or field of an element raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local warm = graphics3d.newLensFlares({intensity = 0.6, occlusionRadius = 6, elements = {
    {distance = 0, size = 0.2, color = m.color(1, 0.8, 0.5, 1)},
    {distance = 1.4, size = 0.06, color = m.color(1, 0.6, 0.3, 1)},
}})
graphics3d.addPostEffect('warmFlares', warm, {owner = self})
camera.post = {effects = {'warmFlares'}}
```

## LightShafts3D

Light shafts with options of their own, the rays that a bright light casts through a hazy air past the edges of what hides it, for each light whose `lightShafts` is `true`, as the [post-processing guide](../3d/post-processing.md#light-shafts) explains. Their properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `intensity` | number | `1` | The share of the light that the shafts add to the view, 0 or more. A value below 0 raises `The intensity of light shafts must be a finite number of at least 0.` |
| `radius` | number | `0.25` | The radius of the glow of the open sky around a light, as a share of the height of the view, above 0. Another value raises `The radius of light shafts must be a finite share of the height of the view above 0.` |
| `length` | number | `0.8` | The share of the way from each pixel toward the light over which the weight of the glow it gathers fades to about a twentieth, above 0 and at most 1. Another value raises `The length of light shafts must be a share of the way to the light above 0 and of at most 1.` |

### graphics3d.newLightShafts(options)

Returns new `LightShafts3D`, whose options are their properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local golden = graphics3d.newLightShafts({intensity = 1.5, radius = 0.4, length = 1})
graphics3d.addPostEffect('goldenShafts', golden, {owner = self})
camera.post = {effects = {'goldenShafts'}}
```

## Lens3D

A lens with options of its own, the marks that a real lens and film leave on the image, in one pass: the bend of the lens, the split of the colors toward the edges, a sharpening of edges, the darkened corners of a vignette and the grain of film, as the [post-processing guide](../3d/post-processing.md#lens) explains. The built-in `'lens'` changes nothing until the app gives it options. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `chromaticAberration` | number | `0` | The split of the colors at the corners, as a share of half the height of the image, from 0 to 0.1. |
| `distortion` | number | `0` | The bend of the lens, from -0.9, which bulges the image out, to 0.9, which pinches it in, while the image scales to fill the view again. |
| `sharpen` | number | `0` | The share of sharpening of edges, from 0 to 1. |
| `vignette` | number | `0` | How much the vignette darkens the corners, from 0 to 1. |
| `vignetteSmoothness` | number | `0.5` | The share of the way from the middle of each edge that the vignette fades over, above 0 and at most 1. |
| `vignetteRoundness` | number | `0` | How round the vignette is, from the shape of the image at 0 to a circle at 1. |
| `grain` | number | `0` | The strength of the grain of film, from 0 to 1, which changes in every frame and holds still while the system asks for reduced motion. |
| `grainSize` | number | `1.5` | The size of a grain in pixels, 1 or more. |

A value that a check refuses raises its sentence:

- `Every option of a lens must be a finite number.`
- `The chromatic aberration of a lens must be a share from 0 to 0.1 of half the height of the image.`
- `The distortion of a lens must be from -0.9 to 0.9.`
- `The sharpening, the vignette, the roundness of the vignette and the grain of a lens must be shares from 0 to 1.`
- `The smoothness of the vignette of a lens must be a share above 0 and of at most 1.`
- `The grain size of a lens must be 1 pixel or more.`

### graphics3d.newLens(options)

Returns a new `Lens3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local film = graphics3d.newLens({chromaticAberration = 0.01, vignette = 0.4, vignetteRoundness = 1, grain = 0.15})
graphics3d.addPostEffect('film', film, {owner = self})
camera.post = {effects = {'bloom', 'film'}}
```

## DepthOfField3D

A depth of field with options of its own, which keeps sharp what lies in focus and blurs what lies in front of it and behind it into the discs of light, or the shapes of the blades of an aperture, that a lens draws from bright points out of focus, as the [post-processing guide](../3d/post-processing.md#depth-of-field) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'distance'` | What decides the blur: `'distance'`, the distances below, `'physical'`, the lens, aperture and sensor of the `physical` camera of the view, focused at `focusDistance`, or `'tiltShift'`, a band across the image. |
| `focusDistance` | number | `10` | The distance in meters that lies in focus, above 0. |
| `focusRange` | number | `1` | The half width in meters of the band around the focus distance that stays sharp, 0 or more. |
| `nearTransition` | number | `2` | The meters in front of the sharp band over which the blur grows to its most, above 0. |
| `farTransition` | number | `10` | The meters behind the sharp band over which the blur grows to its most, above 0. |
| `maxBlur` | number | `0.01` | The most blur as a share of the height of the image, from 0 to 0.05. |
| `blades` | integer | `0` | The blades of the aperture, `0` for a round one or from 3 to 16. |
| `bandCenter` | number | `0.5` | The middle of the sharp band of `'tiltShift'`, as a share of the height of the image from the top. |
| `bandWidth` | number | `0.1` | The half width of the sharp band of `'tiltShift'`, as a share of the height of the image. |
| `bandTransition` | number | `0.2` | The share of the height of the image over which the blur of `'tiltShift'` grows away from the band, above 0 and at most 1. |

A value that a check refuses raises its sentence:

- `The focus distance and the transitions of a depth of field must be finite numbers of meters above 0.`
- `The focus range of a depth of field must be a finite number of meters of at least 0.`
- `The most blur of a depth of field must be a share from 0 to 0.05 of the height of the image.`
- `The blades of a depth of field must be 0 for a round aperture or from 3 to 16.`
- `The band center and width of a depth of field must be shares from 0 to 1 of the height of the image, and its transition a share above 0 and of at most 1.`

The mode `'physical'` draws only through a camera with `physical` settings, and a view of a camera without them fails with `A depth of field of the mode "physical" draws only through a camera with "physical" settings.` On a device that draws or filters no images of half floats, `support()` answers `'unsupported'` and views show their light sharp.

### graphics3d.newDepthOfField(options)

Returns a new `DepthOfField3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local portrait = graphics3d.newDepthOfField({focusDistance = 2.5, focusRange = 0.2, maxBlur = 0.02, blades = 6})
graphics3d.addPostEffect('portrait', portrait, {owner = self})
camera.post = {effects = {'portrait', 'bloom'}}
portrait.focusDistance = (subject.worldPosition - camera.position):length()
```

## MotionBlur3D

A motion blur with options of its own, which spreads each pixel along the motion of what it shows since the frame before, so each object blurs by its own speed and the turn of the camera blurs the whole view, as the [post-processing guide](../3d/post-processing.md#motion-blur) explains. While the system asks for reduced motion, views show their light without it. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `intensity` | number | `0.5` | The share of the motion of a frame that the shutter keeps open, from 0 to 1. |
| `maxLength` | number | `0.05` | The most that a pixel blurs over, as a share of the height of the image, from 0, which blurs nothing, to 0.25. |
| `samples` | integer | `12` | The lookups along the motion, from 4 to 32. Where something moves past what lies beside it, a pixel takes about twice as many, along its own motion and along the one that passes it, and an odd count leaves one out of its own. |

A value that a check refuses raises its sentence:

- `The intensity of a motion blur must be a share from 0 to 1 of the motion of a frame.`
- `The most length of a motion blur must be a share from 0 to 0.25 of the height of the image.`
- `The samples of a motion blur must be from 4 to 32.`

On a device that draws into no images of half floats or samples no depth image of 3D views, `support()` answers `'unsupported'` and views show what moves sharp.

### graphics3d.newMotionBlur(options)

Returns a new `MotionBlur3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local shutter = graphics3d.newMotionBlur({intensity = 0.8, samples = 16})
graphics3d.addPostEffect('shutter', shutter, {owner = self})
camera.post = {effects = {'shutter', 'bloom'}}
```

## RadialBlur3D

A radial blur with options of its own, which spins the image around a center or zooms it toward that center, as a camera that turns or rushes forward while its shutter is open does, such as for a boost of speed or a hit, as the [post-processing guide](../3d/post-processing.md#radial-blur) explains. While the system asks for reduced motion, views show their light without it. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'zoom'` | `'zoom'` blurs toward the center, and `'spin'` blurs around it. |
| `strength` | number | `0.1` | The share of the way to the center that `'zoom'` blurs over, from 0 to 0.5, or the angle in radians that `'spin'` blurs over, from 0 to 1. |
| `center` | `Vec2` | `(0.5, 0.5)` | The center as a share of the size of the image from its top-left corner. |
| `samples` | integer | `12` | The lookups along the blur, from 4 to 32. |

A value that a check refuses raises its sentence:

- `The strength of a radial blur that spins must be an angle from 0 to 1 radian.`
- `The strength of a radial blur that zooms must be a share from 0 to 0.5 of the way to its center.`
- `The center of a radial blur must be finite.`
- `The samples of a radial blur must be from 4 to 32.`

### graphics3d.newRadialBlur(options)

Returns a new `RadialBlur3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local boost = graphics3d.newRadialBlur({mode = 'zoom', strength = 0})
graphics3d.addPostEffect('boost', boost, {owner = self})
camera.post = {effects = {'boost'}}

-- In the update of the scene, the blur grows with the speed of the car.
boost.strength = math.min(car.speed * 0.004, 0.2)
```

## ColorVision3D

The color vision of 3D views, which shows a view as a person with a deficiency of color vision sees it, or corrects for the deficiency, as the [accessibility guide](../3d/accessibility.md#color-vision) explains. It changes the colors of the display after the tone mapping. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `vision` | string | `'normal'` | The deficiency: `'normal'`, which leaves the view as it is, `'protanopia'`, `'deuteranopia'` or `'tritanopia'`. |
| `correct` | boolean | `false` | Whether the view shifts the differences that such an eye cannot see into colors it can, in place of showing what it sees. |

### graphics3d.newColorVision(options)

Returns a new `ColorVision3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local vision = graphics3d.newColorVision({vision = 'deuteranopia', correct = true})
graphics3d.addPostEffect('vision', vision, {owner = self})
camera.post = {effects = {'vision'}}
```

## FlashReduction3D

The flash reduction of 3D views, which dims light that comes up too fast over a large part of the view, such as lightning or a strobe, as the [accessibility guide](../3d/accessibility.md#flashes) explains. Views show their light as it is while the system does not ask for reduced motion, unless `always` is on. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maxRise` | number | `0.3` | How much brighter a part of the view may become in a second, as a share of the white of the display. |
| `always` | boolean | `false` | Whether it works while the system does not ask for reduced motion too. |

A `maxRise` that is not a finite number above 0 raises `The most that a flash reduction lets a part of the view brighten in a second must be a finite number above 0.` A device that draws into no images of half floats answers `'unsupported'` from `effect:support()`, and its views show their flashes.

### graphics3d.newFlashReduction(options)

Returns a new `FlashReduction3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local calm = graphics3d.newFlashReduction({always = true})
graphics3d.addPostEffect('calm', calm, {owner = self})
camera.post = {effects = {'bloom', 'calm'}}
```

## EdgeLines3D

The lines of a drawing over the light of 3D views, along the silhouettes, the creases and the borders of the instances, as the [post-processing guide](../3d/post-processing.md#edge-lines) explains. They run on the light of the scene before the antialiasing. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `color` | color | black | The color of the lines, whose alpha is their strength. |
| `width` | number | `1` | The width of the lines in points of the screen, above 0 and at most 16. |
| `depth` | number | `0.02` | The step away from its plane that draws a line where a surface ends in front of another, as a share of its distance, and 0 for no such line. |
| `normal` | number | `0.6` | The turn between two normals that draws a line along a crease, in radians from 0 to π, and 0 for no such line. |
| `brightness` | number | `0` | The step of brightness that draws a line along a color, and 0 for no such line. |
| `instances` | boolean | `true` | Whether the border between two mesh instances draws a line. |
| `background` | color | transparent | The color that covers the surfaces and the sky behind the lines by its alpha, such as the white of a paper. |
| `maxDistance` | number | `0` | The distance in meters where the lines end, and 0 for lines at every distance. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The width of the edge lines must be above 0 and at most 16 points.`
- `The turn of the normals that draws an edge line must be an angle from 0 to half a turn, in radians.`
- `The steps of depth and brightness and the farthest distance of the edge lines must be finite numbers from 0.`
- `The "color" of the edge lines must be a color of finite numbers.`
- `The "background" of the edge lines must be a color of finite numbers.`

### graphics3d.newEdgeLines(options)

Returns edge lines, a new `EdgeLines3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'edgeLines'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local drawing = graphics3d.newEdgeLines({width = 1.5, background = '#FFF6F1E3'})
graphics3d.addPostEffect('drawing', drawing, {owner = self})
camera.post = {effects = {'drawing'}}
```

## EyeDome3D

The eye-dome lighting of 3D views, which darkens each pixel that lies behind the pixels around it, so a cloud of points shows its shape without normals and without lights, as the [guide of large point clouds](../3d/point-clouds.md#light-and-shape) explains. It runs on the light of the scene before the antialiasing and leaves the sky as it is. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `strength` | number | `1` | How dark a step of depth turns, from 0, which changes nothing, to 10. |
| `radius` | number | `1` | How far around a pixel the effect looks, and how wide its shade is, in points of the screen, above 0 and at most 16. |

A value it cannot draw with raises `The strength of the eye-dome lighting must be a number from 0 to 10.` or `The radius of the eye-dome lighting must be above 0 and at most 16 points.`, from its constructor, from its property and from the settings of a camera alike.

### graphics3d.newEyeDome(options)

Returns an eye-dome lighting, a new `EyeDome3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'eyeDome'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local relief = graphics3d.newEyeDome({strength = 2, radius = 1.5})
graphics3d.addPostEffect('relief', relief, {owner = self})
camera.post = {effects = {'relief'}}
```

## Pixelation3D

The pixelation of 3D views, which shows a view in square cells of one color with outlines one cell wide, as the [post-processing guide](../3d/post-processing.md#looks-of-old-screens-and-prints) explains. It runs at the stage `'display'`. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | number | `4` | The side of a cell in points of the screen, from 1 to 64. |
| `depthEdge` | number | `0.4` | How much a cell darkens where a surface ends in front of another, from 0 to 1. |
| `normalEdge` | number | `0.3` | How much a cell brightens along a crease, from 0 to 1. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The size of the cells of a pixelation must be from 1 to 64 points.`
- `The edges of depth and of the normals of a pixelation must be shares from 0 to 1.`

### graphics3d.newPixelation(options)

Returns a pixelation, a new `Pixelation3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'pixelation'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local pixels = graphics3d.newPixelation({size = 5})
graphics3d.addPostEffect('pixels', pixels, {owner = self})
camera.post = {effects = {'pixels'}}
```

## Posterize3D

The posterization of 3D views, which rounds the colors that a view writes to a few steps of each channel with a dither, as the [post-processing guide](../3d/post-processing.md#looks-of-old-screens-and-prints) explains. It runs at the stage `'output'`. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `levels` | integer | `6` | The steps of each channel, from 2 to 256. |
| `dither` | string | `'ordered'` | How the rounding spreads over the cells around it: `'none'`, `'ordered'`, the cells of a Bayer matrix, or `'noise'`. |
| `size` | number | `1` | The side of a cell of the dither in points of the screen, from 1 to 64. |
| `strength` | number | `1` | The share of the effect, from 0 to 1. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The levels of a posterization must be from 2 to 256.`
- `The size of the cells of the dither of a posterization must be from 1 to 64 points.`
- `The strength of a posterization must be a share from 0 to 1.`

### graphics3d.newPosterize(options)

Returns a posterization, a new `Posterize3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'posterize'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local poster = graphics3d.newPosterize({levels = 4, size = 2})
graphics3d.addPostEffect('poster', poster, {owner = self})
camera.post = {effects = {'poster'}}
```

## Halftone3D

The halftone of 3D views, which prints a view as dots that grow where it darkens, as the [post-processing guide](../3d/post-processing.md#looks-of-old-screens-and-prints) explains. It runs at the stage `'output'`. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'inks'` | `'inks'` prints the four inks of a press, each on a grid of its own angle, and `'dots'` prints one ink on paper. |
| `size` | number | `6` | The side of a cell in points of the screen, from 2 to 64. |
| `angle` | number | `0` | The turn of the grid in radians. |
| `ink` | color | near black | The ink of the mode `'dots'`. |
| `paper` | color | warm white | The paper of the mode `'dots'`. |
| `strength` | number | `1` | The share of the effect, from 0 to 1. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The size of the cells of a halftone must be from 2 to 64 points.`
- `The angle of the grid of a halftone must be a finite number of radians.`
- `The strength of a halftone must be a share from 0 to 1.`
- `The "ink" of a halftone must be a color of finite numbers.`
- `The "paper" of a halftone must be a color of finite numbers.`

### graphics3d.newHalftone(options)

Returns a halftone, a new `Halftone3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'halftone'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local print = graphics3d.newHalftone({mode = 'dots', size = 5, angle = math.pi / 4})
graphics3d.addPostEffect('print', print, {owner = self})
camera.post = {effects = {'print'}}
```

## Glitch3D

The glitch of 3D views, the faults of a broken signal, as the [post-processing guide](../3d/post-processing.md#moments-of-a-game) explains. It runs at the stage `'output'`. Its faults hold still while the person asks the system for less motion. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `strength` | number | `0.5` | How many bands and blocks break and how far the colors split, from 0, which skips the pass, to 1. |
| `rate` | number | `10` | How many times in a second the faults change, and 0 to hold them still. |
| `bandHeight` | number | `8` | The height of a band in points of the screen, 1 or more. |
| `slip` | number | `0.08` | The farthest that a band slips, as a share of the width of the view, from 0 to 1. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The strength and the slip of a glitch must be shares from 0 to 1.`
- `The rate of a glitch must be a finite number from 0, the changes of its faults in a second.`
- `The band height of a glitch must be a finite number of 1 point or more.`

### graphics3d.newGlitch(options)

Returns a glitch, a new `Glitch3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'glitch'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local signal = graphics3d.newGlitch({strength = 0})
graphics3d.addPostEffect('signal', signal, {owner = self})
camera.post = {effects = {'signal'}}
```

## ColorLook3D

The color look of 3D views, the colors of an old or a treated film and a color that covers the view, as the [post-processing guide](../3d/post-processing.md#looks-of-film) explains. It runs at the stage `'output'`. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `look` | string | `'none'` | `'none'`, `'sepia'`, `'bleachBypass'`, a film that kept its silver, with hard contrast and pale colors, `'colorize'`, the tones of `color`, or `'twoStrip'`, the orange reds and blue greens of the first films of color. |
| `strength` | number | `1` | The share of the look, from 0 to 1. |
| `color` | color | warm yellow | The color of the look `'colorize'`. |
| `fade` | color | transparent | The color that covers the view by its alpha, such as black to fade a scene out. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The strength of a color look must be a share from 0 to 1.`
- `The "color" of a color look must be a color of finite numbers.`
- `The "fade" of a color look must be a color of finite numbers.`

### graphics3d.newColorLook(options)

Returns a color look, a new `ColorLook3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'colorLook'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local film = graphics3d.newColorLook({look = 'sepia', strength = 0.8})
graphics3d.addPostEffect('film', film, {owner = self})
camera.post = {effects = {'film'}}
```

## Mirror3D

The mirror of 3D views, which shows one half of a view twice or the wedges of a kaleidoscope, as the [post-processing guide](../3d/post-processing.md#moments-of-a-game) explains. It runs at the stage `'display'`. The mirrors that surfaces of a scene show are [reflectors](#mirrors-refractors-and-portals). Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'left'` | The half that the view shows twice, `'left'`, `'right'`, `'top'` or `'bottom'`, or `'kaleidoscope'`. |
| `wedges` | integer | `12` | The wedges of the kaleidoscope, from 2 to 64. |
| `angle` | number | `0` | The turn of the wedges in radians. |
| `center` | [`Vec2`](math.md#vec2) | `(0.5, 0.5)` | The center of the line or of the wedges, as a share of the size of the view from its top-left corner. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The wedges of a kaleidoscope must be from 2 to 64.`
- `The angle of a kaleidoscope must be a finite number of radians.`
- `The center of a mirror must lie in the view, from 0 to 1 along x and y.`

### graphics3d.newMirror(options)

Returns a mirror, a new `Mirror3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'mirror'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local kaleidoscope = graphics3d.newMirror({mode = 'kaleidoscope', wedges = 8})
graphics3d.addPostEffect('kaleidoscope', kaleidoscope, {owner = self})
camera.post = {effects = {'kaleidoscope'}}
```

## Ascii3D

The characters of 3D views, which write a view as a screen of text, as the [post-processing guide](../3d/post-processing.md#looks-of-old-screens-and-prints) explains. They run at the stage `'output'`. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | number | `12` | The height of a cell in points of the screen, from 8 to 64. A cell is three quarters as wide. |
| `colored` | boolean | `true` | Whether each character takes the color of its cell, times the `ink`, or the `ink` alone. |
| `ink` | color | white | The ink of the characters. |
| `paper` | color | black | The color behind the characters. |
| `strength` | number | `1` | The share of the effect, from 0 to 1. |
| `glyphs` | [`Texture`](graphics.md#texture) or `nil` | `nil` | A strip of glyphs side by side, from the emptiest to the densest, whose red channel holds the ink, or `nil` for the characters of the engine. |
| `glyphCount` | integer | `10` | The count of the glyphs in the strip, from 2 to 256. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The size of the characters of a view must be from 8 to 64 points.`
- `The strength of the characters of a view must be a share from 0 to 1.`
- `The count of the glyphs in the texture of the characters of a view must be from 2 to 256.`
- `The "ink" of the characters of a view must be a color of finite numbers.`
- `The "paper" of the characters of a view must be a color of finite numbers.`

### graphics3d.newAscii(options)

Returns the characters of a view, a new `Ascii3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'ascii'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local terminal = graphics3d.newAscii({colored = false, ink = '#FF6CFF8A'})
graphics3d.addPostEffect('terminal', terminal, {owner = self})
camera.post = {effects = {'terminal'}}
```

## Crt3D

The tube of 3D views, which shows a view as the tube of an old screen does, as the [post-processing guide](../3d/post-processing.md#looks-of-old-screens-and-prints) explains. It runs at the stage `'output'`. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `scanlines` | number | `0.4` | How dark the gaps between the lines are, from 0 to 1. |
| `lineHeight` | number | `3` | The height of a line in points of the screen, from 1 to 64. |
| `phosphors` | number | `0.3` | How strong the red, green and blue stripes of the phosphors are, from 0 to 1. |
| `phosphorWidth` | number | `3` | The width of the three stripes together in points of the screen, from 1 to 64. |
| `curvature` | number | `0.06` | How far the glass bulges, from 0 for a flat one to 0.5. |
| `corners` | number | `0.5` | How dark the corners of the glass are, from 0 to 1. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The scanlines, the phosphors and the corners of a tube must be shares from 0 to 1.`
- `The line height and the phosphor width of a tube must be from 1 to 64 points.`
- `The curvature of a tube must be from 0 to 0.5.`

### graphics3d.newCrt(options)

Returns a tube, a new `Crt3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'crt'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local tube = graphics3d.newCrt({lineHeight = 4, curvature = 0.1})
graphics3d.addPostEffect('tube', tube, {owner = self})
camera.post = {effects = {'tube'}}
```

## Blur3D

The blur of 3D views, which blurs the whole image, as the [post-processing guide](../3d/post-processing.md#blur) explains. It runs at the stage `'display'`. Its properties read and write:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'gaussian'` | `'gaussian'`, the soft blur of a lens, `'box'`, an even blur, or `'bilateral'`, which smooths the surfaces and keeps the edges between unlike colors. |
| `radius` | number | `6` | How far the blur reaches in points of the screen, from 0, which skips the pass, to 64. |
| `tolerance` | number | `0.15` | The difference between two colors that the mode `'bilateral'` takes as an edge, above 0. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The radius of a blur must be from 0 to 64 points.`
- `The tolerance of a bilateral blur must be a finite number above 0.`

### graphics3d.newBlur(options)

Returns a blur, a new `Blur3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'blur'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local behindMenu = graphics3d.newBlur({radius = 0})
graphics3d.addPostEffect('behindMenu', behindMenu, {owner = self})
camera.post = {effects = {'behindMenu'}}
```

## Afterimage3D

The afterimage of 3D views, the trail that bright things leave as they move, as the [post-processing guide](../3d/post-processing.md#moments-of-a-game) explains. It runs at the stage `'display'`. Views show no trail while the person asks the system for less motion. Its property reads and writes:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `persistence` | number | `0.4` | The seconds that a trail takes to fade to a tenth of its light, above 0 and at most 10. |

A value it cannot draw with raises an error, from its constructor, from its property and from the settings of a camera alike:

- `The persistence of an afterimage must be above 0 and at most 10 seconds.`

### graphics3d.newAfterimage(options)

Returns an afterimage, a new `Afterimage3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".` The renderer offers one with the default options under the name `'afterimage'`, which a camera names without a constructor.

```lua
local graphics3d = require('haylen.graphics3d')

local dream = graphics3d.newAfterimage({persistence = 0.8})
graphics3d.addPostEffect('dream', dream, {owner = self})
camera.post = {effects = {'dream'}}
```

## AntialiasingMaterial3D

An antialiasing material, a shader of the app that smooths the edges of a view, such as a filter of one frame or a method that gathers samples over frames, as the [rendering guide](../3d/rendering.md#an-antialiasing-of-an-app) explains. Its property `shader`, which only reads, is its `Shader`. It has the method `material:support()` of every antialiasing. Its uniforms and textures take their values through `set` and `get`, and they also read and write as fields of the material by their names in the source, as those of a [`PostMaterial3D`](#postmaterial3d) do.

### graphics3d.newAntialiasingMaterial(shader, options)

Returns a new `AntialiasingMaterial3D` that runs the shader, a `.shader` package compiled from a source that includes `haylen/3d/antialiasing3d.glsl` and declares one program. The options hold these fields and the values of the uniforms and textures of the shader by their names in the source:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `jitter` | list of `Vec2` | `{}` | The offsets of the samples of the view in pixels, right and down, each from -0.5 to 0.5, which the frames take in turns. Up to 64 offsets, and none keeps the samples at the center of each pixel. |
| `passes` | list of tables | one pass | The passes of the material in order, as [`graphics3d.newPostMaterial`](#graphics3dnewpostmaterialshader-options) takes them. |

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local gather = graphics3d.newAntialiasingMaterial(assets.shader('shaders/gather.shader'), {
    jitter = {m.vec2(-0.375, -0.125), m.vec2(0.125, -0.375), m.vec2(0.375, 0.125), m.vec2(-0.125, 0.375)},
    feedback = 0.9,
})
graphics3d.addAntialiasing('gather', gather, {owner = self})
camera.antialiasing = 'gather'
```

An offset out of its range raises `Each offset of the jitter of an antialiasing material is a share of a pixel and must be from -0.5 to 0.5 along each axis.`, and more offsets than fit raise `The jitter of an antialiasing material holds <count> offsets, and the most that it takes is 64.` The shader and the passes raise the sentences of `graphics3d.newPostMaterial` with `an antialiasing material` in place of `a post material`, the library `haylen/3d/antialiasing3d.glsl` in place of `haylen/3d/post3d.glsl`, the uniform blocks of the material from binding 3 and its textures from binding 6.

The method `material:support()` answers `'unsupported'` with the reason for a shader that reads the normals of the view, which a view gives its post materials alone, for a `jitter` whose shader reads no history to gather its samples in, and for a shader that reads the motion, or the depth that comes with it, on a device that draws no image of the format of motion.

### antialiasingMaterial:set(name, value)

Sets a uniform or a texture of the shader by its name in the source, as [`postMaterial:set`](#postmaterialsetname-value) does. A change of a value starts the gathering of a still view over.

### antialiasingMaterial:get(name)

Returns the value of a uniform of the shader, zero until it is set, or the texture set, or `nil`, as [`material:get`](#materialgetname) does.

## PostMaterial3D

A post material, a shader of the app that a view runs on its image at a stage of its post chain, such as scanlines or the palette of an old screen, as the [post-processing guide](../3d/post-processing.md#post-materials) explains. It has these properties, which only read:

| Property | Type | Meaning |
| --- | --- | --- |
| `shader` | `Shader` | The shader of the material. |
| `stage` | string | The stage that the material runs at: `'scene'`, `'lens'`, `'display'` or `'output'`. |

It has the method `material:support()` of every effect of the lens. Its uniforms and textures take their values through `set` and `get`, and they also read and write as fields of the material by their names in the source, so `glow.strength = 2` sets the uniform `strength` and a [tween](tween.md) animates it.

```lua
local tween = require('haylen.tween')

glow.strength = 1
tween.to(glow, 0.5, {strength = 3}, {owner = self})
```

### graphics3d.newPostMaterial(shader, options)

Returns a new `PostMaterial3D` that runs the shader, a `.shader` package compiled from a source that includes `haylen/3d/post3d.glsl` and declares one program. The options hold its `stage`, `'display'` by default, its `passes`, and the values of its uniforms and textures by their names in the source, which take what `material:set` takes.

The option `passes` lists the passes of the material in order, one pass of the program itself when it is missing. Each pass is a table of two fields, and the last pass draws the image of the view, so its `scale` is 1:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `features` | list of strings | `{}` | The features of the variant of the program that the pass draws, as the source declares them with `@feature` and `@variants`. |
| `scale` | integer | `1` | The number from 1 to 16 that divides the size of the view into the size of the image of the pass, rounded up, such as `4` for a quarter. |

Each pass reads the image of the pass before it with `haylen_post_read`, the first pass the image of the view, and every pass reads the image of the view with `haylen_post_read_light`. A material whose program declares the depth, the normals or the motion of `haylen/3d/post3d.glsl` makes the view draw them in its G-buffer, as the [post-processing guide](../3d/post-processing.md#post-materials) shows.

```lua
local glow = graphics3d.newPostMaterial(assets.shader('shaders/glow.shader'), {
    stage = 'lens',
    passes = {{features = {'bright'}, scale = 4}, {features = {'blur'}, scale = 4}, {}},
    threshold = 1,
    strength = 0.6,
})
```

A shader that holds no single program raises `The shader "<name>" holds no single program, which a post material runs. Compile it from a source that includes "haylen/3d/post3d.glsl" and declares one "@program".`, a multisampled texture raises `The shader "<name>" declares the multisampled texture "<texture>", which a post material cannot bind. Declare it as a "texture2D" to sample a texture of the material.`, a storage buffer raises `The shader "<name>" reads the storage buffer "<buffer>", which a post material cannot bind.`, a texture of the material below binding 5 raises `The shader "<name>" declares its texture "<texture>" at binding <binding>, which the library "haylen/3d/post3d.glsl" keeps for the images of the view. Declare the textures of the material from binding 5.`, a uniform block of the material below binding 2 raises `The shader "<name>" declares its uniform block "<block>" at binding <binding>, which the library "haylen/3d/post3d.glsl" keeps for the numbers of the view. Declare the uniform blocks of the material from binding 2.`, and a name that the shader lacks raises `The shader "<shader>" has no uniform named "<name>".` A pass whose variant the shader lacks raises `The shader "<name>" holds no variant of its program "<program>" with the features "<feature>", which pass <number> of a post material draws. Declare the features with "@feature" and the variant with "@variants" in its source.`, a pass without the variant `stereo` raises `The shader "<name>" holds no variant of its program "<program>" with the feature "stereo", which pass <number> of a post material draws for a view of two eyes. Keep the group "[stereo]" in the "@variants" of its program.` once a view of the two eyes of an XR session draws it, a scale out of range raises `The scale of a pass of a post material divides the size of the view and must be a whole number from 1 to 16.`, a last pass of another scale raises `The last pass of a post material draws the image of the view, so its scale must be 1.`, and an unknown field of a pass raises `Unknown option "<key>".`

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local scanlines = graphics3d.newPostMaterial(assets.shader('shaders/scanlines.shader'), {stage = 'display', strength = 0.2})
graphics3d.addPostEffect('scanlines', scanlines, {owner = self})
camera.post = {effects = {'scanlines'}, scanlines = {strength = 0.3}}
```

### postMaterial:set(name, value)

Sets a uniform or a texture of the shader by its name in the source, for every camera that gives the material no values of its own, as [`material:set`](#materialsetname-value) does for a material of 3D, with the same sentences for what it refuses. A texture that the material leaves unset reads as white.

```lua
scanlines:set('strength', 0.4)
```

### postMaterial:get(name)

Returns the value of a uniform of the shader, zero until it is set, or the texture set, or `nil`, as [`material:get`](#materialgetname) does.

```lua
print(scanlines:get('strength')) -- 0.4
```

## AmbientOcclusion3D

An ambient occlusion with options of its own, which darkens the ambient and hemisphere light where the surfaces around a point hide the sky above it, as the [post-processing guide](../3d/post-processing.md#ambient-occlusion) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `radius` | number | `0.5` | The distance in meters within which surfaces hide one another, above 0. |
| `intensity` | number | `1` | The strength of the darkening, 0 or more. |
| `bias` | number | `0.05` | The share of the radius by which a surface must stand above the plane of a point to hide its sky from the points of the hemisphere, from 0 up to 1, which keeps flat surfaces from darkening themselves. |
| `method` | string or `nil` | `nil` | `'horizons'` or `'hemisphere'`, or `nil` for the horizons on the modern tier and the hemisphere on the portable tier. An unknown method raises an error that names it. |
| `history` | number | `0.9` | The share of the history of the horizons that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The radius of ambient occlusion must be a number of meters above 0.`
- `The intensity of ambient occlusion must be a number of 0 or more.`
- `The bias of ambient occlusion must be a share of its radius from 0 up to 1.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newAmbientOcclusion(options)

Returns a new `AmbientOcclusion3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local occlusion = graphics3d.newAmbientOcclusion({radius = 0.8, method = 'horizons'})
occlusion.intensity = 1.2
graphics3d.addEffect('closeOcclusion', occlusion)
```

## ContactShadows3D

Contact shadows with options of their own, the short shadows where surfaces meet, which hold back the light of the first three lights of a view that ask for `contactShadows`, as the [post-processing guide](../3d/post-processing.md#contact-shadows) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `length` | number | `0.25` | The length of the rays toward the lights in meters, above 0. |
| `thickness` | number | `0.1` | The thickness in meters that a surface takes behind what the view sees, above 0. |
| `history` | number | `0.8` | The share of the history of the rays that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The length of contact shadows must be a number of meters above 0.`
- `The thickness of contact shadows must be a number of meters above 0.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newContactShadows(options)

Returns new `ContactShadows3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local long = graphics3d.newContactShadows({length = 0.6, thickness = 0.2})
graphics3d.addEffect('longContact', long)
camera.effects = {'longContact'}
```

## ScreenReflections3D

Reflections of the screen with options of their own, which show what the view sees in the surfaces that mirror it, as the [post-processing guide](../3d/post-processing.md#reflections-of-the-screen) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `distance` | number | `10` | The farthest a ray travels in meters, above 0. |
| `thickness` | number | `0.3` | The thickness in meters that a surface takes behind what the view sees, above 0. |
| `maxRoughness` | number | `0.6` | The roughness from which surfaces reflect only the sky, from 0 to 1. |
| `history` | number | `0.9` | The share of the history of the rays that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The distance of the reflections of the screen must be a number of meters above 0.`
- `The thickness of the reflections of the screen must be a number of meters above 0.`
- `The most rough surface that the reflections of the screen reach must have a roughness from 0 to 1.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newScreenReflections(options)

Returns new `ScreenReflections3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local mirror = graphics3d.newScreenReflections({distance = 30, maxRoughness = 0.4})
graphics3d.addEffect('farReflections', mirror)
camera.effects = {'ambientOcclusion', 'farReflections'}
```

## ScreenGlobalIllumination3D

A global illumination of the screen with options of its own, the light that the surfaces a view sees bounce onto one another, which runs on the modern tier and falls back to the light of the sky on the portable tier, as the [post-processing guide](../3d/post-processing.md#global-illumination-of-the-screen) explains. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `distance` | number | `2` | The farthest a ray travels in meters, above 0. |
| `thickness` | number | `0.3` | The thickness in meters that a surface takes behind what the view sees, above 0. |
| `history` | number | `0.95` | The share of the history of the rays that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The distance of the global illumination of the screen must be a number of meters above 0.`
- `The thickness of the global illumination of the screen must be a number of meters above 0.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newScreenGlobalIllumination(options)

Returns a new `ScreenGlobalIllumination3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local bounce = graphics3d.newScreenGlobalIllumination({distance = 4})
graphics3d.addEffect('wideBounce', bounce)
camera.effects = {'ambientOcclusion', 'wideBounce'}
```

## VoxelGlobalIllumination3D

A global illumination of the voxels with options of its own, the indirect light and the reflections of the surfaces around the camera, also of those that the view does not see, as the [post-processing guide](../3d/post-processing.md#global-illumination-of-the-voxels) explains. It runs on the modern tier and is `'unsupported'` on the portable tier. The [quality](#graphics3dquality) sets the size and the price of its volume in `voxels`. Its properties read and write, and each takes the check of the options:

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `voxelSize` | number | `0.25` | The size of the smallest voxels in meters, from 0.05 to 4. |
| `centerDistance` | number | `0` | The distance in meters in front of the camera where the volume has its middle, 0 or more. |
| `distance` | number | `50` | The farthest a ray travels in meters, above 0. |
| `roughnessFade` | number | `0.2` | The roughness from 0 to 1 below which the reflections of the voxels fade, where 0 keeps them on every surface. |
| `history` | number | `0.95` | The share of the history of the rays that each frame keeps, from 0 to 0.98. |

A value that a check refuses raises its sentence:

- `The size of the voxels of the global illumination must be a number of meters from 0.05 to 4.`
- `The distance from the camera to the middle of the voxels must be a number of meters from 0.`
- `The distance of the global illumination of the voxels must be a number of meters above 0.`
- `The roughness below which the reflections of the voxels fade must be a number from 0 to 1.`
- `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.`

### graphics3d.newVoxelGlobalIllumination(options)

Returns a new `VoxelGlobalIllumination3D`, whose options are its properties. An unknown option raises `Unknown option "<key>".`

```lua
local graphics3d = require('haylen.graphics3d')

local voxels = graphics3d.newVoxelGlobalIllumination({voxelSize = 0.125, roughnessFade = 0})
graphics3d.addEffect('fineVoxels', voxels)
camera.effects = {'fineVoxels'}
```

## EffectMaterial3D

An effect material, a shader of the app that measures the light of the screen on the surfaces of a view before they light themselves, such as an ambient occlusion, reflections or indirect light, as the [post-processing guide](../3d/post-processing.md#effects-of-an-app) explains. Its property `shader`, which only reads, is its `Shader`. It has the method `material:support()` of every effect. Its uniforms and textures take their values through `set` and `get`, and they also read and write as fields of the material by their names in the source, as those of a [`PostMaterial3D`](#postmaterial3d) do.

### graphics3d.newEffectMaterial(shader, options)

Returns a new `EffectMaterial3D` that runs the shader, a `.shader` package compiled from a source that includes `haylen/3d/effect3d.glsl` and declares one program. The options hold these fields and the values of the uniforms and textures of the shader by their names in the source:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `denoise` | table | none | The options of a denoiser that gathers what the shader measures over the frames, where `{}` takes their defaults. Without it the material writes what its last pass draws. |
| `output` | string | `'occlusion'` | The image that the material writes: `'occlusion'`, `'reflections'` or `'indirect'`. |
| `passes` | list of tables | one pass | The passes of the material in order, as [`graphics3d.newPostMaterial`](#graphics3dnewpostmaterialshader-options) takes them. With `denoise` the last pass takes a `scale` too. |

The options of `denoise` are:

| Field | Type | Default | Meaning |
| --- | --- | --- | --- |
| `followsRoughness` | boolean | `false` | Whether the blur narrows with the roughness of each surface, which keeps the reflection of a mirror sharp. |
| `history` | number | `0.9` | The share of the history that each frame keeps, from 0, which gathers no frames, to 0.98. |
| `spatialPasses` | integer | `2` | The passes of the blur across each surface, from 0 to 4, each twice as wide as the one before it. |

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local corners = graphics3d.newEffectMaterial(assets.shader('shaders/corners.shader'), {
    passes = {{scale = 2}},
    denoise = {history = 0.95},
    radius = 0.5,
})
graphics3d.addEffect('corners', corners, {owner = self})
camera.effects = {'corners'}
corners.radius = 0.8
```

A value of `denoise` out of its range raises `The history of a denoiser must be a share from 0 to 0.98 of the light that each frame keeps.` or `The spatial passes of a denoiser must be a whole number from 0 to 4.`, and an unknown field raises `Unknown option "<key>".` The shader and the passes raise the sentences of `graphics3d.newPostMaterial` with `an effect material` in place of `a post material`, the library `haylen/3d/effect3d.glsl` in place of `haylen/3d/post3d.glsl`, the uniform blocks of the material from binding 3 and its textures from binding 6.

The method `material:support()` answers `'unsupported'` with the reason on a device that draws into or filters no images of half floats, unless the material writes an occlusion without `denoise` and its shader reads neither the motion nor the light of the frame before.

### effectMaterial:set(name, value)

Sets a uniform or a texture of the shader by its name in the source, as [`postMaterial:set`](#postmaterialsetname-value) does. A change of a value starts the gathering of a still view over.

### effectMaterial:get(name)

Returns the value of a uniform of the shader, zero until it is set, or the texture set, or `nil`, as [`material:get`](#materialgetname) does.

## Errors

| Message | Cause |
| --- | --- |
| `The model atlas is destroyed, so it draws no models.` | Raised by [ModelAtlas3D](#modelatlas3d), as its section explains. |
| `The model was removed from its atlas.` | Raised by [AtlasModel3D](#atlasmodel3d), as its section explains. |
| `The "unitsPerMeter" of a model atlas must be a finite number above 0.` | Raised by `graphics3d.newModelAtlas`, as its section explains. The `resolution` and the `exposure` raise the same sentence with their names. |
| `The "pitch" of a model atlas must lie from 0, at the side of the models, to a quarter turn over them, in radians.` | Raised by `graphics3d.newModelAtlas`, as its section explains. |
| `The "yaw" of a model atlas must be a finite number of radians.` | Raised by `graphics3d.newModelAtlas`, as its section explains. |
| `The "pageSize" of a model atlas must be a number of pixels above 0.` | Raised by `graphics3d.newModelAtlas`, as its section explains. |
| `The "width", the "height" and the "scale" of a model of an atlas must be finite numbers above 0.` | Raised by `atlas:addModel`, as its section explains. |
| `A model atlas draws no gaussian splats, which blend over the whole view. Draw the model "<file>" with a camera of its own into a render target.` | Raised by `atlas:addModel` for a model with a cloud of splats. |
| `The model "<file>" has no mesh to show in a model atlas.` | Raised by `atlas:addModel` for a model without triangles. |
| `The picture of the model "<file>" takes <width> by <height> pixels, and this device draws at most <largest> on each side. Give the model a smaller "scale", "width" and "height", or the atlas a smaller "unitsPerMeter" or "resolution".` | Raised by `atlas:addModel`, and by a frame whose window grew past what the device draws. |
| `A pointer handle needs a "pointer3d" component.` | Raised by `graphics3d.pointer`, as its section explains. |
| `The direction of a "pointer3d" component must be a finite vector with a length.` | Raised by the [pointer component](#pointer-component-properties), as its section explains. |
| `The "snap" of a "pointer3d" component must be a finite number of meters of 0 or more.` | Raised by the [pointer component](#pointer-component-properties), as its section explains. |
| `The visibility of a node needs a component of the type "visibility3d".` | Raised by `graphics3d.visibility`, as its section explains. |
| `The visibility of a node has no event "<event>". Listen to "enter" or "exit".` | Raised by `visibility:on`, as its section explains. |
| `The box of a "visibility3d" component takes a finite "center" and a finite "size" of at least 0.` | Raised by the [visibility component](#visibility-component-properties), as its section explains. |
| `A behavior handle needs a "behavior3d" component.` | Raised by `graphics3d.behavior`, as its section explains. |
| `The model "<file>" has no behavior graph "<name>". Pick one of the names of its "behaviors".` | Raised by `behavior.graph`, as its section explains. |
| `The node "<node>" holds a behavior and is no root of a copy of a model with behavior graphs. Place the model with "model:instantiate", which adds the component to each copy of such a model.` | Raised by [Behavior3D](#behavior3d), as its section explains. |
| `The behavior graph "<name>" of "<file>" does not run. <Reason>` | The `problem` of a [Behavior3D](#behavior3d) whose graph breaks a rule of the extension, which the log also reports. |
| `The behavior graph "<name>" of "<file>" stopped. <Reason>` | The `problem` of a [Behavior3D](#behavior3d) whose graph ran without an end, which the log also reports. |
| `The behavior graph has no event "<id>". Pick the "id" of one of the "events" of the behavior.` | Raised by `behavior:emit` and `behavior:on`, as its section explains. |
| `The event "<id>" has no value "<value>". Name its values by the "id" of its "sockets".` | Raised by `behavior:emit`, as its section explains. |
| `The behavior graph cannot take the event "<id>", since <count> events wait for its next update already. A graph takes no update while its behavior is paused or its node is off, so send it events only while it runs.` | Raised by `behavior:emit`, as its section explains. |
| `<Value> needs <what its type takes>.` | Raised by the setters of [Behavior3D](#behavior3d) and [BehaviorCall3D](#behaviorcall3d), as its section explains. |
| `The property "<pointer>" of the model "<file>" only reads.` | Raised by `behavior:setProperty`, as its section explains. |
| `The behavior operation "<name>" needs a function in "run", which runs its nodes.` | Raised by `graphics3d.addBehaviorOperation`, as its section explains. |
| `The behavior operation "<name>" gives its sockets in the function "sockets" or in the lists "inputs", "outputs", "entries" and "flows". Use one of the two.` | Raised by `graphics3d.addBehaviorOperation`, as its section explains. |
| `The item <place> of "<list>" of the behavior operation "<name>" needs an "id", the name of the value in the file.` | Raised by `graphics3d.addBehaviorOperation`, as its section explains. |
| `The behavior operation "<name>" needs the name of the glTF extension that defines it.` | Raised by `graphics3d.addBehaviorOperation`, as its section explains. |
| `The behavior operation "<name>" needs a name with its domain and a slash, such as "spawner/spawn".` | Raised by `graphics3d.addBehaviorOperation`, as its section explains. |
| `The behavior operation "<name>" of the extension "<extension>" is already added. Disconnect it before adding it again.` | Raised by `graphics3d.addBehaviorOperation`, as its section explains. |
| `The behavior operation has no input "<id>". Name it in the "inputs" of the operation.` | Raised by `call:input`, as its section explains. |
| `The behavior operation has no output "<id>". Name it in the "outputs" of the operation.` | Raised by `call:setOutput`, as its section explains. |
| `The behavior operation has no output flow "<flow>". Name it in the "flows" of the operation.` | Raised by `call:follow` and `call:delay`, as its section explains. |
| `A behavior operation resumes with a step of 1 or more, since the step 0 is the run that a flow began.` | Raised by `call:resume`, as its section explains. |
| `The behavior operation keeps <count> numbers for each node, so it has no number <index>. Give the count in the "state" of the operation, whose first number is 1.` | Raised by `call:state` and `call:setState`, as its section explains. |
| `A behavior operation without "entries" and without a "trigger" only writes its outputs from its inputs. Name an entry for a node that activates flows or changes the model.` | Raised by [BehaviorCall3D](#behaviorcall3d), as its section explains. |
| `The property "<pointer>" of the model only tells what the model does, so nothing sets it.` | Raised by `call:setProperty`, as its section explains. |
| `The model has no property "<pointer>".` | Raised by `call:property` and `call:setProperty`, as its section explains. |
| `A cloud of splats holds no splats. Give it at least one position.` | Raised by [Splats3D](#splats3d), as its section explains. |
| `A cloud of splats needs a rotation, a scale and an opacity for each of its positions.` | Raised by [Splats3D](#splats3d), as its section explains. |
| `The splats of "<file>" are damaged or in a version of SPZ that Haylen does not read. Export them again from the tool that made them.` | Raised by a load of a `splats3d` asset or of a model with compressed splats, as [Splats3D](#splats3d) explains. |
| `The splats of "<file>" are <count>, past the 16777216 of one cloud. Split them into smaller files.` | Raised by a load of a `splats3d` asset or of a model with compressed splats, as [Splats3D](#splats3d) explains. |
| `This device samples no images of floats or of half floats, which hold the splats of a cloud, so it draws no gaussian splats.` | Raised by [Splats3D](#splats3d), as its section explains. |
| `A mesh instance with a batch draws no cloud of splats. Draw the cloud with an instance of its own.` | Raised by [MeshInstance3D](#meshinstance3d), as its section explains. |
| `A mesh instance that draws a cloud of splats takes no materials, since the cloud colors its splats itself. Give the instance a mesh first.` | Raised by [MeshInstance3D](#meshinstance3d), as its section explains. |
| `A mesh component with copies draws no cloud of splats. Draw each cloud with a component of its own.` | Raised by `graphics3d.setSplats`, as its section explains. |
| `A mesh of a pool holds the attributes of the pool and no other, so "<name>" must be there.`, or `left out` in place of `there` | Raised by [`graphics3d.newMesh`](#graphics3dnewmeshoptions) for a mesh whose attributes differ from those of its pool. |
| `A mesh with a skin or morph targets takes no mesh pool. Make it without the option "pool".` | Raised by [`graphics3d.newMesh`](#graphics3dnewmeshoptions) for a mesh that bends. |
| `A mesh pool takes no "<name>", since a skinned mesh keeps buffers of its own. Make such a mesh without a pool.` | Raised by [`graphics3d.newMeshPool`](#graphics3dnewmeshpooloptions) for `joints` or `weights`. |
| `The attributes of a mesh pool name "<name>" more than once.` | Raised by [`graphics3d.newMeshPool`](#graphics3dnewmeshpooloptions). |
| `The attributes of a mesh pool must hold "position", which every mesh has.` | Raised by [`graphics3d.newMeshPool`](#graphics3dnewmeshpooloptions). |
| `A mesh pool holds at most 4294967295 vertices and as many indices. Spread its meshes over several pools.` | Raised by [`graphics3d.newMesh`](#graphics3dnewmeshoptions) for a mesh that its pool cannot hold. |
| `The rays of the controllers need a length in meters above 0.` | Raised by [XrControllers3D](#xrcontrollers3d), as its section explains. |
| `The "<option>" of the hands of XR must be a color of finite numbers.` | Raised by [XrHands3D](#xrhands3d) for each of its colors. |
| `The "<option>" of the controllers of XR must be a color of finite numbers.` | Raised by [XrControllers3D](#xrcontrollers3d) for each of its colors. |
| `A camera with logarithmic depth needs a near plane above 0 meters and a finite far plane past it, where its view ends.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `At most 8 clip planes cut a surface, not <count>.` | Raised by the `clipPlanes` of a [Camera3D](#camera3d) and of a [Material3D](#material3d), as their sections explain. |
| `A clip plane needs a normal with a length of 1 and a finite distance.` | Raised by the `clipPlanes` of a [Camera3D](#camera3d) and of a [Material3D](#material3d). |
| `A cap closes a cut with a solid face, so its material needs the alpha mode "opaque", tone mapping and its depth, and no transmission and no overlay. Give the cap such a material with "clipCap", or set "clipCap" to false.` | Raised by the `clipCap` of a [Material3D](#material3d), the `cap` of a [ClipGroup3D](#clipgroup3d) and of a `clipGroup3d` component and `graphics3d.setClipCap`, and by a view that draws a cap whose material changed so since. |
| `A cap is one flat face that the renderer finds with the stencil, so its material takes no stencil, no shells and no displacement map. Give the cap another material with "clipCap", or set "clipCap" to false.` | Raised by the `clipCap` of a [Material3D](#material3d), the `cap` of a [ClipGroup3D](#clipgroup3d) and of a `clipGroup3d` component and `graphics3d.setClipCap`, and by a view that draws a cap whose material changed so since. |
| `The material of a cap closes its own cuts with another material. Set "clipCap" of the material of the cap to true or false.` | Raised by the `clipCap` of a [Material3D](#material3d), the `cap` of a [ClipGroup3D](#clipgroup3d) and of a `clipGroup3d` component and `graphics3d.setClipCap`, and by a view that draws a cap whose material changed so since. |
| `The cap of a clip group needs a component of the type "clipGroup3d".` | Raised by `graphics3d.setClipCap`, as its section explains. |
| `At most 8 clip planes cut a surface, and its camera gives <count>, its clip groups <count> and its material <count>. Take planes away from one of them.` | Raised when a view draws a surface, or a ray meets one, whose camera, clip groups and material hold more than 8 planes together. |
| `The render world holds no such clip group.` | Raised by a [ClipGroup3D](#clipgroup3d) that was removed, and by whatever names it in `clipGroup` or `parent`. |
| `This clip group belongs to another render world.` | Raised by the `clipGroup` of an instance or a part, by the `parent` of a [ClipGroup3D](#clipgroup3d) and by [world:removeClipGroup](#worldremoveclipgroupgroup). |
| `A clip group cannot lie inside itself.` | Raised by the `parent` of a [ClipGroup3D](#clipgroup3d). |
| `A component of a node gives this part its clip group. Read the group with "world:findClipGroup(node)".` | Raised when the `clipGroup` of a sprite, a text, lines, points, a point cloud, a panel or a particle effect that a component shows is read. |
| `A plane of a clip group takes four finite numbers, the x, y and z of a normal that is not zero and the distance of the plane along it.` | Raised by the `planes` of a [`clipGroup3d` component](#the-clip-group-component). |
| `A camera with logarithmic depth cannot take an oblique plane, since logarithmic depth replaces the depth that the oblique plane clips with.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `A camera that clears to an image needs a background image. Set the image of its background, or clear to a color.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The "clearColor" of a camera must be a color of finite numbers.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The background image of a camera must be a flat texture, not one of the kind "<kind>".` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The intensity of the background of a camera must be a finite number of at least 0.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The transforms of the background of a camera must be 2D affine transforms of finite numbers, whose last row is 0, 0, 1.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The rotation of the background of a camera must be a finite number of radians.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `A panorama in the background of a camera takes no depth, which only a flat image of the view takes. Take the depth away, or make the background flat.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The depth of the background of a camera must be a flat texture, not one of the kind "<kind>".` | Raised by [Camera3D](#camera3d), as its section explains. |
| `A camera with logarithmic depth takes no depth of its background. Turn its logarithmic depth off, or take the depth of its background away.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `A camera with an oblique plane takes no depth of its background, since the oblique plane bends the depth that the distances of the background turn into. Take the oblique plane or the depth of its background away.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `No antialiasing of 3D views has the name "<name>". Add the antialiasing with "addAntialiasing" before a camera names it.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The position of a camera must hold finite numbers.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The rotation of a camera must be a finite quaternion longer than 0.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The jitter of a camera must hold finite numbers of pixels.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The samples of a camera must be 1, 2, 4 or 8.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The seconds in which the levels of detail of a camera change must be a finite number of 0 or more.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The resolution scale of a camera must be a number from 0.25 to 4.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `A 3D view of <width> by <height> pixels at the resolution scale <scale> draws <width> by <height> pixels, more than this device holds in an image, <size> pixels on a side. Lower the resolution scale of the camera.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `A camera draws its light into "rgba16Float", "rg11B10Float" or "rgba8Srgb", not into "<format>".` | Raised by [Camera3D](#camera3d), as its section explains. |
| `This device draws no 3D views into "<format>". Leave the color format of the camera unset for the format the device draws, "<format>".` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The corners of the screen of a camera must be finite points of a rectangle, the lower right and the upper left apart from the lower left at a right angle.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `No effect of 3D views has the name "<name>". Add the effect with "addEffect" before a camera names it.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `A camera with effects cannot take an oblique plane, since the oblique plane bends the depth that the effects read the distance of each surface from.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `The lenses of a stereo camera take a "displayWidth", a "separation" and a "displayDistance" of finite meters above 0, with the display wider than the separation, and a finite "height".` | Raised by the `stereo` of a [Camera3D](#camera3d) with lenses that no viewer has. |
| `The field of view of the lenses of a stereo camera must lie between 0 and half a turn, in radians.` | Raised by the `stereo` of a [Camera3D](#camera3d) with such lenses. |
| `The lenses of a stereo camera take a "distortion" of two finite numbers of 0 or more and an "aberration" of two finite numbers above -1.` | Raised by the `stereo` of a [Camera3D](#camera3d) with such lenses. |
| `The centers of the lenses of a stereo camera lie outside its view. Give the "lenses" a "height" within half the height of the display.` | Raised by a view of a camera whose lenses lie above or below the display that the view covers. |
| `The eye separation and the convergence of a stereo camera must be finite numbers of meters above 0.` | Raised by [Camera3D](#camera3d), as its section explains. |
| `No effect of the lens of 3D views has the name "<name>". Add the effect with "addPostEffect" before a camera names it.` | Raised by [The post chain](#the-post-chain), as its section explains. |
| `Unknown option "<key>".` | Raised by [The post chain](#the-post-chain), as its section explains. |
| `The settings of the effect "<name>" in "post" are refused.` | Raised by [The post chain](#the-post-chain), as its section explains. |
| `The effect "<name>" has the name of a key of "post". Add the effect with "addPostEffect" under another name.` | Raised by [The post chain](#the-post-chain), as its section explains. |
| `The settings "<name>" of "post" are for an effect that "effects" does not name. Name the effect in "effects" to give it settings.` | Raised by [The post chain](#the-post-chain), as its section explains. |
| `No effect of the lens of 3D views has the name "<name>". Add the effect with "addPostEffect" before a camera gives it settings.` | Raised by [The post chain](#the-post-chain), as its section explains. |
| `The effect of the lens "<name>" takes no settings from Lua, since its plugin gives them no Lua table.` | Raised by [The post chain](#the-post-chain), as its section explains. |
| `The mask of the effect "<name>" in "post" must be a table with "layers", "stencil" and "invert".` | Raised by [Masks of the post chain](#masks-of-the-post-chain), as its section explains. |
| `A camera cannot look at its own position, so the point it looks at must lie apart from it.` | Raised by `camera:lookAt`, as its section explains. |
| `The camera has no stereo. Give it the eye separation and the convergence of its "stereo" first.` | Raised by `camera:eyePosition`, as its section explains. |
| `A stereo camera needs a perspective, a frustum or a screen projection, since an orthographic view shows no depth to the eyes.` | Raised by `camera:eyePosition`, as its section explains. |
| `A surface needs the three corners "lowerLeft", "lowerRight" and "upperLeft".` | Raised by [Mirrors, refractors and portals](#mirrors-refractors-and-portals), as its section explains. |
| `A camera that looks into a mirror, a refractor or a portal must have a perspective, since the view through the surface starts from its eye.` | Raised by [Mirrors, refractors and portals](#mirrors-refractors-and-portals), as its section explains. |
| `A camera with two eyes cannot look into a mirror, a refractor or a portal. Give each eye a camera of its own at the position of that eye.` | Raised by [Mirrors, refractors and portals](#mirrors-refractors-and-portals), as its section explains. |
| `The index of refraction of a surface must be a finite number above 0.` | Raised by `graphics3d.refract`, as its section explains. |
| `The exit of a portal must have the proportions of its entrance, so the view out of it keeps its shape.` | Raised by `graphics3d.throughPortal`, as its section explains. |
| `Framing needs a box with a size, whose corners are finite numbers.` | Raised by `graphics3d.framing`, as its section explains. |
| `The area of framing must lie inside the view, from 0 to 1 along each axis, with a width and a height above 0.` | Raised by `graphics3d.framing`, as its section explains. |
| `The padding of framing must be a number from 0 up to below 0.5, the share of the area kept clear on each side.` | Raised by `graphics3d.framing`, as its section explains. |
| `Framing needs an aspect and a radius that are finite numbers above 0.` | Raised by `graphics3d.framingDistance`, as its section explains. |
| `The padding of framing must be a finite number of 0 or more.` | Raised by `graphics3d.framingDistance`, as its section explains. |
| `A fly control has no "target". Use an orbit, follow or rail control to look at a point.` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `A fly control follows nothing. Use an orbit, follow or rail control to follow an object.` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `Only orbit controls have "targetBounds".` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `Only orbit and rail controls have a "distance". A follow control has "armLength".` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `Only follow controls have an "armLength".` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `Only fly controls have a "position".` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `The position of a fly control must be finite.` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `Only an orbit control slides to frame a box. Use "graphics3d.framing" to place the camera of another control.` | Raised by `control:frame`, as its section explains. |
| `The step length of a fly control must be a finite number of meters above 0.` | Raised by `graphics3d.newFlyControl`, as its section explains. |
| `No camera control is named "<name>". Add the plugin that provides it to the app.` | Raised by `graphics3d.newCameraControl`, as its section explains. |
| `Only fly controls have a "speed".` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `The distance of an orbit control must be finite.` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `The distance along the rail of a rail control must be finite.` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `The option "gamepad" of a camera control counts the gamepads from 1.` | Raised by [CameraControl3D](#cameracontrol3d), as its section explains. |
| `The direction that an orbit control looks from must be finite with a length above 0.` | Raised by `control:lookFrom`, as its section explains. |
| `Only an orbit control looks from a side of its target. Use "graphics3d.newOrbitControl" to turn a camera to an axis.` | Raised by `control:lookFrom`, as its section explains. |
| `The pitch limits of a fly control must lie within a right angle up and down, with the least at most the most.` | Raised by `graphics3d.newFlyControl`, as its section explains. |
| `The <name> of a camera control must be a finite number of 0 or more.` | Raised by `graphics3d.newFlyControl`, as its section explains. |
| `The audio bus "<name>" of the sounds of a model does not exist. Add the bus first or name another one.` | The [`bus` of the sounds of a model](#modelsounds3d-properties) names no bus of the mixer, or the bus left before a sound started. |
| `The zoom speed of an orbit or a follow control must be a share of the distance from 0 to below 1.` | The `zoomSpeed` of an [orbit control](#graphics3dneworbitcontrolcamera-options) or a [follow control](#graphics3dnewfollowcontrolcamera-options) lies outside that range. |
| `The rail of a rail control needs a length above 0.` | Raised by `graphics3d.newRailControl`, as its section explains. |
| `The target of a rail control must be finite.` | Raised by `graphics3d.newRailControl`, as its section explains. |
| `The trauma of a camera shake must be finite.` | Raised by [CameraShake3D](#camerashake3d), as its section explains. |
| `The limits of a camera shake must be finite numbers of 0 or more.` | Raised by `graphics3d.newCameraShake`, as its section explains. |
| `The decay and the frequency of a camera shake must be finite numbers of 0 or more.` | Raised by `graphics3d.newCameraShake`, as its section explains. |
| `The time of an update of a camera control must be a finite number of seconds of 0 or more.` | Raised by [`control:update`](#controlupdatedt-input), as its section explains. |
| `The rotation, the pan, the zoom, the move and the roll that a camera control takes must be finite.` | Raised by [`control:update`](#controlupdatedt-input), as its section explains. |
| `The focus of the zoom of a camera control must be finite, with the aspect of the view, a finite number above 0.` | Raised by [`control:update`](#controlupdatedt-input), as its section explains. |
| `The time of an update of a camera shake must be a finite number of seconds of 0 or more.` | Raised by `shake:apply`, as its section explains. |
| `The time of an update of a camera transition must be a finite number of seconds of 0 or more.` | Raised by `transition:apply`, as its section explains. |
| `The trauma that a camera shake takes must be finite.` | Raised by `shake:addTrauma`, as its section explains. |
| `The duration of a camera transition must be a finite number above 0.` | Raised by `graphics3d.newCameraTransition`, as its section explains. |
| `The draw range of a mesh must take whole triangles within its <count> indices.` | Raised by [Mesh3D](#mesh3d), as its section explains. |
| `A list of the indices of a mesh counts its vertices from 1.` | Raised by `graphics3d.newMesh` and `data:setIndices`, as their sections explain. |
| `The attribute "<name>" of a mesh takes <count> numbers for each vertex, but <count> numbers make no whole vertices.` | Raised by `data:setAttribute`, as its section explains. |
| `The joints of a mesh go from 0 to 65535.` | Raised by `data:setAttribute`, as its section explains. |
| `Only a dynamic mesh takes new vertices. Make the mesh with "dynamic" set to true.` | Raised by `mesh:updateVertices`, as its section explains. |
| `An update of <count> vertices from the vertex <first> reaches past the <count> vertices of the mesh.` | Raised by `mesh:updateVertices`, as its section explains. |
| `The index at place <place> of an update of a mesh names a vertex past the last of its <count> vertices.` | Raised by `mesh:updateIndices`, as its section explains. |
| `The bounds of a mesh must be a finite box whose largest corner lies on no axis below its smallest corner.` | Raised by `mesh:setBounds`, as its section explains. |
| `The mesh keeps no data on the CPU. Make it, or load its model, with the option "keepData" to read its data.` | Raised by `mesh:data`, as its section explains. |
| `A mesh has the sets of texture coordinates 0 and 1.` | Raised by `mesh:repeatSize`, as its section explains. |
| `The mesh is not pickable. Make it with the option "pickable" to cast rays against it.` | Raised by `mesh:raycast`, as its section explains. |
| `The threshold angle of the edges of a mesh must be an angle from 0 to pi radians.` | Raised by `graphics3d.primitives.edges`, as its section explains. |
| `A meshlet takes 4 to 256 vertices and 1 to 512 triangles, but <count> vertices and <count> triangles were asked for.` | Raised by `graphics3d.meshTools.buildMeshlets`, as its section explains. |
| `The cone weight of meshlets must be from 0 to 1.` | Raised by `graphics3d.meshTools.buildMeshlets`, as its section explains. |
| `The center of a stroke must be finite.` | Raised by `graphics3d.meshTools.sculpt`, as its section explains. |
| `The radius and the strength of a stroke must be finite numbers above 0.` | Raised by `graphics3d.meshTools.sculpt`, as its section explains. |
| `The direction of a stroke must be finite and longer than 0.` | Raised by `graphics3d.meshTools.sculpt`, as its section explains. |
| `The undo of a stroke belongs to another mesh, so it cannot put that mesh back.` | Raised by `graphics3d.meshTools.sculpt`, as its section explains. |
| `The base color texture of a material must be a flat texture, not one of the kind "<kind>".` | Raised by [Material3D](#material3d), as its section explains. |
| `The base color texture of a material must hold colors, not the depth of a render target.` | Raised by [Material3D](#material3d), as its section explains. |
| `The base color texture of a material is filtered, and this device samples the format "<format>" only without filtering. ...` | Raised by [Material3D](#material3d), as its section explains, and by the other textures of a material, a decal, a bloom, lens flares and a camera, each with its own name. |
| `The metallic share of a material must lie from 0 to 1.` | Raised by [Material3D](#material3d), as its section explains. |
| `The roughness of a material must lie from 0 to 1.` | Raised by [Material3D](#material3d), as its section explains. |
| `The metallic and roughness texture of a material holds values, not colors, so it takes a texture of the color space "linear", such as one loaded with the option colorSpace = "linear", not one of "<space>".` | Raised by [Material3D](#material3d), as its section explains. |
| `The normal scale of a material must be a finite number.` | Raised by [Material3D](#material3d), as its section explains. |
| `The occlusion strength of a material must lie from 0 to 1.` | Raised by [Material3D](#material3d), as its section explains. |
| `The emissive strength of a material must be a finite number of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The alpha cutoff of a material must be a finite number of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The transmission of a material must lie from 0 to 1.` | Raised by [Material3D](#material3d), as its section explains. |
| `A material of the model "<model>" lets no light through, so its transmission must be 0. Give it the model "lit", "toon" or "hair", or set its transmission to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `A material of the model "<model>" reflects no sky, so it takes no reflection environment. Give it an environment mapping, make it lit, or leave out its reflection environment.` | Raised by [Material3D](#material3d), as its section explains. |
| `Only a material of the model "unlit", "lambert" or "blinnPhong" takes an environment mapping, since the model "<model>" reflects the environment by itself or shows no color of its own. Give it one of those models, or set its environment mapping to "none".` | Raised by [Material3D](#material3d), as its section explains. |
| `Only the standard surface draws the models besides "lit" and "unlit" and an environment mapping, so a material with a shader of its own shades in its shader. Set its model to "lit" or "unlit" and its environment mapping to "none", or leave out its shader.` | Raised by [Material3D](#material3d), as its section explains. |
| `A material of the model "shadowOnly" shows what lies behind it wherever no shadow falls, so it takes the alpha mode "blend".` | Raised by [Material3D](#material3d), as its section explains. |
| `A material of the model "matcap" shows the picture of a lit ball, so it needs its matcap texture. Set the texture before the model, or both at once.` | Raised by [Material3D](#material3d), as its section explains. |
| `The toon bands of a material must be a finite number of 1 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The hair shift of a material must lie from -1 to 1.` | Raised by [Material3D](#material3d), as its section explains. |
| `The start and the end of the range of a material must be two different finite numbers of meters of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `A material of the model "<model>" projects its textures on a mesh with texture coordinates, which the mesh it draws lacks. Give the mesh texture coordinates, or the material the model "lit" or "unlit".` | Raised by [Material3D](#material3d), as its section explains. |
| `The strands of a material of the model "hair" run along the texture coordinates of the mesh it draws, which the mesh lacks. Give the mesh texture coordinates.` | Raised by [Material3D](#material3d), as its section explains. |
| `A material of the model "<model>" reads its maps, its projection, its stochastic tiling and its normals in the space of the mesh on a mesh with normals, which the mesh it draws lacks. Give the mesh normals, or the material the model "lit" or "unlit".` | Raised by [Material3D](#material3d), as its section explains. |
| `A material without tone mapping draws after the light of its view, so no light passes through it. Turn on its tone mapping, or set its transmission to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `The index of refraction of a material must be a finite number of 1 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The thickness of a material must be a finite number of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The attenuation distance of a material must be above 0, or infinite for light that keeps its color.` | Raised by [Material3D](#material3d), as its section explains. |
| `The shader "<name>" is neither a surface shader nor a raw shader of 3D. Compile it from a source that includes "haylen/3d/surface3d.glsl" and declares no program of its own, or that includes "haylen/3d/raw3d.glsl" and declares the program "raw3d".` | Raised by [Material3D](#material3d), as its section explains. |
| `The raw shader "<name>" draws its color as it is, without the lights of its world. Set the "model" of its material to "unlit".` | Raised by [Material3D](#material3d), as its section explains. |
| `The raw shader "<name>" reads no depth of its view, so it does not fade softly. Set the "softDistance" of its material to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `The soft distance of a material must be a finite number of meters of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `Only a material with a surface shader and without transmission fades softly, so give it a shader, such as the particles of "graphics3d.surfaceShader", or set its soft distance to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `The shells of a material must be a whole number from 1 to 64.` | Raised by [Material3D](#material3d), as its section explains. |
| `Only a material whose surface shader draws in shells, such as the fur of "graphics3d.surfaceShader", takes more than one shell. Give it such a shader, or set its shells to 1.` | Raised by [Material3D](#material3d), as its section explains. |
| `The contour width of a material must be a finite number of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The contour of a material moves the vertices of the mesh it draws out along their normals, which the mesh lacks. Give the mesh normals, or set the contour width of the material to 0.` | Raised at the first draw of a mesh without normals that is dynamic or was made with `contour = false`. |
| `The contour of a material shows its back faces behind the surface that hides them, so only a solid material takes one. Give it the alpha mode "opaque", "mask" or "hashed", no transmission and no overlay, or set its contour width to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `Only the standard surface draws a contour, since a shader of its own may move the vertices or cut the surface away from the line. Set the contour width of the material to 0, or leave out its shader.` | Raised by [Material3D](#material3d), as its section explains. |
| `A displacement map moves the surface away from its contour, so a material with a contour takes none. Raise the mesh itself with "displace" of its data, or set the contour width to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `The contour of a masked or a hashed material is cut by the alpha of its base color texture along the texture coordinates, so the material takes no alpha map, height map, projection, stochastic tiling or stereo image. Leave them out, or set its contour width to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `The wireframe width of a material must be a finite number of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `A material that draws its wireframe alone has no surface for a contour to surround. Set its contour width to 0, or draw the wireframe over the surface.` | Raised by [Material3D](#material3d), as its section explains. |
| `Only the standard surface draws a wireframe, since a shader of its own may move the vertices away from the lines. Set the wireframe width of the material to 0, or draw the lines in its shader, which reads the coordinates of the triangles with the feature "barycentric".` | Raised by [Material3D](#material3d), as its section explains. |
| `A displacement map moves the surface away from its wireframe, so a material with a wireframe takes none. Raise the mesh itself with "displace" of its data, or set the wireframe width to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `The wireframe of a material finds the edges of the triangles by the barycentric coordinates of the mesh it draws, which the mesh lacks. Give them to the data of the mesh with "meshTools.addBarycentrics", load its model with the option "barycentrics", or set the wireframe width of the material to 0.` | Raised at the first draw of a mesh without barycentric coordinates by a material with a wireframe. |
| `The shader "<name>" reads the barycentric coordinates of its mesh, which the mesh lacks. Give them to the data of the mesh with "meshTools.addBarycentrics", or load its model with the option "barycentrics".` | Raised at the first draw of a mesh without barycentric coordinates by a shader that takes the feature `barycentric`. |
| `The shader "<name>" reads the attribute "barycentric" without the feature that binds it. Write "(barycentric)" in each of its "@variants" lines.` | Raised at the first draw of a shader that reads the coordinates without the feature. |
| `The "<option>" of a material must be a color of finite numbers.` | Raised by [Material3D](#material3d) for each of its colors. |
| `The dispersion of a material must be a finite number of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The <layer> of a material must lie from 0 to 1.` | Raised by [Material3D](#material3d), as its section explains. |
| `The clear coat normal scale and the anisotropy rotation of a material must be finite numbers.` | Raised by [Material3D](#material3d), as its section explains. |
| `The index of refraction of the thin film of a material must be a finite number of 1 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The thicknesses of the thin film of a material must be finite numbers of nanometers of 0 or more.` | Raised by [Material3D](#material3d), as its section explains. |
| `The flake density of a material must be a finite number of cells above 0 for each unit of its texture coordinates.` | Raised by [Material3D](#material3d), as its section explains. |
| `The subsurface radius of a material must be a finite number of meters above 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `The subsurface anisotropy of a material must lie between -1 and 1, without either end.` | Raised by [Material3D](#material3d), as its section explains. |
| `The transmission scatter anisotropy of a material must lie between -1 and 1, without either end.` | Raised by [Material3D](#material3d), as its section explains. |
| `The map texture of a material must be a texture array of the color space "linear", which holds every map of the material as values, such as one made with "graphics3d.newMapTexture".` | Raised by [Material3D](#material3d), as its section explains. |
| `A map of a material names its "layer", a layer of its map texture counted from 1, or is nil for no map.` | Raised by [Material3D](#material3d), as its section explains. |
| `A map of a material names a layer that its map texture of <count> layers lacks. Give the material a map texture with that layer, or leave the map out.` | Raised by [Material3D](#material3d), as its section explains. |
| `A texture or a map of a material reads the texture coordinates 0 or 1.` | Raised by [Material3D](#material3d), as its section explains. |
| `The offset, rotation and scale of a texture or a map of a material must be finite numbers.` | Raised by [Material3D](#material3d), as its section explains. |
| `A map of a material wraps with "clamp", "repeat" or "mirror", not with "border".` | Raised by [Material3D](#material3d), as its section explains. |
| `A texture or a map of a material reads the second texture coordinates, which the mesh it draws lacks. Give the mesh second texture coordinates, or set the "texCoord" of its transform to 0.` | Raised by [Material3D](#material3d), as its section explains. |
| `A material that tiles its textures at random along their texture coordinates draws on a mesh with texture coordinates, which the mesh it draws lacks. Give the mesh texture coordinates, or project the textures of the material along the world or the mesh with its "projection".` | Raised by [Material3D](#material3d), as its section explains. |
| `The maps and the flakes of a material read the texture coordinates of the mesh it draws, which the mesh lacks. Give the mesh texture coordinates, or leave the map texture and the flakes out of the material.` | Raised by [Material3D](#material3d), as its section explains. |
| `Item <item> of the images of a map texture is not an image. Make images with "graphics.decodeImage" or "graphics.newImage".` | Raised by `graphics3d.newMapTexture`, as its section explains. |
| `A map texture needs at least one image, one for each map of its material.` | Raised by `graphics3d.newMapTexture`, as its section explains. |
| `An image of a map texture is empty. Give each layer an image of at least one pixel.` | Raised by `graphics3d.newMapTexture`, as its section explains. |
| `The material has no surface shader, so it has no uniforms or textures of its own. Give it a shader with the option "shader".` | Raised by `material:set`, as its section explains. |
| `The shader "<shader>" has no uniform named "<name>".` | Raised by `material:set`, as its section explains. |
| `The uniform "<name>" is <shape> "<type>", which takes <count> numbers, not <count>.` | Raised by `material:set`, as its section explains. |
| `The uniform "<name>" takes finite numbers.` | Raised by `material:set`, as its section explains. |
| `The uniform "<name>" takes whole numbers from -2147483648 to 2147483647.` | Raised by `material:set`, as its section explains. |
| `The texture "<name>" of the shader "<shader>" takes a texture of the kind "<kind>", not one of "<kind>".` | Raised by `material:set`, as its section explains. |
| `The time of a render world must be a finite number of seconds.` | Raised by [RenderWorld3D](#renderworld3d), as its section explains. |
| `The time scale of a render world must be a finite number of 0 or more.` | Raised by [RenderWorld3D](#renderworld3d), as its section explains. |
| `The environment rotation of a render world must be a quaternion of length one.` | Raised by [RenderWorld3D](#renderworld3d), as its section explains. |
| `The length of the day of a time of day takes a number of seconds from 0, which stands still.` | Raised by the `dayLength` of a [`timeOfDay3d` component](#the-environment-component) below 0 or not finite. |
| `A mesh instance needs a mesh.` | Raised by `world:add`, as its section explains. |
| `A mesh instance needs at least one material.` | Raised by `world:add`, as its section explains. |
| `The item <item> of "materials" is not a material. Make materials with "graphics3d.newMaterial".` | Raised by `world:add`, as its section explains. |
| `The transform of a mesh instance must hold finite numbers.` | Raised by `world:add`, as its section explains. |
| `The draw distances of a mesh instance must be numbers of 0 or more, the least finite and at most the most.` | Raised by `world:add`, as its section explains. |
| `The bias of the levels of detail of a mesh instance must be a finite number above 0.` | Raised by `world:add`, as its section explains. |
| `The colors of the outline of a mesh instance must have channels from 0 to 1.` | Raised by `world:add`, as its section explains. |
| `The width of the outline of a mesh instance must be a number of points above 0 and at most 32.` | Raised by `world:add`, as its section explains. |
| `The glow of the outline of a mesh instance must be a number of points from 0 to 48.` | Raised by `world:add`, as its section explains. |
| `The pulse of the outline of a mesh instance must be from 0 to 3 times a second.` | Raised by `world:add`, as its section explains. |
| `The hidden opacity of the outline of a mesh instance must be a number from 0 to 1, the share of the outline that shows where the instance lies behind other surfaces.` | Raised by `world:add`, as its section explains. |
| `A 3D view draws at most 16 different outlines in a frame, and its mesh instances ask for more. Give more of them the same outline, with the same colors, width, hidden opacity, glow and pulse.` | Raised by `world:add`, as its section explains. |
| `The mesh instance is not in this render world, since it was removed or belongs to another world.` | Raised by `world:remove`, as its section explains. |
| `This mesh instance belongs to another render world.` | Raised by `world:remove`, as its section explains. |
| `This list of mesh instances belongs to another render world.` | Raised by `world:setTransforms`, as its section explains. |
| `Placing the mesh instances needs 16 floats for each one, <count> in all, and the buffer holds <count> from the first position.` | Raised by `world:setTransforms`, as its section explains. |
| `Placing the mesh instances needs 7 floats for each one, <count> in all, and the buffer holds <count> from the first position.` | Raised by `world:writeTransforms`, as its section explains. |
| `Placing mesh instances takes finite positions and rotations that are not zero.` | Raised by `world:writeTransforms`, as its section explains. |
| `A mesh instance was placed by a matrix with a shear, which a position and a rotation cannot keep, so place it by its matrix instead.` | Raised by `world:writeTransforms`, as its section explains. |
| `The scale of placed mesh instances must be a finite number above 0.` | Raised by `world:writeTransforms`, as its section explains. |
| `A batch takes 16 floats for each copy, and <count> floats are no whole number of copies.` | Raised by `world:setBatch` and `graphics3d.setBatch`, as their sections explain. |
| `A batch holds at most 65536 copies, not <count>.` | Raised by `world:setBatch` and `graphics3d.setBatch`, as their sections explain. |
| `The written copies of a batch need a "count" and the "bounds" that hold them.` | Raised by `world:setBatch` with the records of a compute program, as its section explains. |
| `The records of the copies of a batch need a buffer of the usages "storage" and "vertex", which a compute program writes and the batch draws.` | Raised by `world:setBatch` with the records of a compute program, as its section explains. |
| `The records of <count> copies take <size> bytes, and their buffer holds <size>.` | Raised by `world:setBatch` with the records of a compute program, as its section explains. |
| `A batch of written copies draws at most 16777216 copies, not <count>.` | Raised by `world:setBatch` with the records of a compute program, as its section explains. |
| `The box of the written copies of a batch needs finite corners, the lowest first.` | Raised by `world:setBatch` with the records of a compute program, as its section explains. |
| `The copies that a compute program writes take no part of a light map. Give their instance the light map place of the whole image, or hand the copies as floats with a place for each.` | Raised by `world:setBatch` with the records of a compute program for an instance whose `lightMapPlace` is a part of its light map, and by `instance.lightMapPlace` of an instance that draws such records. |
| `A batch takes 4 floats of <list> for each copy or none, <count> floats against <count> copies.` | Raised by `world:setBatch` and `graphics3d.setBatch` for the lists `tints`, `customData` and `lightMapPlaces`, as their sections explain. |
| `A batch takes the visibility of every copy or of none, <count> against <count> copies.` | Raised by `world:setBatch` and `graphics3d.setBatch`, as their sections explain. |
| `An attribute of a copy takes 4 floats, and <count> floats are no whole number of attributes.` | Raised by `world:setBatch` and `graphics3d.setBatch`, as their sections explain. |
| `A batch takes the same count of attributes for every copy, and <count> attributes do not divide among <count> copies.` | Raised by `world:setBatch` and `graphics3d.setBatch`, as their sections explain. |
| `A copy of a batch takes at most 8 attributes, not <count>.` | Raised by `world:setBatch` and `graphics3d.setBatch`, as their sections explain. |
| `A mesh instance takes at most 8 attributes, not <count>.` | Raised by `instance.attributes`, `world:add` and `graphics3d.setAttributes`, as [MeshInstance3D](#meshinstance3d) explains. |
| `The attributes of a mesh instance must hold finite numbers.` | Raised by `instance.attributes`, `world:add` and `graphics3d.setAttributes`, as [MeshInstance3D](#meshinstance3d) explains. |
| `The "tint" of a mesh instance must be a color of finite numbers.` | Raised by `instance.tint` and `world:add`, as [MeshInstance3D](#meshinstance3d) explains. |
| `The place of a mesh instance in its light map takes finite numbers and a size of 0 or more.` | Raised by `instance.lightMapPlace`, `world:add`, `world:setBatch` and `graphics3d.setBatch`, as [MeshInstance3D](#meshinstance3d) explains. |
| `The copies of a batch must hold finite numbers.` | Raised by `world:setBatch` and `graphics3d.setBatch`, as their sections explain. |
| `The light is not in this render world, since it was removed or belongs to another world.` | Raised by `world:removeLight`, as its section explains. |
| `This light belongs to another render world.` | Raised by `world:removeLight`, as its section explains. |
| `The decal is not in this render world, since it was removed or belongs to another world.` | Raised by the properties of a [DecalInstance3D](#decalinstance3d) that left its world. |
| `This decal belongs to another render world.` | Raised by `world:removeDecal`, as its section explains. |
| `A decal of a node needs a component of the type "decal3d".` | Raised by `graphics3d.setDecal`, as its section explains. |
| `The position of a decal must hold finite numbers.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The rotation of a decal must be a finite quaternion longer than 0.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The size of a decal must be a finite width, height and depth in meters above 0.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The "<option>" of a decal must be a color of finite numbers.` | Raised by [DecalInstance3D](#decalinstance3d) for its `color` and its `emissiveColor`. |
| `The colors of a decal must hold numbers of 0 or more.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The alpha of the color of a decal is the share by which it covers a surface, so it must run from 0 to 1.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The emissive strength of a decal must be a finite number of 0 or more.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The normal scale of a decal must be a finite number.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The metallic share and the roughness of a decal must run from 0 to 1.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The region of a decal must have a finite place and a finite width and height above 0, in shares of its textures.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The largest angle of a decal must be above 0 and at most pi radians, and its fade from 0 to that angle.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The largest distance of a decal must be a number of meters above 0, and its fade a finite number of meters of 0 or more.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The textures of a decal must be flat images. Name the part of a sheet that a decal shows with its region.` | Raised by [DecalInstance3D](#decalinstance3d), as its section explains. |
| `The decals and the cookies of the lights around the cameras of a frame draw more than 255 different textures. Share the textures of the decals and the lights, or put several pictures in one image and name the part of each decal with its region.` | Raised by a frame whose decals and light cookies use more textures than their texture array holds, as [DecalInstance3D](#decalinstance3d) explains. |
| `The reflection probe is not in this render world, since it was removed or belongs to another world.` | Raised by the properties of a [ReflectionProbeInstance3D](#reflectionprobeinstance3d) that left its world. |
| `This reflection probe belongs to another render world.` | Raised by `world:removeReflectionProbe`, as its section explains. |
| `A reflection probe of a node needs a component of the type "reflectionProbe3d".` | Raised by `graphics3d.setReflectionProbe` and `graphics3d.refreshReflectionProbe`, as their sections explain. |
| `The rotation of a reflection probe must be a finite quaternion longer than 0.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The size of a reflection probe must be a finite width, height and depth in meters above 0.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The position and the capture offset of a reflection probe must hold finite numbers.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The blend distance of a reflection probe must be a finite number of meters of 0 or more.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The intensity of a reflection probe must be a finite number of 0 or more.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The resolution of a reflection probe must be a power of 2 from 16 to 512.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The update interval of a reflection probe must be a finite number of seconds of 0 or more.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `A reflection probe draws from 1 to 6 faces of its capture in a frame.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The near plane of a reflection probe must be above 0 meters and its far plane a finite distance beyond it.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The "clearColor" of a reflection probe must be a color of finite numbers.` | Raised by [ReflectionProbeInstance3D](#reflectionprobeinstance3d), as its section explains. |
| `The grid of light probes is not in this render world, since it was removed or belongs to another world.` | Raised by the properties of a [LightProbeGridInstance3D](#lightprobegridinstance3d) that left its world. |
| `This grid of light probes belongs to another render world.` | Raised by `world:removeLightProbeGrid`, as its section explains. |
| `A grid of light probes of a node needs a component of the type "lightProbeGrid3d".` | Raised by `graphics3d.setLightProbeGrid` and `graphics3d.refreshLightProbeGrid`, as their sections explain. |
| `The position of a grid of light probes must hold finite numbers.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The rotation of a grid of light probes must be a finite quaternion longer than 0.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The size of a grid of light probes must be a finite width, height and depth in meters above 0.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The blend distance and the normal bias of a grid of light probes must be finite numbers of meters of 0 or more.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The intensity of a grid of light probes must be a finite number of 0 or more.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The resolution of a grid of light probes must be a power of 2 from 8 to 64.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The update interval of a grid of light probes must be a finite number of seconds of 0 or more.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `A grid of light probes captures from 1 to 8 probes in a frame.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The light of a grid of light probes takes from 1 to 8 bounces.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `A grid of light probes has from 1 to 4 levels.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `Each probe of a grid of light probes sends from 16 to 256 rays.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The hysteresis of a grid of light probes must be a number from 0 to 0.99.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The near plane of a grid of light probes must be above 0 meters and its far plane a finite distance beyond it.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The "clearColor" of a grid of light probes must be a color of finite numbers.` | Raised by [LightProbeGridInstance3D](#lightprobegridinstance3d), as its section explains. |
| `The volume of fog is not in this render world, since it was removed or belongs to another world.` | Raised by the properties of a [FogVolumeInstance3D](#fogvolumeinstance3d) that left its world. |
| `This volume of fog belongs to another render world.` | Raised by `world:removeFogVolume`, as its section explains. |
| `A volume of fog of a node needs a component of the type "fogVolume3d".` | Raised by `graphics3d.setFogVolume`, as its section explains. |
| `The <option> of a volume of fog must be a number from <least> to <most>.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d) for a density, a share of the environment, a scattering, an anisotropy or a noise out of its range. |
| `The position of a volume of fog must hold finite numbers.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d), as its section explains. |
| `The rotation of a volume of fog must be a finite quaternion longer than 0.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d), as its section explains. |
| `The size of a volume of fog must be a finite width, height and depth in meters above 0.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d), as its section explains. |
| `The fade distance of a volume of fog must be a finite number of meters of 0 or more.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d), as its section explains. |
| `The "color" of a volume of fog must be a color of finite numbers.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d), as its section explains. |
| `The intensity of a volume of fog must be a finite number of 0 or more.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d), as its section explains. |
| `The "tint" of a volume of fog must be a color of finite numbers.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d), as its section explains. |
| `The noise size of a volume of fog must be a finite number of meters above 0, and its noise velocity must hold finite numbers.` | Raised by [FogVolumeInstance3D](#fogvolumeinstance3d), as its section explains. |
| `The occluder is not in this render world, since it was removed or belongs to another world.` | Raised by `world:removeOccluder`, as its section explains. |
| `This occluder belongs to another render world.` | Raised by `world:removeOccluder`, as its section explains. |
| `A mesh of a node needs a component of the type "mesh3d".` | Raised by `graphics3d.setMesh`, `graphics3d.setMorphWeights`, `graphics3d.morphWeights`, `graphics3d.setAttributes`, `graphics3d.attributes`, `graphics3d.setBatch`, `graphics3d.clearBatch` and `graphics3d.batch`, as their sections explain. |
| `The mesh of the component has no morph targets, so it takes no morph weights.` | Raised by `graphics3d.setMorphWeights` for a mesh without morph targets. |
| `The mesh of the component takes one morph weight for each of its <count> targets, while <count> were given.` | Raised by `graphics3d.setMorphWeights` for another count of weights. |
| `The morph weights of a mesh component must be finite numbers.` | Raised by `graphics3d.setMorphWeights` for weights that are not finite. |
| `A camera of a node needs a component of the type "camera3d".` | Raised by `graphics3d.camera` and `graphics3d.setCamera`, as their sections explain. |
| `An environment of a node needs a component of the type "environment3d".` | Raised by `graphics3d.setEnvironment` and `graphics3d.environment`, as their sections explain. |
| `A mesh component needs at least one material, and every material must be valid.` | Raised by `graphics3d.setMesh`, as its section explains. |
| `The model "<file>" has a skeleton or animations, which play through an animator of the plugin "haylen.animation3d". Keep that plugin in the "engine" section of "haylen.json".` | Raised by [Model3D](#model3d), as its section explains. |
| `The texture <index> that the material <index> of the glTF file "<file>" reads names no image that Haylen reads. Give the texture a PNG, JPEG, WebP or KTX2 image in the tool that made the file.` | Raised by a load of a [Model3D](#model3d) whose texture names no image. |
| `The model "<file>" has no mesh <mesh>. Pass the place of one of its <count> "meshes", counted from 1.` | Raised by [`model:meshMaterials`](#modelmeshmaterialsmesh-variant) and [`model:findMaterialSlot`](#modelfindmaterialslotmesh-name) for a mesh that the model lacks. |
| `The model "<file>" has no scene "<name>". Pick one of the names of its "scenes".` | Raised by [`model:instantiate`](#modelinstantiateparent-properties) with a `scene` that the file lacks. |
| `The model "<file>" has no variant "<name>" of its materials. Pick one of the names of its "materialVariants".` | Raised by [`model:meshMaterials`](#modelmeshmaterialsmesh-variant) and [`graphics3d.setMaterialVariant`](#graphics3dsetmaterialvariantroot-name) for a variant that the model lacks. |
| `The textures of the material <index> of the glTF file "<file>" read the sets <first>, <second> and <third> of texture coordinates, while a mesh of Haylen holds two sets for each material. Bring the textures of the material to two sets in the tool that made the file.` | Raised by a load of a [Model3D](#model3d) with a material whose textures read more than two sets of texture coordinates. |
| `The materials that draw the primitive <index> of mesh <mesh> of the glTF file "<file>" in its variants and levels of detail read different sets of texture coordinates, while a mesh of Haylen holds two sets for all of them. Bring those materials to the same two sets in the tool that made the file.` | Raised by a load of a [Model3D](#model3d) whose variants or levels of a material read other sets of texture coordinates than the material of the primitive. |
| `The list holds <count> values, so a value goes at a position from 1 to <count + 1>.` | Raised by [InstanceList3D](#instancelist3d), as its section explains. |
| `nil` | Raised by [InstanceList3D](#instancelist3d), as its section explains. |
| `A list holds no nil. Take a value out with "remove".` | Raised by [InstanceList3D](#instancelist3d), as its section explains. |
| `The list holds <count> values, so it has no position <index> to remove.` | Raised by [InstanceList3D](#instancelist3d), as its section explains. |
| `The list is empty, so it has nothing to remove.` | Raised by [InstanceList3D](#instancelist3d), as its section explains. |
| `The mesh of the instance has no skin, so it takes no palette.` | Raised by `instance:setPose`, as its section explains. |
| `The rows of the palette of the mesh instance take <count> values, while the buffer holds <count> from its first one.` | Raised by `instance:setPalette`, as its section explains. |
| `The palette of a mesh instance must hold finite numbers.` | Raised by `instance:setPalette`, as its section explains. |
| `A joint of the palette of a mesh instance that bends by dual quaternions scales an axis to zero, which holds no rotation. Bend the instance by matrices, or keep every joint at a scale above zero.` | An instance whose `dualQuaternions` is `true` takes a pose or a palette that scales an axis of a joint to zero, or a posed instance turns `dualQuaternions` on. |
| `The mesh of the instance has no morph targets, so it takes no morph weights.` | Raised by `instance:writeMorphWeights`, as its section explains. |
| `The intensity of a light must be a finite number.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `Only a point, spot, rectangle or disk light takes its intensity in lumens, since a directional, ambient or hemisphere light has no end.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The temperature of a light must run from 1000 to 40000 kelvin.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The specular share of a light must be a finite number of 0 or more.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The fog intensity of a light must be a number from 0 to 100.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The largest distance of a light must be a number of meters above 0, and its fade a finite number of meters of 0 or more.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The position of a light must hold finite numbers.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The direction of a light must be a finite vector longer than 0.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The range of a light must be a finite number of meters above 0.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `A disk light casts no shadows, so it cannot ask to cast them.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `A rectangle light casts no shadows, so it cannot ask to cast them.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The outer angle of a spot light that casts shadows must stay below a right angle, pi / 2 radians, since one shadow map covers its cone.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The shadow maps of a light take a power of 2 from 256 to 2048 texels on a side.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The shadows of a light take from 1 to 4 cascades.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The shadow distance of a light must be a finite number of meters above 0.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The shadow biases of a light must be finite numbers of texels of 0 or more.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The source radius of a light must be a finite number of meters of 0 or more.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The source angle of a light must run from 0 to 0.5 radians.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The shadow blur of a light must run from 0 to 8 texels.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The cone of a light must run from an inner angle of 0 or more to a larger outer angle of at most a right angle, pi / 2 radians.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The size of a light must be a finite width and height in meters above 0.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The width axis of a disk light must be a finite vector that does not lie along its direction.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The width axis of a rectangle light must be a finite vector that does not lie along its direction.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The width axis of a light with a profile must be a finite vector that does not lie along its direction.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `Only a point light shines by a profile.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `Only a directional, point or spot light shines through a cookie.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The cookie of a light must be a flat image.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The width axis of a light with a cookie must be a finite vector that does not lie along its direction.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The lights of a world shine by at most 8 different profiles.` | Raised by [LightInstance3D](#lightinstance3d), as its section explains. |
| `The "<option>" of a light must be a color of finite numbers.` | Raised by [LightInstance3D](#lightinstance3d) for its `color` and its `groundColor`. |
| `The transform of an occluder must hold finite numbers.` | Raised by [OccluderInstance3D](#occluderinstance3d), as its section explains. |
| `The size of an occluder must have finite sides above 0.` | Raised by [OccluderInstance3D](#occluderinstance3d), as its section explains. |
| `The screen sizes of a group of levels of detail must run from below 1 to above 0, each below the one before it.` | Raised by [LodGroup3D](#lodgroup3d), as its section explains. |
| `The group of levels of detail has the levels 0 to <last>, one after the first for each of its screen sizes, but the level <level> was asked for.` | Raised by [MeshInstance3D](#meshinstance3d) and [LodGroup3D](#lodgroup3d), as their sections explain. |
| `A group of levels of detail cannot be a member of itself or of a group inside it.` | Raised by [LodGroup3D](#lodgroup3d), as its section explains. |
| `The engine has no surface shader "<name>". The surface shaders are "bend", "effects", "energy", "foliage", "fur", "impostor", "particle", "retro", "terrain", "trail", "vertexAnimation" and "water".` | Raised by `graphics3d.surfaceShader`, as its section explains. |
| `An instance of a vertex animation needs the name of the "clip" that it plays.` | Raised by `animation:customData`, as its section explains. |
| `The vertex animation has no clip named "<name>".` | Raised by `animation:customData` and `data:sample`, as [VertexAnimation3D](#vertexanimation3d) explains. |
| `A vertex animation plays at a finite speed, from a finite time.` | Raised by `animation:customData`, as its section explains. |
| `The vertex animation draws with the material <place> of its model, but the list holds <count>. Give it the materials of the model that it was baked from.` | Raised by `animation:newMaterials`, as its section explains. |
| `Only a material whose surface shader pastes the block "haylen_vertex_animation3d" takes a vertex animation. Take the surface "vertexAnimation" of "graphics3d.surfaceShader", or include "haylen/3d/vertexanimation3d.glsl" in the shader.` | Raised by `animation:writeTo`, as its section explains. |
| `The vertex animation has <count> vertices, counted from 1, and none at the place <vertex>.` | Raised by `data:sample`, as its section explains. |
| `The frames of a vertex animation need a texture of <count> rows, but this device holds at most <count>. Bake fewer clips, a lower rate or a mesh with fewer vertices.` | Raised by `graphics3d.newVertexAnimation` and by a load of a `vertexAnimation3d` asset, on a device whose textures are smaller than the frames need. |
| `A vertex animation needs its "mesh", a "MeshData3D" with the vertices that its frames move.` | Raised by `graphics3d.newVertexAnimationData` for a table without a `mesh`. |
| `A vertex animation needs its "clips", a list of tables with a "name" and "frames".` | Raised by `graphics3d.newVertexAnimationData` for a table without `clips`. |
| `A vertex animation takes 1 to 64 clips, not <count>.` | Raised by `graphics3d.newVertexAnimationData` and `graphics3d.bakeVertexAnimationAsync` for no clip or too many. |
| `The clip <number> of a vertex animation has no name.` | Raised by `graphics3d.newVertexAnimationData` for a clip without a `name`. |
| `A vertex animation has two clips named "<name>". Give each clip a name of its own.` | Raised by `graphics3d.newVertexAnimationData` and `graphics3d.bakeVertexAnimationAsync` for a name that repeats. |
| `The clip "<name>" of a vertex animation has no frames.` | Raised by `graphics3d.newVertexAnimationData` for a clip without `frames`. |
| `The clip "<name>" of a vertex animation needs a finite number of frames per second above 0.` | Raised by `graphics3d.newVertexAnimationData` for another `framesPerSecond`. |
| `A frame of the clip "<name>" of a vertex animation has other vertices than its mesh. Give every frame the <count> vertices of the mesh, with the normals and the tangents that the mesh has.` | Raised by `graphics3d.newVertexAnimationData` for a frame that does not fit the mesh. |
| `The mesh of a vertex animation has <count> material slots, but <count> materials name theirs.` | Raised by `graphics3d.newVertexAnimationData` for a list of `materials` of another length than the slots. |
| `The name of the clip <number> of a vertex animation is longer than 256 bytes.` | Raised by `graphics3d.newVertexAnimationData` and `graphics3d.bakeVertexAnimationAsync` for a longer name. |
| `A frame of the clip "<name>" of a vertex animation holds a number that is not finite.` | Raised by `graphics3d.newVertexAnimationData` for a frame with such a number. |
| `The frames of a vertex animation reach too far apart to pack. Keep every frame near the origin of the mesh.` | Raised by `graphics3d.newVertexAnimationData` and `graphics3d.bakeVertexAnimationAsync` for frames whose box has no finite size. |
| `The mesh of a vertex animation takes at most 1024 material slots, but its submeshes name <count>.` | Raised by `graphics3d.newVertexAnimationData` for a mesh with more slots. |
| `The item <number> of the "materials" of a vertex animation is neither the place of a material, counted from 1, nor false for a slot without one.` | Raised by `graphics3d.newVertexAnimationData` for another value in the list. |
| `A vertex animation of <count> vertices holds at most <count> frames, but its clips have <count>. Bake fewer clips, a lower rate or a mesh with fewer vertices.` | Raised by `graphics3d.newVertexAnimationData` and `graphics3d.bakeVertexAnimationAsync` for more frames than one texture holds. |
| `A vertex animation bakes at a finite number of frames per second above 0.` | Raised by `graphics3d.bakeVertexAnimationAsync` for another `framesPerSecond`. |
| `The model "<name>" has no node named "<name>".` | Raised by `graphics3d.bakeVertexAnimationAsync` for a `node` that the model lacks. |
| `The model "<name>" has <count> nodes named "<name>", so the name tells none of them. Rename the node in the source of the model, so no other node has its name.` | Raised by `graphics3d.bakeVertexAnimationAsync` for a `node` whose name several nodes have. |
| `This device runs no compute programs, so none writes the vertices of a mesh. Make the mesh without the option "written".` | Raised by `graphics3d.newMesh` with `written` on a device without compute programs, such as WebGL2. |
| `A mesh whose vertices a compute program writes needs the option "dynamic" and takes no "pool", "pickable" or "keepData".` | Raised by `graphics3d.newMesh` with `written` beside one of them. |
| `A mesh whose vertices a compute program writes needs the option "bounds", the box around every vertex that the program writes, since only the GPU knows them.` | Raised by `graphics3d.newMesh` with `written` and without `bounds`. |
| `A mesh that tells the motion of its vertices needs the option "dynamic" and takes no "pool".` | Raised by `graphics3d.newMesh` with `motion` without the one or beside the other. |
| `The option "motion" needs the feature of 3D "morphTargets", which "graphics3d.features" in "haylen.json" does not list. Add "morphTargets" to "graphics3d.features", or set "motion" to "false".` | Raised by `graphics3d.newMesh` with `motion`, and by [`particles3d.newCloth`](particles3d.md#particles3dnewclothdata-options), whose cloths have the option unless it is `false`. |
| `This device follows the motion of at most <count> vertices of a mesh, but the mesh has <count>. Split the mesh into smaller meshes, or set "motion" to "false".` | Raised by `graphics3d.newMesh` with `motion` for a mesh whose motion takes more rows than the images of the device have. The oldest devices follow about a million vertices. |
| `No compute program writes the motion of the vertices of the mesh. Make the mesh with "written" and "motion" set to true.` | Raised by [`mesh:beginMotion`](#meshbeginmotion) of another mesh. |
| `The model "<name>" has no clip named "<name>".` | Raised by `graphics3d.bakeVertexAnimationAsync` for a name of `clips` or `heldClips` that the model lacks. |
| `The model "<name>" has no clips to bake.` | Raised by `graphics3d.bakeVertexAnimationAsync` for a model without animations. |
| `The model "<name>" shows no mesh to bake.` | Raised by `graphics3d.bakeVertexAnimationAsync` for a model whose scene shows no triangles. |
| `An occluder mesh aims for 1 to 16384 triangles, but <count> were asked for.` | Raised by `graphics3d.newOccluderMesh`, as its section explains. |
| `The error of an occluder mesh must be a finite number of 0 or more.` | Raised by `graphics3d.newOccluderMesh`, as its section explains. |
| `An occluder needs a mesh with triangles that have an area.` | Raised by `graphics3d.newOccluderMesh`, as its section explains. |
| `An occluder takes at most 16384 triangles, but the mesh keeps <count> within its error. Give the occluder a larger error or a simpler mesh.` | Raised by `graphics3d.newOccluderMesh`, as its section explains. |
| `The node "<name>" of the model "<name>" holds no mesh to bake.` | Raised by `graphics3d.bakeVertexAnimationAsync` for a `node` without meshes under it. |
| `Only a material with the fur surface shader of "graphics3d.surfaceShader" takes a coat of fur.` | Raised by `graphics3d.setFur`, as its section explains. |
| `The shells of fur show its strands by what their alpha cuts away, so a material of fur takes the alpha mode "mask" or "hashed".` | Raised by `graphics3d.setFur`, as its section explains. |
| `A coat of fur needs finite numbers, a length, a droop and a wind influence of 0 or more and a density of 1 strand or more along each texture coordinate.` | Raised by `graphics3d.setFur`, as its section explains. |
| `The "color" of a coat of fur must be a color of finite numbers.` | Raised by `graphics3d.setFur`, as its section explains. |
| `The length variation, the thickness, the root shade, the roughness and the shade variation of a coat of fur must lie from 0 to 1.` | Raised by `graphics3d.setFur`, as its section explains. |
| `The water of a world needs its "material", whose surfaces it moves.` | Raised by `world:addWater`, as its section explains. |
| `The water of a world needs a material with the water surface shader of "graphics3d.surfaceShader", such as the one that "graphics3d.newMaterial" makes with the preset "water".` | Raised by `world:addWater`, as its section explains. |
| `The water of a world takes "waves" or a "spectrum", which brings waves of its own, not both.` | Raised by `world:addWater`, as its section explains. |
| `The "detailSize" of the water is 64, 128 or 256 texels, or 0 for water without short waves, not <size>.` | Raised by `world:addWater`, as its section explains. |
| `The "foamLife" of the water must be a finite number of seconds above 0.` | Raised by `world:addWater`, as its section explains. |
| `The "wakeSize" of the water is 128, 256 or 512 texels, or 0 for water without wakes, not <size>.` | Raised by `world:addWater`, as its section explains. |
| `The "wakeArea" of the water must be a finite number of meters above 0, and the "wakeLife" of seconds above 0.` | Raised by `world:addWater`, as its section explains. |
| `The "wakeCenter" of the water must be a finite place.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The flow of the water needs a finite velocity, and a map holds finite velocities that fill rows of "columns" each over a finite "center" and a "size" above zero.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The map of the flow of the water takes two numbers for each place, the velocity along "x" and "z".` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The map of the flow of the water holds <columns> by <rows> velocities, more than the <size> along a side that a texture of this device holds.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The map of the flow of the water holds velocities of at most 65504 meters per second along each axis, not <speed>.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The "level" of the water must be a finite height.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The "reflectionScale" of the water must be a number from 0.1 to 1.` | Raised by `world:addWater`, as its section explains. |
| `The "causticsSize" of the water is 128, 256 or 512 texels, not <size>.` | Raised by `world:addWater`, as its section explains. |
| `The "causticsArea" and the "causticsDepth" of the water must be finite numbers of meters above 0.` | Raised by `world:addWater`, as its section explains. |
| `The water surface cuts away at most 8 boxes, while the list holds <count>.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `A box that keeps the water out needs a finite center and rotation and half extents above zero.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The water surface takes at most 8 pushers, while the list holds <count>.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `A pusher of the water needs a finite center, a radius above 0 and a depth of 0 or more.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `Only a material with the energy surface shader of "graphics3d.surfaceShader", such as the presets "shield" and "hologram", shows hits.` | Raised by `graphics3d.addShieldHit`, as its section explains. |
| `A hit needs a finite point in the space of the mesh and the time of the world in seconds, a finite number above 0.` | Raised by `graphics3d.addShieldHit`, as its section explains. |
| `A material takes a "preset" or a "shader", not both, since a preset brings the surface shader that it needs.` | Raised by `graphics3d.newMaterial`, as its section explains. |
| `The preset "<name>" never reads "<option>", so leave it out.` | Raised by `graphics3d.newMaterial`, as its section explains. |
| `The preset "<name>" takes its <subject> from "<value>" in "values", not from "<option>".` | Raised by `graphics3d.newMaterial`, as its section explains. |
| `The water surface draws at most 16 waves, while the waves hold <count>.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The time of the waves must be a finite number of seconds.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The origin of the waves must be a finite place.` | Raised by `world:addWater` and the properties of `Water3D`, as [its section](#water3d) explains. |
| `The name of a collection of parameters is made of letters, digits and underscores, as the uniform block of a shader that reads it writes it, not "<name>".` | Raised by `graphics3d.setParameters` and `camera:updateParameters`, as their sections explain. |
| `The name of a parameter is made of letters, digits and underscores, as the uniform block of a shader that reads it writes it, not "<name>".` | Raised by `graphics3d.setParameters` and `camera:updateParameters`, as their sections explain. |
| `The parameter "<name>_before" of the scene holds what the frame before drew of "<name>", which Haylen keeps by itself. Set "<name>" alone.` | Raised by `graphics3d.setParameters` for a name that ends in `_before`. |
| `The parameter "<name>" of the collection "<collection>" takes one finite number or more.` | Raised by `graphics3d.setParameters` and `camera:updateParameters`, as their sections explain. |
| `Tables of parameters only accept string keys.` | Raised by `graphics3d.setParameters`, `camera:updateParameters` and the property `parameters` of a camera for a value without a name. |
| `The parameters "<collection>" of a camera take a table of values, such as { point = m.vec3(0, 1, 0) }.` | Raised when the property `parameters` of a camera gives a collection anything but a table. |
| `The uniform "<name>" of the shader "<shader>" reads the parameters "<collection>" of the scene, which every material shares. Set it with "graphics3d.setParameters".` | Raised when a material or a post material sets a uniform of a shared block, with `view` and `camera:updateParameters` for a block of the camera. |
| `The parameters "<collection>" of the scene hold no "<name>", which the shader "<shader>" reads. Set it with "graphics3d.setParameters".` | Raised by the first draw of a surface whose shared block reads a uniform that its collection lacks, with `view` and `camera:updateParameters` for a block of the camera. |
| `The uniform "<name>" of the shader "<shader>" takes <count> numbers, but the parameters "<collection>" of the scene give it <count>.` | Raised by the first draw of a surface whose collection gives a uniform another count of numbers, with `view` for a block of the camera. |
| `A wind needs finite numbers, a strength and a frequency of 0 or more, a gust strength and a flutter from 0 to 1 and a gust length above 0.` | Raised by `graphics3d.setSceneWind`, as its section explains. |
| `A bender of a wind needs a finite center and a radius of 0 or more.` | Raised by `graphics3d.setSceneWind`, as its section explains. |
| `A wind takes at most 16 benders, not <count>.` | Raised by `graphics3d.setSceneWind` and `graphics3d.shiftWind`, as their sections explain. |
| `A 3D view draws only while the frame draws, such as in the render hook of a scene.` | Raised by `graphics3d.render`, as its section explains. |
| `No tone mapping of 3D views has the name "<name>". Add the tone mapping with "addToneMapping" before a camera names it.` | Raised by `graphics3d.render`, as its section explains. |
| `The tone mapping of 3D views "<name>" is blocked. Unblock its connection before a camera names it.` | Raised by `graphics3d.render`, as its section explains. |
| `A group camera draws from 1 to 16 subcameras.` | Raised by `graphics3d.renderGroup`, as its section explains. |
| `Every subcamera of a group camera must be a camera.` | Raised by `graphics3d.renderGroup`, as its section explains. |
| `A group camera sees for its subcameras through one sight, so it takes no stereo. Give each eye a subcamera of its own.` | Raised by `graphics3d.renderGroup`, as its section explains. |
| `A subcamera of a group camera draws one view, so it takes no stereo. Give each eye a subcamera of its own.` | Raised by `graphics3d.renderGroup`, as its section explains. |
| `The camera of an XR session draws the eyes that the runtime gives, so it takes no stereo.` | Raised by `graphics3d.renderSession`, as its section explains. |
| `The frame of the XR session has more views than the 3D renderer draws.` | Raised by `graphics3d.renderSession`, as its section explains. |
| `The XR runtime "<runtime>" hands images of the graphics API "<api>", while the app draws through "<api>".` | Raised by `graphics3d.renderSession`, as its section explains. |
| `A sprite of 3D needs a flat texture.` | Raised by [Sprite3D](#sprite3d), as its section explains. |
| `The "frame" of a sprite of 3D is a rectangle of its texture or a table with "source", such as a frame of "animation:frameData".` | Raised by [Sprite3D](#sprite3d), as its section explains. |
| `The source of the frame of a sprite of 3D must lie inside its texture.` | Raised by [Sprite3D](#sprite3d), as its section explains. |
| `The offset of the frame of a sprite of 3D must be finite, and its original size and the size of the sprite must be finite numbers of 0 or more.` | Raised by [Sprite3D](#sprite3d), as its section explains. |
| `The "color" of a sprite of 3D must be a color of finite numbers.` | Raised by [Sprite3D](#sprite3d), as its section explains. |
| `The pivot and the rotation of a sprite of 3D must be finite numbers.` | Raised by [Sprite3D](#sprite3d), as its section explains. |
| `The alpha cutoff of a sprite of 3D must be from 0 to 1.` | Raised by [Sprite3D](#sprite3d), as its section explains. |
| `The pixels per meter of a sprite or a text of 3D must be a finite number above 0.` | Raised by [Sprite3D](#sprite3d), as its section explains. |
| `The anchor of a text of 3D must be finite.` | Raised by [Text3D](#text3d), as its section explains. |
| `The "color" of a text of 3D must be a color of finite numbers.` | Raised by [Text3D](#text3d), as its section explains. |
| `The "<option>" of the style of a text of 3D must be a color of finite numbers.` | Raised by [Text3D](#text3d) for each color of its style. |
| `A text along a path stays on its curve, so it faces no camera and keeps no size on the screen.` | Raised by [Text3D](#text3d), as its section explains. |
| `The style of a text of 3D takes no anchor, rotation, scale or pixel snap. Use the anchor and the transform of the text instead.` | Raised by [Text3D](#text3d), as its section explains. |
| `Text in the world needs the plugin "haylen.text". Take it out of "engine.remove" in "haylen.json" to use it.` | Raised by `world:addText`, as its section explains. |
| `This part belongs to another render world. Remove it from the world that you added it to.` | Raised by `world:remove`, as its section explains. |
| `The width of the lines of 3D must be a finite number of 0 or more.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The miter limit of the lines of 3D must be a finite number of 1 or more.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The dashes of the lines of 3D are at most 8 lengths, or 3 for an odd count, which repeats twice.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The dashes of the lines of 3D must be finite numbers of 0 or more, at least one of them above 0, and their offset a finite number.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The dash offset of the lines of 3D must be a finite number.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The "color" of the lines of 3D must be a color of finite numbers.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The render order of lines or points of 3D must be from <least> to <most>.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The positions of the lines of 3D must be finite.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The "colors" of the lines of 3D must be colors of finite numbers.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The widths of the lines of 3D must be finite numbers of 0 or more.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The <list> of the lines of 3D are <count> for <count> positions. Give one for each point, or none.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The "starts" of the lines of 3D count the points from 1.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The "starts" of the lines of 3D must begin at the first point and rise from line to line within the points.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The lines of 3D with "segments" join their points in pairs, so they take an even count of points and neither "closed" nor "starts".` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The list "<list>" holds <count> entries, which is fewer than the "count" of <count>.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The float buffer of "<list>" holds <count> numbers, where each entry takes <count>. Give a buffer with every entry, and how many of them count as "count" when it holds room for more.` | Raised by [Lines3D](#lines3d), as its section explains. |
| `The size of the points of 3D must be a finite number of 0 or more.` | Raised by [Points3D](#points3d), as its section explains. |
| `The "color" of the points of 3D must be a color of finite numbers.` | Raised by [Points3D](#points3d), as its section explains. |
| `The rotation of the points of 3D must be a finite number.` | Raised by [Points3D](#points3d), as its section explains. |
| `The points of 3D take a flat texture.` | Raised by [Points3D](#points3d), as its section explains. |
| `The positions of the points of 3D must be finite.` | Raised by [Points3D](#points3d), as its section explains. |
| `The "colors" of the points of 3D must be colors of finite numbers.` | Raised by [Points3D](#points3d), as its section explains. |
| `The sizes of the points of 3D must be finite numbers of 0 or more.` | Raised by [Points3D](#points3d), as its section explains. |
| `The rotations of the points of 3D must be finite numbers.` | Raised by [Points3D](#points3d), as its section explains. |
| `The <list> of the points of 3D are <count> for <count> positions. Give one for each point, or none.` | Raised by [Points3D](#points3d), as its section explains. |
| `Lines with "data" share everything about the points of others, so they take no "<option>" of their own.` | Raised by `world:addLines`, as its section explains. |
| `Points with "data" share everything about the points of others, so they take no "<option>" of their own.` | Raised by `world:addPoints`, as its section explains. |
| `The lines of a node need a component of the type "lines3d".` | Raised by `graphics3d.setLineData`, as its section explains. |
| `The points of a node need a component of the type "points3d".` | Raised by `graphics3d.setPointData`, as its section explains. |
| `The transfer function of a volume needs at least one point with a value and a color.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The values of the points of a transfer function must run from 0 to 1 in their order.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `A color of a volume needs finite numbers of 0 or more and an alpha from 0 to 1.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The window of a volume needs two finite values of its data, the second one above the first.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The crop of a volume is a box inside the one from 0 to 1, in shares of the sides of the volume.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The amount and the gain of the noise of a volume must be from 0 to 1.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The noise of a volume needs a finite frequency above 0 and a finite speed.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The noise of a volume has from 1 to 8 octaves.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The density of a volume must be a finite number of 0 or more.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The size of a volume must be three finite numbers of meters above 0. Leave it out for a longest side of one meter.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The emission of a volume must be a finite number of 0 or more.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `A volume needs a step size above 0 and from 1 to 1024 steps at most.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The render order of a volume must be from <least> to <most>.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `The volume has <width> by <height> by <depth> values, but this device holds at most <count> along each side. Make the volume of fewer values.` | Raised by [Volume3D](#volume3d), as its section explains. |
| `A volume needs either its "values", a list or a float buffer with one number for each cell, or its "bytes", a string or a data view with one byte for each cell.` | Raised by [VolumeData3D](#volumedata3d), as its section explains. |
| `A volume needs from 1 to 65535 values along each side, not <width> by <height> by <depth>.` | Raised by [VolumeData3D](#volumedata3d), as its section explains. |
| `A volume of <width> by <height> by <depth> takes <count> values, not <count>.` | Raised by [VolumeData3D](#volumedata3d), as its section explains. |
| `The values of a volume must be finite numbers from -65504 to 65504.` | Raised by [VolumeData3D](#volumedata3d), as its section explains. |
| `The function "data:update" needs the new "values", a list or a float buffer with one number for each cell of the box.` | Raised by `data:update`, as its section explains. |
| `The box of values reaches past the volume, which has <width> by <height> by <depth> of them.` | Raised by `data:update`, as its section explains. |
| `A volume needs its values in "data", which "graphics3d.newVolumeData" makes and the asset type "volume3d" loads.` | Raised by `world:addVolume`, as its section explains. |
| `The volume of a node needs a component of the type "volume3d".` | Raised by `graphics3d.setVolumeData`, as its section explains. |
| `The transfer function of a "volume3d" component needs one color in "transferColors" for each value in "transferValues".` | Raised by the [volume component](#the-volume-component), as its section explains. |
| `The file "<file>" holds no volume of one number for each cell. Save it as a KTX2 file of a 3D texture in the format "r8", "r16Float" or "r32Float".` | Raised by a load of a `volume3d` asset from any other image. |
| `The file "<file>" holds a volume with values that are not finite numbers from -65504 to 65504. Scale its values into that range and save it again.` | Raised by a load of a `volume3d` asset whose values a volume cannot hold. |
| `The point cloud of a node needs a component of the type "pointCloud3d".` | Raised by `graphics3d.setPointCloudData`, as its section explains. |
| `The most points that the point clouds draw must be from 10000 to 100000000.` | Raised by `graphics3d.setMaxPoints`, as its section explains. |
| `A point cloud needs its points in "data", which "graphics3d.newPointCloudData" makes and the clouds of a model hold.` | Raised by `world:addPointCloud`, as its section explains. |
| `The gap between the points of a point cloud must be a finite number of pixels above 0.` | Raised by [PointCloud3D](#pointcloud3d), as its section explains. |
| `The size of the points of a point cloud must be a finite number above 0. Leave it out for points as wide as the gaps between them.` | Raised by [PointCloud3D](#pointcloud3d), as its section explains. |
| `The "color" of a point cloud must be a color of finite numbers.` | Raised by [PointCloud3D](#pointcloud3d), as its section explains. |
| `A point cloud needs at least one point.` | Raised by [PointCloudData3D](#pointclouddata3d), as its section explains. |
| `A point cloud holds at most 134217728 points, and this one has <count>.` | Raised by [PointCloudData3D](#pointclouddata3d), as its section explains. |
| `The points of a point cloud must be finite numbers.` | Raised by [PointCloudData3D](#pointclouddata3d), as its section explains. |
| `The points of this cloud split into more than <count> parts, the most that one point cloud holds. Split the cloud into several clouds with fewer points.` | Raised by [PointCloudData3D](#pointclouddata3d), as its section explains. |
| `The "colors" of the point clouds of 3D must be colors of finite numbers.` | Raised by [PointCloudData3D](#pointclouddata3d), as its section explains. |
| `The colors of the point clouds of 3D are <count> for <count> positions. Give one for each point, or none.` | Raised by [PointCloudData3D](#pointclouddata3d), as its section explains. |
| `The normals of the point clouds of 3D are <count> for <count> positions. Give one for each point, or none.` | Raised by [PointCloudData3D](#pointclouddata3d), as its section explains. |
| `The strength of the eye-dome lighting must be a number from 0 to 10.` | Raised by [EyeDome3D](#eyedome3d), as its section explains. |
| `The radius of the eye-dome lighting must be above 0 and at most 16 points.` | Raised by [EyeDome3D](#eyedome3d), as its section explains. |
| `A panel of GUIs in the world needs the plugin "haylen.ui". Take it out of "engine.remove" in "haylen.json" to use it.` | Raised by `world:addGuiPanel`, as its section explains. |
| `The size of a panel of the world must be two finite numbers of meters above 0.` | Raised by [GuiPanel3D](#guipanel3d), as its section explains. |
| `The radius of a panel of the world must be a finite number of meters, 0 for a flat panel, whose whole turn is at least as long as the width of the panel.` | Raised by [GuiPanel3D](#guipanel3d), as its section explains. |
| `The units per meter of a panel of the world must be a finite number above 0.` | Raised by [GuiPanel3D](#guipanel3d), as its section explains. |
| `The resolution of a panel of the world, the pixels in a unit of the UI, must be a finite number above 0, or 0 for the pixels that the views show.` | Raised by [GuiPanel3D](#guipanel3d), as its section explains. |
| `The longest side of the image of a panel of the world must be from 1 to <count> pixels.` | Raised by [GuiPanel3D](#guipanel3d), as its section explains. |
| `The render order of a panel of the world must be from <least> to <most>.` | Raised by [GuiPanel3D](#guipanel3d), as its section explains. |
| `The "<option>" of a panel of the world must be a color of finite numbers.` | Raised by [GuiPanel3D](#guipanel3d) for its `color` and its `clearColor`. |
| `A panel of the world that bends away from the viewer has no layer of XR. Give it a curve radius of 0 or above.` | Raised by `panel:updateLayer`, as its section explains. |
| `The component is no "guiPanel3d" component.` | Raised by `graphics3d.guiPanel`, as its section explains. |
| `The captions of a world need the plugin "haylen.ui". Take it out of "engine.remove" in "haylen.json" to use them.` | Raised by `world:addCaptions`, as its section explains. |
| `The point of the captions of a world must be of finite numbers.` | Raised by [Captions3D](#captions3d), as its section explains. |
| `The distance of the captions of a world must be a finite number of meters above 0.` | Raised by [Captions3D](#captions3d), as its section explains. |
| `The elevation of the captions of a world must be an angle within a quarter turn, in radians.` | Raised by [Captions3D](#captions3d), as its section explains. |
| `The width of the captions of a world must be an angle from 0.1 to 2 radians.` | Raised by [Captions3D](#captions3d), as its section explains. |
| `The slack and the time to follow of the captions of a world must be finite numbers of 0 or more.` | Raised by [Captions3D](#captions3d), as its section explains. |
| `A caption needs a text.` | Raised by `captions:show`, as its section explains. |
| `The duration of a caption must be a finite number of seconds of 0 or more.` | Raised by `captions:show`, as its section explains. |
| `These captions of a world ended with their owner or with the app. Add new ones to the world.` | Raised by `captions:show`, as its section explains. |
| `A text path of 3D follows a curve of "haylen.math", such as one of "spline3d", "curvePath3d" or "helix".` | Raised by `graphics3d.newTextPath`, as its section explains. |
| `The offset of the path of a text of 3D must be a finite number of meters.` | Raised by [TextPath3D](#textpath3d), as its section explains. |
| `The distance of a text of 3D from its path must be a finite number of meters.` | Raised by [TextPath3D](#textpath3d), as its section explains. |
| `A texture of a node needs a component of the type "sprite3d" or "points3d".` | Raised by `graphics3d.setTexture`, as its section explains. |
| `A font of a node needs a component of the type "text3d".` | Raised by `graphics3d.setFont`, as its section explains. |
| `The point that a 3D anchor follows must be finite.` | Raised by [Anchor3D](#anchor3d), as its section explains. |
| `The width of the leader of a 3D anchor must be a finite number above 0.` | Raised by [Anchor3D](#anchor3d), as its section explains. |
| `The "leader.color" of a 3D anchor must be a color of finite numbers.` | Raised by [Anchor3D](#anchor3d), as its section explains. |
| `The offset and the pivot of a 3D anchor must be finite.` | Raised by [Anchor3D](#anchor3d), as its section explains. |
| `The scale distance of a 3D anchor must be a finite number of meters of at least 0.` | Raised by [Anchor3D](#anchor3d), as its section explains. |
| `The minimum and maximum scales of a 3D anchor must be finite numbers above 0, the minimum no larger than the maximum.` | Raised by [Anchor3D](#anchor3d), as its section explains. |
| `The fade time and the occlusion radius of a 3D anchor must be finite numbers of at least 0.` | Raised by [Anchor3D](#anchor3d), as its section explains. |
| `bad argument #2 to 'newAnchor' (Vec3, Node3D or MeshInstance3D expected, got <type>)` | Raised by [Anchor3D](#anchor3d), as its section explains. |
| `The transform of a gizmo needs finite numbers.` | Raised by [Gizmo3D](#gizmo3d), as its section explains. |
| `The scale of the transform of a gizmo cannot be 0 on an axis.` | Raised by [Gizmo3D](#gizmo3d), as its section explains. |
| `A gizmo needs at least one of the modes "move", "rotate" and "scale".` | Raised by [Gizmo3D](#gizmo3d), as its section explains. |
| `A gizmo shows only a mode that it offers.` | Raised by [Gizmo3D](#gizmo3d), as its section explains. |
| `The size, the reach of the handles and the speed of steering of a gizmo must be finite numbers above 0.` | Raised by [Gizmo3D](#gizmo3d), as its section explains. |
| `The steps of the snapping of a gizmo must be finite numbers of 0 or more.` | Raised by [Gizmo3D](#gizmo3d), as its section explains. |
| `The option "gamepad" of a gizmo counts the gamepads from 1.` | Raised by `gizmo:readInput`, as its section explains. |
| `A point handle of a gizmo needs a name.` | Raised by `gizmo:addPointHandle`, as its section explains. |
| `Another handle of the gizmo takes the name "<name>". Give each handle a name of its own.` | Raised by `gizmo:addPointHandle`, as its section explains. |
| `The direction of a point handle of a gizmo cannot have a length of 0.` | Raised by `gizmo:addPointHandle`, as its section explains. |
| `The radius of a point handle of a gizmo must be a finite number above 0.` | Raised by `gizmo:addPointHandle`, as its section explains. |
| `The "color" of a point handle of a gizmo must be a color of finite numbers.` | Raised by `gizmo:addPointHandle`, as its section explains. |
| `A gizmo handler needs a "name" that no other handle of the gizmo takes.` | Raised by `gizmo:addHandle`, as its section explains. |
| `The "distance" of the gizmo handle "<name>" must return a number of 0 or more, or nil.` | Raised by `gizmo:addHandle`, as its section explains. |
| `The "opacity" of the gizmo handle "<name>" must return a number from 0 to 1.` | Raised by `gizmo:addHandle`, as its section explains. |
| `The gizmo handler "<name>" needs the functions "distance", "drag" and "draw".` | Raised by `gizmo:addHandle`, as its section explains. |
| `The point of a point handle of a gizmo must be finite numbers.` | Raised by [GizmoPointHandle](#gizmopointhandle), as its section explains. |
| `The anchor of a point handle of a gizmo must be finite numbers.` | Raised by [GizmoPointHandle](#gizmopointhandle), as its section explains. |
| `A gizmo context works only while the call of its handler runs. Read what the handler needs during that call.` | Raised by [GizmoContext](#gizmocontext), as its section explains. |
| `The gizmo handed this call of the handler no view.` | Raised by [GizmoContext](#gizmocontext), as its section explains. |
| `The size of a view gizmo must be a finite number above 0.` | Raised by [ViewGizmo3D](#viewgizmo3d), as its section explains. |
| `The margin and the reach of a finger of a view gizmo must be finite numbers of 0 or more.` | Raised by [ViewGizmo3D](#viewgizmo3d), as its section explains. |
| `An effect of 3D views needs a name.` | Raised by `graphics3d.addEffect`, as its section explains. |
| `Another effect of 3D views already has the name "<name>". Give the effect another name.` | Raised by `graphics3d.addEffect`, as its section explains. |
| `A pass of 3D views needs a name.` | Raised by `graphics3d.addPass`, as its section explains. |
| `The option "material" of the pass "<name>" is not a material. Make materials with "graphics3d.newMaterial".` | Raised by `graphics3d.addPass`, as its section explains. |
| `The pass of 3D views "<name>" needs at least one layer of the mesh instances it draws.` | Raised by `graphics3d.addPass`, as its section explains. |
| `Another pass of 3D views already has the name "<name>". Give the pass another name.` | Raised by `graphics3d.addPass`, as its section explains. |
| `A source of picks of 3D views needs a name.` | Raised by `graphics3d.addPickSource`, as its section explains. |
| `Another source of picks of 3D views already has the name "<name>". Give the source of picks another name.` | Raised by `graphics3d.addPickSource`, as its section explains. |
| `The source of picks "<name>" needs a function in "place", which tells where an instance stands.` | Raised by `graphics3d.addPickSource`, as its section explains. |
| `The function "place" of the source of picks "<name>" must return a table with the "transform" of the instance, or nil for an instance that it does not place.` | Fails the frame, as `graphics3d.addPickSource` explains. |
| `The table that "place" of the source of picks "<name>" returns needs a "transform", the matrix of the instance in the space of its parent.` | Fails the frame, as `graphics3d.addPickSource` explains. |
| `The source of picks "<name>" must place an instance by affine matrices, whose last row is 0, 0, 0 and 1. Give the identity matrix as the parent of an instance in the space of the world.` | Fails the frame, as `graphics3d.addPickSource` explains. |
| `A debug drawing of 3D views needs a name, such as "navigation3d".` | Raised by `graphics3d.addDebugDrawer`, as its section explains. |
| `The debug drawing of a view draws only during the call of its drawer. Draw in the function that "graphics3d.addDebugDrawer" calls, or into "graphics3d.debugDraw" anywhere else.` | Raised by [DebugDraw3D](#debugdraw3d), as its section explains. |
| `The option "duration" belongs to "graphics3d.debugDraw". A drawer draws its view again in every frame.` | Raised by [DebugDraw3D](#debugdraw3d), as its section explains. |
| `The offset of the origin of a debug drawing of 3D must be a vector of three finite numbers.` | Raised by [DebugDraw3D](#debugdraw3d), as its section explains. |
| `The option "thickness" of a debug drawing of 3D must be a number of points above 0.` | Raised by [DebugDraw3D](#debugdraw3d), as its section explains. |
| `The option "size" of a label of a debug drawing of 3D must be a number of points above 0.` | Raised by [DebugDraw3D](#debugdraw3d), as its section explains. |
| `A tone mapping of 3D views needs a name.` | Raised by `graphics3d.addToneMapping`, as its section explains. |
| `Another tone mapping of 3D views already has the name "<name>". Give the tone mapping another name.` | Raised by `graphics3d.addToneMapping`, as its section explains. |
| `The shader of the tone mapping of 3D views "<name>" holds no variant of one program with the features of a color table, an automatic exposure, added light, a layer of a pair of eyes and the light of surfaces without tone mapping. Compile a source that includes "haylen/3d/output3d.glsl", which makes the thirty-two variants of a tone mapping.` | Raised by `graphics3d.addToneMapping`, as its section explains. |
| `An antialiasing of 3D views needs a name.` | Raised by `graphics3d.addAntialiasing`, as its section explains. |
| `Another antialiasing of 3D views already has the name "<name>". Give the antialiasing another name.` | Raised by `graphics3d.addAntialiasing`, as its section explains. |
| `Each offset of the jitter of an antialiasing material is a share of a pixel and must be from -0.5 to 0.5 along each axis.` | Raised by `graphics3d.newAntialiasingMaterial`, as its section explains. |
| `The jitter of an antialiasing material holds <count> offsets, and the most that it takes is 64.` | Raised by `graphics3d.newAntialiasingMaterial`, as its section explains. |
| `An effect of the lens of 3D views needs a name.` | Raised by `graphics3d.addPostEffect`, as its section explains. |
| `Another effect of the lens of 3D views already has the name "<name>". Give the effect of the lens another name.` | Raised by `graphics3d.addPostEffect`, as its section explains. |
| `The intensity of light shafts must be a finite number of at least 0.` | Raised by [LightShafts3D](#lightshafts3d), as its section explains. |
| `The radius of light shafts must be a finite share of the height of the view above 0.` | Raised by [LightShafts3D](#lightshafts3d), as its section explains. |
| `The length of light shafts must be a share of the way to the light above 0 and of at most 1.` | Raised by [LightShafts3D](#lightshafts3d), as its section explains. |
| `The shader "<name>" holds no single program, which a post material runs. Compile it from a source that includes "haylen/3d/post3d.glsl" and declares one "@program".` | Raised by `graphics3d.newPostMaterial`, as its section explains. |
| `The shader "<name>" declares the multisampled texture "<texture>", which a post material cannot bind. Declare it as a "texture2D" to sample a texture of the material.` | Raised by `graphics3d.newPostMaterial`, as its section explains. |
| `The shader "<name>" reads the storage buffer "<buffer>", which a post material cannot bind.` | Raised by `graphics3d.newPostMaterial`, as its section explains. |
| `The shader "<name>" declares its texture "<texture>" at binding <binding>, which the library "haylen/3d/post3d.glsl" keeps for the images of the view. Declare the textures of the material from binding 5.` | Raised by `graphics3d.newPostMaterial`, as its section explains. |
| `The shader "<name>" holds no variant of its program "<program>" with the features "<feature>", which pass <number> of a post material draws. Declare the features with "@feature" and the variant with "@variants" in its source.` | Raised by `graphics3d.newPostMaterial`, as its section explains. |
| `The shader "<name>" holds no variant of its program "<program>" with the feature "stereo", which pass <number> of a post material draws for a view of two eyes. Keep the group "[stereo]" in the "@variants" of its program.` | Reaches the error screen when a view of the two eyes of an XR session draws the post material, as the section of `graphics3d.newPostMaterial` explains. |
| `The scale of a pass of a post material divides the size of the view and must be a whole number from 1 to 16.` | Raised by `graphics3d.newPostMaterial`, as its section explains. |
| `The last pass of a post material draws the image of the view, so its scale must be 1.` | Raised by `graphics3d.newPostMaterial`, as its section explains. |
| `The "graphics3d" section of "haylen.json" must be an object, such as {"features": ["shadows"]}.` | The section holds another value. |
| `The value of "graphics3d.features" in "haylen.json" must be a list of the features of 3D the app draws with, such as ["shadows", "materialTextures"], or [] for an app without 3D.` | The key `features` of the section holds another value. |
| `Item <index> of "graphics3d.features" in "haylen.json" must be one of <names>.` | A name of `features` is no feature of 3D. |
| `The feature "<name>" appears twice in "graphics3d.features" in "haylen.json".` | Two names of `features` are equal. |
| `The app draws in 3D, while "graphics3d.features" in "haylen.json" is an empty list, which leaves 3D out of the app. List the features of 3D the app draws with, or remove the key so the app keeps every feature.` | A camera draws a world in an app without 3D. |
| `The surface shader "<name>" of the engine needs <list>, which this draw does not have.` | A surface of [`graphics3d.surfaceShader`](#graphics3dsurfaceshadername) draws with a material, a mesh or an instance that it does not serve, such as fur without the alpha mode `'mask'` or `'hashed'`. The list names what to change. |
| `The shader "<name>" reads the <attribute> of its mesh, which none of its variants takes, so the surface would draw without them. Add "[<feature>]" to its "@variants surface3d" lines.` | A surface shader with [variants of its own](../3d/surfaces.md#variants) reads the vertex colors or the tangents of a mesh and lists `color` or `tangent` in no line. |
| `The draw needs the feature of 3D "<feature>". This app brings no shaders of 3D of its own, so it draws with those of the app "<name>" around it, whose "graphics3d.features" in "haylen.json" does not list the feature. Build this app, so its package holds the shaders that it draws with, or add "<feature>" to "graphics3d.features" of "<name>".` | An app without shaders of 3D that another app [launched or embeds](../platform/embedded-apps.md#the-shaders-of-3d) draws with a feature that the other app leaves out. |
| `The package of the app holds no "<path>", the shaders of 3D that the app draws with, and no app that launched or embeds it brings them. Build the app or run it with "haylen app run", which gives its package the shaders of 3D that "graphics3d.features" in "haylen.json" declares.` | A package that no command of `haylen` built draws in 3D, and no app around it carries the shaders. |
| `The captures of 3D views draw only while the frame draws.` | A capture runs outside the drawing of a frame. |
| `A scene transition of 3D draws only while the frame draws, such as in the render hook of a scene.` | A transition of 3D runs outside the drawing of a frame. |
| `The aspect of the view of a camera must be a finite number above 0.` | A method of [Camera3D](#camera3d) got an aspect of zero or less. |
| `The view of a camera must be a finite number of pixels above 0 on both axes.` | A method of [Camera3D](#camera3d) got a view without a size. |
| `The depth of a point that a camera unprojects must be a finite number of meters.` | `camera:unproject` got a depth that is not finite. |
| `A point of the view of a camera must have finite coordinates.` | A method of [Camera3D](#camera3d) got a point that is not finite. |
| `The settings of the effect "<name>" in "post" are refused. <problem>` | The effect of a plugin refuses its settings in the `post` of a camera. |
| `The settings that the camera gives the effect of the lens "<name>" have no Lua table, since its plugin gives them none.` | A script reads the settings that a plugin set for its own effect. |
| `The camera gives the effect "<name>" settings that it refuses. <problem>` | An effect of the post chain refuses its settings while it draws. |
| `The target of a follow control must be finite.` | The `target` of a follow control is not finite. |
| `The probe of a follow control made in Lua runs only while its "update" runs.` | The `probe` of a follow control is called outside `control:update`. |
| `A submesh of a mesh counts its first index and its material slot from 1.` | A submesh got a place below 1. |
| `The draw range of a mesh counts its first index from 1.` | The draw range of a mesh starts below 1. |
| `An update of the vertices of a mesh counts its first vertex from 1.` | An update of the vertices starts below 1. |
| `An update of the indices of a mesh counts its first index from 1.` | An update of the indices starts below 1. |
| `An update of the vertices of a mesh holds the attributes of the mesh and no other, so "<attribute>" must be <kind>.` | An update has other attributes than the mesh was made with. |
| `An update of <count> indices from the index <first> reaches past the <size> indices of the mesh.` | An update does not fit the mesh. |
| `A mesh holds at most 4294967295 vertices and as many indices.` | A mesh is too large. |
| `Indices of 16 bits reach 65536 vertices, but the mesh has <count>. Give it indices of 32 bits.` | A large mesh asks for indices of 16 bits. |
| `The indices of a mesh pool take 32 bits. Leave the option "indexType" out for a mesh of a pool.` | A mesh of a pool asks for indices of 16 bits. |
| `An update of the vertices of a mesh brings barycentric coordinates, which the mesh lacks. Make the mesh with them, or leave them out of the update.` | An update of a mesh made without barycentric coordinates holds some. |
| `The attributes of a mesh pool take no "barycentric", since the pool holds the coordinates of each mesh that brings some. Leave it out.` | A pool names `barycentric` among its attributes. |
| `The edge angle of the barycentric coordinates of a mesh must be an angle from 0 to pi radians.` | Raised by `meshTools.addBarycentrics` and by a load of a model with `barycentrics`. |
| `An impostor shows a model at rest, so a mesh with a skin or morph targets takes none as a level of detail.` | Raised by `meshTools.addImpostorLevel`. |
| `The level of an impostor needs a mesh with normals and texture coordinates, which its quad draws with.` | Raised by `meshTools.addImpostorLevel`. |
| `The last level of detail of this mesh draws nothing, so an impostor after it never shows. Add the impostor before that level.` | Raised by `meshTools.addImpostorLevel`. |
| `The screen size of the level of an impostor must lie above 0 and below the screen size of the level before it, and below 1.` | Raised by `meshTools.addImpostorLevel`. |
| `The contour normals hold <count> vertices, while the mesh has <size>.` | The contour normals of a mesh do not match its vertices. |
| `The attribute "<attribute>" of a mesh and its positions differ in count, <count> against <size>. Give it one value for each vertex, or none.` | An attribute of a mesh does not match its positions. |
| `The attribute "<attribute>" of a mesh holds a number that is not finite at vertex <index>.` | A value of an attribute is not finite. |
| `The morph target "<name>" of a mesh moves <count> <attribute> of a mesh of <size> vertices. Give it one offset for each vertex, or none.` | A morph target does not match the vertices of its mesh. |
| `The levels of detail of a mesh must have screen sizes from 0 to below 1, each below the one before it.` | The levels of a mesh are out of order or out of range. |
| `The smoothing angle of the normals of a mesh must be an angle from 0 to pi radians.` | The angle of the normals of a mesh is out of range. |
| `The submesh <index> of a mesh must start at a whole triangle and take whole triangles.` | The range of a submesh does not divide by three. |
| `The submesh <index> of a mesh takes indices past the end of its <count> indices.` | The range of a submesh passes the indices of its mesh. |
| `A mesh that keeps a shadow volume must be closed, but an edge of it borders one triangle alone.` | A mesh with a shadow volume has a hole. |
| `A mesh that keeps a shadow volume must be closed, but an edge of it joins more than two triangles.` | Two parts of a mesh with a shadow volume share an edge. |
| `A mesh that keeps a shadow volume must face one way, but two of its triangles run the same way along their edge.` | The triangles of a mesh with a shadow volume wind in different directions. |
| `A skinned or morphed 3D mesh of <count> vertices casts shadows, while this device bends at most <limit> vertices of a mesh for its shadows. Split the mesh into smaller meshes.` | A character is too large for the images of the device. |
| `The skinned and morphed instances of a 3D world hold <count> vertices, past the <limit> that this device bends for their shadows. Draw fewer of them in one world, or give their meshes fewer vertices.` | A world draws too many characters that cast shadows. |
| `The palettes and the morph weights of the skinned and morphed instances of a 3D world take <rows> rows of <size> texels, past the <limit> rows of the images of this device. Draw fewer of them in one world, or give their meshes fewer joints and morph targets.` | A world draws too many characters. |
| `The value of "<key>" must be a list of materials.` | The `materials` of a mesh instance or of a mesh component hold another value. |
| `The material <index> of a mesh instance is empty, so make each material before the instance takes it.` | A material of the list of an instance is none. |
| `The matrices of the palette of a mesh instance must hold finite numbers.` | The palette of a skinned instance is not finite. |
| `The palette of a mesh instance takes <count> floats for each joint, while <size> were given.` | The buffer of the palette of an instance has another size. |
| `A mesh instance that draws a cloud of splats takes no batch. Draw each cloud with an instance of its own.` | A batch is given to an instance of splats. |
| `A mesh instance that draws a cloud of splats draws no outline, since its splats cover no surface whose edge the outline follows.` | An outline is given to an instance of splats. |
| `A mesh component that draws a cloud of splats takes no copies. Draw each cloud with a component of its own.` | Copies are given to a `mesh3d` component of splats. |
| `A skinned mesh takes its pose from an animator, which the plugin "haylen.animation3d" holds. Keep that plugin in the "engine" section of "haylen.json".` | A `mesh3d` component draws a skinned mesh in an app that removed the animation. |
| `The render order of a sprite or a text of 3D must be from <least> to <most>.` | The render order of a sprite or of a text is out of range. |
| `The path of a text of 3D must cover a finite length above 0.` | The path that a text follows is a single point. |
| `The visibility of a 3D anchor is a share from 0 to 1.` | The visibility that hides an anchor is out of range. |
| `The surface shader "<name>" declares the multisampled texture "<texture>", which no material binds. Declare it as a "texture2D" to sample a texture of the material.` | A material takes a surface shader with a multisampled texture. |
| `The surface shader "<name>" reads the storage buffer "<buffer>", which no material binds. A material reads only the storage buffers of the shader library, while a renderer of a plugin draws a shader with storage buffers of its own and binds them through the graphics device.` | A material takes a surface shader with a storage buffer of its own. |
| `The material file "<path>" makes no material. <problem>` | A `.material` file breaks a rule of [Material3D](#material3d), which `<problem>` names. |
| `The values that the camera gives the post material of the shader "<name>" are for another shader.` | A camera takes the values of one post material for another. |
| `This model holds nothing. Load a model with the asset type "model3d" or make one from its meshes.` | A model that never loaded is used. |
| `The cloud of splats is empty. Make one from its splats or load a ".spz" file.` | A cloud that never loaded is used. |
| `The primitive <index> of mesh <mesh> of the glTF file "<path>" has no positions, so it draws nothing. Export the model again from the tool that made it, so it follows glTF 2.0.` | A primitive of a file lacks the attribute `POSITION`. |
| `The primitive <index> of mesh <mesh> of the glTF file "<path>" has no joints, while a skin bends its mesh. Export the model again from the tool that made it, so it follows glTF 2.0.` | A node with a skin draws a mesh without joints. |
| `The primitives of the <mesh> hold different counts of morph targets. Export the model again from the tool that made it, so it follows glTF 2.0.` | The primitives of one mesh of a file disagree on their targets. |
| `The primitive of slot <index> of the <mesh> has no joints, while the other primitives of its skinned mesh have them. Export the model again from the tool that made it, so it follows glTF 2.0.` | Some primitives of a skinned mesh of a file lack joints. |
| `The mesh <index> of the <level> draws no triangles, so its level draws nothing. Give every level a mesh of triangles.` | A level of detail of a file holds points or lines. |
| `The node <node> of the glTF file "<path>" places <count> copies of its mesh, more than the <limit> that one batch draws. Split the copies over several nodes.` | A node with `EXT_mesh_gpu_instancing` holds too many copies. |
| `The node <node> of the glTF file "<path>" is a level of detail of node <first> without a mesh. Give the node with the levels of "MSFT_lod" and each of its levels a mesh, since the levels of a node are the levels of its mesh.` | A level of `MSFT_lod` has no mesh. |
| `The node <node> of the glTF file "<path>" is a lower level of detail of node <first> with children, copies, a camera, a light or another skin. Keep only a mesh with the skin of node <first> on it, since its mesh takes the place of the mesh of that node.` | A level of `MSFT_lod` holds more than a mesh. |
| `The image <index> of the glTF file "<path>" is a face of an image-based light whose faces are squares of <size> pixels, but it is <width> by <height> pixels. Make the faces of the light in the tool that made the file again.` | A face of `EXT_lights_image_based` has another size. |
| `The KTX2 image <index> of the glTF file "<path>" is a map of a layer of a material, the picture of a texture before its video plays or an image that a procedural graph reads, which takes the pixels of one flat image of low dynamic range. Give it a PNG, JPEG or WebP image, or a KTX2 image of ETC1S or UASTC, in the tool that made the file.` | A map of a material layer, such as that of a clearcoat, the image of a texture with a video or an image that a procedural graph reads is a KTX2 image of another kind. |
| `The gaussian splats of mesh <mesh> of the glTF file "<path>" lie in two color spaces, which one cloud of a mesh does not draw. Export every primitive of splats of the mesh in one color space.` | The primitives of splats of a mesh disagree on their color space. |
| `The gaussian splats of mesh <mesh> of the glTF file "<path>" do not draw. <problem>` | The splats of a file break a rule of [Splats3D](#splats3d), which `<problem>` names. |
| `The compressed gaussian splats of mesh <mesh> of the glTF file "<path>" are <count>, while the attributes of their primitive hold <size> vertices. Export the model again from the tool that made it.` | The compressed splats of a file do not match their attributes. |
| `A primitive of gaussian splats of the glTF file "<path>" names the point <index> past its <count> vertices. Export the model again from the tool that made it, so it follows glTF 2.0.` | The indices of a primitive of splats pass its vertices. |
| `A clip keys "<target>" with the track "<property>", which takes the pointer of a property of a material of a glTF file, such as "/materials/0/pbrMetallicRoughness/baseColorFactor".` | A track of a clip made in code animates a material by another name. |
| `A clip animates a material of a model on a node that is no root of a copy of a model that lives. Play the clips of a model on the animator of the copy that "instantiate" places.` | A clip that animates materials plays on another animator. |
| `A clip animates material <index> of the model "<name>", which has <count> materials. Export the model again from the tool that made it, so its animations name its own materials.` | A clip names a material that its model lacks. |
| `The model view could not show the model "<path>". <problem>` | Reported by a [model view](../ui/ui.md) of the UI whose model does not load. |
| `The event "<id>" has no value "<name>". Name its values by the "id" of its "sockets".` | `behavior:emit` gives a value that the event lacks. |
| `The behavior graph "<graph>" has no variable "<name>". Pick one of the names of its variables.` | `behavior:variable` or `behavior:setVariable` names a variable that the graph lacks. |
| `The pointer "<pointer>" names no property of the model "<name>".` | `behavior:property` or `behavior:setProperty` got a pointer to nothing. |
| `The IES file "<path>" <problem>.` | An IES profile does not load, and `<problem>` says what breaks the format, such as a count of angles that is not a whole number. |
| `The vertex animation is empty. Load one from a file or make one of its data first.` | A vertex animation that never loaded is used. |
| `The vertex animation has <count> clips and none at the place <index>.` | A clip of a vertex animation is asked for past the last one. |
| `The controllers of XR update once in a frame, never from a listener of their rays.` | A listener of the rays of the controllers updates them. |
| `The vertex animation has no such clip or vertex.` | `data:sample` got a clip or a vertex past the last one. |
| `A vertex animation samples at a finite number of seconds.` | `data:sample` got a time that is not finite. |
| `The function "probe" of a camera control returns a distance or nil, and it returned a value of the type "<type>".` | The `probe` of a [follow control](#graphics3dnewfollowcontrolcamera-options) returned another value. |
| `The drawing of bounds takes an instance of a render world or a node of a 3D tree.` | The method `draw:bounds` of a [`DebugDraw3D`](#debugdraw3d) got another value. |
| `The option "aspect" of the drawing of a camera must be the width of its view divided by its height, a number above 0.` | The option `aspect` of `draw:camera` is out of range. |
| `The drawing of a tree takes an octree, a BVH, an AABB tree or the BVH of a mesh of "haylen.spatial3d".` | The method `draw:tree` got another value. |
| `The option "<option>" maps names to values, while it holds a key that is no name.` | The `inputs` of a node of a [material graph](#materialgraph3d), or the inputs or outputs of a subgraph, are a list instead of a table by name. |
| `The function that describes the sockets of the operation "<name>" returns a table or nil, and it returned a value of the type "<type>".` | The function `sockets` of a behavior operation returned another value. |
| `The "draw" of the gizmo handle "<name>" must return a list of pieces, or nil.` | The function `draw` of a handle of [`gizmo:addHandle`](#gizmoaddhandlehandler) returned another value. |
| `Each piece that the "draw" of a gizmo handle returns must be a table with its "shape", "transform", "color" and "tube".` | The list that the function `draw` of a handle returned holds a value that is not a table. |
