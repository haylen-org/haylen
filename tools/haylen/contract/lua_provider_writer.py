from typing import Any, ClassVar

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_entry import ContractEntry
from haylen.contract.contract_names import ContractNames
from haylen.contract.contract_type import ContractType
from haylen.core.errors.invalid_manifest_error import InvalidManifestError


class LuaProviderWriter:
    """Writes the providers of the Lua layer, through which the Lua part of a plugin gives a service of the contract from the table of its plugin file: for each service whose functions all run on the frame thread and take and return only values that Lua carries, a class `lua::<context>::Scripted<Service>` that derives from the provider of the service and from `lua::ScriptedProvider` and calls the method of the table with the name of each function, and the class `lua::ScriptedProviders`, which makes the provider of a service by its name or tells why Lua cannot provide it."""

    FOLDER = "haylen/lua"
    INDEX = "haylen/lua/ScriptedProviders.hpp"
    # The kinds that Lua carries as one value that `lua::Stack` converts.
    STACK: ClassVar[frozenset[str]] = frozenset(
        {"bool", "i32", "u32", "i64", "u64", "f32", "f64", "string", "vec2", "vec3", "vec4", "quat", "mat3", "mat4", "rect", "color", "handle", "owner", "enum"}
    )
    # What a sentence says of a function of each thread besides the frame thread.
    THREADS: ClassVar[dict[str, str]] = {"any": "any thread may call", "worker": "runs on the threads of the workers", "realtime": "runs on the realtime thread of the audio"}
    # What a sentence calls a value of each kind that Lua does not carry.
    WORDS: ClassVar[dict[str, str]] = {
        "bytes": "bytes",
        "name": "a name of the contract",
        "transform2d": "a 2D transform",
        "view": "a data view",
        "instance": "an instance of a registered type",
        "list": "a list",
        "object": "an object of an interface",
        "callback": "a callback",
        "sink": "a sink",
    }

    def __init__(self, description: ContractDescription) -> None:
        self.description = description

    def files(self) -> dict[str, str]:
        """The files of the providers and of their index by their paths relative to the public headers of the Lua layer."""
        written = {}
        provided = []
        refused = []
        for _, document in self.description.contexts:
            context = document["context"]
            for service in document.get("services", []):
                qualified = ContractNames.qualified(context, None, service["name"])
                refusal = self.refusal(context, service)
                if refusal is not None:
                    refused.append((qualified, refusal))
                    continue
                written[f"{LuaProviderWriter.FOLDER}/{context}/Scripted{service['name']}.hpp"] = self.provider(context, service)
                provided.append((qualified, context, service["name"]))
        written[LuaProviderWriter.INDEX] = self.index(provided, refused)
        return written

    def refusal(self, context: str, service: dict[str, Any]) -> str | None:
        """The sentence that says why a Lua plugin cannot provide the service, or nothing when it can."""
        qualified = ContractNames.qualified(context, None, service["name"])
        for function in service.get("functions", []):
            if function["thread"] != "frame":
                return f'The service "{qualified}" has the function "{function["name"]}", which {LuaProviderWriter.THREADS[function["thread"]]}, while Lua runs only on the frame thread, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin.'
            values = [("takes", parameter["type"]) for parameter in function["parameters"]]
            if "returns" in function:
                values.append(("returns", function["returns"]["type"]))
            for verb, text in values:
                kind = self.unsupported(context, service["name"], ContractType.parse(text))
                if kind is not None:
                    return f'The service "{qualified}" has the function "{function["name"]}", which {verb} {LuaProviderWriter.WORDS[kind]}, a value that Lua does not carry, so a Lua plugin cannot provide it. Provide it from the engine part of the plugin.'
        return None

    def unsupported(self, context: str, owner: str | None, parsed: ContractType | None) -> str | None:
        """The kind of a value that Lua does not carry inside a type, or nothing for a type that Lua carries whole."""
        if parsed is None:
            return "name"
        if parsed.kind in LuaProviderWriter.STACK or parsed.kind == "variant":
            return None
        if parsed.kind == "struct":
            entry = self.entry(context, owner, parsed)
            for field in entry.data["fields"]:
                kind = self.unsupported(entry.context, entry.owner, ContractType.parse(field["type"]))
                if kind is not None:
                    return kind
            return None
        return parsed.kind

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
        if parsed.kind in ("handle",):
            return "HaylenHandle"
        return self.entry(context, owner, parsed).cpp_type("lua.scripted")

    def structs(self, context: str, service: dict[str, Any], direction: str | None = None) -> list[ContractEntry]:
        """The structs that the functions of the service pass, the parameters with `parameters`, the results with `results` or both, with the structs of their fields, each once and after the structs it holds."""
        found: list[ContractEntry] = []
        for parsed in self.values(context, service, direction):
            self.collect(context, service["name"], parsed, found)
        return found

    def collect(self, context: str, owner: str | None, parsed: ContractType | None, found: list[ContractEntry]) -> None:
        if parsed is None or parsed.kind != "struct":
            return
        entry = self.entry(context, owner, parsed)
        if entry in found:
            return
        for field in entry.data["fields"]:
            self.collect(entry.context, entry.owner, ContractType.parse(field["type"]), found)
        found.append(entry)

    @staticmethod
    def values(context: str, service: dict[str, Any], direction: str | None = None) -> list[ContractType | None]:
        """The types of the parameters, the results or both of the functions of the service."""
        found = []
        for function in service.get("functions", []):
            if direction != "results":
                found += [ContractType.parse(parameter["type"]) for parameter in function["parameters"]]
            if direction != "parameters" and "returns" in function:
                found.append(ContractType.parse(function["returns"]["type"]))
        return found

    def provider(self, context: str, service: dict[str, Any]) -> str:
        name = service["name"]
        provider = f"haylen::{context}::{ContractNames.provider(name)}"
        structs = self.structs(context, service)
        functions = service.get("functions", [])
        uses = {
            "<string_view>",
            '"haylen/lua/ScriptedProvider.hpp"',
            '"haylen/lua/Stack.hpp"',
            f'"haylen/{context}/{ContractNames.provider(name)}.hpp"',
        }
        texts = any(self.texts_in(entry) for entry in self.structs(context, service, "results"))
        returned = [ContractType.parse(function["returns"]["type"]) for function in functions if "returns" in function]
        if texts:
            uses.add("<deque>")
        if texts or any(parsed is not None and parsed.kind == "string" for parsed in returned):
            uses.add("<string>")
        if any(not function.get("errors") for function in functions):
            uses.add("<exception>")
        kinds = self.kinds(context, service)
        if "variant" in kinds:
            uses |= {'"haylen/core/Variant.hpp"', '"haylen/lua/VariantConverter.hpp"'}
        if {"vec2", "vec3", "vec4", "quat", "mat3", "mat4", "rect", "color"} & kinds:
            uses.add('"haylen/lua/TypeConverter.hpp"')
        lines = [
            "#pragma once",
            "",
            *(["#include <lua.hpp>", ""] if structs else []),
            *self.includes(uses),
            "",
            f"namespace haylen::lua::{context} {{",
            "",
            f"// The provider of `{ContractNames.qualified(context, None, name)}` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. {service['documentation']}",
            f"class Scripted{name} final : public {provider}, public haylen::lua::ScriptedProvider {{",
            "  public:",
            f"    Scripted{name}() noexcept : ScriptedProvider(kService) {{}}",
            "",
            f'    static constexpr std::string_view kService = "{ContractNames.qualified(context, None, name)}";',
            "",
            "    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {",
            "        return getObject();",
            "    }",
        ]
        kept = []
        for function in functions:
            lines.append("")
            body, member = self.function(context, name, function)
            lines += body
            if member is not None:
                kept.append(member)
        private = [f"    {member}" for member in kept]
        if texts:
            private.append("    std::deque<std::string> texts;")
        helpers = []
        for entry in self.structs(context, service, "parameters"):
            helpers += ["", *self.push_struct(entry)]
        for entry in self.structs(context, service, "results"):
            helpers += ["", *self.read_struct(entry)]
        if private or helpers:
            lines += ["", "  private:"]
            lines += helpers[1:] if helpers else []
            if private:
                if helpers:
                    lines.append("")
                lines += private
        lines += ["};", "", f"}} // namespace haylen::lua::{context}"]
        return "\n".join(lines) + "\n"

    def kinds(self, context: str, service: dict[str, Any]) -> set[str]:
        """Every kind of value that the functions of the service pass, with the kinds of the fields of their structs."""
        found = {parsed.kind for parsed in LuaProviderWriter.values(context, service) if parsed is not None}
        for entry in self.structs(context, service):
            found |= {parsed.kind for parsed in (ContractType.parse(field["type"]) for field in entry.data["fields"]) if parsed is not None}
        return found

    def texts_in(self, entry: ContractEntry) -> bool:
        return any(ContractType.parse(field["type"]).kind == "string" for field in entry.data["fields"])

    @staticmethod
    def helper(entry: ContractEntry) -> str:
        """The name that the helpers of a struct take, after the service or interface that holds it and its own name."""
        return (entry.owner or "") + entry.name

    def function(self, context: str, owner: str, function: dict[str, Any]) -> tuple[list[str], str | None]:
        """The override of a function of the service, and the member that keeps its result when the result lives until the next call."""
        fails = bool(function.get("errors"))
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        name = function["name"]
        parameters = []
        for parameter in function["parameters"]:
            parsed = ContractType.parse(parameter["type"])
            assert parsed is not None
            cpp = self.cpp_type(context, owner, parsed)
            by_reference = parsed.kind in ("struct", "mat3", "mat4", "variant")
            parameters.append(f"const {cpp}& {parameter['name']}" if by_reference else f"{cpp} {parameter['name']}")
        member = None
        result_type = "void"
        if returned is not None:
            result_type = self.cpp_type(context, owner, returned)
            if returned.kind == "string":
                member = f"std::string {name}Result;"
            elif returned.kind == "variant":
                member = f"haylen::core::Variant {name}Result;"
                result_type = f"const {result_type}&"
        nodiscard = "[[nodiscard]] " if returned is not None else ""
        qualifier = "" if fails else " noexcept"
        head = f"    {nodiscard}{result_type} {name}({', '.join(parameters)}){qualifier} override {{"

        statements = []
        for parameter in function["parameters"]:
            parsed = ContractType.parse(parameter["type"])
            assert parsed is not None
            statements.append(self.push(context, owner, parsed, parameter["name"]))
        results = 0 if returned is None else 1
        statements.append(f"callMethod(L, {len(function['parameters'])}, {results});")
        local = None
        if returned is not None:
            if member is not None:
                statements.append(f"{name}Result = {self.read(context, owner, returned, '-1', kept=False)};")
            else:
                local = "result"
                statements.append(f"result = {self.read(context, owner, returned, '-1', kept=True)};")

        run = ["// clang-format off", f'runMethod("{name}", [&](lua_State* L) {{', *[f"    {statement}" for statement in statements], "});", "// clang-format on"]
        lines = [head]
        indent = "        "
        if returned is not None and returned.kind == "struct" and self.reads_texts(self.entry(context, owner, returned)):
            lines.append(f"{indent}texts.clear();")
        if local is not None:
            lines.append(f"{indent}{result_type} {local}{{}};")
        if fails:
            lines += [f"{indent}{line}" for line in run]
        else:
            lines.append(f"{indent}try {{")
            lines += [f"{indent}    {line}" for line in run]
            lines += [f"{indent}}} catch (const std::exception& failure) {{", f"{indent}    reportFailure(failure);", f"{indent}}}"]
        if returned is not None:
            lines.append(f"{indent}return {local or name + 'Result'};")
        lines.append("    }")
        return lines, member

    def push(self, context: str, owner: str | None, parsed: ContractType, expression: str) -> str:
        if parsed.kind == "variant":
            return f"haylen::lua::VariantConverter::push(L, {expression});"
        if parsed.kind == "struct":
            return f"push{LuaProviderWriter.helper(self.entry(context, owner, parsed))}(L, {expression});"
        return f"haylen::lua::Stack::push(L, {expression});"

    def read(self, context: str, owner: str | None, parsed: ContractType, index: str, kept: bool) -> str:
        """The expression that reads a value at `index` of the stack, whose text a struct keeps in `texts` until the next call."""
        if parsed.kind == "variant":
            return f"haylen::lua::VariantConverter::read(L, {index})"
        if parsed.kind == "struct":
            return f"read{LuaProviderWriter.helper(self.entry(context, owner, parsed))}(L, {index})"
        if parsed.kind == "string":
            if kept:
                return f"texts.emplace_back(haylen::lua::Stack::read<std::string>(L, {index}))"
            return f"haylen::lua::Stack::read<std::string>(L, {index})"
        return f"haylen::lua::Stack::read<{self.cpp_type(context, owner, parsed)}>(L, {index})"

    def push_struct(self, entry: ContractEntry) -> list[str]:
        cpp = entry.cpp_type("lua.scripted")
        fields = entry.data["fields"]
        lines = [f"    static void push{LuaProviderWriter.helper(entry)}(lua_State* L, const {cpp}& value) {{", f"        lua_createtable(L, 0, {len(fields)});"]
        for field in fields:
            parsed = ContractType.parse(field["type"])
            assert parsed is not None
            lines += [f"        {self.push(entry.context, entry.owner, parsed, 'value.' + field['name'])}", f'        lua_setfield(L, -2, "{field["name"]}");']
        lines.append("    }")
        return lines

    def read_struct(self, entry: ContractEntry) -> list[str]:
        """Reads a table into a struct, where a missing field keeps its empty value."""
        cpp = entry.cpp_type("lua.scripted")
        static = "" if self.reads_texts(entry) else "static "
        lines = [f"    [[nodiscard]] {static}{cpp} read{LuaProviderWriter.helper(entry)}(lua_State* L, int index) {{", f"        {cpp} result;"]
        for field in entry.data["fields"]:
            parsed = ContractType.parse(field["type"])
            assert parsed is not None
            lines += [
                f'        lua_getfield(L, index, "{field["name"]}");',
                "        if (!lua_isnil(L, -1)) {",
                f"            result.{field['name']} = {self.read(entry.context, entry.owner, parsed, '-1', kept=True)};",
                "        }",
                "        lua_pop(L, 1);",
            ]
        lines += ["        return result;", "    }"]
        return lines

    def reads_texts(self, entry: ContractEntry) -> bool:
        return self.texts_in(entry) or self.holds_texts(entry)

    def holds_texts(self, entry: ContractEntry) -> bool:
        """Whether a struct holds a struct with text at any depth, whose reading keeps it."""
        for field in entry.data["fields"]:
            parsed = ContractType.parse(field["type"])
            if parsed is not None and parsed.kind == "struct":
                inner = self.entry(entry.context, entry.owner, parsed)
                if self.texts_in(inner) or self.holds_texts(inner):
                    return True
        return False

    def index(self, provided: list[tuple[str, str, str]], refused: list[tuple[str, str]]) -> str:
        uses = {"<array>", "<memory>", "<string_view>", "<utility>", '"haylen/lua/ScriptedProvider.hpp"'}
        uses |= {f'"{LuaProviderWriter.FOLDER}/{context}/Scripted{name}.hpp"' for _, context, name in provided}
        lines = [
            "#pragma once",
            "",
            *self.includes(uses),
            "",
            "namespace haylen::lua {",
            "",
            "// The providers that the Lua part of a plugin gives for the services of the contract that its `plugin.json` declares, by the names of the services, and the reason that Lua cannot provide each other service.",
            "class ScriptedProviders final {",
            "  public:",
            "    // Makes the provider of a service, or null when Lua cannot provide it or the contract describes no service of the name.",
            "    [[nodiscard]] static std::unique_ptr<ScriptedProvider> create(std::string_view service) {",
        ]
        for qualified, context, name in provided:
            lines += [f'        if (service == "{qualified}") {{', f"            return std::make_unique<haylen::lua::{context}::Scripted{name}>();", "        }"]
        lines += ["        return nullptr;", "    }", ""]
        lines += [
            "    // The sentence that says why Lua cannot provide a service of the contract, or an empty text for a service that Lua provides or that the contract does not describe.",
            "    [[nodiscard]] static std::string_view findRefusal(std::string_view service) noexcept {",
            "        for (const auto& [name, refusal] : kRefusals) {",
            "            if (name == service) {",
            "                return refusal;",
            "            }",
            "        }",
            "        return {};",
            "    }",
            "",
            "  private:",
            f"    static constexpr std::array<std::pair<std::string_view, std::string_view>, {len(refused)}> kRefusals{{{{",
        ]
        lines += [f"        {{{LuaProviderWriter.literal(qualified)}, {LuaProviderWriter.literal(refusal)}}}," for qualified, refusal in refused]
        lines += ["    }};", "};", "", "} // namespace haylen::lua"]
        return "\n".join(lines) + "\n"

    @staticmethod
    def literal(text: str) -> str:
        escaped = text.replace("\\", "\\\\").replace('"', '\\"')
        return f'"{escaped}"'

    @staticmethod
    def includes(uses: set[str]) -> list[str]:
        system = sorted(use for use in uses if use.startswith("<"))
        engine = sorted(use for use in uses if use.startswith('"'))
        lines = [f"#include {use}" for use in system]
        if system and engine:
            lines.append("")
        lines += [f"#include {use}" for use in engine]
        return lines
