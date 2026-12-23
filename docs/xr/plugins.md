# 🧩 XR in plugins

This page covers how a plugin grows XR: a runtime of its own, such as the augmented reality of a phone, and the extensions that add features to the sessions of every runtime, such as features that a permission guards.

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
