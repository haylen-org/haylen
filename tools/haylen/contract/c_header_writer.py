from typing import Any

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames
from haylen.contract.contract_type import ContractType
from haylen.core.errors.invalid_manifest_error import InvalidManifestError


class CHeaderWriter:
    """Writes the C header of a context of the description: the names of its stages, its enums, its structs with their headers and type ids, and the table of the functions of each interface and service, in the terms of `HaylenContract.h`."""

    BOUNDARY = "haylen/contract/HaylenContract.h"
    VERSION = "haylen/contract/c/HaylenContractVersion.h"
    FOLDER = "haylen/contract/c"

    def __init__(self, description: ContractDescription) -> None:
        self.description = description

    def version_header(self) -> str:
        lines = [
            "#pragma once",
            "",
            "// The version of the plugin contract that these headers describe, which every plugin records in its definition and the engine compares before the plugin runs. No other header of the contract includes this one, since the number grows with every change and would compile every source again, so the source that fills a definition includes it.",
            f"enum {{ HAYLEN_CONTRACT_VERSION = {self.description.version} }};",
        ]
        return "\n".join(lines) + "\n"

    def header(self, document: dict[str, Any]) -> str:
        context = document["context"]
        lines = ["#pragma once", "", f'#include "{CHeaderWriter.BOUNDARY}"']
        lines += [f'#include "{CHeaderWriter.FOLDER}/{ContractNames.c_header(other)}"' for other in self.referenced_contexts(document)]
        lines += ["", "#ifdef __cplusplus", 'extern "C" {', "#endif", "", f"// {document['documentation']}"]

        for stage in document.get("stages", []):
            lines += ["", f"// {stage['documentation']}", f'static const char {ContractNames.stage_constant(context, stage["name"])}[] = "{ContractNames.stage(context, stage["name"])}";']
        for enum in document.get("enums", []):
            lines += self.enum(context, None, enum)
        for struct in document.get("structs", []):
            lines += self.struct(context, None, struct)
        for _, holder in self.description.holders(document):
            name = holder["name"]
            for enum in holder.get("enums", []):
                lines += self.enum(context, name, enum)
            for struct in holder.get("structs", []):
                lines += self.struct(context, name, struct)
            for event in holder.get("events", []):
                lines += self.struct(context, name, event)
                lines += [
                    "",
                    f"// The name of the type of `{ContractNames.c_type(context, name, event['name'])}` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.",
                    f'static const char {ContractNames.c_constant(context, name, event["name"])}_NAME[] = "{event["name"]}";',
                ]
        for category, holder in self.description.holders(document):
            lines += self.table(context, category, holder)

        lines += ["", "#ifdef __cplusplus", "}", "#endif"]
        return "\n".join(lines) + "\n"

    def referenced_contexts(self, document: dict[str, Any]) -> list[str]:
        context = document["context"]
        found = set()
        for parsed, _, holder, _ in self.description.types_of(document):
            named = parsed.item if parsed is not None and parsed.item is not None else parsed
            if named is None or named.argument is None or named.kind == "handle":
                continue
            entry = self.description.resolve(context, holder, named.argument)
            if entry is not None and entry.context != context:
                found.add(entry.context)
        return sorted(found)

    def enum(self, context: str, owner: str | None, enum: dict[str, Any]) -> list[str]:
        constant = ContractNames.c_constant(context, owner, enum["name"])
        values = ", ".join(f"{constant}_{ContractNames.upper(value['name'])} = {index}" for index, value in enumerate(enum["values"]))
        return ["", f"// {enum['documentation']}", f"enum {ContractNames.c_type(context, owner, enum['name'])} {{ {values} }};"]

    def struct(self, context: str, owner: str | None, struct: dict[str, Any]) -> list[str]:
        name = ContractNames.c_type(context, owner, struct["name"])
        qualified = ContractNames.qualified(context, owner, struct["name"])
        lines = ["", f"// {struct['documentation']}", f"typedef struct {name} {{", "    HaylenStruct header;"]
        for field in struct["fields"]:
            lines += [f"    {declaration};" for declaration in self.declarations(context, owner, ContractType.parse(field["type"]), field["name"], field=True)]
        lines += [
            f"}} {name};",
            "",
            f"// The id of the type of `{name}`, the hash of `{qualified}`.",
            f"static const uint64_t {ContractNames.c_constant(context, owner, struct['name'])}_TYPE = 0x{ContractNames.struct_id(qualified):016X}ULL;",
        ]
        return lines

    def table(self, context: str, category: str, holder: dict[str, Any]) -> list[str]:
        name = holder["name"]
        table = ContractNames.c_type(context, name, "Table")
        lines = [""]
        if category == "service":
            lines += [
                f"// The qualified name by which plugins provide and require the service whose table is `{table}`.",
                f'static const char {ContractNames.c_constant(context, None, name)}_SERVICE[] = "{ContractNames.qualified(context, None, name)}";',
                "",
            ]
        lines += [f"// {holder['documentation']}", f"typedef struct {table} {{"]
        for function in holder.get("functions", []):
            lines += [f"    // {function['documentation']}", *CHeaderWriter.left_out(function), f"    {self.function_pointer(context, name, function)};"]
        lines.append(f"}} {table};")
        return lines

    @staticmethod
    def left_out(function: dict[str, Any]) -> list[str]:
        """The comment of a function that a table may leave out, which says what a call of it does then."""
        if "optional" not in function:
            return []
        named = ContractDescription.capabilities_named(function)
        if named:
            return [f"    // The pointer is null unless the backend names the capability {' or '.join(f'`{name}`' for name in named)}."]
        optional = function["optional"]
        then = f'A call then fails with `HAYLEN_RESULT_UNSUPPORTED`: "{optional["fails"]}"' if "fails" in optional else optional.get("documentation", "A call then does nothing.")
        return [f"    // The pointer may be null. {then}"]

    def function_pointer(self, context: str, owner: str, function: dict[str, Any]) -> str:
        parameters = ["void* self"]
        for parameter in function["parameters"]:
            parameters += self.declarations(context, owner, ContractType.parse(parameter["type"]), parameter["name"], field=False)
        fails = bool(function.get("errors"))
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        result = "void"
        if returned is not None and (fails or not self.is_scalar(returned)):
            parameters.append(f"{self.c_type(context, owner, returned)}* result")
        elif returned is not None:
            result = self.c_type(context, owner, returned)
        if fails:
            parameters.append("HaylenError* error")
            result = "HaylenResult"
        return f"{result} (*{function['name']})({', '.join(parameters)})"

    def declarations(self, context: str, owner: str | None, parsed: ContractType | None, name: str, field: bool) -> list[str]:
        """The C declarations of a field or parameter, two for a list: its items and their count."""
        if parsed is None:
            return []
        if parsed.kind == "list" and parsed.item is not None:
            return [f"{parsed.items(self.c_type(context, owner, parsed.item))}* {name}", f"size_t {name}Count"]
        if parsed.kind == "struct" and not field:
            return [f"const {self.c_type(context, owner, parsed)}* {name}"]
        return [f"{self.c_type(context, owner, parsed)} {name}"]

    def is_scalar(self, parsed: ContractType) -> bool:
        return parsed.kind != "struct"

    def c_type(self, context: str, owner: str | None, parsed: ContractType) -> str:
        if parsed.kind in ContractType.SCALARS:
            return ContractType.SCALARS[parsed.kind]
        simple = {"enum": "uint32_t", "handle": "HaylenHandle", "object": "HaylenObject", "callback": "HaylenCallback", "sink": "HaylenSink"}
        if parsed.kind in simple:
            return simple[parsed.kind]
        entry = self.description.resolve(context, owner, parsed.argument or "")
        if entry is None:
            raise InvalidManifestError(f'The type "{parsed.text()}" of the description of the context "{context}" names no entry of the description. Describe it, or name one that exists.')
        return entry.c_type()
