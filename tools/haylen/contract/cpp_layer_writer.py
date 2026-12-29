import re
from typing import Any, ClassVar

from haylen.contract.c_header_writer import CHeaderWriter
from haylen.contract.contract_argument import ContractArgument
from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames
from haylen.contract.contract_type import ContractType
from haylen.core.errors.invalid_manifest_error import InvalidManifestError


class CppLayerWriter:
    """Writes the C++ layer of a context of the description: the class `Stages` with the names of its stages, for each service and interface a client class that calls its table and a provider base that fills one, with the enums, structs and events of the holder nested in its client, and a file of its own for each enum and struct of the context. Every event has the accessors that read its fields for the type registry, `addType`, which registers its type through `haylen.core.Types`, and `emit`, which publishes it through `haylen.core.Events`. Every client converts its arguments to the C forms without allocating and throws the `core::ContractError` that `core::ContractGuard::Collector` makes when a call fails, answers a function that a provider left out as the description says, and every provider runs its functions through `core::ContractGuard` with the checks of `core::ContractChecks`: the type of each struct that a call passes, and in development the thread of each function that runs on the frame thread."""

    # The kinds that the C++ layer passes by reference instead of by value.
    BY_REFERENCE: ClassVar[frozenset[str]] = frozenset({"struct", "mat3", "mat4", *ContractType.VARIANTS})
    # The kind of the property of the type registry that each kind of the field of an event becomes, with the function of `core::Variant` that holds its value.
    PROPERTIES: ClassVar[dict[str, tuple[str, str]]] = {
        "bool": ("Boolean", "fromBool"),
        "i32": ("Integer", "fromInteger"),
        "u32": ("Integer", "fromInteger"),
        "i64": ("Integer", "fromInteger"),
        "u64": ("Integer", "fromInteger"),
        "f32": ("Number", "fromNumber"),
        "f64": ("Number", "fromNumber"),
        "string": ("String", "fromString"),
        "vec2": ("Vec2", "fromVec2"),
        "vec3": ("Vec3", "fromVec3"),
        "vec4": ("Vec4", "fromVec4"),
        "dvec3": ("Dvec3", "fromDVec3"),
        "quat": ("Quat", "fromQuat"),
        "color": ("Color", "fromColor"),
    }
    MATH: ClassVar[dict[str, str]] = {
        "vec2": "Vec2",
        "vec3": "Vec3",
        "vec4": "Vec4",
        "dvec3": "DVec3",
        "quat": "Quat",
        "mat3": "Mat3",
        "mat4": "Mat4",
        "rect": "Rect2D",
        "color": "Color",
        "transform2d": "Transform2D",
        "box3d": "Box3D",
    }

    def __init__(self, description: ContractDescription) -> None:
        self.description = description

    def files(self, document: dict[str, Any]) -> dict[str, str]:
        """The files of the C++ layer of a context by their paths relative to `engine/include`."""
        folder = ContractNames.folder(document["context"])
        written = {}
        if document.get("stages"):
            written[f"haylen/{folder}/Stages.hpp"] = self.stages(document)
        for enum in document.get("enums", []):
            written[f"haylen/{folder}/{enum['name']}.hpp"] = self.own_enum(document, enum)
        for struct in document.get("structs", []):
            written[f"haylen/{folder}/{struct['name']}.hpp"] = self.own_struct(document, struct)
        for category, holder in self.description.holders(document):
            written[f"haylen/{folder}/{ContractNames.client(holder['name'])}.hpp"] = self.client(document, category, holder)
            written[f"haylen/{folder}/{ContractNames.provider(holder['name'])}.hpp"] = self.provider(document, holder)
        return written

    def stages(self, document: dict[str, Any]) -> str:
        context = document["context"]
        lines = [
            "#pragma once",
            "",
            "#include <string_view>",
            "",
            f"namespace haylen::{context} {{",
            "",
            f"// The names of the stages that the context `{context}` describes, which plugins hook in their definitions.",
            "class Stages final {",
            "  public:",
        ]
        for index, stage in enumerate(document["stages"]):
            if index > 0:
                lines.append("")
            lines += [f"    // {stage['documentation']}", f'    static constexpr std::string_view k{ContractNames.pascal(stage["name"])} = "{ContractNames.stage(context, stage["name"])}";']
        lines += ["};", "", f"}} // namespace haylen::{context}"]
        return "\n".join(lines) + "\n"

    def own_enum(self, document: dict[str, Any], enum: dict[str, Any]) -> str:
        context = document["context"]
        lines = [
            "#pragma once",
            "",
            *self.includes({"<array>", "<cstdint>", '"haylen/core/EnumTable.hpp"'}),
            "",
            f"namespace haylen::{context} {{",
        ]
        lines += self.enum_lines(enum, "")
        lines.append("")
        lines += self.closing(context, [(f"haylen::{context}::{enum['name']}", enum)])
        return "\n".join(lines) + "\n"

    def own_struct(self, document: dict[str, Any], struct: dict[str, Any]) -> str:
        context = document["context"]
        uses = self.struct_uses(context, None, struct)
        lines = ["#pragma once", "", *self.includes(uses | {f'"{CHeaderWriter.FOLDER}/{ContractNames.c_header(context)}"'}), "", f"namespace haylen::{context} {{", ""]
        lines += self.struct_lines(context, None, struct, "")
        lines += ["", f"}} // namespace haylen::{context}"]
        return "\n".join(lines) + "\n"

    def client(self, document: dict[str, Any], category: str, holder: dict[str, Any]) -> str:
        context = document["context"]
        name = holder["name"]
        client = ContractNames.client(name)
        table = ContractNames.c_type(context, name, "Table")
        uses = {"<string_view>", '"haylen/contract/HaylenContract.h"', f'"{CHeaderWriter.FOLDER}/{ContractNames.c_header(context)}"', '"haylen/core/ContractGuard.hpp"'}
        for struct in holder.get("structs", []):
            uses |= self.struct_uses(context, name, struct)
        if holder.get("enums"):
            uses |= {"<array>", "<cstdint>", '"haylen/core/EnumTable.hpp"'}
        for function in holder.get("functions", []):
            uses |= self.function_uses(context, name, function) | CppLayerWriter.left_out_uses(function)
            if self.guarded_releases(context, name, function, "absent" in holder):
                uses.add('"haylen/core/ContractArguments.hpp"')
                uses |= self.taken_uses(context, name, function)
        for event in holder.get("events", []):
            uses |= self.struct_uses(context, name, event) | CppLayerWriter.event_uses(event)
        if "capabilities" in holder:
            uses |= {"<optional>", '"haylen/core/ContractCapabilities.hpp"', *self.type_uses(context, name, CppLayerWriter.capabilities_type(holder))}
        absent = holder.get("absent")
        if absent is not None:
            uses |= {"<string>", '"haylen/core/ContractError.hpp"'}
        uses.discard(f'"haylen/{ContractNames.folder(context)}/{client}.hpp"')

        word = "service" if category == "service" else "interface"
        lines = [
            "#pragma once",
            "",
            *self.includes(uses),
            "",
            f"namespace haylen::{context} {{",
            "",
            f"// The client of the {word} `{ContractNames.qualified(context, None, name)}`, which calls the table of its provider. {holder['documentation']}",
            f"class {client} final {{",
            "  public:",
        ]
        for enum in holder.get("enums", []):
            lines += self.enum_lines(enum, "    ")
            lines.append("")
        for struct in holder.get("structs", []):
            lines += self.struct_lines(context, name, struct, "    ")
            lines.append("")
        for event in holder.get("events", []):
            lines += self.struct_lines(context, name, event, "    ", self.event_members(context, name, event, "        "))
            lines.append("")
        lines += [
            f'    static constexpr std::string_view kName = "{ContractNames.qualified(context, None, name)}";',
            *([f"    static constexpr std::string_view kAbsent = {CppLayerWriter.literal(absent)};"] if absent is not None else []),
            "",
            f"    {client}() = default;",
            f"    explicit {client}(HaylenObject object) noexcept : table(static_cast<const {table}*>(object.table)), self(object.self) {{}}",
            "",
            "    [[nodiscard]] bool isPresent() const noexcept {",
            "        return table != nullptr;",
            "    }",
            "    [[nodiscard]] HaylenObject getObject() const noexcept {",
            "        return {table, self};",
            "    }",
            *(CppLayerWriter.missing_lines(holder) if category == "interface" else []),
            *(self.mismatch_lines(context, holder) if "capabilities" in holder else []),
        ]
        for function in holder.get("functions", []):
            lines.append("")
            lines += self.client_function(context, name, function, absent is not None)
        lines += ["", "  private:", f"    const {table}* table = nullptr;", "    void* self = nullptr;", "};", ""]
        names = [(f"haylen::{context}::{client}::{enum['name']}", enum) for enum in holder.get("enums", [])]
        lines += self.closing(context, names)
        return "\n".join(lines) + "\n"

    def closing(self, context: str, names: list[tuple[str, dict[str, Any]]]) -> list[str]:
        """The end of the namespace of a context with the tables of the names of its enums, which live in the namespace of the core."""
        if not names:
            return [f"}} // namespace haylen::{context}"]
        if context == "core":
            return [*self.enum_names_entries(names)[1:], "", "} // namespace haylen::core"]
        return [f"}} // namespace haylen::{context}", "", "namespace haylen::core {", *self.enum_names_entries(names), "", "} // namespace haylen::core"]

    def provider(self, document: dict[str, Any], holder: dict[str, Any]) -> str:
        context = document["context"]
        name = holder["name"]
        provider = ContractNames.provider(name)
        table = ContractNames.c_type(context, name, "Table")
        capable = "capabilities" in holder
        uses = {"<cstdint>", "<span>", '"haylen/contract/HaylenContract.h"', '"haylen/core/ContractGuard.hpp"', f'"haylen/{ContractNames.folder(context)}/{ContractNames.client(name)}.hpp"'}
        for function in holder.get("functions", []):
            uses |= self.function_uses(context, name, function) | CppLayerWriter.left_out_uses(function)
            if self.checked(context, name, function):
                uses.add('"haylen/core/ContractChecks.hpp"')
            if self.chained(context, name, function):
                uses.add('"haylen/core/ContractChain.hpp"')
            if self.forwards_variant(context, name, holder):
                uses.add('"haylen/core/Variant.hpp"')
            refused = self.object_checks(context, name, function) or self.owner_checks(context, name, function)
            if refused or self.refusable(context, name, provider, function) or ("optional" in function and self.releases(context, name, function)):
                uses.add('"haylen/core/ContractArguments.hpp"')
                uses |= {f'"{argument.interface.cpp_header()}"' for argument in self.arguments(context, name, function) if argument.interface is not None}
        if capable:
            uses.add("<type_traits>")
        lines = [
            "#pragma once",
            "",
            *self.includes(uses),
            "",
            f"namespace haylen::{context} {{",
            "",
            f"// The base of an implementation of `{ContractNames.qualified(context, None, name)}`, whose object fills the table of the contract with the functions of the class.",
            f"class {provider} {{",
            "  public:",
            f"    virtual ~{provider}() = default;",
            "",
            f"    {provider}(const {provider}&) = delete;",
            f"    {provider}& operator=(const {provider}&) = delete;",
            "",
            "    [[nodiscard]] HaylenObject getObject() noexcept {",
            "        return {table, this};" if capable else "        return {&getTable(), this};",
            "    }",
            "",
            "    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.",
            f"    [[nodiscard]] {ContractNames.client(name)} getClient() noexcept {{",
            f"        return {ContractNames.client(name)}(getObject());",
            "    }",
            "",
            "    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.",
            f"    [[nodiscard]] static {provider}* findProvider(HaylenObject object) noexcept {{",
            f"        return {'isOwn(object)' if capable else 'object.table == &getTable()'} ? static_cast<{provider}*>(object.self) : nullptr;",
            "    }",
            *(CppLayerWriter.inner_lines(ContractNames.client(name)) if self.wrappable(context, name) else []),
            "",
            "    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.",
            "    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {",
            "        return {};",
            "    }",
        ]
        if any(self.releases_chain(context, name, function) for function in holder.get("functions", [])):
            lines += [
                "",
                "    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.",
                "    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}",
            ]
        functions = holder.get("functions", [])
        if functions:
            lines.append("")
        for function in functions:
            lines.append(f"    {self.provider_declaration(context, name, function)}")
        constructor = (
            [
                "    // Takes `this` of the final class that implements the interface, whose table leaves out every function that may be left out and that the class does not override.",
                f"    template <typename Implementation> explicit {provider}(const Implementation* /*implementation*/) noexcept : table(&getTable<Implementation>()) {{}}",
            ]
            if capable
            else [f"    {provider}() = default;"]
        )
        lines += ["", "  protected:", *constructor, "", "  private:"]
        if self.wrappable(context, name):
            lines += ["    HaylenObject inner{};", *([f"    {ContractNames.scope(context, 'core')}Variant forwarded;"] if self.forwards_variant(context, name, holder) else []), ""]
        for function in functions:
            lines += self.provider_entry(context, name, provider, function)
            lines.append("")
        entries = ", ".join(f".{function['name']} = &{provider}::{function['name']}Entry" for function in functions)
        lines += (
            CppLayerWriter.own_table_lines(provider, table, entries, functions)
            if capable
            else [
                f"    [[nodiscard]] static const {table}& getTable() noexcept {{",
                f"        static constexpr {table} table{{{entries}}};",
                "        return table;",
                "    }",
            ]
        )
        lines += [
            "};",
            "",
            f"}} // namespace haylen::{context}",
        ]
        return "\n".join(lines) + "\n"

    def enum_lines(self, enum: dict[str, Any], indent: str) -> list[str]:
        lines = [f"{indent}// {enum['documentation']}", f"{indent}enum class {enum['name']} : std::uint32_t {{"]
        lines += [f"{indent}    {ContractNames.pascal(value['name'])}," for value in enum["values"]]
        lines.append(f"{indent}}};")
        return lines

    def enum_names_entries(self, enums: list[tuple[str, dict[str, Any]]]) -> list[str]:
        lines = []
        for qualified, enum in enums:
            pairs = ", ".join(f'{{"{value["name"]}", Value::{ContractNames.pascal(value["name"])}}}' for value in enum["values"])
            lines += [
                "",
                f"template <> struct EnumNames<{qualified}> : EnumTable<{qualified}> {{",
                f"    static constexpr std::array<Entry, {len(enum['values'])}> kNames{{{{{pairs}}}}};",
                "};",
            ]
        return lines

    def struct_lines(self, context: str, owner: str | None, struct: dict[str, Any], indent: str, members: list[str] | None = None) -> list[str]:
        name = struct["name"]
        c_name = ContractNames.c_type(context, owner, name)
        constant = ContractNames.c_constant(context, owner, name)
        lines = [
            f"{indent}// {struct['documentation']}",
            f"{indent}struct {name} {{",
            f"{indent}    static constexpr std::uint64_t kType = {constant}_TYPE;",
            f'{indent}    static constexpr std::string_view kTypeName = "{ContractNames.qualified(context, owner, name)}";',
            "",
        ]
        for field in struct["fields"]:
            parsed = ContractType.parse(field["type"])
            lines.append(f"{indent}    {self.cpp_type(context, owner, parsed)} {field['name']}{self.initializer(parsed)};")
        lines += [f"{indent}    const HaylenStruct* next = nullptr;", ""]

        lines += [
            f"{indent}    [[nodiscard]] static {c_name} toC(const {name}& value){self.noexcept_of(context, owner, struct)} {{",
            f"{indent}        {c_name} result{{}};",
            f"{indent}        result.header.type = kType;",
            f"{indent}        result.header.next = value.next;",
        ]
        for field in struct["fields"]:
            lines += [f"{indent}        {line}" for line in self.field_to_c(context, owner, ContractType.parse(field["type"]), field["name"])]
        lines += [f"{indent}        return result;", f"{indent}    }}"]

        lines += [f"{indent}    [[nodiscard]] static {name} fromC(const {c_name}& value){self.noexcept_of(context, owner, struct)} {{", f"{indent}        {name} result;"]
        for field in struct["fields"]:
            lines.append(f"{indent}        {self.field_from_c(context, owner, ContractType.parse(field['type']), field['name'])}")
        lines += [f"{indent}        result.next = value.header.next;", f"{indent}        return result;", f"{indent}    }}"]
        if members:
            lines += ["", *members]
        lines.append(f"{indent}}};")
        return lines

    @staticmethod
    def event_uses(event: dict[str, Any]) -> set[str]:
        uses = {
            "<array>",
            "<cstdint>",
            "<span>",
            "<string_view>",
            '"haylen/core/ContractError.hpp"',
            '"haylen/core/EventsClient.hpp"',
            '"haylen/core/TypeAccessorsClient.hpp"',
            '"haylen/core/TypeAccessorsProvider.hpp"',
            '"haylen/core/TypesClient.hpp"',
            '"haylen/core/Variant.hpp"',
        }
        if any(ContractType.parse(field["type"]).kind == "string" for field in event["fields"]):
            uses.add("<string>")
        return uses

    def event_members(self, context: str, owner: str, event: dict[str, Any], indent: str) -> list[str]:
        """The members of an event besides its fields and its conversions: the name of its type, the accessors that read its fields for the type registry, `addType` and `emit`."""
        core = ContractNames.scope(context, "core")
        name = event["name"]
        c_name = ContractNames.c_type(context, owner, name)
        fields = event["fields"]
        lines = [
            f"{indent}// The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.",
            f'{indent}static constexpr std::string_view kName = "{name}";',
            "",
            f"{indent}// Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.",
            f"{indent}class Accessors final : public {core}TypeAccessorsProvider {{",
            f"{indent}  public:",
        ]
        if fields:
            lines += [
                f"{indent}    [[nodiscard]] const {core}Variant& read(HaylenInstance target, std::uint32_t property) override {{",
                f"{indent}        const auto& event = *static_cast<const {c_name}*>(target.pointer);",
                f"{indent}        switch (property) {{",
            ]
            for index, field in enumerate(fields):
                lines += [
                    f"{indent}        case {index}:",
                    f"{indent}            value = {self.variant_of(context, ContractType.parse(field['type']), 'event.' + field['name'])};",
                    f"{indent}            break;",
                ]
            lines += [
                f"{indent}        default:",
                f'{indent}            throw {core}ContractError(HAYLEN_RESULT_INVALID, "The event \\"{name}\\" has no property at that place.");',
                f"{indent}        }}",
                f"{indent}        return value;",
                f"{indent}    }}",
            ]
        else:
            lines += [
                f"{indent}    [[nodiscard]] const {core}Variant& read(HaylenInstance, std::uint32_t) override {{",
                f'{indent}        throw {core}ContractError(HAYLEN_RESULT_INVALID, "The event \\"{name}\\" has no properties.");',
                f"{indent}    }}",
            ]
        lines += [
            f"{indent}    void write(HaylenInstance, std::uint32_t, const {core}Variant&) override {{",
            f'{indent}        throw {core}ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \\"{name}\\" are read-only.");',
            f"{indent}    }}",
            f"{indent}    [[nodiscard]] const {core}Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {{",
            f'{indent}        throw {core}ContractError(HAYLEN_RESULT_INVALID, "The event \\"{name}\\" has no methods.");',
            f"{indent}    }}",
            f"{indent}    [[nodiscard]] bool isValid(HaylenInstance) noexcept override {{",
            f"{indent}        return true;",
            f"{indent}    }}",
        ]
        if fields:
            lines += ["", f"{indent}  private:", f"{indent}    {core}Variant value;"]
        lines += [f"{indent}}};", ""]
        properties = [
            f'{indent}        {core}TypesClient::Property::toC({{.name = "{field["name"]}", .kind = {core}TypesClient::Kind::{CppLayerWriter.PROPERTIES[ContractType.parse(field["type"]).kind][0]}, .access = {core}TypesClient::Access::ReadOnly}}),'
            for field in fields
        ]
        lines += [
            f"{indent}// Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.",
            f"{indent}[[nodiscard]] static std::uint32_t addType(const {core}TypesClient& types) {{",
            f"{indent}    static const std::array<HaylenCoreTypesProperty, {len(fields)}> properties{{{{",
            *properties,
            f"{indent}    }}}};",
            f"{indent}    static Accessors& accessors = *new Accessors();",
            f"{indent}    return types.add({{.name = kName, .category = {core}TypesClient::Category::Event, .properties = properties, .methods = {{}}}}, accessors.getClient());",
            f"{indent}}}",
            "",
            f"{indent}// Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.",
            f"{indent}[[nodiscard]] static bool emit(const {core}EventsClient& events, std::uint32_t type, const {name}& published, std::string_view channel) {{",
            f"{indent}    {c_name} form = toC(published);",
            f"{indent}    return events.emit({{.type = type, .pointer = &form}}, channel);",
            f"{indent}}}",
        ]
        return lines

    @staticmethod
    def variant_of(context: str, parsed: ContractType, expression: str) -> str:
        """The `core::Variant` that holds the value of a field of the C form of an event."""
        core = ContractNames.scope(context, "core")
        function = CppLayerWriter.PROPERTIES[parsed.kind][1]
        if parsed.kind == "string":
            return f"{core}Variant::{function}(std::string({core}ContractValues::fromC({expression})))"
        if parsed.kind in ("i32", "u32", "i64", "u64"):
            return f"{core}Variant::{function}(static_cast<std::int64_t>({expression}))"
        if parsed.kind in CppLayerWriter.MATH:
            return f"{core}Variant::{function}({core}ContractValues::fromC({expression}))"
        return f"{core}Variant::{function}({expression})"

    def noexcept_of(self, context: str, owner: str | None, struct: dict[str, Any]) -> str:
        """Conversions of structs that hold a variant, directly or in a struct inside them, may fail, and the others cannot, since a list crosses as it is."""
        fields = [ContractType.parse(field["type"]) for field in struct["fields"]]
        converted = [parsed for parsed in fields if parsed.kind != "list"]
        return "" if any(self.description.holds(context, owner, parsed, ContractType.VARIANTS) for parsed in converted) else " noexcept"

    def initializer(self, parsed: ContractType) -> str:
        """The value of a field that nobody filled, which means the same as the zeros of a struct of C, so a color starts transparent instead of white."""
        if parsed.kind in ("view", "kernel"):
            return " = nullptr"
        if parsed.kind == "color":
            return "{0.0F, 0.0F, 0.0F, 0.0F}"
        return "{}"

    def field_to_c(self, context: str, owner: str | None, parsed: ContractType, name: str) -> list[str]:
        if parsed.kind == "list":
            return [f"result.{name} = value.{name}.data();", f"result.{name}Count = value.{name}.size();"]
        return [f"result.{name} = {self.to_c(context, owner, parsed, f'value.{name}')};"]

    def field_from_c(self, context: str, owner: str | None, parsed: ContractType, name: str) -> str:
        if parsed.kind == "list" and parsed.item is not None:
            item = parsed.items(self.c_type(context, owner, parsed.item))
            return f"result.{name} = value.{name}Count == 0 ? std::span<{item}>() : std::span<{item}>(value.{name}, value.{name}Count);"
        return f"result.{name} = {self.from_c(context, owner, parsed, f'value.{name}')};"

    def to_c(self, context: str, owner: str | None, parsed: ContractType, expression: str) -> str:
        core = ContractNames.scope(context, "core")
        if parsed.kind in ContractType.CONVERTED:
            return f"{core}ContractValues::{parsed.conversion('to')}({expression})"
        if parsed.kind == "enum":
            return f"static_cast<std::uint32_t>({expression})"
        if parsed.kind == "struct":
            return f"{self.cpp_type(context, owner, parsed)}::toC({expression})"
        if parsed.kind == "object":
            return f"{expression}.getObject()"
        return expression

    def from_c(self, context: str, owner: str | None, parsed: ContractType, expression: str) -> str:
        core = ContractNames.scope(context, "core")
        if parsed.kind in ContractType.CONVERTED:
            return f"{core}ContractValues::{parsed.conversion('from')}({expression})"
        if parsed.kind == "enum":
            return f"static_cast<{self.cpp_type(context, owner, parsed)}>({expression})"
        if parsed.kind in ("struct", "object"):
            cpp = self.cpp_type(context, owner, parsed)
            return f"{cpp}::fromC({expression})" if parsed.kind == "struct" else f"{cpp}({expression})"
        return expression

    def client_function(self, context: str, owner: str, function: dict[str, Any], answers_absent: bool) -> list[str]:
        """The function of a client that calls the table. The client of a service that answers without a provider throws `unsupported` with its sentence from a function that can fail, and returns at once, with a value-initialized result, from one that cannot. A call that ends before it reaches the table releases what it hands over. A call that succeeds without an object that the description does not mark as one that may be missing fails with a sentence that names it."""
        core = ContractNames.scope(context, "core")
        fails = bool(function.get("errors"))
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        result_type = self.cpp_type(context, owner, returned) if returned is not None else "void"
        parameters = ", ".join(self.parameter(context, owner, parameter) for parameter in function["parameters"])
        qualifiers = " const" + ("" if fails else " noexcept")
        nodiscard = CppLayerWriter.nodiscard(function)
        lines = [f"    {nodiscard}{result_type} {function['name']}({parameters}){qualifiers} {{"]
        releases = self.guarded_releases(context, owner, function, answers_absent)
        if releases:
            lines += [
                "        // clang-format off",
                f"        {core}ContractArguments::Handover handed([&]() noexcept {{",
                *(f"            {line}" for line in releases),
                "        });",
                "        // clang-format on",
            ]
        if answers_absent:
            answer = f"throw {core}ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));" if fails else ("return {};" if returned is not None else "return;")
            lines += ["        if (table == nullptr) {", f"            {answer}", "        }"]
        if function["name"] == "release" and not function["parameters"]:
            lines += ["        if (table->release == nullptr) {", "            return;", "        }"]
        if "optional" in function:
            lines += [f"        if (table->{function['name']} == nullptr) {{", f"            {self.left_out(context, owner, function)}", "        }"]

        arguments = ["self"]
        for parameter in function["parameters"]:
            parsed = ContractType.parse(parameter["type"])
            name = parameter["name"]
            if parsed.kind == "struct":
                lines.append(f"        const {self.c_type(context, owner, parsed)} {name}Value = {self.to_c(context, owner, parsed, name)};")
                arguments.append(f"&{name}Value")
            elif parsed.kind == "list":
                arguments += [f"{name}.data()", f"{name}.size()"]
            elif releases and parsed.kind in ContractType.VARIANTS:
                lines.append(f"        const auto {name}Value = {self.to_c(context, owner, parsed, name)};")
                arguments.append(f"{name}Value")
            else:
                arguments.append(self.to_c(context, owner, parsed, name))

        out = returned is not None and (fails or returned.kind == "struct")
        if out and returned is not None:
            lines.append(f"        {self.c_type(context, owner, returned)} result{{}};")
            arguments.append("&result")
        if fails:
            lines.append(f"        {core}ContractGuard::Collector failure;")
            arguments.append("failure.getError()")
        call = f"table->{function['name']}({', '.join(arguments)})"
        if releases:
            lines.append("        handed.pass();")

        if fails:
            lines += [f"        const HaylenResult code = {call};", f'        failure.check(code, kName, "{function["name"]}");']
            for path in self.description.required_objects(context, owner, function["returns"]) if returned is not None else []:
                client = self.object_client(context, owner, function["returns"], path)
                checked = "requireWholeBorrowed" if "borrowed" in function["returns"] else "requireWhole"
                lines.append(f'        failure.{checked}<{client}>(result{f".{path}" if path else ""}, kName, "{function["name"]}"{f', "{path}"' if path else ""});')
        elif returned is not None and not out:
            lines.append(f"        return {self.from_c(context, owner, returned, call)};")
        else:
            lines.append(f"        {call};")
        if out and returned is not None:
            lines.append(f"        return {self.from_c(context, owner, returned, 'result')};")
        lines.append("    }")
        return lines

    def object_client(self, context: str, owner: str | None, value: dict[str, Any], path: str) -> str:
        """The client of the object that a value holds at the path of its fields, or of the value itself for an empty path, as the code of `context` names it."""
        holding = (context, owner)
        parsed = ContractType.parse(value["type"])
        for name in path.split(".") if path else []:
            entry = self.description.resolve(*holding, parsed.argument if parsed is not None else "")
            assert entry is not None
            holding = (entry.context, entry.owner)
            parsed = ContractType.parse(next(field["type"] for field in entry.data["fields"] if field["name"] == name))
        return self.cpp_type(*holding, parsed, context)

    @staticmethod
    def left_out_uses(function: dict[str, Any]) -> set[str]:
        """The headers that a client or a provider needs for the answer of a function that the provider left out."""
        return {'"haylen/core/ContractError.hpp"'} if "fails" in function.get("optional", {}) else set()

    def left_out(self, context: str, owner: str, function: dict[str, Any]) -> str:
        """The statement that answers a call of a function that its provider left out."""
        optional = function["optional"]
        if "fails" in optional:
            return f"throw {ContractNames.scope(context, 'core')}ContractError(HAYLEN_RESULT_UNSUPPORTED, {CppLayerWriter.literal(optional['fails'])});"
        if "returns" not in function:
            return "return;"
        returned = ContractType.parse(function["returns"]["type"])
        answer = optional["answers"]
        if returned.kind == "bool":
            return f"return {'true' if answer else 'false'};"
        if returned.kind == "enum":
            return f"return {self.cpp_type(context, owner, returned)}::{ContractNames.pascal(answer)};"
        if answer is None:
            return "return {};"
        return f"return {float(answer)}{'F' if returned.kind == 'f32' else ''};" if returned.kind in ("f32", "f64") else f"return {answer};"

    @staticmethod
    def missing_lines(holder: dict[str, Any]) -> list[str]:
        """The function of a client that names what the table of its object needs and does not give, a function that the interface requires, one of each list of `requiresOne` or a part of a list of `together`."""
        checks = [(f"table->{function['name']} == nullptr", f'the function "{function["name"]}"') for function in holder.get("functions", []) if "optional" not in function]
        for group in holder.get("requiresOne", []):
            checks.append((" && ".join(f"table->{name} == nullptr" for name in group), f"one of the functions {CppLayerWriter.quoted(group)}"))
        for first, *others in holder.get("together", []):
            parts = " || ".join(f"(table->{first} == nullptr) != (table->{other} == nullptr)" for other in others)
            checks.append((parts, f"all of the functions {CppLayerWriter.quoted([first, *others])} or none of them"))
        lines = [
            "",
            "    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.",
            "    [[nodiscard]] std::string_view findMissing() const noexcept {",
        ]
        for condition, missing in checks:
            lines += [f"        if ({condition}) {{", f"            return {CppLayerWriter.literal(missing)};", "        }"]
        return [*lines, "        return {};", "    }"]

    @staticmethod
    def own_table_lines(provider: str, table: str, entries: str, functions: list[dict[str, Any]]) -> list[str]:
        """The tables of a provider whose interface has capabilities, one for each class that implements it, without the functions that the class leaves out."""
        required = next(function["name"] for function in functions if "optional" not in function)
        lines = [
            "    // The table of every class holds the same required functions, by which the provider knows its own objects.",
            "    [[nodiscard]] static bool isOwn(HaylenObject object) noexcept {",
            f"        return object.table != nullptr && static_cast<const {table}*>(object.table)->{required} == &{provider}::{required}Entry;",
            "    }",
            "",
            f"    template <typename Implementation> [[nodiscard]] static constexpr {table} makeTable() noexcept {{",
            f"        {table} made{{{entries}}};",
        ]
        for function in functions:
            if "optional" in function:
                name = function["name"]
                lines += [
                    f"        if constexpr (requires {{ requires std::is_same_v<decltype(&Implementation::{name}), decltype(&{provider}::{name})>; }}) {{",
                    f"            made.{name} = nullptr;",
                    "        }",
                ]
        return [
            *lines,
            "        return made;",
            "    }",
            "",
            f"    template <typename Implementation> [[nodiscard]] static const {table}& getTable() noexcept {{",
            f"        static constexpr {table} made = makeTable<Implementation>();",
            "        return made;",
            "    }",
            "",
            f"    const {table}* table;",
        ]

    @staticmethod
    def capabilities_type(holder: dict[str, Any]) -> ContractType | None:
        return ContractType.parse(f"struct<{holder['capabilities']}>")

    def mismatch_lines(self, context: str, holder: dict[str, Any]) -> list[str]:
        """What a client says of a backend without each capability of its functions, and the function that finds where the table and the capabilities that the backend names disagree."""
        core = ContractNames.scope(context, "core")
        groups: dict[tuple[str, ...], list[str]] = {}
        for function in holder["functions"]:
            named = ContractDescription.capabilities_named(function)
            if named:
                groups.setdefault(tuple(named), []).append(function["name"])
        used = {name for group in groups for name in group}
        capabilities = self.cpp_type(context, holder["name"], CppLayerWriter.capabilities_type(holder))
        lines = ["", "    // What a backend without a capability lacks, as the end of a sentence about the backend."]
        for field in self.description.capabilities_of(context, holder):
            if field["name"] in used:
                lines.append(f"    static constexpr std::string_view kWithout{ContractNames.pascal(field['name'])} = {CppLayerWriter.literal(field['lacks'])};")
        lines += [
            "",
            "    // Finds the first function that the table lacks for a capability that the backend names, or gives for one that it does not name.",
            f"    [[nodiscard]] std::optional<{core}ContractCapabilities::Mismatch> findMismatch(const {capabilities}& capabilities) const noexcept {{",
        ]
        for group, names in groups.items():
            condition = " || ".join(f"capabilities.{name}" for name in group)
            named = "".join(f'capabilities.{name} ? "{name}" : ' for name in group[1:]) + f'"{group[0]}"'
            entries = ", ".join(f'{{"{name}", table->{name} != nullptr}}' for name in names)
            lines += [
                f"        if (const auto found = {core}ContractCapabilities::find({named}, {condition}, {{{entries}}})) {{",
                "            return found;",
                "        }",
            ]
        return [*lines, "        return std::nullopt;", "    }"]

    @staticmethod
    def quoted(names: list[str]) -> str:
        """The names as a sentence lists them, such as `"render", "ui" and "update"`."""
        *first, last = (f'"{name}"' for name in names)
        return f"{', '.join(first)} and {last}" if first else last

    @staticmethod
    def literal(text: str) -> str:
        """A C++ string literal of a sentence of the description."""
        escaped = text.replace("\\", "\\\\").replace('"', '\\"')
        return f'"{escaped}"'

    def parameter(self, context: str, owner: str, parameter: dict[str, Any], namespace: str | None = None) -> str:
        parsed = ContractType.parse(parameter["type"])
        cpp = self.cpp_type(context, owner, parsed, namespace)
        if parsed.kind in CppLayerWriter.BY_REFERENCE:
            return f"const {cpp}& {parameter['name']}"
        return f"{cpp} {parameter['name']}"

    @staticmethod
    def nodiscard(function: dict[str, Any]) -> str:
        """The attribute of a function whose result its caller has to use, which the handle of a registration is not, since its owner or its object ends the registration."""
        return "[[nodiscard]] " if "returns" in function and "registration" not in function else ""

    def provider_signature(self, context: str, owner: str, function: dict[str, Any], namespace: str | None = None) -> tuple[str, str, str]:
        """The type that the function of a provider returns, its parameters and its qualifier, as code in the namespace `haylen::<namespace>` names them, the namespace of the context by default."""
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        result_type = self.cpp_type(context, owner, returned, namespace) if returned is not None else "void"
        # A provider keeps the variant it returns, whose text the caller borrows until the next call of the provider.
        if returned is not None and returned.kind in ContractType.VARIANTS:
            result_type = f"const {result_type}&"
        parameters = ", ".join(self.parameter(context, owner, parameter, namespace) for parameter in function["parameters"])
        qualifier = "" if function.get("errors") else " noexcept"
        return result_type, parameters, qualifier

    def provider_declaration(self, context: str, owner: str, function: dict[str, Any]) -> str:
        result_type, parameters, qualifier = self.provider_signature(context, owner, function)
        nodiscard = CppLayerWriter.nodiscard(function)
        if "optional" not in function:
            return f"{nodiscard}virtual {result_type} {function['name']}({parameters}){qualifier} = 0;"
        # The body names only the parameters that it uses.
        releases = self.releases(context, owner, function)
        forward = self.forward(context, owner, function)
        text = " ".join([*forward, *releases])
        named = [self.parameter(context, owner, parameter) for parameter in function["parameters"]]
        shown = [
            declared if re.search(rf"\b{parameter['name']}\b", text) else f"{declared.removesuffix(parameter['name'])}/*{parameter['name']}*/"
            for parameter, declared in zip(function["parameters"], named, strict=True)
        ]
        answer = self.left_out(context, owner, function)
        body = " ".join([*forward, *releases, *([] if answer == "return;" else [answer])])
        return f"{nodiscard}virtual {result_type} {function['name']}({', '.join(shown)}){qualifier} {{ {body} }}"

    def wrappable(self, context: str, owner: str) -> bool:
        """Whether a plugin can wrap what the provider gives, which holds for a service and not for an interface, whose objects a plugin hands over itself."""
        entry = self.description.resolve(context, None, owner)
        return entry is not None and entry.category == "service"

    def forwards_variant(self, context: str, owner: str, holder: dict[str, Any]) -> bool:
        """Whether the provider of a service may leave out a function that returns a variant, whose value from the inner provider it then keeps until its next call."""
        returned = [ContractType.parse(function["returns"]["type"]) for function in holder.get("functions", []) if "optional" in function and "returns" in function]
        return self.wrappable(context, owner) and any(parsed is not None and parsed.kind in ContractType.VARIANTS for parsed in returned)

    @staticmethod
    def inner_lines(client: str) -> list[str]:
        """What a provider of a service has as a wrapper: where the host writes the object that it stands in front of, and the client that calls it."""
        return [
            "",
            "    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.",
            "    [[nodiscard]] HaylenObject& getInnerObject() noexcept {",
            "        return inner;",
            "    }",
            "",
            "    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.",
            f"    [[nodiscard]] {client} getInner() const noexcept {{",
            f"        return {client}(inner);",
            "    }",
        ]

    def forward(self, context: str, owner: str, function: dict[str, Any]) -> list[str]:
        """The statement with which a provider that wraps its service hands a function that it leaves out to the provider inside, so a wrapper that knows nothing of a function never hides it."""
        if not self.wrappable(context, owner):
            return []
        call = f"getInner().{function['name']}({', '.join(parameter['name'] for parameter in function['parameters'])});"
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        if returned is None:
            forwarding = f"{call} return;"
        elif returned.kind in ContractType.VARIANTS:
            forwarding = f"forwarded = {call} return forwarded;"
        else:
            forwarding = f"return {call}"
        return [f"if (inner.table != nullptr) {{ {forwarding} }}"]

    def provider_entry(self, context: str, owner: str, provider: str, function: dict[str, Any]) -> list[str]:
        core = ContractNames.scope(context, "core")
        declared_fails = bool(function.get("errors"))
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        parameters = ["void* self"]
        arguments = []
        for parameter in function["parameters"]:
            parsed = ContractType.parse(parameter["type"])
            name = parameter["name"]
            if parsed.kind == "list" and parsed.item is not None:
                item = parsed.items(self.c_type(context, owner, parsed.item))
                parameters += [f"{item}* {name}", f"size_t {name}Count"]
                arguments.append(f"{name}Count == 0 ? std::span<{item}>() : std::span<{item}>({name}, {name}Count)")
            elif parsed.kind == "struct":
                parameters.append(f"const {self.c_type(context, owner, parsed)}* {name}")
                arguments.append(self.from_c(context, owner, parsed, f"*{name}"))
            else:
                parameters.append(f"{self.c_type(context, owner, parsed)} {name}")
                arguments.append(self.from_c(context, owner, parsed, name))
        out = returned is not None and (declared_fails or returned.kind == "struct")
        if out and returned is not None:
            parameters.append(f"{self.c_type(context, owner, returned)}* result")
        if declared_fails:
            parameters.append("HaylenError* error")
        call = f"static_cast<{provider}*>(self)->{function['name']}({', '.join(arguments)})"
        checks = self.checks(context, owner, function)
        if self.refusable(context, owner, provider, function):
            return self.handing_entry(context, owner, provider, function, f"{function['name']}Entry({', '.join(parameters)})", arguments)

        if declared_fails:
            body = f"*result = {self.to_c(context, owner, returned, call)};" if out and returned is not None else f"{call};"
            checked = "" if checks is None else f"{{{checks}}}, "
            head = f"    static HaylenResult {function['name']}Entry({', '.join(parameters)}) noexcept {{"
            argument_checks = self.argument_checks(context, owner, provider, function)
            if not argument_checks:
                return [head, f"        return {core}ContractGuard::run(error, {checked}[&] {{ {body} }});", "    }"]
            # The lambda of an entry that checks its arguments holds several statements, which the markers keep as the generator lays them out.
            lambda_lines = [f"            {statement}" for statement in [*argument_checks, body]]
            return [head, "        // clang-format off", f"        return {core}ContractGuard::run(error, {checked}[&] {{", *lambda_lines, "        });", "        // clang-format on", "    }"]
        c_result = "void" if returned is None or out else self.c_type(context, owner, returned)
        if out and returned is not None:
            body = f"*result = {self.to_c(context, owner, returned, call)};"
        elif returned is not None:
            body = f"return {self.to_c(context, owner, returned, call)};"
        else:
            body = f"{call};"
        checked = "" if checks is None else f"{{{checks}}}, "
        returning = "return " if c_result != "void" else ""
        object_checks = self.object_checks(context, owner, function)
        if object_checks:
            lambda_lines = [f"            {statement}" for statement in [*object_checks, body]]
            head = f"    static {c_result} {function['name']}Entry({', '.join(parameters)}) noexcept {{"
            return [
                head,
                "        // clang-format off",
                f"        {returning}{core}ContractGuard::call({checked}[&]() noexcept -> {c_result} {{",
                *lambda_lines,
                "        });",
                "        // clang-format on",
                "    }",
            ]
        return [f"    static {c_result} {function['name']}Entry({', '.join(parameters)}) noexcept {{", f"        {returning}{core}ContractGuard::call({checked}[&]() noexcept {{ {body} }});", "    }"]

    def chained(self, context: str, owner: str, function: dict[str, Any]) -> bool:
        """Whether the provider checks the chains of the structs that a call passes, which every function with errors that takes a struct does."""
        return bool(function.get("errors")) and any(ContractType.parse(parameter["type"]).kind == "struct" for parameter in function["parameters"])

    def chain_checks(self, context: str, owner: str, provider: str, function: dict[str, Any]) -> list[str]:
        core = ContractNames.scope(context, "core")
        if not self.chained(context, owner, function):
            return []
        checks = []
        for parameter in function["parameters"]:
            if ContractType.parse(parameter["type"]).kind == "struct":
                name = parameter["name"]
                checks.append(f'{core}ContractChain::requireKnown({name}->header.next, static_cast<{provider}*>(self)->getKnownChains(), {ContractNames.client(owner)}::kName, "{function["name"]}");')
        return checks

    def argument_checks(self, context: str, owner: str, provider: str, function: dict[str, Any]) -> list[str]:
        """The statements that refuse a call before the provider runs, for a chained struct that the provider does not know, for a missing object and for a registration in a service without an owner."""
        return [*self.chain_checks(context, owner, provider, function), *self.object_checks(context, owner, function), *self.owner_checks(context, owner, function)]

    def handing_entry(self, context: str, owner: str, provider: str, function: dict[str, Any], signature: str, arguments: list[str]) -> list[str]:
        """The entry of a function whose call hands callbacks or objects over, which releases them unless the call reaches the provider with every argument read. The structs of a refused call may be missing or of another type, so their fields are read only from a struct of the right one."""
        core = ContractNames.scope(context, "core")
        declared_fails = bool(function.get("errors"))
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        out = returned is not None and (declared_fails or returned.kind == "struct")
        c_result = "HaylenResult" if declared_fails else ("void" if returned is None or out else self.c_type(context, owner, returned))
        releases = []
        body = self.argument_checks(context, owner, provider, function)
        read = []
        for parameter, argument in zip(function["parameters"], arguments, strict=True):
            parsed = ContractType.parse(parameter["type"])
            name = parameter["name"]
            held = self.release_statements(context, self.visit(context, owner, parameter, ContractArgument(parameter, parsed, name, name), "->"))
            if parsed.kind == "struct" and parsed.argument is not None:
                if self.chained(context, owner, function):
                    held.append(f"static_cast<{provider}*>(self)->releaseChain({name}->header.next);")
                entry = self.description.resolve(context, owner, parsed.argument)
                if held and entry is not None:
                    held = [f"if ({name} != nullptr && {name}->header.type == {entry.c_constant()}_TYPE) {{", *(f"    {line}" for line in held), "}"]
            releases += held
            if parsed.kind == "struct" or parsed.kind in ContractType.VARIANTS:
                body.append(f"const auto {name}Value = {argument};")
                read.append(f"{name}Value")
            else:
                read.append(argument)

        call = f"static_cast<{provider}*>(self)->{function['name']}({', '.join(read)})"
        body.append("handed.pass();")
        if returned is None:
            body.append(f"{call};")
        else:
            body.append(f"{'*result =' if out else 'return'} {self.to_c(context, owner, returned, call)};")
        checks = self.checks(context, owner, function)
        checked = "" if checks is None else f"{{{checks}}}, "
        if declared_fails:
            guard = f"return {core}ContractGuard::run(error, {checked}"
            handed = "[&](auto& handed) {"
        else:
            guard = f"{'' if c_result == 'void' else 'return '}{core}ContractGuard::call({checked}"
            handed = f"[&](auto& handed) noexcept -> {c_result} {{"
        return [
            f"    static {c_result} {signature} noexcept {{",
            "        // clang-format off",
            f"        {guard}[&]() noexcept {{",
            *(f"            {line}" for line in releases),
            f"        }}, {handed}",
            *(f"            {line}" for line in body),
            "        });",
            "        // clang-format on",
            "    }",
        ]

    def converts(self, context: str, owner: str, function: dict[str, Any]) -> bool:
        """Whether the conversion of an argument of the function may fail, as that of a variant does."""
        return any(self.description.holds(context, owner, ContractType.parse(parameter["type"]), ContractType.VARIANTS) for parameter in function["parameters"])

    def refusable(self, context: str, owner: str, provider: str, function: dict[str, Any]) -> bool:
        """Whether the entry of a function hands callbacks or objects over and may end the call before the provider takes them."""
        ends = self.checked(context, owner, function) or bool(self.argument_checks(context, owner, provider, function)) or self.converts(context, owner, function)
        return ends and bool(self.releases(context, owner, function))

    def guarded_releases(self, context: str, owner: str, function: dict[str, Any], answers_absent: bool) -> list[str]:
        """The releases of a call of a client that may end before it reaches the table, for a service that answers without a provider, a function that a provider may leave out or an argument whose conversion may fail, and nothing for any other call."""
        return self.releases(context, owner, function) if answers_absent or "optional" in function or self.converts(context, owner, function) else []

    def releases(self, context: str, owner: str, function: dict[str, Any]) -> list[str]:
        """The statements that release the callbacks and the objects that a call of a client hands over, as arguments, in the fields of its structs and in the items of its lists."""
        held = []
        for parameter in function["parameters"]:
            argument = ContractArgument(parameter, ContractType.parse(parameter["type"]), parameter["name"], parameter["name"])
            held += self.visit(context, owner, parameter, argument, ".", cpp=True)
        return self.release_statements(context, held)

    def release_statements(self, context: str, arguments: list[ContractArgument]) -> list[str]:
        """The statements that release the callbacks and the objects that a call hands over among its arguments."""
        core = ContractNames.scope(context, "core")
        lines = []
        for argument in arguments:
            if argument.parsed.kind == "callback":
                lines += argument.looped(f"{core}ContractArguments::release({argument.expression});")
            elif argument.interface is not None and argument.value.get("taken"):
                lines += argument.looped(f"{core}ContractArguments::release<{argument.interface.cpp_type(context)}>({argument.expression});")
        return lines

    def taken_uses(self, context: str, owner: str, function: dict[str, Any]) -> set[str]:
        """The headers of the clients that release the objects which a call hands over."""
        return {f'"{argument.interface.cpp_header()}"' for argument in self.arguments(context, owner, function) if argument.interface is not None and argument.value.get("taken")}

    def owner_checks(self, context: str, owner: str, function: dict[str, Any]) -> list[str]:
        """The statements that refuse a registration in a service without an owner, whose end ends what it registers, while one that belongs to an object ends with the object."""
        if function.get("registration") != "service":
            return []
        core = ContractNames.scope(context, "core")
        checks = []
        for argument in self.arguments(context, owner, function):
            if argument.parsed.kind == "owner":
                checks += argument.looped(f'{core}ContractArguments::requireOwner({argument.expression}, {ContractNames.client(owner)}::kName, "{function["name"]}", "{argument.path}");')
        return checks

    def releases_chain(self, context: str, owner: str, function: dict[str, Any]) -> bool:
        """Whether a refused call of the function releases what it hands over with the structs that it chains, which a function that takes a struct and a callback or an object to release does."""
        return self.chained(context, owner, function) and any(argument.parsed.kind == "callback" or argument.value.get("taken") for argument in self.arguments(context, owner, function))

    def object_checks(self, context: str, owner: str, function: dict[str, Any]) -> list[str]:
        """The statements that refuse a call without an object that the description does not mark as one that may be missing, in an argument, in a field of a struct or in an item of a list. A function without errors leaves the call out instead."""
        core = ContractNames.scope(context, "core")
        checks = []
        for argument in self.arguments(context, owner, function):
            if argument.interface is None:
                continue
            named = f'{argument.expression}, {ContractNames.client(owner)}::kName, "{function["name"]}", "{argument.path}"'
            # A call that keeps the object, a registration or one that takes it over, refuses a table that lacks a function, which would only fail at a later call.
            keeps = "registration" in function or "taken" in argument.value
            if function.get("errors") and keeps:
                checked = "requireWhole" if not argument.value.get("optional") else "requireWholeOrNone"
                checks += argument.looped(f"{core}ContractArguments::{checked}<{argument.interface.cpp_type(context)}>({named});")
            elif argument.value.get("optional"):
                continue
            elif function.get("errors"):
                checks += argument.looped(f"{core}ContractArguments::require({named});")
            else:
                checks += argument.looped(f"if (!{core}ContractArguments::admit({named})) {{", f"    return{' {}' if 'returns' in function else ''};", "}")
        return checks

    def arguments(self, context: str, owner: str, function: dict[str, Any]) -> list[ContractArgument]:
        """The objects, the callbacks and the owners that a call of the function hands over in its C form, as arguments, in the fields of its structs and in the items of its lists."""
        return [
            argument
            for parameter in function["parameters"]
            for argument in self.visit(context, owner, parameter, ContractArgument(parameter, ContractType.parse(parameter["type"]), parameter["name"], parameter["name"]), "->")
        ]

    def visit(self, context: str, owner: str | None, value: dict[str, Any], argument: ContractArgument, access: str, cpp: bool = False) -> list[ContractArgument]:
        """The objects and the callbacks inside an argument, whose expressions read the C form of a call or, with `cpp`, the values of the C++ layer, where the items of a list keep their C form."""
        parsed = argument.parsed
        if parsed.kind in ("callback", "owner"):
            return [argument]
        if parsed.kind == "list" and parsed.item is not None:
            item = f"item{len(argument.loops)}" if argument.loops else "item"
            items = argument.expression if cpp else f"std::span({argument.expression}, {argument.expression}Count)"
            loop = f"for (const {self.c_type(context, owner, parsed.item)}& {item} : {items}) {{"
            return self.visit(context, owner, value, ContractArgument(value, parsed.item, item, argument.path, (*argument.loops, loop)), ".")
        if parsed.kind not in ("object", "struct") or parsed.argument is None:
            return []
        entry = self.description.resolve(context, owner, parsed.argument)
        if entry is None:
            return []
        if parsed.kind == "object":
            expression = f"{argument.expression}.getObject()" if cpp else argument.expression
            return [ContractArgument(value, parsed, expression, argument.path, argument.loops, entry)]
        found = []
        for field in entry.data["fields"]:
            held = ContractArgument(field, ContractType.parse(field["type"]), f"{argument.expression}{access}{field['name']}", f"{argument.path}.{field['name']}", argument.loops)
            found += self.visit(entry.context, entry.owner, field, held, ".", cpp)
        return found

    def checked(self, context: str, owner: str, function: dict[str, Any]) -> bool:
        """Whether the provider checks a call of the function: one that runs on the frame thread or that passes a struct."""
        return self.checks(context, owner, function) is not None

    def checks(self, context: str, owner: str, function: dict[str, Any]) -> str | None:
        """The arguments of the checks of a call of the function, which name its thread, its service, its name and the structs it passes with their types, or nothing for a function of any thread that passes no struct."""
        core = ContractNames.scope(context, "core")
        passed = []
        for parameter in function["parameters"]:
            parsed = ContractType.parse(parameter["type"])
            if parsed.kind == "struct" and parsed.argument is not None:
                entry = self.description.resolve(context, owner, parsed.argument)
                if entry is not None:
                    name = parameter["name"]
                    passed.append(f'{{{name} == nullptr ? nullptr : &{name}->header, {entry.c_constant()}_TYPE, "{entry.qualified()}"}}')
        thread = function["thread"]
        if thread != "frame" and not passed:
            return None
        arguments = [f"{core}ContractChecks::Thread::{ContractNames.pascal(thread)}", f"{ContractNames.client(owner)}::kName", f'"{function["name"]}"', "{" + ", ".join(passed) + "}"]
        return ", ".join(arguments)

    def cpp_type(self, context: str, owner: str | None, parsed: ContractType | None, namespace: str | None = None) -> str:
        """The C++ type of a type of a context, as code in the namespace `haylen::<namespace>` names it, the namespace of the context by default."""
        seen = namespace or context
        if parsed is None:
            return "void"
        if parsed.kind in ContractType.CPP_SCALARS:
            scalar = ContractType.CPP_SCALARS[parsed.kind]
            scalar_namespace, _, local = scalar.partition("::")
            return ContractNames.scope(seen, scalar_namespace) + local if scalar_namespace in ("core", "math") else scalar
        if parsed.kind == "list" and parsed.item is not None:
            return f"std::span<{parsed.items(self.c_type(context, owner, parsed.item))}>"
        simple = {"handle": "HaylenHandle", "callback": "HaylenCallback", "sink": "HaylenSink"}
        if parsed.kind in simple:
            return simple[parsed.kind]
        entry = self.description.resolve(context, owner, parsed.argument or "")
        if entry is None:
            raise InvalidManifestError(f'The type "{parsed.text()}" of the description of the context "{context}" names no entry of the description. Describe it, or name one that exists.')
        return entry.cpp_type(seen)

    def c_type(self, context: str, owner: str | None, parsed: ContractType) -> str:
        return CHeaderWriter(self.description).c_type(context, owner, parsed)

    def struct_uses(self, context: str, owner: str | None, struct: dict[str, Any]) -> set[str]:
        uses = {"<cstdint>", "<string_view>", '"haylen/contract/HaylenContract.h"', f'"{CHeaderWriter.FOLDER}/{ContractNames.c_header(context)}"'}
        for field in struct["fields"]:
            uses |= self.type_uses(context, owner, ContractType.parse(field["type"]))
        return uses

    def function_uses(self, context: str, owner: str, function: dict[str, Any]) -> set[str]:
        uses: set[str] = set()
        for parameter in function["parameters"]:
            uses |= self.type_uses(context, owner, ContractType.parse(parameter["type"]))
        if "returns" in function:
            uses |= self.type_uses(context, owner, ContractType.parse(function["returns"]["type"]))
        return uses

    def type_uses(self, context: str, owner: str | None, parsed: ContractType | None) -> set[str]:
        if parsed is None:
            return set()
        if parsed.kind == "list" and parsed.item is not None:
            return {"<span>"} | self.type_uses(context, owner, parsed.item)
        if parsed.kind in ("i32", "u32", "i64", "u64"):
            return {"<cstdint>"}
        if parsed.kind == "string":
            return {"<string_view>", '"haylen/core/ContractValues.hpp"'}
        if parsed.kind == "bytes":
            return {"<cstddef>", "<span>", '"haylen/core/ContractValues.hpp"'}
        if parsed.kind in CppLayerWriter.MATH:
            return {f'"haylen/math/{CppLayerWriter.MATH[parsed.kind]}.hpp"', '"haylen/core/ContractValues.hpp"'}
        if parsed.kind in ContractType.VARIANTS:
            return {'"haylen/core/Variant.hpp"', '"haylen/core/ContractValues.hpp"'}
        if parsed.kind in ("struct", "object", "enum"):
            entry = self.description.resolve(context, owner, parsed.argument or "")
            if entry is not None:
                return {"<cstdint>", f'"{entry.cpp_header()}"'}
        return set()

    def includes(self, uses: set[str]) -> list[str]:
        """The includes of a file, the headers of the standard library first and the headers of the engine after them, each group sorted."""
        system = sorted(use for use in uses if use.startswith("<"))
        engine = sorted(use for use in uses if use.startswith('"'))
        lines = [f"#include {use}" for use in system]
        if system and engine:
            lines.append("")
        lines += [f"#include {use}" for use in engine]
        return lines
