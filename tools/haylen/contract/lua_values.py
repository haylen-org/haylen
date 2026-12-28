from typing import Any, ClassVar

from haylen.contract.c_header_writer import CHeaderWriter
from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_entry import ContractEntry
from haylen.contract.contract_names import ContractNames
from haylen.contract.contract_type import ContractType
from haylen.core.errors.invalid_manifest_error import InvalidManifestError


class LuaValues:
    """Writes the C++ that moves each value kind of the contract between the Lua stack and the C++ layer for one generated class of the Lua layer, and gathers the helpers of its structs, lists, objects, callbacks and sinks and the headers they use, so the class lists them once."""

    # The kinds that `lua::Stack` moves as one Lua value.
    STACK: ClassVar[frozenset[str]] = frozenset(
        {"bool", "i32", "u32", "i64", "u64", "f32", "f64", "vec2", "vec3", "vec4", "dvec3", "quat", "mat3", "mat4", "rect", "color", "transform2d", "box3d", "handle", "enum"}
    )
    # The kinds that `lua::ContractValues` moves by functions of their own names.
    OWN: ClassVar[dict[str, str]] = {"char": "Character", "name": "Name", "bytes": "Bytes", "view": "View", "instance": "Instance", "owner": "Owner"}
    MATH: ClassVar[frozenset[str]] = frozenset({"vec2", "vec3", "vec4", "dvec3", "quat", "mat3", "mat4", "rect", "color", "transform2d", "box3d"})
    # The kinds whose reading keeps something in the storage of the call.
    KEPT: ClassVar[frozenset[str]] = frozenset({"string", "bytes", "view", "callVariant", "callback", "sink", "list"})

    FOLDER = "haylen/lua"

    @staticmethod
    def namespace(context: str) -> str:
        """The namespace of the generated classes of a context, which the context `lua` of the Lua layer shares with the layer itself."""
        return "haylen::lua" if context == "lua" else f"haylen::lua::{context}"

    @staticmethod
    def folder(context: str) -> str:
        """The folder of the generated classes of a context, relative to the public headers of the Lua layer."""
        return LuaValues.FOLDER if context == "lua" else f"{LuaValues.FOLDER}/{ContractNames.folder(context)}"

    def __init__(self, description: ContractDescription, refusals: dict[str, str], *, lasting: bool = False) -> None:
        """The `refusals` say why Lua cannot implement each service and interface that they name, and every other one a table of a script implements. The storage of a class whose values are `lasting` outlives its calls, so a table that it reads again keeps the provider that it became."""
        self.description = description
        self.refusals = refusals
        self.lasting = lasting
        self.helpers: dict[str, list[str]] = {}
        self.uses: set[str] = {"<lua.hpp>", '"haylen/lua/ContractValues.hpp"', '"haylen/lua/Stack.hpp"'}

    def entry(self, context: str, owner: str | None, parsed: ContractType) -> ContractEntry:
        found = self.description.resolve(context, owner, parsed.argument or "")
        if found is None:
            raise InvalidManifestError(f'The type "{parsed.text()}" of the description of the context "{context}" names no entry of the description. Describe it, or name one that exists.')
        return found

    def cpp_type(self, context: str, owner: str | None, parsed: ContractType) -> str:
        """The C++ type of a value seen from the namespace of the Lua layer, where every name of the engine is written in full."""
        if parsed.kind in ContractType.CPP_SCALARS:
            scalar = ContractType.CPP_SCALARS[parsed.kind]
            return f"haylen::{scalar}" if scalar.startswith(("core::", "math::")) else scalar
        if parsed.kind == "list" and parsed.item is not None:
            return f"std::span<{parsed.items(self.c_type(context, owner, parsed.item))}>"
        simple = {"handle": "HaylenHandle", "callback": "HaylenCallback", "sink": "HaylenSink"}
        if parsed.kind in simple:
            return simple[parsed.kind]
        entry = self.entry(context, owner, parsed)
        self.uses.add(f'"{entry.cpp_header()}"')
        return entry.cpp_type("lua.scripted")

    def c_type(self, context: str, owner: str | None, parsed: ContractType) -> str:
        return CHeaderWriter(self.description).c_type(context, owner, parsed)

    def kept(self, context: str, owner: str | None, parsed: ContractType) -> bool:
        """Whether reading the value keeps something in the storage of the call."""
        if parsed.kind in LuaValues.KEPT:
            return True
        if parsed.kind == "object":
            return self.entry(context, owner, parsed).qualified() not in self.refusals
        if parsed.kind == "struct":
            entry = self.entry(context, owner, parsed)
            return any(self.kept(entry.context, entry.owner, LuaValues.parse(field["type"])) for field in entry.data["fields"])
        return False

    @staticmethod
    def literal(text: str) -> str:
        escaped = text.replace("\\", "\\\\").replace('"', '\\"')
        return f'"{escaped}"'

    @staticmethod
    def parse(text: str) -> ContractType:
        parsed = ContractType.parse(text)
        if parsed is None:
            raise InvalidManifestError(f'The type "{text}" of the description names no value kind.')
        return parsed

    def helper(self, context: str, owner: str | None, parsed: ContractType) -> str:
        """The name that the helpers of a value take, after its kind, or after the holder and the name of the entry that it names."""
        if parsed.kind == "list" and parsed.item is not None:
            return self.helper(context, owner, parsed.item) + "List"
        if parsed.argument is None or parsed.kind == "handle":
            return ContractNames.pascal(parsed.kind)
        entry = self.entry(context, owner, parsed)
        return ContractNames.pascal(entry.context) + (entry.owner or "") + entry.name

    def push(self, context: str, owner: str | None, parsed: ContractType, expression: str, lent: str | None) -> str:
        """The statement that pushes a value of the C++ layer, where `lent` names the `Lent` of a call that lends its objects and sinks, or nothing for a value that the script keeps."""
        if parsed.kind in LuaValues.STACK:
            if parsed.kind in LuaValues.MATH:
                self.uses.add('"haylen/lua/TypeConverter.hpp"')
            return f"haylen::lua::Stack::push(L, {expression});"
        if parsed.kind == "string":
            return f"haylen::lua::Stack::push(L, {expression});"
        if parsed.kind in ContractType.VARIANTS:
            self.uses |= {'"haylen/core/Variant.hpp"', '"haylen/lua/VariantConverter.hpp"'}
            return f"haylen::lua::VariantConverter::push(L, {expression});"
        if parsed.kind in LuaValues.OWN:
            return f"haylen::lua::ContractValues::push{LuaValues.OWN[parsed.kind]}(L, {expression});"
        if parsed.kind == "object":
            entry = self.entry(context, owner, parsed)
            return f'haylen::lua::ContractValues::pushObject(L, {expression}.getObject(), "{entry.qualified()}"{", &" + lent if lent else ""});'
        if parsed.kind == "callback":
            name = self.struct_helpers(context, owner, parsed, callback=True)
            return f"haylen::lua::ContractValues::pushCallback(L, {expression}, &call{name});"
        if parsed.kind == "sink":
            if lent is None:
                raise InvalidManifestError(f'The sink "{parsed.text()}" of the context "{context}" reaches Lua outside a call that lends it. Pass a sink only as a parameter of a function.')
            name = self.struct_helpers(context, owner, parsed, sink=True)
            return f"haylen::lua::ContractValues::pushSink(L, {expression}, &write{name}, {lent});"
        if parsed.kind == "struct":
            return f"push{self.struct_helpers(context, owner, parsed, push=True)}(L, {expression});"
        if parsed.kind == "list":
            return f"push{self.list_helpers(context, owner, parsed, push=True)}(L, {expression});"
        raise InvalidManifestError(f'The value kind "{parsed.kind}" of the context "{context}" has no form in Lua.')

    def read(self, context: str, owner: str | None, parsed: ContractType, index: str, storage: str, optional: bool = False, borrowed: bool = False) -> str:
        """The expression that reads a value at `index` of the stack, whose texts, bytes, items and providers `storage` keeps, where `nil` stands for an `optional` object that is missing and a `borrowed` object stays with the script."""
        if parsed.kind in LuaValues.STACK:
            if parsed.kind in LuaValues.MATH:
                self.uses.add('"haylen/lua/TypeConverter.hpp"')
            return f"haylen::lua::Stack::read<{self.cpp_type(context, owner, parsed)}>(L, {index})"
        if parsed.kind == "string":
            return f"{storage}.keepText(haylen::lua::Stack::read<std::string_view>(L, {index}))"
        if parsed.kind == "variant":
            self.uses |= {'"haylen/core/Variant.hpp"', '"haylen/lua/VariantConverter.hpp"'}
            return f"haylen::lua::VariantConverter::read(L, {index})"
        if parsed.kind == "callVariant":
            self.uses.add('"haylen/core/Variant.hpp"')
            return f"haylen::lua::ContractValues::readCallVariant(L, {index}, {storage})"
        if parsed.kind in ("bytes", "view"):
            return f"haylen::lua::ContractValues::read{LuaValues.OWN[parsed.kind]}(L, {index}, {storage})"
        if parsed.kind in LuaValues.OWN:
            return f"haylen::lua::ContractValues::read{LuaValues.OWN[parsed.kind]}(L, {index})"
        if parsed.kind == "object":
            name = self.object_helper(context, owner, parsed, borrowed)
            kept = f", {storage}" if self.kept(context, owner, parsed) else ""
            read = f"read{name}(L, {index}{kept})"
            return f"lua_isnoneornil(L, {index}) ? {self.cpp_type(context, owner, parsed)}() : {read}" if optional else read
        if parsed.kind == "callback":
            name = self.struct_helpers(context, owner, parsed, from_c=True)
            return f"haylen::lua::ContractValues::readCallback(L, {index}, &pushC{name}, {storage})"
        if parsed.kind == "sink":
            name = self.struct_helpers(context, owner, parsed, from_c=True)
            return f"haylen::lua::ContractValues::readSink(L, {index}, &pushC{name}, {storage})"
        if parsed.kind == "struct":
            name = self.struct_helpers(context, owner, parsed, read=True)
            kept = f", {storage}" if self.kept(context, owner, parsed) else ""
            return f"read{name}(L, {index}{kept})"
        if parsed.kind == "list":
            return f"read{self.list_helpers(context, owner, parsed, read=True)}(L, {index}, {storage})"
        raise InvalidManifestError(f'The value kind "{parsed.kind}" of the context "{context}" has no form in Lua.')

    def from_c(self, context: str, owner: str | None, parsed: ContractType, expression: str) -> str:
        """The C++ form of a value in its C form, such as an item of a list."""
        if parsed.kind in ContractType.CONVERTED:
            self.uses.add('"haylen/core/ContractValues.hpp"')
            return f"haylen::core::ContractValues::{parsed.conversion('from')}({expression})"
        if parsed.kind == "enum":
            return f"static_cast<{self.cpp_type(context, owner, parsed)}>({expression})"
        if parsed.kind == "struct":
            return f"{self.cpp_type(context, owner, parsed)}::fromC({expression})"
        if parsed.kind == "object":
            return f"{self.cpp_type(context, owner, parsed)}({expression})"
        return expression

    def to_c(self, context: str, owner: str | None, parsed: ContractType, expression: str) -> str:
        if parsed.kind in ContractType.CONVERTED:
            self.uses.add('"haylen/core/ContractValues.hpp"')
            return f"haylen::core::ContractValues::{parsed.conversion('to')}({expression})"
        if parsed.kind == "enum":
            return f"static_cast<std::uint32_t>({expression})"
        if parsed.kind == "struct":
            return f"{self.cpp_type(context, owner, parsed)}::toC({expression})"
        if parsed.kind == "object":
            return f"{expression}.getObject()"
        return expression

    def struct_helpers(self, context: str, owner: str | None, parsed: ContractType, push: bool = False, read: bool = False, callback: bool = False, sink: bool = False, from_c: bool = False) -> str:
        """Writes the helpers of a struct that a class uses: the one that pushes it, the one that reads it, the writer of a callback or a sink that takes it, or the pusher of its C form that a callback or a sink of a script receives, and returns the name they share."""
        parsed = ContractType("struct", argument=parsed.argument)
        entry = self.entry(context, owner, parsed)
        name = self.helper(context, owner, parsed)
        cpp = self.cpp_type(context, owner, parsed)
        c_name = entry.c_type()
        kept = self.kept(context, owner, parsed)
        if (push or from_c) and f"push{name}" not in self.helpers:
            self.helpers[f"push{name}"] = []
            self.helpers[f"push{name}"] = self.struct_push(entry, name, cpp)
        if (read or callback or sink) and f"read{name}" not in self.helpers:
            self.helpers[f"read{name}"] = []
            self.helpers[f"read{name}"] = self.struct_read(entry, name, cpp, kept)
        if callback and f"call{name}" not in self.helpers:
            self.helpers[f"call{name}"] = self.writer(name, cpp, c_name, "call", "const haylen::core::ContractCallback& callback", "callback.invoke(converted.header);", kept)
        if sink and f"write{name}" not in self.helpers:
            self.helpers[f"write{name}"] = self.writer(name, cpp, c_name, "write", "const HaylenSink& sink", "sink.write(sink.user, &converted);", kept)
        if from_c and f"pushC{name}" not in self.helpers:
            self.uses.add('"haylen/core/ContractStruct.hpp"')
            self.helpers[f"pushC{name}"] = [f"static void pushC{name}(lua_State* L, const void* value) {{", f"    push{name}(L, haylen::core::ContractStruct::read<{cpp}>(value));", "}"]
        return name

    def struct_push(self, entry: ContractEntry, name: str, cpp: str) -> list[str]:
        fields = entry.data["fields"]
        lines = [f"static void push{name}(lua_State* L, const {cpp}& value) {{", f"    lua_createtable(L, 0, {len(fields)});"]
        for field in fields:
            field_type = LuaValues.parse(field["type"])
            lines += [f"    {self.push(entry.context, entry.owner, field_type, 'value.' + field['name'], None)}", f'    lua_setfield(L, -2, "{field["name"]}");']
        return [*lines, "}"]

    def struct_read(self, entry: ContractEntry, name: str, cpp: str, kept: bool) -> list[str]:
        """Reads a table into a struct, where a missing field keeps its empty value, unless it is an object that the struct needs, and the storage keeps what its fields borrow, such as the sink of a function, for the call."""
        storage = ", haylen::lua::ContractValues::Storage& storage" if kept else ""
        lines = [
            f"[[nodiscard]] static {cpp} read{name}(lua_State* L, int index{storage}) {{",
            "    haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);",
            "    const int table = lua_absindex(L, index);",
            f"    {cpp} result;",
        ]
        for field in entry.data["fields"]:
            field_type = LuaValues.parse(field["type"])
            value = self.read(entry.context, entry.owner, field_type, "-1", "storage")
            reader = "requireField" if field_type.kind == "object" and "optional" not in field else "readField"
            lines.append(f'    haylen::lua::ContractValues::{reader}(L, table, "{field["name"]}", [&] {{ result.{field["name"]} = {value}; }});')
        return [*lines, "    return result;", "}"]

    @staticmethod
    def writer(name: str, cpp: str, c_name: str, verb: str, target: str, hand: str, kept: bool) -> list[str]:
        """The function that reads the table of a struct and hands its C form to a callback or a sink, which keeps what it read until it handed it over."""
        lines = [f"static void {verb}{name}(lua_State* L, int index, {target}) {{"]
        if kept:
            lines += ["    haylen::lua::ContractValues::Storage storage;", f"    const {cpp} value = read{name}(L, index, storage);"]
        else:
            lines.append(f"    const {cpp} value = read{name}(L, index);")
        return [*lines, f"    const {c_name} converted = {cpp}::toC(value);", f"    {hand}", "}"]

    def list_helpers(self, context: str, owner: str | None, parsed: ContractType, push: bool = False, read: bool = False) -> str:
        """Writes the helpers that push a list as a table and read a table as a list, whose items the storage keeps in their C form, with the C++ values whose C forms borrow from them."""
        item = parsed.item
        assert item is not None
        if parsed.mutable:
            raise InvalidManifestError(
                f'The list "{parsed.text()}" of the context "{context}" has no form in Lua, since the changes of a table would never reach its items. Give the entry the reason why it stays out of Lua.'
            )
        self.uses |= {"<span>", "<cstddef>"}
        name = self.helper(context, owner, parsed)
        c_item = self.c_type(context, owner, item)
        constant = parsed.items(c_item)
        if push and f"push{name}" not in self.helpers:
            self.helpers[f"push{name}"] = []
            value = self.from_c(context, owner, item, "items[position]")
            self.helpers[f"push{name}"] = [
                f"static void push{name}(lua_State* L, std::span<{constant}> items) {{",
                "    lua_createtable(L, static_cast<int>(items.size()), 0);",
                "    for (std::size_t position = 0; position < items.size(); ++position) {",
                f"        {self.push(context, owner, item, value, None)}",
                "        lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));",
                "    }",
                "}",
            ]
        if read and f"read{name}" not in self.helpers:
            self.helpers[f"read{name}"] = []
            borrowed = item.kind in ("struct", *ContractType.VARIANTS)
            lines = [
                f"[[nodiscard]] static std::span<{constant}> read{name}(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {{",
                "    haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);",
                "    const int table = lua_absindex(L, index);",
                "    const auto count = static_cast<std::size_t>(luaL_len(L, table));",
                f"    const std::span<{c_item}> items = storage.makeItems<{c_item}>(count);",
            ]
            if borrowed:
                cpp_item = self.cpp_type(context, owner, item)
                lines.append(f"    const std::span<{cpp_item}> values = storage.makeItems<{cpp_item}>(count);")
            lines += ["    for (std::size_t position = 0; position < count; ++position) {"]
            value = self.read(context, owner, item, "-1", "storage")
            if borrowed:
                lines.append(f"        haylen::lua::ContractValues::readItem(L, table, position + 1, [&] {{ values[position] = {value}; }});")
                lines.append(f"        items[position] = {self.to_c(context, owner, item, 'values[position]')};")
            else:
                lines.append(f"        haylen::lua::ContractValues::readItem(L, table, position + 1, [&] {{ items[position] = {self.to_c(context, owner, item, value)}; }});")
            lines += ["    }", "    return items;", "}"]
            self.helpers[f"read{name}"] = lines
        return name

    @staticmethod
    def releases(holder: dict[str, Any]) -> bool:
        """Whether whoever receives an object of the interface lets it go once with its function `release`."""
        return any(LuaValues.lets_go(function) for function in holder.get("functions", []))

    @staticmethod
    def lets_go(function: dict[str, Any]) -> bool:
        """Whether the function is the `release` that lets go of its object, which a table of Lua may leave out, since Lua lets go of its values by itself."""
        return function["name"] == "release" and not function["parameters"]

    def taken(self, context: str, owner: str | None, parsed: ContractType, marked: bool) -> list[tuple[str, ...]]:
        """The objects of an argument that its call takes over, each by the path of its field through the structs of the argument, which is empty for the argument itself."""
        if marked:
            return [()]
        if parsed.kind != "struct":
            return []
        entry = self.entry(context, owner, parsed)
        found = []
        for field in entry.data["fields"]:
            inner = self.taken(entry.context, entry.owner, LuaValues.parse(field["type"]), "taken" in field)
            found += [(field["name"], *path) for path in inner]
        return found

    @staticmethod
    def hand_over(index: str, path: tuple[str, ...], receiver: str) -> str:
        """The statement that ends the client of an object that a script handed over, where `receiver` tells whom the object belongs to from then on."""
        fields = ", ".join(LuaValues.literal(field) for field in path)
        return f"haylen::lua::ContractValues::handOver(L, {index}, {{{fields}}}, {LuaValues.literal(receiver)});"

    def object_helper(self, context: str, owner: str | None, parsed: ContractType, borrowed: bool = False) -> str:
        """Writes the helper that reads the client of an object of an interface, or a table that becomes a provider of the interface when Lua can implement it, which the storage keeps."""
        entry = self.entry(context, owner, parsed)
        released = self.releases(entry.data) and not borrowed
        name = self.helper(context, owner, parsed) + ("BorrowedObject" if borrowed else "Object")
        if f"read{name}" in self.helpers:
            return name
        cpp = self.cpp_type(context, owner, parsed)
        qualified = entry.qualified()
        refusal = self.refusals.get(qualified)
        storage = ", haylen::lua::ContractValues::Storage& storage" if refusal is None else ""
        lines = [
            f"[[nodiscard]] static {cpp} read{name}(lua_State* L, int index{storage}) {{",
            "    HaylenObject object{};",
            f'    if (haylen::lua::ContractValues::testObject(L, index, "{qualified}", object)) {{',
            f"        return {cpp}(object);",
            "    }",
        ]
        if refusal is None:
            self.uses |= {"<memory>", "<string>", f'"{LuaValues.folder(entry.context)}/{ContractNames.scripted(entry.name)}.hpp"', '"haylen/lua/Reference.hpp"'}
            lines.append("    if (lua_istable(L, index)) {")
            if self.lasting and not released:
                lines += [
                    f'        if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "{qualified}")) {{',
                    f"            return {cpp}(kept->getProvidedObject());",
                    "        }",
                ]
            scripted = f"{LuaValues.namespace(entry.context)}::{ContractNames.scripted(entry.name)}"
            lines += [
                f"        auto provider = std::make_unique<{scripted}>();",
                "        if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {",
                f'            haylen::lua::ContractValues::refuseIncomplete(L, index, "{qualified}", missing);',
                "        }",
                "        provider->bindTable(haylen::lua::Reference(L, index));",
                "        const HaylenObject made = provider->getProvidedObject();",
                f"        storage.{'keepUntilRelease' if self.lasting and released else 'keepProvider'}(std::move(provider));",
                f"        return {cpp}(made);",
                "    }",
                f'    haylen::lua::ContractValues::refuseObject(L, index, "{qualified}");',
            ]
        else:
            lines.append(f'    haylen::lua::ContractValues::refuseObject(L, index, "{qualified}", {LuaValues.literal(refusal)});')
        self.helpers[f"read{name}"] = [*lines, f"    return {cpp}();", "}"]
        return name

    def helper_lines(self, indent: str) -> list[str]:
        """Every helper that the class uses, in the order that their names sort, each after a blank line."""
        lines: list[str] = []
        for name in sorted(self.helpers):
            lines += ["", *[f"{indent}{line}" if line else "" for line in self.helpers[name]]]
        return lines
