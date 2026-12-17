import re
from pathlib import Path

from haylen.contract.contract_generator import ContractGenerator
from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class ContractNamesTest:
    """The names of the plugin contract follow one grammar: a plugin id is words of lowercase letters, digits and dashes that start with a letter, joined by dots, only the engine takes the prefix `haylen.` and adds its plugins with `addBuiltIn`, a service names what it is and never ends in `Plugin`, the entries of the description are `PascalCase` with their stages in `camelCase`, and an asset type is `camelCase` with the dimension of its context once that context has a description."""

    PLUGIN_ID = re.compile(r"[a-z][a-z0-9-]*(\.[a-z][a-z0-9-]*)*")
    TYPE_NAME = re.compile(r"[A-Z][A-Za-z0-9]*")
    STAGE_NAME = re.compile(r"[a-z][A-Za-z0-9]*")
    ASSET_TYPE = re.compile(r"[a-z][A-Za-z0-9]*")
    SET_ID = re.compile(r'\bsetId\(\s*"([^"]*)"')
    ADD_BUILT_IN = re.compile(r"\.addBuiltIn\(")
    SERVICE = re.compile(r'\bkService\s*=\s*"([^"]*)"')
    ASSET_REGISTRATION = re.compile(r'registerType\(\{\s*\.name\s*=\s*"([^"]*)"')
    # The C plugins name their ids in the strings that their definitions point to.
    C_PLUGIN_ID = re.compile(r'definition->id\s*=\s*\{\s*"([^"]*)"')
    SUFFIXES = frozenset({".h", ".hpp", ".c", ".cpp", ".m", ".mm"})
    # The folders of the engine whose code is the engine itself, which alone adds plugins with the prefix of the engine, and the tests of the engine, which prove the refusal of the prefix.
    ENGINE_CODE = ("engine/src/", "engine/lua/src/")
    ENGINE_TESTS = ("engine/tests/", "engine/lua/tests/")

    @staticmethod
    def sources() -> dict[str, str]:
        names = [name for name in TrackedFiles.names(".") if Path(name).suffix in ContractNamesTest.SUFFIXES]
        return {name: (Repository.ROOT / name).read_text(encoding="utf-8") for name in names}

    @staticmethod
    def descriptions() -> list[tuple[str, dict]]:
        documents = []
        for generator in (ContractGenerator.repository(Repository.ROOT, "clang-format"), ContractGenerator.tests(Repository.ROOT, "clang-format")):
            folder = generator.shown(generator.paths.description)
            documents += [(f"{folder}/{file}", document) for file, document in generator.load().contexts]
        return documents

    def test_every_plugin_id_follows_the_grammar(self):
        wrong = []
        for name, text in ContractNamesTest.sources().items():
            ids = ContractNamesTest.SET_ID.findall(text) + ContractNamesTest.C_PLUGIN_ID.findall(text)
            wrong += [f'{name} names the plugin "{plugin}"' for plugin in ids if not ContractNamesTest.PLUGIN_ID.fullmatch(plugin)]
        assert wrong == [], f"These plugin ids break the grammar of the plugin ids: {sorted(wrong)}."

    def test_only_the_engine_takes_the_prefix_of_the_engine(self):
        taking = []
        for name, text in ContractNamesTest.sources().items():
            if name.startswith(ContractNamesTest.ENGINE_CODE):
                continue
            taking += [f'{name} names the plugin "{plugin}"' for plugin in ContractNamesTest.SET_ID.findall(text) if plugin.startswith("haylen.")]
            if ContractNamesTest.ADD_BUILT_IN.search(text) and not name.startswith(ContractNamesTest.ENGINE_TESTS):
                taking.append(f'{name} calls "addBuiltIn"')
        assert taking == [], f"Only the engine adds plugins with the prefix of the engine: {sorted(taking)}."

    def test_the_engine_adds_every_plugin_of_its_own_as_a_built_in(self):
        plain = []
        for name, text in ContractNamesTest.sources().items():
            if name.startswith(ContractNamesTest.ENGINE_CODE) and re.search(r"\bset\.add\(std::make_unique<", text):
                plain.append(name)
        assert plain == [], f'These files of the engine add plugins with "add" instead of "addBuiltIn": {sorted(plain)}.'

    def test_no_service_ends_in_plugin(self):
        services = []
        for name, text in ContractNamesTest.sources().items():
            services += [f'{name} names the service "{service}"' for service in ContractNamesTest.SERVICE.findall(text) if service.endswith("Plugin")]
        for name, document in ContractNamesTest.descriptions():
            services += [f'{name} describes the service "{service["name"]}"' for service in document.get("services", []) if service["name"].endswith("Plugin")]
        assert services == [], f"A service names what it is, never the plugin that provides it: {sorted(services)}."

    def test_the_entries_of_every_description_follow_the_grammar(self):
        wrong = []
        for name, document in ContractNamesTest.descriptions():
            entries = document.get("enums", []) + document.get("structs", [])
            for holder in document.get("services", []) + document.get("interfaces", []):
                entries += [holder, *holder.get("enums", []), *holder.get("structs", []), *holder.get("events", [])]
            wrong += [f'{name} names an entry "{entry["name"]}"' for entry in entries if not ContractNamesTest.TYPE_NAME.fullmatch(entry["name"])]
            wrong += [f'{name} names a stage "{stage["name"]}"' for stage in document.get("stages", []) if not ContractNamesTest.STAGE_NAME.fullmatch(stage["name"])]
            wrong += [f'{name} names the Lua module "{module}"' for module in document.get("luaModules", []) if not module.startswith("haylen.")]
        assert wrong == [], f"These entries of the description break the grammar of the contract: {sorted(wrong)}."

    def test_every_asset_type_is_camel_case_with_the_dimension_of_a_described_context(self):
        described = {document["context"] for _, document in ContractNamesTest.descriptions()}
        wrong = []
        for name, text in ContractNamesTest.sources().items():
            if not name.startswith(ContractNamesTest.ENGINE_CODE):
                continue
            plugin = re.search(r'\bsetId\(\s*"haylen\.([a-z0-9]+)', text)
            context = plugin.group(1) if plugin else None
            for asset in ContractNamesTest.ASSET_REGISTRATION.findall(text):
                if not ContractNamesTest.ASSET_TYPE.fullmatch(asset):
                    wrong.append(f'{name} registers the asset type "{asset}"')
                dimension = context[-2:] if context in described and context.endswith(("2d", "3d")) else None
                if dimension and not asset.endswith(dimension):
                    wrong.append(f'{name} registers the asset type "{asset}" without the dimension "{dimension}" of its context')
        assert wrong == [], f"These asset types break the grammar of the asset types: {sorted(wrong)}."
