from typing import Any, ClassVar

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames
from haylen.contract.contract_type import ContractType
from haylen.contract.cpp_layer_writer import CppLayerWriter
from haylen.contract.lua_values import LuaValues


class LuaProviderWriter:
    """Writes the providers of the Lua layer, through which a Lua table gives a service or an interface of the contract: for each service and interface whose functions all run on the frame thread, a class `lua::<context>::Scripted<Name>Provider` that derives from its provider `<Name>Provider` and from `lua::ScriptedProvider` and calls the method of the table with the name of each function, with every value moving through `lua::LuaValues`, and the class `lua::ScriptedProviders`, which makes the provider of a service by its name or tells why Lua cannot provide it."""

    INDEX = "haylen/lua/ScriptedProviders.hpp"
    # What a sentence says of a function of each thread besides the frame thread.
    THREADS: ClassVar[dict[str, str]] = {"any": "any thread may call", "worker": "runs on the threads of the workers", "realtime": "runs on the realtime thread of the audio"}
    # What a sentence says of who gives a service and an interface in place of Lua.
    INSTEAD: ClassVar[dict[str, tuple[str, str]]] = {
        "service": ("a Lua plugin cannot provide it", "Provide it from the engine part of the plugin."),
        "interface": ("scripts cannot implement it", "Implement it in the engine part of the plugin."),
    }

    def __init__(self, description: ContractDescription) -> None:
        self.description = description

    @staticmethod
    def holders(description: ContractDescription) -> list[tuple[str, str, dict[str, Any]]]:
        """Every service and interface of the description with its context and whether it is a `service` or an `interface`."""
        found = []
        for _, document in description.contexts:
            for category in ("services", "interfaces"):
                found += [(document["context"], category[:-1], holder) for holder in document.get(category, [])]
        return found

    @staticmethod
    def reason(holder: dict[str, Any]) -> str | None:
        """The sentence of the key `lua` that keeps the service or interface out of Lua, so the Lua layer holds no client, provider or value of it, or nothing for one that Lua reaches."""
        return holder.get("lua", {}).get("reason")

    @staticmethod
    def refusals(description: ContractDescription) -> dict[str, str]:
        """The sentences that say why a Lua table cannot implement a service or an interface, by the qualified names of those it cannot."""
        found = {ContractNames.qualified(context, None, holder["name"]): LuaProviderWriter.refusal(context, category, holder) for context, category, holder in LuaProviderWriter.holders(description)}
        return {qualified: refusal for qualified, refusal in found.items() if refusal is not None}

    @staticmethod
    def refusal(context: str, category: str, holder: dict[str, Any]) -> str | None:
        """The sentence that says why a Lua table cannot implement the service or interface, or nothing when it can."""
        qualified = ContractNames.qualified(context, None, holder["name"])
        reason = LuaProviderWriter.reason(holder)
        refused, instead = LuaProviderWriter.INSTEAD[category]
        if reason is not None:
            return f'The {category} "{qualified}" stays out of Lua. {reason} {instead}'
        called = holder.get("lua", {}).get("called")
        if called is not None:
            return f'Scripts call the objects of the interface "{qualified}" and implement none. {called} {instead}'
        for function in holder.get("functions", []):
            if function["thread"] != "frame":
                return f'The {category} "{qualified}" has the function "{function["name"]}", which {LuaProviderWriter.THREADS[function["thread"]]}, while Lua runs only on the frame thread, so {refused}. {instead}'
        return None

    def files(self) -> dict[str, str]:
        """The files of the providers and of their index by their paths relative to the public headers of the Lua layer."""
        written = {}
        provided = []
        refused = []
        refusals = LuaProviderWriter.refusals(self.description)
        for context, category, holder in LuaProviderWriter.holders(self.description):
            qualified = ContractNames.qualified(context, None, holder["name"])
            if qualified in refusals:
                if category == "service":
                    refused.append((qualified, refusals[qualified]))
                continue
            written[f"{LuaValues.folder(context)}/{ContractNames.scripted(holder['name'])}.hpp"] = self.provider(context, category, holder, refusals)
            if category == "service":
                provided.append((qualified, context, holder["name"]))
        written[LuaProviderWriter.INDEX] = self.index(provided, refused)
        return written

    def provider(self, context: str, category: str, holder: dict[str, Any], refusals: dict[str, str]) -> str:
        name = holder["name"]
        values = LuaValues(self.description, refusals, lasting=True)
        values.uses |= {"<string>", "<string_view>", '"haylen/lua/ScriptedProvider.hpp"', f'"haylen/{ContractNames.folder(context)}/{ContractNames.provider(name)}.hpp"'}
        provider = f"haylen::{context}::{ContractNames.provider(name)}"
        functions = holder.get("functions", [])
        kept_results = any(self.keeps_result(context, name, function, values) for function in functions)
        returns_objects = any(self.keeps_objects(context, name, function, values) for function in functions)
        body = []
        members = []
        failures: dict[str, list[str]] = {}
        for function in functions:
            lines, member = self.function(context, name, function, values, failures)
            body += ["", *lines]
            if member is not None:
                members.append(member)
        if any(len(constant) > 1 for constant in failures.values()):
            values.uses.add("<array>")
        if any(not function.get("errors") for function in functions):
            values.uses.add("<exception>")
        lines = [
            "#pragma once",
            "",
            *self.includes(values.uses),
            "",
            f"namespace {LuaValues.namespace(context)} {{",
            "",
            f"// The provider of the {category} `{ContractNames.qualified(context, None, name)}` that a Lua table gives, calling the method of the table with the name of each function. {holder['documentation']}",
            f"class {ContractNames.scripted(name)} final : public {provider}, public haylen::lua::ScriptedProvider {{",
            "  public:",
            f"    {ContractNames.scripted(name)}() noexcept : ScriptedProvider(kName) {{}}",
            "",
            f'    static constexpr std::string_view kName = "{ContractNames.qualified(context, None, name)}";',
            "",
            "    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {",
            "        return getObject();",
            "    }",
            *(["", "    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {", "        return &getInnerObject();", "    }"] if category == "service" else []),
            *LuaProviderWriter.missing_lines(holder),
            *body,
        ]
        private = [*[line for name in sorted(failures) for line in ("", *failures[name])], *values.helper_lines("    ")]
        if kept_results:
            members.append("haylen::lua::ContractValues::Storage results;")
        if returns_objects:
            members.append("haylen::lua::ContractValues::Storage objects;")
        if returns_objects:
            lines += ["", "  protected:", "    void unbindObjects() noexcept override {", "        objects.unbindProviders();", "    }"]
        if private or members:
            lines += ["", "  private:"]
            lines += private[1:] if private else []
            if members:
                if private:
                    lines.append("")
                lines += [f"    {member}" for member in members]
        lines += ["};", "", f"}} // namespace {LuaValues.namespace(context)}"]
        return "\n".join(lines) + "\n"

    @staticmethod
    def missing_lines(holder: dict[str, Any]) -> list[str]:
        """The function that names what a table does not give of the functions that it may not leave out and of the lists `requiresOne` and `together`, for a service or an interface that needs any."""
        required = [function["name"] for function in holder.get("functions", []) if "optional" not in function and not LuaValues.lets_go(function)]
        groups = [(key, group) for key in ("requiresOne", "together") for group in holder.get(key, [])]
        if not required and not groups:
            return []
        lines = ["", "    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {"]
        named = f"nameMissing(L, index, {{{', '.join(LuaValues.literal(name) for name in required)}}})"
        if not groups:
            return [*lines, f"        return {named};", "    }"]
        if required:
            lines += [f"        if (std::string missing = {named}; !missing.empty()) {{", "            return missing;", "        }"]
        for key, group in groups:
            tests = [f'hasMethod(L, index, "{name}")' for name in group]
            if key == "requiresOne":
                condition = " && ".join(f"!{test}" for test in tests)
                missing = f"one of the functions {CppLayerWriter.quoted(group)}"
            else:
                condition = " || ".join(f"{tests[0]} != {test}" for test in tests[1:])
                missing = f"all of the functions {CppLayerWriter.quoted(group)} or none of them"
            lines += [f"        if ({condition}) {{", f"            return {LuaValues.literal(missing)};", "        }"]
        return [*lines, "        return {};", "    }"]

    @staticmethod
    def returned(function: dict[str, Any]) -> ContractType | None:
        return LuaValues.parse(function["returns"]["type"]) if "returns" in function else None

    def keeps_result(self, context: str, owner: str, function: dict[str, Any], values: LuaValues) -> bool:
        """Whether the result of the function keeps what it read in the storage of the results until the next call, which an object keeps for as long as the provider lives instead."""
        returned = self.returned(function)
        return returned is not None and returned.kind != "object" and values.kept(context, owner, returned)

    def keeps_objects(self, context: str, owner: str, function: dict[str, Any], values: LuaValues) -> bool:
        """Whether the function returns an object that a table may give, whose provider lives as long as the provider that returned it."""
        returned = self.returned(function)
        return returned is not None and returned.kind == "object" and values.kept(context, owner, returned)

    def failure(self, context: str, owner: str, parsed: ContractType, values: LuaValues) -> tuple[str, list[str]] | None:
        """The name and the lines of the constant that tells how the answer of a callback says that its call failed, by the key `failure` of its struct or of the struct that its field `answer` holds, or nothing for an answer that cannot say it."""
        entry = values.entry(context, owner, parsed)
        failure = entry.data.get("failure")
        if failure is None:
            return None
        name = f"k{values.helper(context, owner, parsed)}Failure"
        holder = failure.get("answer")
        if holder is not None:
            field = next(field for field in entry.data["fields"] if field["name"] == holder)
            failure = values.entry(entry.context, entry.owner, LuaValues.parse(field["type"])).data["failure"]
        states = failure.get("states", [])
        lines = []
        if states:
            lines.append(f"    static constexpr std::array<std::string_view, {len(states)}> {name}States{{{', '.join(LuaValues.literal(state) for state in states)}}};")
        texts = {"holder": holder, "state": failure.get("state"), "code": failure.get("code"), "message": failure["message"], "data": failure.get("data")}
        shown = {key: "nullptr" if text is None else LuaValues.literal(text) for key, text in texts.items()}
        lines.append(
            f"    static constexpr FailedAnswer {name}{{.holder = {shown['holder']}, .state = {shown['state']}, .states = {name + 'States' if states else '{}'}, .code = {shown['code']}, .message = {shown['message']}, .data = {shown['data']}}};"
        )
        return name, lines

    def function(self, context: str, owner: str, function: dict[str, Any], values: LuaValues, failures: dict[str, list[str]]) -> tuple[list[str], str | None]:
        """The override of a function, and the member that keeps a variant result until the next call, where `failures` gathers the constants of the answers that say how their call failed."""
        fails = bool(function.get("errors"))
        returned = self.returned(function)
        name = function["name"]
        parameters = []
        lends = False
        for parameter in function["parameters"]:
            parsed = LuaValues.parse(parameter["type"])
            cpp = values.cpp_type(context, owner, parsed)
            lends = lends or (parsed.kind in ("object", "sink") and "taken" not in parameter)
            by_reference = parsed.kind in ("struct", "mat3", "mat4", *ContractType.VARIANTS)
            parameters.append(f"const {cpp}& {parameter['name']}" if by_reference else f"{cpp} {parameter['name']}")
        member = None
        result_type = "void"
        if returned is not None:
            result_type = values.cpp_type(context, owner, returned)
            if returned.kind in ContractType.VARIANTS:
                member = f"haylen::core::Variant {name}Result;"
                result_type = f"const {result_type}&"
        nodiscard = CppLayerWriter.nodiscard(function)
        qualifier = "" if fails else " noexcept"
        head = f"    {nodiscard}{result_type} {name}({', '.join(parameters)}){qualifier} override {{"

        statements = []
        for parameter in function["parameters"]:
            # A call lends its objects until it returns, besides the ones that it hands over, which the script keeps until it releases them or hands them on.
            lent = "lent" if lends and "taken" not in parameter else None
            statements.append(values.push(context, owner, LuaValues.parse(parameter["type"]), parameter["name"], lent))
        completes = returned is None and bool(function["parameters"]) and LuaValues.parse(function["parameters"][-1]["type"]).kind == "callback"
        if completes:
            failure = self.failure(context, owner, LuaValues.parse(function["parameters"][-1]["type"]), values)
            if failure is not None:
                failures[failure[0]] = failure[1]
            statements.append(f'callCompleting(L, "{name}", {len(function["parameters"])}{", " + failure[0] if failure is not None else ""});')
        else:
            statements.append(f"callMethod(L, {len(function['parameters'])}, {0 if returned is None else 1});")
        local = None
        if returned is not None:
            storage = "objects" if returned.kind == "object" else "results"
            value = values.read(context, owner, returned, "-1", storage, "optional" in function["returns"], borrowed="borrowed" in function["returns"])
            if member is not None:
                statements.append(f"{name}Result = {value};")
            else:
                local = "result"
                statements.append(f"result = {value};")
            if returned.kind == "object" and "borrowed" not in function["returns"] and LuaValues.releases(values.entry(context, owner, returned).data):
                qualified = ContractNames.qualified(context, None, owner)
                statements.append(LuaValues.hand_over("-1", (), f'the caller of "{name}" of "{qualified}", which the function returned it to'))

        body = [f"    {statement}" for statement in statements]
        if "optional" in function:
            base = f"haylen::{context}::{ContractNames.provider(owner)}::{name}({', '.join(parameter['name'] for parameter in function['parameters'])})"
            leaving = [f"    return {base};"] if returned is not None else [f"    {base};"]
            run = ["// clang-format off", f'const bool given = tryMethod("{name}", [&](lua_State* L) {{', *body, "});", "// clang-format on", "if (!given) {", *leaving, "}"]
        elif LuaValues.lets_go(function):
            run = ["// clang-format off", f'static_cast<void>(tryMethod("{name}", [&](lua_State* L) {{', *body, "}));", "// clang-format on"]
        else:
            run = ["// clang-format off", f'runMethod("{name}", [&](lua_State* L) {{', *body, "});", "// clang-format on"]
        lines = [head]
        indent = "        "
        releases = LuaValues.lets_go(function)
        if releases:
            lines.append(f"{indent}if (isBound()) {{")
            indent += "    "
        if self.keeps_result(context, owner, function, values):
            lines.append(f"{indent}results.clear();")
        if lends:
            lines.append(f"{indent}haylen::lua::ContractValues::Lent lent;")
        if local is not None:
            lines.append(f"{indent}{result_type} {local}{{}};")
        if fails:
            lines += [f"{indent}{line}" for line in run]
        else:
            lines.append(f"{indent}try {{")
            lines += [f"{indent}    {line}" for line in run]
            lines += [f"{indent}}} catch (const std::exception& failure) {{", f"{indent}    reportFailure(failure);", f"{indent}}}"]
        if releases:
            indent = indent[4:]
            lines += [f"{indent}}}", f"{indent}finish();"]
        if returned is not None:
            lines.append(f"{indent}return {local or name + 'Result'};")
        lines.append("    }")
        return lines, member

    def index(self, provided: list[tuple[str, str, str]], refused: list[tuple[str, str]]) -> str:
        uses = {"<array>", "<memory>", "<string_view>", "<utility>", '"haylen/lua/ScriptedProvider.hpp"'}
        uses |= {f'"{LuaValues.folder(context)}/{ContractNames.scripted(name)}.hpp"' for _, context, name in provided}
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
            lines += [f'        if (service == "{qualified}") {{', f"            return std::make_unique<{LuaValues.namespace(context)}::{ContractNames.scripted(name)}>();", "        }"]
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
        lines += [f"        {{{LuaValues.literal(qualified)}, {LuaValues.literal(refusal)}}}," for qualified, refusal in refused]
        lines += ["    }};", "};", "", "} // namespace haylen::lua"]
        return "\n".join(lines) + "\n"

    @staticmethod
    def includes(uses: set[str]) -> list[str]:
        system = sorted(use for use in uses if use.startswith("<"))
        engine = sorted(use for use in uses if use.startswith('"'))
        lines = [f"#include {use}" for use in system]
        if system and engine:
            lines.append("")
        lines += [f"#include {use}" for use in engine]
        return lines
