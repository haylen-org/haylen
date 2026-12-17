import re
from pathlib import Path

from haylen.contract.contract_generator import ContractGenerator
from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class LuaVocabularyTest:
    """The Lua modules that bind a context through its generated clients, which the `luaModules` of its description names, speak the verbs of the Lua API: a free object starts with `new` and a part with `add`, an object ends with `destroy`, `remove`, `close`, `cancel`, `disconnect` or `release`, and a listener ends with its `Connection`, so no function of such a module creates, kills, frees, deletes, registers or unregisters anything."""

    # The verbs that a function of such a module never starts with, by the verbs that take their place.
    FORBIDDEN: tuple[tuple[str, str], ...] = (
        ("create", '"new" for a free object or "add" for a part'),
        ("kill", '"stop", "cancel" or "remove"'),
        ("free", '"destroy" or "release"'),
        ("delete", '"destroy" or "remove"'),
        ("register", '"add"'),
        ("unregister", '"remove" or the "Connection"'),
        ("unlisten", 'the "Connection"'),
        ("off", 'the "Connection"'),
    )
    PRELOAD = re.compile(r'Binding::preload\(\s*L\s*,\s*"([^"]+)"')
    # The names that a binding gives its functions and members, in a table of `luaL_Reg` or through the class builder of the toolkit.
    FUNCTION = re.compile(r'\{\s*"([A-Za-z_][A-Za-z0-9_]*)"\s*,\s*&|\.(?:method|function|property|staticFunction)\(\s*"([A-Za-z_][A-Za-z0-9_]*)"')

    @staticmethod
    def described_modules() -> list[str]:
        modules = []
        for generator in (ContractGenerator.repository(Repository.ROOT, "clang-format"), ContractGenerator.tests(Repository.ROOT, "clang-format")):
            for _, document in generator.load().contexts:
                modules += document.get("luaModules", [])
        return modules

    @staticmethod
    def bindings() -> dict[str, str]:
        """The source of the binding of every Lua module of the engine, by the name that it preloads."""
        found = {}
        for name in TrackedFiles.names("engine/lua/src"):
            if Path(name).suffix != ".cpp":
                continue
            text = (Repository.ROOT / name).read_text(encoding="utf-8")
            for module in LuaVocabularyTest.PRELOAD.findall(text):
                found[module] = name
        return found

    @staticmethod
    def starts_with(name: str, verb: str) -> bool:
        rest = name[len(verb) :]
        return name.startswith(verb) and (rest == "" or rest[0].isupper())

    def test_the_core_describes_the_modules_of_its_events_and_types(self):
        assert {"haylen.events", "haylen.types"} <= set(LuaVocabularyTest.described_modules())

    def test_every_described_module_has_its_binding(self):
        bindings = LuaVocabularyTest.bindings()
        missing = [module for module in LuaVocabularyTest.described_modules() if module not in bindings]
        assert missing == [], f"The descriptions name these Lua modules, which no binding of engine/lua/src preloads: {missing}."

    def test_the_described_modules_speak_the_verbs_of_the_lua_api(self):
        bindings = LuaVocabularyTest.bindings()
        found = []
        for module in LuaVocabularyTest.described_modules():
            source = bindings.get(module)
            if source is None:
                continue
            text = (Repository.ROOT / source).read_text(encoding="utf-8")
            names = {first or second for first, second in LuaVocabularyTest.FUNCTION.findall(text)}
            for name in sorted(names):
                found += [
                    f'{source} gives "{module}" the function "{name}", where the Lua API says {instead}' for verb, instead in LuaVocabularyTest.FORBIDDEN if LuaVocabularyTest.starts_with(name, verb)
                ]
        assert found == [], f"These functions of the described Lua modules are outside the verbs of the Lua API: {found}."
