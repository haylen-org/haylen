import re
from typing import ClassVar

from tests.support.engine_sources import EngineSources


class AssetTypesTest:
    """Every asset type of the engine is added by the plugin that owns the value it hands out, in the source of that plugin, in `engine/src/plugins/` or in the folder of its context, and its name is `camelCase` with the dimension of the context of its plugin, such as `spriteAtlas2d` of `haylen.animation2d`."""

    REGISTRATION = re.compile(r"\b(?:addType|replaceType)<(?P<types>.*?)>\(\{\s*\.name\s*=\s*\"(?P<name>[^\"]*)\"", re.DOTALL)
    PLUGIN_ID = re.compile(r'\bsetId\(\s*"haylen\.(?P<context>[a-z0-9]+)"')
    NAMESPACE = re.compile(r"\b(?!std::)(?P<namespace>[a-z][a-z0-9]*)::")
    SOURCE_NAMESPACE = re.compile(r"^namespace haylen::(?P<namespace>[a-z][a-z0-9]*) \{", re.MULTILINE)
    NAME = re.compile(r"[a-z][A-Za-z0-9]*")
    PLUGIN_SOURCE = re.compile(r"engine/src/(?:[a-z0-9]+/)+\w+Plugin\.cpp")
    ENGINE_CODE = ("engine/src/", "engine/lua/src/")
    # The plain JSON of a file belongs to the core, which has no plugin, so the content plugin that delivers the files of the package adds its type.
    CORE_VALUES: ClassVar[dict[str, str]] = {"content": "core"}

    @staticmethod
    def registrations() -> list[tuple[str, str | None, str, str, str | None]]:
        """Each asset type that a source of the engine adds, with the context of the plugin of the source, its name, its value types and the namespace of the source, which owns the types that the source names without one."""
        found = []
        for path, text in EngineSources.read().items():
            if not path.startswith(AssetTypesTest.ENGINE_CODE):
                continue
            plugin = AssetTypesTest.PLUGIN_ID.search(text)
            context = plugin.group("context") if plugin else None
            namespace = AssetTypesTest.SOURCE_NAMESPACE.search(text)
            for match in AssetTypesTest.REGISTRATION.finditer(text):
                found.append((path, context, match.group("name"), match.group("types"), namespace.group("namespace") if namespace else None))
        return found

    @staticmethod
    def owner(types: str, source_namespace: str | None) -> str | None:
        namespace = AssetTypesTest.NAMESPACE.search(types)
        return namespace.group("namespace") if namespace else source_namespace

    def test_finds_the_asset_types_of_the_engine(self):
        names = {name for _, _, name, _, _ in AssetTypesTest.registrations()}
        assert {"texture", "font", "spriteAtlas2d", "navMesh3d"} <= names

    def test_only_the_plugin_that_owns_a_value_adds_its_asset_type(self):
        wrong = []
        for path, context, name, types, namespace in AssetTypesTest.registrations():
            owner = AssetTypesTest.owner(types, namespace)
            if not AssetTypesTest.PLUGIN_SOURCE.fullmatch(path) or context is None:
                wrong.append(f'{path} adds the asset type "{name}" outside the source of a plugin')
            elif owner is None or owner not in (context, AssetTypesTest.CORE_VALUES.get(context)):
                wrong.append(f'{path} adds the asset type "{name}" of the context "{owner}" in the plugin "haylen.{context}"')
        assert wrong == [], f"These asset types are added outside the plugin that owns their value: {sorted(wrong)}."

    def test_every_asset_type_is_camel_case_with_the_dimension_of_its_plugin(self):
        wrong = []
        for path, context, name, _, _ in AssetTypesTest.registrations():
            dimension = context[-2:] if context is not None and context.endswith(("2d", "3d")) else None
            if not AssetTypesTest.NAME.fullmatch(name):
                wrong.append(f'{path} adds the asset type "{name}", which is not camelCase')
            elif dimension is not None and not name.endswith(dimension):
                wrong.append(f'{path} adds the asset type "{name}" without the dimension "{dimension}" of its plugin')
        assert wrong == [], f"These asset types break the grammar of the asset types: {sorted(wrong)}."

    def test_reads_the_owner_of_a_value_past_the_standard_library_or_from_the_namespace_of_its_source(self):
        assert AssetTypesTest.owner("std::shared_ptr<animation2d::SpriteAtlas>, DecodedAtlas, animation2d::SpriteAtlas", "plugins") == "animation2d"
        assert AssetTypesTest.owner("std::shared_ptr<const core::Json>, core::Json, core::Json", "content") == "core"
        assert AssetTypesTest.owner("std::shared_ptr<SpriteAtlas>, DecodedAtlas, SpriteAtlas", "animation2d") == "animation2d"
