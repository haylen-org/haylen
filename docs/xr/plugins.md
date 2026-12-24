# 🧩 XR in plugins

This page covers how a plugin grows XR: a runtime of its own, such as the augmented reality of a phone, and the extensions that add features to the sessions of every runtime, such as features that a permission guards. It also shows how a plugin of any language opens a session.

## Runtimes of plugins

A plugin adds a runtime through the registry `haylen.xr.Runtimes` of the plugin contract, in C, C++ or Lua. In C++ the runtime derives `xr::RuntimeProvider` and its sessions derive `xr::SessionProvider`. A runtime answers `getSupport` once through its callback, opens a session in the state `idle` and reports every later state through the callback of the session on the frame thread. Its first state after `idle` answers the request, and the kinds `denied`, `unsupported` and `failed` of the event of a session refuse the request with the message of the runtime. The session publishes what the runtime tracks through the `xr::TrackingClient` that `open` hands it, with `setHand`, `setPlane`, `setMesh` and `setAnchor` and their `remove` calls, under numbers of its own, and the engine gives each a number of the app. A runtime that tracks no anchors answers `addAnchor` with `unsupported`, and the engine keeps the anchors of the app itself. A runtime of augmented reality also publishes the image of its camera with `setCamera` or `setCameraPixels`, the light it estimates with `setLight`, the depth of the room with `setDepth` and the hits of the hit tests of the app with `setHits`, and answers `addHitTest` and `removeHitTest`, as the [guide of augmented reality](augmented-reality.md#a-runtime-of-a-plugin) explains.

```cpp
class HeadsetRuntime final : public haylen::xr::RuntimeProvider {
  public:
    std::string_view getName() noexcept override {
        return "headset";
    }

    void getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) override {
        const haylen::core::ContractCallback answer(done);
        const auto state = mode == haylen::xr::RuntimeClient::Mode::ImmersiveVr ? haylen::xr::RuntimeClient::SupportState::Granted : haylen::xr::RuntimeClient::SupportState::Unsupported;
        answer.invoke(haylen::xr::RuntimeClient::Support::toC({.state = state}).header);
    }

    haylen::xr::SessionClient open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) override;
};
```

The plugin adds it once it starts, under an owner of `haylen.core.Lifetimes`, so the runtime leaves when the plugin ends that owner. A runtime that leaves ends the sessions that it opened. The engine releases each one while the runtime still lives, and the app hears the state `ended`.

```cpp
owner = engine.getClient<haylen::core::LifetimesClient>().create({});
handle = engine.getClient<haylen::xr::RuntimesClient>().add(headset.getClient(), owner);
```

## Extensions

An extension of XR adds to the runtimes what they do not track themselves, such as the hands, the body or the face that a camera sees, the planes of a vendor or the persistent anchors of a cloud service, without being a runtime of its own. A plugin adds it through the registry `haylen.xr.Extensions` of the plugin contract, in C, C++ or Lua. When a session opens, the engine asks every extension for the features that it needs of the runtime with `listFeatures`, each required or optional, and joins them to the features of the app. Once the session opens, it calls `start` with the session and an `xr::TrackingClient` of the extension, `update` in every frame once the runtime predicted it, and `stop` when the session or the extension ends, which takes out everything that it published. An extension that throws in a frame leaves the session, and the app sees its sentence as an error of the engine.

An extension reaches the objects of the runtime through `getNative` of the session, which answers the handle of a name that the runtime documents, such as the session and the instance of the system, and `notFound` for a name that it does not know. The runtime `openXr` hands out the instance, the session and the space of OpenXR, as the [OpenXR guide](openxr.md#objects-for-plugins) lists. The runtimes `inline` and `simulator` and the runtime `webXr` hand out none, since a page reaches WebXR through `context.xr` of its web module.

```cpp
class PlanesExtension final : public haylen::xr::ExtensionProvider {
  public:
    std::string_view getName() noexcept override {
        return "planes";
    }

    void listFeatures(std::string_view, haylen::xr::RuntimeClient::Mode, HaylenSink features) noexcept override {
        const HaylenXrExtensionFeature planes = haylen::xr::ExtensionClient::Feature::toC({.name = "planeDetection", .required = false});
        features.write(features.user, &planes);
    }

    void start(haylen::xr::SessionClient session, haylen::xr::TrackingClient published) override {
        tracking = published;
    }

    void update(haylen::xr::SessionClient, const haylen::xr::SessionClient::Frame&) override {
        tracking->setPlane({.id = 1, .pose = floorPose, .alignment = haylen::xr::TrackingClient::PlaneAlignment::Horizontal, .label = "floor"}, floorOutline);
    }

    void stop(haylen::xr::SessionClient) noexcept override {
        tracking.reset();
    }

  private:
    std::optional<haylen::xr::TrackingClient> tracking;
};
```

The plugin adds it once it starts, under an owner, as it adds a runtime.

```cpp
handle = engine.getClient<haylen::xr::ExtensionsClient>().add(planes.getClient(), owner);
```

## Sessions from plugins

A plugin opens a session of XR through the service `haylen.xr.Sessions` of the plugin contract, such as a kit of doors that take the player into a headset or a language runtime. The call `getSupport` asks the runtimes for a mode as [`xr.sessionSupportAsync`](../lua-api/xr.md#xrsessionsupportasyncmode-options) does, and `open` asks for the session under an owner, which ends the session when it ends. Both answer once through their callback on the frame thread.

```c
static HaylenResult hearSession(void* user, const HaylenStruct* arguments, HaylenError* error) {
    PortalState* state = (PortalState*)user;
    const HaylenXrSessionsOpened* opened = (const HaylenXrSessionsOpened*)arguments;
    (void)error;
    if (opened->outcome == HAYLEN_XR_SESSIONS_OUTCOME_OPENED) {
        state->session = opened->session;
    } else {
        showSentence(state, opened->message);
    }

    return HAYLEN_RESULT_OK;
}

static HaylenResult enterHeadset(PortalState* state, HaylenError* error) {
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenCallback opened = {hearSession, state, NULL};
    const HaylenXrSessionsOptions options = {
        .header.type = HAYLEN_XR_SESSIONS_OPTIONS_TYPE,
        .mode = HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_VR,
        .hasSpace = true,
        .space = HAYLEN_XR_SESSION_SPACE_LOCAL_FLOOR,
    };
    return sessions->open(state->sessions.self, &options, state->owner, opened, error);
}
```

The outcome is `opened` with the handle of the session, `denied` when the person or the system refused the mode, `unsupported` when no runtime has the mode or a feature that the session needs, or `failed`, each with the sentence that says why. A second immersive session fails at once with `invalid`, since the person sees one immersive world at a time. A browser opens an immersive session only inside a gesture of the person, so a plugin asks for one from the press of a button.

While the session runs, `getFrame` and `getView` answer the frame that the app updates, and `locate` tells where a space is, such as the head of the person as the space `viewer`. A plugin that moves something with the head reads it in the stage `haylen.stage.update`. The call `list` writes every session of the app, those of scripts too, and `close` ends one. A session that ended is `stale`, and the bus tells of every change of its state as the event `XrSessionStateChanged`. An [extension](#extensions) of the plugin receives the session itself, to add layers and to publish what it tracks.

A plugin also reads what the session [tracks](input.md#hands-planes-meshes-and-anchors), whoever found it, in the frame that the app updates:

| Call | What it gives |
| --- | --- |
| `listInputs` | The controllers, hands, gazes and fingers with their rays, grips, buttons and sticks. |
| `readBounds` | The outline of the area that the person walks in. |
| `readHands` | Both hands with their pinch and their ray, and the 26 joints of each. |
| `readBody` | Whether the body is tracked, and its 22 joints. |
| `readFace` | Where the head is, how sure the runtime is of the face, and the 52 expressions. |
| `listPlanes` | The floor, the walls and the tables with their outlines and labels. |
| `listSceneMeshes`, `readSceneMesh` | The meshes of the room with their revisions, and the triangles of one of them. |
| `listAnchors` | The anchors of the app, of the runtime and of the extensions. |

The large sets cross in one call into memory of the plugin, a [data view](../platform/platform-bridge.md) that it makes once and fills in every frame, so reading them allocates nothing. A view that is too small fails with `invalid` and stays as it was, and a null view of the hands, the body, the face and the bounds leaves the set out. A joint takes nine floats: 1 for a tracked joint or 0, its position, its turn as `x`, `y`, `z` and `w`, and its radius, or its confidence in the body. The `revision` of a mesh grows when it changes, so a plugin reads the triangles again only then.

```c
enum { JOINT_FLOATS = 9, RIGHT_INDEX_TIP = 36 };

static HaylenResult findFingertip(PortalState* state, HaylenVec3* tip, HaylenError* error) {
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenPlatformDataViewsTable* views = (const HaylenPlatformDataViewsTable*)state->views.table;
    HaylenXrSessionsHands hands = {.header.type = HAYLEN_XR_SESSIONS_HANDS_TYPE};
    HaylenBytes joints;
    HaylenResult result = sessions->readHands(state->sessions.self, state->session, state->joints, &hands, error);
    if (result == HAYLEN_RESULT_OK) {
        result = views->read(state->views.self, state->joints, &joints, error);
    }

    if (result == HAYLEN_RESULT_OK && hands.right.tracked) {
        memcpy(tip, (const float*)joints.data + RIGHT_INDEX_TIP * JOINT_FLOATS + 1, sizeof *tip);
    }

    return result;
}
```

A session of [augmented reality](augmented-reality.md) also gives a plugin what a tool that measures a room or places a product in it needs:

| Call | What it does |
| --- | --- |
| `addHitTest`, `readHits`, `removeHitTest` | Casts a ray into the world in every frame, and gives the places that it meets, the nearest first, each with its distance and its plane. |
| `addAnchor`, `removeAnchor` | Fixes a place to the world, such as the end of a measure, under the number that `listAnchors` gives. |
| `getLight` | The light from every side, the strongest light and the nine harmonics that the runtime estimates. |
| `listDepths`, `readDepth`, `getDistance` | The images of the depth of the room, all distances of one of them in one call, and the distance at one point of a view. |
| `listCameras`, `getCameraTexture` | The cameras behind the views, and the texture of one of them. |
| `requestModels`, `listModels`, `listModelNodes`, `getModelData` | The models of the controllers with the parts that move, and the file of one of them, a binary file of glTF. |

The hit tests, the anchors and the texture of a camera end with the owner that the plugin names. The texture is one of `haylen.graphics.Textures`, so its pixels stay on the GPU. It shows the newest image in every frame, so a plugin asks for it once and keeps no image of an earlier frame.

This plugin lays the start of a measure on the floor, at the nearest place that the ray of its hit test meets:

```c
static void seeHit(void* user, const void* item) {
    RulerState* state = (RulerState*)user;
    if (state->hits++ == 0) {
        state->nearest = ((const HaylenXrTrackingHit*)item)->pose;
    }
}

static HaylenResult startMeasure(RulerState* state, HaylenError* error) {
    const HaylenXrSessionsTable* sessions = (const HaylenXrSessionsTable*)state->sessions.table;
    const HaylenSink hits = {seeHit, state};
    HaylenResult result = HAYLEN_RESULT_OK;
    state->hits = 0;
    result = sessions->readHits(state->sessions.self, state->ray, hits, error);
    if (result == HAYLEN_RESULT_OK && state->hits > 0) {
        result = sessions->addAnchor(state->sessions.self, state->session, &state->nearest, state->owner, &state->start, error);
    }

    return result;
}
```

A set that neither the runtime nor an extension tracks fails with `unsupported` and a sentence that names the feature to ask for. A runtime that enabled the feature and has not found anything yet answers with `tracked` false or an empty list, as the lists of Lua do.
