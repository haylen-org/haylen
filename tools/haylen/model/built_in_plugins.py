from dataclasses import dataclass

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest


class BuiltInPlugins:
    """The optional built-in plugins of the engine, which every SDK that `haylen sdk build` makes holds, each a static library of its own in the build of the engine. The program of an app links the ones that the `remove` of the `engine` section of its `haylen.json` keeps, and one that is off by default only when the `add` of the section names it, with the Lua modules of those plugins when the app runs Lua, so a removed plugin and the libraries it brings, such as Box2D, Jolt Physics or Recast, never reach the app. A removal takes the optional plugins that build on the plugin along, as the engine does."""

    @dataclass(frozen=True)
    class Module:
        """A Lua module of an optional plugin, with its class and the public header that declares it."""

        name: str
        cpp_class: str
        header: str

    @dataclass(frozen=True)
    class Plugin:
        """An optional plugin, with its class, the public header that declares it, the optional plugins that it does not run without, its Lua modules and whether it stays off until the app adds it."""

        id: str
        cpp_class: str
        header: str
        needs: tuple[str, ...]
        modules: tuple[BuiltInPlugins.Module, ...]
        off_by_default: bool = False

    ALL = (
        Plugin(
            "haylen.physics2d",
            "haylen::physics2d::Physics2DPlugin",
            "haylen/2d/physics/Physics2DPlugin.hpp",
            (),
            (Module("haylen.physics2d", "haylen::lua::modules::Physics2DModule", "haylen/lua/modules/Physics2DModule.hpp"),),
        ),
        Plugin("haylen.physics2d.box2d", "haylen::physics2d::box2d::Box2DPlugin", "haylen/2d/physics/box2d/Box2DPlugin.hpp", ("haylen.physics2d",), ()),
        Plugin(
            "haylen.particles2d",
            "haylen::particles2d::Particles2DPlugin",
            "haylen/2d/particles/Particles2DPlugin.hpp",
            ("haylen.physics2d",),
            (Module("haylen.particles2d", "haylen::lua::modules::Particles2DModule", "haylen/lua/modules/Particles2DModule.hpp"),),
        ),
        Plugin(
            "haylen.navigation2d",
            "haylen::navigation2d::Navigation2DPlugin",
            "haylen/2d/navigation/Navigation2DPlugin.hpp",
            (),
            (Module("haylen.navigation2d", "haylen::lua::modules::Navigation2DModule", "haylen/lua/modules/Navigation2DModule.hpp"),),
        ),
        Plugin("haylen.navigation2d.delaunay", "haylen::navigation2d::delaunay::Delaunay2DPlugin", "haylen/2d/navigation/delaunay/Delaunay2DPlugin.hpp", ("haylen.navigation2d",), ()),
        Plugin("haylen.gltf", "haylen::gltf::Gltf3DPlugin", "haylen/3d/gltf/Gltf3DPlugin.hpp", (), (Module("haylen.gltf", "haylen::lua::modules::GltfModule", "haylen/lua/modules/GltfModule.hpp"),)),
        Plugin("haylen.gltf.draco", "haylen::gltf::Draco3DPlugin", "haylen/3d/gltf/Draco3DPlugin.hpp", ("haylen.gltf",), (), off_by_default=True),
        Plugin(
            "haylen.animation3d",
            "haylen::animation3d::Animation3DPlugin",
            "haylen/3d/animation/Animation3DPlugin.hpp",
            ("haylen.gltf",),
            (Module("haylen.animation3d", "haylen::lua::modules::Animation3DModule", "haylen/lua/modules/Animation3DModule.hpp"),),
        ),
        Plugin(
            "haylen.graphics3d",
            "haylen::graphics3d::Graphics3DPlugin",
            "haylen/3d/graphics/Graphics3DPlugin.hpp",
            ("haylen.gltf", "haylen.animation3d"),
            (Module("haylen.graphics3d", "haylen::lua::modules::Graphics3DModule", "haylen/lua/modules/Graphics3DModule.hpp"),),
        ),
        Plugin(
            "haylen.procedural3d",
            "haylen::procedural3d::Procedural3DPlugin",
            "haylen/3d/procedural/Procedural3DPlugin.hpp",
            ("haylen.graphics3d",),
            (Module("haylen.procedural3d", "haylen::lua::modules::Procedural3DModule", "haylen/lua/modules/Procedural3DModule.hpp"),),
        ),
        Plugin(
            "haylen.procedural3d.manifold",
            "haylen::procedural3d::manifold::Manifold3DPlugin",
            "haylen/3d/procedural/manifold/Manifold3DPlugin.hpp",
            ("haylen.procedural3d",),
            (),
            off_by_default=True,
        ),
        Plugin(
            "haylen.physics3d",
            "haylen::physics3d::Physics3DPlugin",
            "haylen/3d/physics/Physics3DPlugin.hpp",
            ("haylen.gltf", "haylen.animation3d"),
            (Module("haylen.physics3d", "haylen::lua::modules::Physics3DModule", "haylen/lua/modules/Physics3DModule.hpp"),),
        ),
        Plugin("haylen.physics3d.jolt", "haylen::physics3d::jolt::Jolt3DPlugin", "haylen/3d/physics/jolt/Jolt3DPlugin.hpp", ("haylen.physics3d",), ()),
        Plugin(
            "haylen.particles3d",
            "haylen::particles3d::Particles3DPlugin",
            "haylen/3d/particles/Particles3DPlugin.hpp",
            ("haylen.graphics3d", "haylen.physics3d", "haylen.procedural3d"),
            (Module("haylen.particles3d", "haylen::lua::modules::Particles3DModule", "haylen/lua/modules/Particles3DModule.hpp"),),
        ),
        Plugin(
            "haylen.navigation3d",
            "haylen::navigation3d::Navigation3DPlugin",
            "haylen/3d/navigation/Navigation3DPlugin.hpp",
            (),
            (Module("haylen.navigation3d", "haylen::lua::modules::Navigation3DModule", "haylen/lua/modules/Navigation3DModule.hpp"),),
        ),
        Plugin("haylen.navigation3d.recast", "haylen::navigation3d::recast::Recast3DPlugin", "haylen/3d/navigation/recast/Recast3DPlugin.hpp", ("haylen.navigation3d",), ()),
        Plugin(
            "haylen.terrain3d",
            "haylen::terrain3d::Terrain3DPlugin",
            "haylen/3d/terrain/Terrain3DPlugin.hpp",
            ("haylen.graphics3d",),
            (Module("haylen.terrain3d", "haylen::lua::modules::Terrain3DModule", "haylen/lua/modules/Terrain3DModule.hpp"),),
        ),
        Plugin("haylen.audio.miniaudio", "haylen::audio::MiniaudioPlugin", "haylen/audio/MiniaudioPlugin.hpp", ("haylen.audio",), ()),
        Plugin("haylen.audio.vorbis", "haylen::audio::VorbisPlugin", "haylen/audio/VorbisPlugin.hpp", ("haylen.audio",), ()),
        Plugin("haylen.audio.opus", "haylen::audio::OpusPlugin", "haylen/audio/OpusPlugin.hpp", ("haylen.audio",), ()),
        Plugin("haylen.net.webrtc", "haylen::net::WebRtcPlugin", "haylen/net/WebRtcPlugin.hpp", (), ()),
    )

    # The plugin that draws in 3D, and the plugins that everything of 3D builds on, whose removal leaves an app of 2D without any of it.
    RENDERER_3D = "haylen.graphics3d"
    ROOTS_3D = ("haylen.gltf", "haylen.navigation3d")

    @staticmethod
    def draws_3d(app: AppManifest) -> bool:
        """Whether the app draws in 3D, so its package carries the shaders of 3D: it keeps the 3D renderer, and `graphics3d.features` of its `haylen.json` is no empty list."""
        features = app.section("graphics3d").get("features")
        return BuiltInPlugins.RENDERER_3D not in BuiltInPlugins.removed(app) and (features is None or len(features) > 0)

    @staticmethod
    def removed(app: AppManifest) -> frozenset[str]:
        """The optional plugins that the app leaves out: the ones that the `remove` of the `engine` section of its `haylen.json` names and the ones that build on any of them."""
        taken = {str(name) for name in app.section("engine").get("remove", ())}
        grew = True
        while grew:
            grew = False
            for plugin in BuiltInPlugins.ALL:
                if plugin.id not in taken and taken.intersection(plugin.needs):
                    taken.add(plugin.id)
                    grew = True
        return frozenset(taken)

    @staticmethod
    def added(app: AppManifest) -> frozenset[str]:
        """The plugins that the `add` of the `engine` section of `haylen.json` names, each of which is off by default. Raises `InvalidManifestError` for any other plugin and for one that `remove` names too."""
        origin = Repository.shown(app.path)
        added = tuple(str(name) for name in app.section("engine").get("add", ()))
        offered = {plugin.id for plugin in BuiltInPlugins.ALL if plugin.off_by_default}
        for name in added:
            if name in app.section("engine").get("remove", ()):
                raise InvalidManifestError(f'The "engine" section of `{origin}` names the plugin "{name}" in "add" and in "remove". Name it in one of them.', origin=origin)
            if name not in offered:
                raise InvalidManifestError(
                    f'The "engine.add" list of `{origin}` names the plugin "{name}", which is no plugin of the engine that is off by default. Name one that is, such as "haylen.gltf.draco", or take it out of the list.',
                    origin=origin,
                )
        return frozenset(added)

    @staticmethod
    def kept(app: AppManifest) -> tuple[BuiltInPlugins.Plugin, ...]:
        """The optional plugins that the program of the app links, in the order of the engine."""
        added = BuiltInPlugins.added(app)
        removed = BuiltInPlugins.removed(app)
        return tuple(plugin for plugin in BuiltInPlugins.ALL if plugin.id not in removed and (not plugin.off_by_default or plugin.id in added))
