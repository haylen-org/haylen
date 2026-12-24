from typing import Any

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames
from haylen.contract.lua_provider_writer import LuaProviderWriter
from haylen.contract.lua_values import LuaValues


class LuaClientWriter:
    """Writes the clients of the Lua layer, through which scripts call the objects of the services and interfaces of the contract that the C++ layer hands them: for each service and interface that code outside the engine reaches through a table, a class `lua::<context>::<Name>ClientBinding` whose methods call the client of the C++ layer with the functions that the frame thread may call, and the class `lua::ContractClients`, which installs the metatable of every client as the Lua state starts and tells what a plugin file gives to contribute to each registry."""

    INDEX = "haylen/lua/ContractClients.hpp"
    # The threads whose functions scripts call, since Lua runs on the frame thread.
    CALLED = frozenset({"frame", "any"})

    def __init__(self, description: ContractDescription) -> None:
        self.description = description

    def files(self) -> dict[str, str]:
        written = {}
        bindings = []
        contributions = []
        refusals = LuaProviderWriter.refusals(self.description)
        for context, category, holder in LuaProviderWriter.holders(self.description):
            if holder.get("source") or LuaProviderWriter.reason(holder) is not None:
                continue
            name = holder["name"]
            written[f"{LuaValues.folder(context)}/{name}ClientBinding.hpp"] = self.binding(context, category, holder, refusals)
            bindings.append((context, name))
            contribution = self.contribution(context, holder, refusals)
            if category == "service" and holder["kind"] == "registry" and contribution is not None:
                contributions.append((ContractNames.qualified(context, None, name), contribution))
        written[LuaClientWriter.INDEX] = self.index(bindings, contributions)
        return written

    def contribution(self, context: str, holder: dict[str, Any], refusals: dict[str, str]) -> tuple[list[str], int] | None:
        """The names of the parameters of the `add` of a registry and the place of its owner, which a plugin file fills from the fields of each contribution, or nothing for a registry whose `add` takes no owner, that the frame thread does not call or whose objects no table gives."""
        values = LuaValues(self.description, refusals)
        for function in holder.get("functions", []):
            if function["name"] != "add" or function["thread"] not in LuaClientWriter.CALLED:
                continue
            types = [LuaValues.parse(parameter["type"]) for parameter in function["parameters"]]
            kinds = [parsed.kind for parsed in types]
            objects = [values.entry(context, holder["name"], parsed).qualified() for parsed in types if parsed.kind == "object"]
            if "owner" not in kinds or any(qualified in refusals for qualified in objects):
                return None
            return [parameter["name"] for parameter in function["parameters"]], kinds.index("owner")
        return None

    def binding(self, context: str, category: str, holder: dict[str, Any], refusals: dict[str, str]) -> str:
        name = holder["name"]
        qualified = ContractNames.qualified(context, None, name)
        client = f"haylen::{context}::{ContractNames.client(name)}"
        values = LuaValues(self.description, refusals)
        values.uses |= {"<array>", '"haylen/lua/Binding.hpp"', f'"haylen/{ContractNames.folder(context)}/{ContractNames.client(name)}.hpp"'}
        called = [function for function in holder.get("functions", []) if function["thread"] in LuaClientWriter.CALLED]
        methods = []
        for function in called:
            methods += ["", *self.method(context, name, client, qualified, function, values)]
        entries = [f'            {{"{function["name"]}", &{function["name"]}}},' for function in called]
        lines = [
            "#pragma once",
            "",
            *LuaProviderWriter.includes(values.uses),
            "",
            f"namespace {LuaValues.namespace(context)} {{",
            "",
            f"// The client of the {category} `{qualified}` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. {holder['documentation']}",
            f"class {name}ClientBinding final {{",
            "  public:",
            f'    static constexpr const char* kMetatable = "{qualified}";',
            "",
            "    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.",
            "    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {",
            f"        static constexpr std::array<luaL_Reg, {len(called) + 1}> methods{{{{",
            *entries,
            "            {nullptr, nullptr},",
            "        }};",
            "        return methods.data();",
            "    }",
        ]
        private = [*methods[1:], *values.helper_lines("    ")] if methods else values.helper_lines("    ")[1:]
        if private:
            lines += ["", "  private:", *private]
        lines += ["};", "", f"}} // namespace {LuaValues.namespace(context)}"]
        return "\n".join(lines) + "\n"

    def method(self, context: str, owner: str, client: str, qualified: str, function: dict[str, Any], values: LuaValues) -> list[str]:
        """The Lua function of a function of the client, which reads its arguments after the client, keeps what tables became until the call returns or, for a call that takes an owner, until the owner ends, ends the clients of the objects that the call takes over right before it, releases the callbacks that it read when a later argument fails, and pushes its result, while a `release` ends the client."""
        name = function["name"]
        parameters = function["parameters"]
        parsed = [LuaValues.parse(parameter["type"]) for parameter in parameters]
        stored = any(values.kept(context, owner, value) for value in parsed)
        returned = LuaValues.parse(function["returns"]["type"]) if "returns" in function else None
        body = [f"const {client} client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));"]
        if stored:
            body.append("haylen::lua::ContractValues::Storage storage;")
        for position, (parameter, value) in enumerate(zip(parameters, parsed, strict=True)):
            body.append(f"const auto {parameter['name']} = {values.read(context, owner, value, str(position + 2), 'storage', 'optional' in parameter)};")
        owners = [parameter["name"] for parameter, value in zip(parameters, parsed, strict=True) if value.kind == "owner"]
        if stored and owners and any(value.kind == "object" for value in parsed):
            body.append(f"storage.keepUntilEnd(L, {owners[0]});")
        for position, (parameter, value) in enumerate(zip(parameters, parsed, strict=True)):
            taken = values.taken(context, owner, value, "taken" in parameter)
            body += [LuaValues.hand_over(str(position + 2), path, f'"{qualified}", which took it in "{name}"') for path in taken]
        if any(values.description.holds(context, owner, value, frozenset({"callback"})) for value in parsed):
            body.append("storage.handCallbacks();")
        call = f"client.{name}({', '.join(parameter['name'] for parameter in parameters)})"
        if returned is None:
            body.append(f"{call};")
            if name == "release" and not parameters:
                body.append("haylen::lua::ContractValues::endObject(L, 1);")
            body.append("return 0;")
        else:
            body += [f"const auto result = {call};", values.push(context, owner, returned, "result", None), "return 1;"]
        return [
            f"    static int {name}(lua_State* L) {{",
            "        // clang-format off",
            "        return haylen::lua::Binding::guarded(L, [L] {",
            *[f"            {line}" for line in body],
            "        });",
            "        // clang-format on",
            "    }",
        ]

    def index(self, bindings: list[tuple[str, str]], contributions: list[tuple[str, tuple[list[str], int]]]) -> str:
        uses = {"<array>", "<cstddef>", "<optional>", "<span>", "<string_view>", "<lua.hpp>", '"haylen/lua/ContractValues.hpp"'}
        uses |= {f'"{LuaValues.folder(context)}/{name}ClientBinding.hpp"' for context, name in bindings}
        lines = [
            "#pragma once",
            "",
            *LuaProviderWriter.includes(uses),
            "",
            "namespace haylen::lua {",
            "",
            "// The clients of the services and interfaces of the contract for scripts, and what a plugin file gives to contribute to each registry of the contract.",
            "class ContractClients final {",
            "  public:",
            "    // The parameters of the `add` of a registry by their names, which each contribution of a plugin file names as its fields, and the place of the owner, which the plugin fills.",
            "    struct Contribution {",
            "        std::span<const std::string_view> parameters;",
            "        std::size_t owner = 0;",
            "    };",
            "",
            "    // Makes the metatable of every client in the Lua state.",
            "    static void install(lua_State* L) {",
        ]
        lines += [
            f"        ContractValues::installObject(L, {LuaValues.namespace(context)}::{name}ClientBinding::kMetatable, {LuaValues.namespace(context)}::{name}ClientBinding::getMethods());"
            for context, name in bindings
        ]
        lines += [
            "    }",
            "",
            "    // What a plugin file gives to contribute to the registry of the name, or nothing for a name that is no registry whose `add` takes an owner.",
            "    [[nodiscard]] static std::optional<Contribution> findContribution(std::string_view registry) noexcept {",
        ]
        for qualified, (_, owner) in contributions:
            constant = "k" + "".join(ContractNames.pascal(part) for part in qualified.split(".")[1:])
            lines += [f'        if (registry == "{qualified}") {{', f"            return Contribution{{.parameters = {constant}, .owner = {owner}}};", "        }"]
        lines += ["        return std::nullopt;", "    }"]
        if contributions:
            lines += ["", "  private:"]
            for qualified, (parameters, _) in contributions:
                constant = "k" + "".join(ContractNames.pascal(part) for part in qualified.split(".")[1:])
                names = ", ".join(f'"{parameter}"' for parameter in parameters)
                lines.append(f"    static constexpr std::array<std::string_view, {len(parameters)}> {constant}{{{names}}};")
        lines += ["};", "", "} // namespace haylen::lua"]
        return "\n".join(lines) + "\n"
