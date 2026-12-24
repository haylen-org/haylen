import json
import re
from collections import defaultdict
from typing import ClassVar, NamedTuple

from haylen.core.repository import Repository
from tests.support.engine_sources import EngineSources


class TypeNamesTest:
    """Every type of 2D and 3D takes its dimension, one name belongs to one public type of both dimensions, and a type of Lua and a registered type have the name of their C++ type, as `AGENTS.md` describes under its naming."""

    class LuaType(NamedTuple):
        """A type of Lua with the type of C++ that its binding holds and the source that names it."""

        path: str
        cpp: str
        name: str

    DEFINITION = re.compile(r"^(?:template <[^\n]*>(?:\n *requires[^\n]*\n)? ?)?(?P<kind>class|struct|enum class|using) (?:\[\[\w+\]\] )?(?P<name>\w+)(?= (?:final )?[:{=])", re.MULTILINE)
    NAMESPACE = re.compile(r"^namespace haylen::(?P<name>[\w:]+) \{", re.MULTILINE)
    BINDING = re.compile(r"^template <[^\n]*> struct Type<(?:const )?(?P<cpp>[\w:]+)[^\n{]*> \{(?P<body>.*?)^\};", re.MULTILINE | re.DOTALL)
    LUA_NAME = re.compile(r'\bkName = "haylen\.(?P<name>\w+)"')
    # The description that a class gives the registry of types or the kinds of the UI, and the name that it registers.
    DESCRIPTION = re.compile(r"(?:(?P<owner>[\w:]+)::)?describe\((?:\w+::)*(?:Type|Kind)Builder<(?P<cpp>[\w:]+)>& (?P<builder>\w+)\)[^{;]*\{")
    COMPONENT = re.compile(r"\w+Component[23]D")
    CODE = ("engine/include/", "engine/src/", "engine/lua/")
    PUBLIC = "engine/include/"
    # The readers of formats belong to one dimension by nature, so their contexts carry no number.
    FORMATS: ClassVar[dict[str, str]] = {"tiled": "2D", "gltf": "3D"}
    # The folders of a graphics API, whose name ends like a dimension.
    GRAPHICS_APIS = frozenset({"direct3d", "direct3d11", "direct3d12"})
    # The names that several contexts of a dimension share, each with its reason.
    SHARED_ROLES = re.compile(r"Backends?(?:Registry)?[23]D(?:Client|Provider)?")
    SHARED_REASON = "Physics and navigation each play through backends, whose interface, registry, clients and providers have the same role in both."
    # The types of Lua whose name follows no type of C++, each with its reason.
    LUA_EXCEPTIONS: ClassVar[dict[str, str]] = {
        "MapAsset2D": "A loaded map is the `const` map of its asset, which scripts copy into a `Map2D` before they edit it, so one type of C++ gives two types of Lua.",
        "MessagePack": "The codec that a script makes is known by its format, and the extensions that C++ keeps are all that it holds.",
    }
    # The registered names that are not the ones of their classes, each with its reason.
    REGISTERED_EXCEPTIONS: ClassVar[dict[str, str]] = {
        "PointerComponent3D": "The target of a pointer outlives its component while a press lasts, so its class stands beside the component whose settings it registers.",
        "Sound": "The data of a sound registers under the name of `audio::Sound`, the handle that C++ and scripts hold.",
    }

    @staticmethod
    def dimension(namespace: str) -> str | None:
        """The dimension of a namespace, `2D` or `3D`, or none for one without a dimension."""
        for part in reversed(namespace.split("::")):
            if part in TypeNamesTest.GRAPHICS_APIS:
                return None
            if part in TypeNamesTest.FORMATS:
                return TypeNamesTest.FORMATS[part]
            if part.endswith(("2d", "3d")):
                return part[-2:].upper()
        return None

    @staticmethod
    def definitions(path: str, text: str) -> list[tuple[str, str]]:
        """The namespace and the name of every type that a file defines at the scope of a namespace, without the local aliases of a source."""
        spaces = [(match.start(), match.group("name")) for match in TypeNamesTest.NAMESPACE.finditer(text)]
        found = []
        for match in TypeNamesTest.DEFINITION.finditer(text):
            around = [name for start, name in spaces if start < match.start()]
            local = match.group("kind") == "using" and not path.endswith((".h", ".hpp"))
            if around and not local:
                found.append((around[-1], match.group("name")))
        return found

    @staticmethod
    def without_dimension(path: str, text: str) -> list[str]:
        """The types of a file that belong to a dimension and do not take it."""
        wrong = []
        for namespace, name in TypeNamesTest.definitions(path, text):
            dimension = TypeNamesTest.dimension(namespace)
            if dimension is not None and dimension not in name:
                wrong.append(f"{path}: {namespace}::{name}")
        return wrong

    @staticmethod
    def lua_types(path: str, text: str) -> list[TypeNamesTest.LuaType]:
        found = []
        for match in TypeNamesTest.BINDING.finditer(text):
            name = TypeNamesTest.LUA_NAME.search(match.group("body"))
            if name is not None:
                found.append(TypeNamesTest.LuaType(path, match.group("cpp").removeprefix("haylen::"), name.group("name")))
        return found

    @staticmethod
    def follows(entry: TypeNamesTest.LuaType) -> bool:
        """Whether the name of a type of Lua is the one of its C++ type, with the word of its context in front only for a type without a dimension. A type that a binding nests, or one of the Lua layer, holds the type of C++ and takes its name from it."""
        if entry.cpp.startswith("lua::") or entry.name in TypeNamesTest.LUA_EXCEPTIONS:
            return True
        *around, name = entry.cpp.split("::")
        if any(part.endswith("Binding") for part in around):
            return True
        dimension = TypeNamesTest.dimension("::".join(around))
        if dimension is None:
            context = around[-1] if around else ""
            return entry.name in (name, context[:1].upper() + context[1:] + name)
        if around[-1][:1].isupper():
            # A type that a class nests takes the words of the class where its own word alone says too little.
            words = around[-1].removesuffix(dimension)
            return entry.name in (name + dimension, words + name + dimension)
        return entry.name == name

    @staticmethod
    def misnamed(path: str, text: str) -> list[str]:
        """The types of a file that register under another name than the one of their class. A nested type takes the word of its class, a type without a dimension may take the one of its context, and the settings of a component register under the component."""
        described = list(TypeNamesTest.DESCRIPTION.finditer(text))
        spaces = [(match.start(), match.group("name")) for match in TypeNamesTest.NAMESPACE.finditer(text)]
        classes = [(match.start(), match.group("name")) for match in TypeNamesTest.DEFINITION.finditer(text)]
        wrong = []
        for index, match in enumerate(described):
            end = described[index + 1].start() if index + 1 < len(described) else len(text)
            name = re.compile(rf"\b{match.group('builder')}\s*\.name\(\"(\w+)\"\)").search(text, match.end(), end)
            if name is None or name.group(1) in TypeNamesTest.REGISTERED_EXCEPTIONS:
                continue

            own = match.group("cpp").rpartition("::")[2]
            around = match.group("owner").split("::")[:-1] if match.group("owner") else [kind for start, kind in classes if start < match.start()][-1:]
            outer = "".join(part for part in around if part != own)
            namespace = [space for start, space in spaces if start < match.start()][-1]
            context = namespace.rpartition("::")[2]
            allowed = {outer} if TypeNamesTest.COMPONENT.fullmatch(outer) else {own, outer + own}
            if TypeNamesTest.dimension(namespace) is None:
                allowed.add(context[:1].upper() + context[1:] + outer + own)
            if name.group(1) not in allowed:
                wrong.append(f"{path}: {name.group(1)} of {namespace}::{'::'.join([*around, own])}")
        return wrong

    @staticmethod
    def code() -> dict[str, str]:
        return {path: text for path, text in EngineSources.read().items() if path.startswith(TypeNamesTest.CODE) and "/tests/" not in path}

    @staticmethod
    def every_lua_type() -> list[TypeNamesTest.LuaType]:
        return [entry for path, text in TypeNamesTest.code().items() for entry in TypeNamesTest.lua_types(path, text)]

    def test_every_type_of_a_dimension_takes_it(self):
        wrong = [entry for path, text in TypeNamesTest.code().items() for entry in TypeNamesTest.without_dimension(path, text)]
        assert wrong == [], f"These types belong to 2D or 3D and do not take their dimension: {sorted(wrong)}."

    def test_every_type_of_the_contract_of_a_dimension_takes_it(self):
        wrong = []
        for path in sorted((Repository.ENGINE / "contract").glob("*.json")):
            dimension = TypeNamesTest.dimension(path.stem)
            if dimension is None:
                continue
            description = json.loads(path.read_text(encoding="utf-8"))
            for kind in ("enums", "structs", "interfaces", "services"):
                wrong += [f"{path.stem}: {entry['name']}" for entry in description.get(kind, []) if dimension not in entry["name"]]
        assert wrong == [], f"These types of the plugin contract belong to 2D or 3D and do not take their dimension: {wrong}."

    def test_every_type_of_lua_of_a_dimension_ends_with_it(self):
        wrong = []
        for entry in TypeNamesTest.every_lua_type():
            folder = next((part.upper() for part in entry.path.split("/") if part in ("2d", "3d")), None)
            dimension = folder or TypeNamesTest.dimension(entry.cpp.rpartition("::")[0])
            if dimension is not None and not entry.name.endswith(dimension):
                wrong.append(f"{entry.path}: haylen.{entry.name}")
        assert wrong == [], f"These types of Lua belong to 2D or 3D and do not end with their dimension: {sorted(wrong)}."

    def test_a_name_belongs_to_one_public_type_of_both_dimensions(self):
        owners = defaultdict(set)
        for path, text in TypeNamesTest.code().items():
            if path.startswith(TypeNamesTest.PUBLIC):
                for namespace, name in TypeNamesTest.definitions(path, text):
                    if TypeNamesTest.dimension(namespace) is not None:
                        owners[name].add(namespace)
        shared = {name: sorted(spaces) for name, spaces in owners.items() if len(spaces) > 1 and not TypeNamesTest.SHARED_ROLES.fullmatch(name)}
        assert shared == {}, f"These names belong to several public types of 2D and 3D: {shared}. Only the roles of backends share theirs. {TypeNamesTest.SHARED_REASON}"

    def test_a_name_belongs_to_one_type_of_lua(self):
        owners = defaultdict(set)
        for entry in TypeNamesTest.every_lua_type():
            owners[entry.name].add(f"{entry.cpp} of {entry.path}")
        shared = {name: sorted(types) for name, types in owners.items() if len(types) > 1}
        assert shared == {}, f"These names belong to several types of Lua: {shared}."

    def test_a_type_of_lua_takes_the_name_of_its_cpp_type(self):
        wrong = [f"{entry.path}: haylen.{entry.name} of {entry.cpp}" for entry in TypeNamesTest.every_lua_type() if not TypeNamesTest.follows(entry)]
        assert wrong == [], f"These types of Lua do not take the name of their C++ type: {sorted(wrong)}."

    def test_a_registered_type_takes_the_name_of_its_class(self):
        wrong = [entry for path, text in TypeNamesTest.code().items() for entry in TypeNamesTest.misnamed(path, text)]
        assert wrong == [], f"These types register under another name than the one of their class: {sorted(wrong)}."
