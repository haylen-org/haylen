import json
import re
from importlib import resources
from typing import ClassVar

from haylen.core.repository import Repository


class EngineAppKeysTest:
    """The engine reads the runtime keys of `haylen.json`, each section in a function `AppConfig::read<Section>` that checks its keys with `requireObject`, the Lua layer reads its `lua` section, each plugin of the engine reads the section that its definition names with `readSection(kSection)`, the 2D physics plugin with the keys of `WorldSettings2D.hpp`, the 3D physics plugin with the keys and the key of the backend of `WorldSettings3D.hpp` and the key of `CollisionCategories3D.hpp` and the 3D graphics plugin with the keys of `RenderSettings3D.hpp`, the storage plugin with the keys of `StoragePlugin.hpp`, the 2D and 3D navigation plugins with the keys of `Navigation2DPlugin.hpp` and `Navigation3DPlugin.hpp`, and the tooling validates the whole file, so the keys that `AppConfig.cpp`, `Config.cpp`, `WorldSettings2D.hpp`, `WorldSettings3D.hpp`, `CollisionCategories3D.hpp`, `RenderSettings3D.hpp`, `StoragePlugin.hpp`, `Navigation2DPlugin.hpp` and `Navigation3DPlugin.hpp` take in each section are the keys of the schema in the same section, and the top level holds the keys of the engine, the sections of the Lua layer and the sections of the plugins."""

    APP_CONFIG = Repository.ENGINE / "src" / "core" / "AppConfig.cpp"
    LUA_CONFIG = Repository.ENGINE / "lua" / "src" / "runtime" / "Config.cpp"
    TOP_LEVEL = re.compile(r"AppConfig::kKeys\{([^}]*)\}")
    SECTION_KEYS = re.compile(r"AppConfig::read(?P<name>\w+)\(const JsonReader& \w+[^)]*\) \{\s*\w+\.requireObject\(\{(?P<keys>[^}]*)\}\)")
    # The functions that read a part of a section, whose keys sit deeper in the schema than a section of the top level.
    NESTED_PATHS: ClassVar[dict[str, tuple[str, ...]]] = {
        "Updates": ("properties", "content", "properties", "updates", "properties"),
        "DeliveryRule": ("properties", "content", "properties", "delivery", "items", "properties"),
        "Plugin": ("$defs", "pluginEntry", "properties"),
        "ReturnHold": ("properties", "input", "properties", "returnHold", "properties"),
    }
    KNOWN_KEYS = re.compile(r'requireKnownKeys\(\w+, \{([^}]*)\}, "((?:[^"\\]|\\.)*)"')
    WORLD_SETTINGS_2D = Repository.ENGINE / "include" / "haylen" / "2d" / "physics" / "WorldSettings2D.hpp"
    WORLD_KEYS_2D = re.compile(r"kSectionKeys\{([^}]*)\}")
    WORLD_SETTINGS = Repository.ENGINE / "include" / "haylen" / "3d" / "physics" / "WorldSettings3D.hpp"
    WORLD_KEYS = re.compile(r"kKeys\{([^}]*)\}")
    BACKEND_KEY = re.compile(r'kBackendKey = "([A-Za-z]+)"')
    COLLISION_CATEGORIES = Repository.ENGINE / "include" / "haylen" / "3d" / "physics" / "CollisionCategories3D.hpp"
    CATEGORIES_KEY = re.compile(r'kKey = "([A-Za-z]+)"')
    RENDER_SETTINGS = Repository.ENGINE / "include" / "haylen" / "3d" / "graphics" / "RenderSettings3D.hpp"
    RENDER_KEYS = re.compile(r"kKeys\{([^}]*)\}")
    STORAGE_PLUGIN = Repository.ENGINE / "include" / "haylen" / "storage" / "StoragePlugin.hpp"
    PLUGIN_SECTION_KEYS = re.compile(r"kSectionKeys\{([^}]*)\}")
    NAVIGATION_PLUGINS = (
        ("navigation2d", Repository.ENGINE / "include" / "haylen" / "2d" / "navigation" / "Navigation2DPlugin.hpp"),
        ("navigation3d", Repository.ENGINE / "include" / "haylen" / "3d" / "navigation" / "Navigation3DPlugin.hpp"),
    )
    PLUGIN_SECTION = re.compile(r'static constexpr std::string_view kSection = "([a-z0-9]+)";')
    SECTION = re.compile(r'^the \\"([a-zA-Z]+)\\" section of')
    # The sections that the tooling alone reads, which the engine checks only for their types.
    TOOLING_SECTIONS = ("cpp", "platforms", "textures", "models", "xr")

    @staticmethod
    def engine_sections() -> dict[tuple[str, ...], set[str]]:
        """Returns the keys that each section of `AppConfig.cpp` checks with `requireObject` and each `requireKnownKeys` of `Config.cpp` takes, by the path of its section in the schema, with the top level of `AppConfig::kKeys`, the sections that the Lua layer and the plugins of the engine read, the `physics2d` section of `WorldSettings2D::kSectionKeys`, the `physics3d` section of `WorldSettings3D::kKeys` with `WorldSettings3D::kBackendKey` and `CollisionCategories3D::kKey` the `graphics3d` section of `RenderSettings3D::kKeys` the `storage` section of `StoragePlugin::kSectionKeys` and the `navigation2d` and `navigation3d` sections of `Navigation2DPlugin::kSectionKeys` and `Navigation3DPlugin::kSectionKeys`."""
        sections: dict[tuple[str, ...], set[str]] = {}
        app_config = EngineAppKeysTest.APP_CONFIG.read_text(encoding="utf-8")
        for found in EngineAppKeysTest.SECTION_KEYS.finditer(app_config):
            name = found.group("name")
            path = EngineAppKeysTest.NESTED_PATHS.get(name, ("properties", name[0].lower() + name[1:], "properties"))
            sections[path] = set(re.findall(r'"([A-Za-z]+)"', found.group("keys")))
        layer_sections: set[str] = set()
        for keys, context in EngineAppKeysTest.KNOWN_KEYS.findall(EngineAppKeysTest.LUA_CONFIG.read_text(encoding="utf-8")):
            path = EngineAppKeysTest.schema_path(context)
            sections[path] = set(re.findall(r'"([A-Za-z]+)"', keys))
            layer_sections.add(path[1])
        top_level = EngineAppKeysTest.TOP_LEVEL.search(app_config)
        assert top_level, "The file AppConfig.cpp defines no AppConfig::kKeys."
        sections[("properties",)] = set(re.findall(r'"([A-Za-z][A-Za-z0-9]*)"', top_level.group(1))) | layer_sections | EngineAppKeysTest.plugin_sections()
        world_keys_2d = EngineAppKeysTest.WORLD_KEYS_2D.search(EngineAppKeysTest.WORLD_SETTINGS_2D.read_text(encoding="utf-8"))
        assert world_keys_2d, "The file WorldSettings2D.hpp defines no WorldSettings2D::kSectionKeys."
        sections[("properties", "physics2d", "properties")] = set(re.findall(r'"([A-Za-z0-9]+)"', world_keys_2d.group(1)))
        world_settings = EngineAppKeysTest.WORLD_SETTINGS.read_text(encoding="utf-8")
        world_keys = EngineAppKeysTest.WORLD_KEYS.search(world_settings)
        assert world_keys, "The file WorldSettings3D.hpp defines no WorldSettings3D::kKeys."
        backend_key = EngineAppKeysTest.BACKEND_KEY.search(world_settings)
        assert backend_key, "The file WorldSettings3D.hpp defines no WorldSettings3D::kBackendKey."
        categories_key = EngineAppKeysTest.CATEGORIES_KEY.search(EngineAppKeysTest.COLLISION_CATEGORIES.read_text(encoding="utf-8"))
        assert categories_key, "The file CollisionCategories3D.hpp defines no CollisionCategories3D::kKey."
        world_section = set(re.findall(r'"([A-Za-z0-9]+)"', world_keys.group(1)))
        sections[("properties", "physics3d", "properties")] = world_section | {categories_key.group(1), backend_key.group(1)}
        render_keys = EngineAppKeysTest.RENDER_KEYS.search(EngineAppKeysTest.RENDER_SETTINGS.read_text(encoding="utf-8"))
        assert render_keys, "The file RenderSettings3D.hpp defines no RenderSettings3D::kKeys."
        sections[("properties", "graphics3d", "properties")] = set(re.findall(r'"([A-Za-z0-9]+)"', render_keys.group(1)))
        storage_keys = EngineAppKeysTest.PLUGIN_SECTION_KEYS.search(EngineAppKeysTest.STORAGE_PLUGIN.read_text(encoding="utf-8"))
        assert storage_keys, "The file StoragePlugin.hpp defines no StoragePlugin::kSectionKeys."
        sections[("properties", "storage", "properties")] = set(re.findall(r'"([A-Za-z0-9]+)"', storage_keys.group(1)))
        for section, header in EngineAppKeysTest.NAVIGATION_PLUGINS:
            navigation_keys = EngineAppKeysTest.PLUGIN_SECTION_KEYS.search(header.read_text(encoding="utf-8"))
            assert navigation_keys, f"The file {header.name} defines no kSectionKeys."
            sections[("properties", section, "properties")] = set(re.findall(r'"([A-Za-z0-9]+)"', navigation_keys.group(1)))
        return sections

    @staticmethod
    def plugin_sections() -> set[str]:
        """Returns the sections that the plugins of the engine name with `kSection` in their headers and read with `definition.readSection(kSection)` in their sources."""
        sections = set()
        for source in (Repository.ENGINE / "src").rglob("*.cpp"):
            if "definition.readSection(kSection)" not in source.read_text(encoding="utf-8"):
                continue
            headers = [header for header in Repository.ENGINE.rglob(f"{source.stem}.hpp") if "tests" not in header.parts]
            assert headers, f"The plugin {source.stem} reads a section and has no header that names it."
            found = EngineAppKeysTest.PLUGIN_SECTION.search(headers[0].read_text(encoding="utf-8"))
            assert found, f"The header of {source.stem} names no kSection."
            sections.add(found.group(1))
        return sections

    @staticmethod
    def schema_path(context: str) -> tuple[str, ...]:
        section = EngineAppKeysTest.SECTION.match(context)
        assert section, f"The context {context} of Config.cpp names no section that the test knows."
        return ("properties", section.group(1), "properties")

    @staticmethod
    def schema() -> dict[str, object]:
        return json.loads(resources.files("haylen.schemas").joinpath("haylen.schema.json").read_text(encoding="utf-8"))

    @staticmethod
    def keys_at(schema: dict[str, object], path: tuple[str, ...]) -> set[str]:
        node: object = schema
        for part in path:
            assert isinstance(node, dict) and part in node, f"The schema has no {'/'.join(path)}."
            node = node[part]
        assert isinstance(node, dict)
        return set(node)

    def test_every_section_of_the_engine_takes_the_keys_of_the_schema(self):
        schema = EngineAppKeysTest.schema()
        sections = EngineAppKeysTest.engine_sections()

        assert ("properties",) in sections
        for path, keys in sections.items():
            assert keys == EngineAppKeysTest.keys_at(schema, path), f"The keys of {'/'.join(path)} differ."

    def test_every_runtime_section_of_the_schema_has_its_keys_in_the_engine(self):
        schema = EngineAppKeysTest.schema()
        sections = EngineAppKeysTest.engine_sections()
        properties = schema["properties"]
        assert isinstance(properties, dict)

        for name, section in properties.items():
            if name in EngineAppKeysTest.TOOLING_SECTIONS or "properties" not in section:
                continue
            assert ("properties", name, "properties") in sections, f'The engine does not check the keys of the section "{name}".'
