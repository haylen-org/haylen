import re
from pathlib import PurePosixPath

from tests.support.engine_sources import EngineSources


class LuaModulesTest:
    """Every Lua module of the engine has exactly one `lua::Module` of its name, and every file of the Lua layer sits in the namespace of its folder: `haylen::lua` for the toolkit, the runtime of the scripts and the player, `haylen::lua::<context>` for the folder of a context, with the dimension after the context in `2d/` and `3d/`, such as `haylen::lua::physics2d`, while `tiled` and `gltf` keep their names."""

    PRELOAD = re.compile(r'Binding::preload\(L, "([A-Za-z0-9.]+)"')
    MODULE_NAME = re.compile(r"getName\(\) const noexcept override \{\s*return \"([A-Za-z0-9.]+)\";")
    NAMESPACE = re.compile(r"^namespace (haylen::lua(?:::\w+)*) \{\n(.*?)^\} // namespace \1\n", re.MULTILINE | re.DOTALL)
    FORWARD = re.compile(r"^(?:class|struct) \w+;$")
    TYPE_SPECIALIZATION = re.compile(r"^template <> struct Type<(.*?)> \{\n(.*?)^\};", re.MULTILINE | re.DOTALL)
    METATABLE_NAME = re.compile(r"static constexpr (?:const char\*|std::string_view) (\w+) = ")
    # The headers of the toolkit in `haylen::lua`: those at its top and its converters of one dimension.
    OWN_TOOLKIT_HEADER = re.compile(r'#include "haylen/lua/(?:[23]d/)?(\w+)\.hpp"')
    # The folders whose files belong to the namespace of the layer itself.
    LAYER_FOLDERS = frozenset({"toolkit", "runtime", "player", "support"})
    # The contexts that are of one dimension by nature and keep their names, as the guide of the code organization says.
    PLAIN_CONTEXTS = frozenset({"tiled", "gltf"})

    @staticmethod
    def expected_namespace(relative: PurePosixPath) -> str:
        """The namespace of a file of `engine/lua/src` or `engine/lua/tests` by the folders of its path."""
        folders = relative.parts[:-1]
        if not folders or folders[0] in LuaModulesTest.LAYER_FOLDERS:
            return "haylen::lua"
        if folders[0] in ("2d", "3d"):
            if len(folders) == 1:
                return "haylen::lua"
            context = folders[1]
            return f"haylen::lua::{context if context in LuaModulesTest.PLAIN_CONTEXTS else context + folders[0]}"
        return f"haylen::lua::{folders[0]}"

    @staticmethod
    def namespaces(text: str) -> set[str]:
        """The namespaces of the Lua layer that the file defines something in, leaving out the blocks that only declare classes ahead and the specializations of the traits of the toolkit, which live in `haylen::lua`."""
        found = set()
        for match in LuaModulesTest.NAMESPACE.finditer(text):
            lines = [line.strip() for line in match.group(2).split("\n") if line.strip() and not line.strip().startswith("//")]
            if all(LuaModulesTest.FORWARD.match(line) for line in lines):
                continue
            traits = all(line.startswith(("template <> struct Type<", "template <> struct Converter<")) for line in lines if line.startswith("template <>"))
            if match.group(1) == "haylen::lua" and lines[0].startswith("template <>") and traits:
                continue
            found.add(match.group(1))
        return found

    @staticmethod
    def misplaced(name: str, text: str) -> str | None:
        """The namespaces of a file of the Lua layer that differ from the namespace of its folder, or nothing. A source or a test of a header of the toolkit, named after it, belongs to `haylen::lua`."""
        root = "engine/lua/src" if name.startswith("engine/lua/src/") else "engine/lua/tests"
        relative = PurePosixPath(name).relative_to(root)
        expected = LuaModulesTest.expected_namespace(relative)
        stem = relative.stem.removesuffix("Tests")
        if any(header == stem for header in LuaModulesTest.OWN_TOOLKIT_HEADER.findall(text)):
            expected = "haylen::lua"
        wrong = sorted(LuaModulesTest.namespaces(text) - {expected})
        if not wrong:
            return None
        return f"{name} defines code in {', '.join(wrong)} instead of {expected}"

    @staticmethod
    def unnamed_types(name: str, text: str) -> list[str]:
        """The specializations of `lua::Type` in a file that name their metatable with something else than the one constant `kName`."""
        problems = []
        for match in LuaModulesTest.TYPE_SPECIALIZATION.finditer(text):
            constants = LuaModulesTest.METATABLE_NAME.findall(match.group(2))
            if constants != ["kName"]:
                found = ", ".join(f'"{constant}"' for constant in constants) or "no constant"
                problems.append(f'{name}: the type "{match.group(1)}" names its metatable with {found} instead of "kName".')
        return problems

    def test_every_lua_module_has_one_module_of_its_name(self):
        sources = EngineSources.read()
        preloaded = [module for name, text in sources.items() if name.startswith("engine/lua/src/") for module in LuaModulesTest.PRELOAD.findall(text)]
        modules = [module for name, text in sources.items() if name.startswith("engine/lua/") and "/modules/" in name and name.endswith(".hpp") for module in LuaModulesTest.MODULE_NAME.findall(text)]
        problems = [f'The Lua module "{module}" has {modules.count(module)} classes "lua::Module" instead of one.' for module in sorted(set(preloaded)) if modules.count(module) != 1]
        problems += [f'The class "lua::Module" of "{module}" installs no Lua module of that name.' for module in sorted(set(modules) - set(preloaded))]
        problems += [f'The Lua module "{module}" is preloaded twice.' for module in sorted(set(preloaded)) if preloaded.count(module) > 1]
        assert problems == []

    def test_every_file_of_the_lua_layer_sits_in_the_namespace_of_its_folder(self):
        problems = []
        for name, text in EngineSources.read().items():
            if name.startswith(("engine/lua/src/", "engine/lua/tests/")):
                problem = LuaModulesTest.misplaced(name, text)
                if problem:
                    problems.append(problem)
        assert problems == []

    def test_every_bound_type_names_its_metatable_with_k_name(self):
        problems = [problem for name, text in EngineSources.read().items() if name.startswith("engine/lua/") for problem in LuaModulesTest.unnamed_types(name, text)]
        assert problems == []

    def test_the_scans_find_what_the_rules_forbid(self):
        assert LuaModulesTest.expected_namespace(PurePosixPath("2d/physics/Physics2DBinding.cpp")) == "haylen::lua::physics2d"
        assert LuaModulesTest.expected_namespace(PurePosixPath("2d/tiled/TiledBinding.cpp")) == "haylen::lua::tiled"
        assert LuaModulesTest.expected_namespace(PurePosixPath("toolkit/Promise.cpp")) == "haylen::lua"
        source = "namespace haylen::lua {\nclass Debugger;\n} // namespace haylen::lua\n\nnamespace haylen::lua::debug {\n\nclass Tracer final {};\n\n} // namespace haylen::lua::debug\n"
        assert (
            LuaModulesTest.misplaced("engine/lua/src/development/Tracer.hpp", source) == "engine/lua/src/development/Tracer.hpp defines code in haylen::lua::debug instead of haylen::lua::development"
        )
        traits = "namespace haylen::lua {\n\ntemplate <> struct Converter<haylen::navigation2d::Grid::Cell> {\n};\n\n} // namespace haylen::lua\n"
        assert LuaModulesTest.misplaced("engine/lua/src/2d/navigation/GridCellConverter.hpp", traits) is None
        assert LuaModulesTest.MODULE_NAME.findall('[[nodiscard]] std::string_view getName() const noexcept override {\n        return "haylen.ui";\n    }') == ["haylen.ui"]
        bound = 'namespace haylen::lua {\n\ntemplate <> struct Type<Wallet> {\n    static constexpr const char* name = "app.Wallet";\n    using Storage = std::shared_ptr<Wallet>;\n};\n\n} // namespace haylen::lua\n'
        assert LuaModulesTest.unnamed_types("Wallet.hpp", bound) == ['Wallet.hpp: the type "Wallet" names its metatable with "name" instead of "kName".']
        assert LuaModulesTest.unnamed_types("Wallet.hpp", bound.replace(" name = ", " kName = ")) == []
