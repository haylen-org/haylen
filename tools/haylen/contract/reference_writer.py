from typing import Any

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames


class ReferenceWriter:
    """Writes `docs/reference/contract.md`, the reference of every context of the description: its stages, each service and interface with its functions, and each enum and struct with its values and fields."""

    def __init__(self, description: ContractDescription) -> None:
        self.description = description

    def page(self) -> str:
        lines = [
            "# 📜 Plugin contract",
            "",
            "This page lists every service, interface, enum and struct of the plugin contract, which the command `haylen engine contract` writes from the description in `engine/contract/`. The [guide of the contract](../tools/contract.md) explains the description, the boundary and the layers that the tooling generates.",
            "",
            f"The engine follows version {self.description.version} of the contract.",
        ]
        for _, document in self.description.contexts:
            lines += self.context(document)
        return "\n".join(lines) + "\n"

    def context(self, document: dict[str, Any]) -> list[str]:
        context = document["context"]
        lines = ["", f"## The context {context}", "", document["documentation"]]
        modules = document.get("luaModules", [])
        if modules:
            named = ", ".join(f"`{module}`" for module in modules)
            lines += ["", f"The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: {named}."]
        stages = document.get("stages", [])
        if stages:
            lines += ["", f"### The stages of {context}", "", "| Stage | Per view | Description |", "| --- | --- | --- |"]
            lines += [f"| `{ContractNames.stage(context, stage['name'])}` | {'Yes' if stage.get('perView') else 'No'} | {stage['documentation']} |" for stage in stages]
        for enum in document.get("enums", []):
            lines += self.enum(context, None, enum)
        for struct in document.get("structs", []):
            lines += self.struct(context, None, struct)
        for category, holder in self.description.holders(document):
            lines += self.holder(context, category, holder)
        return lines

    def holder(self, context: str, category: str, holder: dict[str, Any]) -> list[str]:
        name = holder["name"]
        qualified = ContractNames.qualified(context, None, name)
        kind = f"A {holder['kind']} service" if category == "service" else "An interface"
        source = " Only code built from source with the SDK may require it." if holder.get("source") else ""
        lines = [
            "",
            f"### `{qualified}`",
            "",
            f"{kind}. {holder['documentation']}{source} The C++ layer calls it through `{context}::{ContractNames.client(name)}` and implements it through `{context}::{ContractNames.provider(name)}`.",
        ]
        if "absent" in holder:
            lines += ["", f"Without a provider: {holder['absent']}"]
        reach = holder.get("lua", {})
        if "module" in reach:
            lines += ["", f"In Lua: the module `{reach['module']}` reaches it."]
        if "reason" in reach:
            lines += ["", f"In Lua: {reach['reason']}"]
        functions = holder.get("functions", [])
        if functions:
            lines += ["", "| Function | Returns | Thread | Errors | Description |", "| --- | --- | --- | --- | --- |"]
            for function in functions:
                parameters = ", ".join(f"{parameter['name']}: {parameter['type']}" for parameter in function["parameters"])
                returned = f"`{function['returns']['type']}`" if "returns" in function else "Nothing"
                errors = ", ".join(f"`{error}`" for error in function.get("errors", [])) or "None"
                lines.append(f"| `{function['name']}({parameters})` | {returned} | `{function.get('thread', '')}` | {errors} | {function['documentation']} |")
        for enum in holder.get("enums", []):
            lines += self.enum(context, name, enum)
        for struct in holder.get("structs", []):
            lines += self.struct(context, name, struct)
        for event in holder.get("events", []):
            lines += self.struct(context, name, event, "event")
        return lines

    def enum(self, context: str, owner: str | None, enum: dict[str, Any]) -> list[str]:
        local = f"{owner}.{enum['name']}" if owner else enum["name"]
        lines = ["", f"#### The enum `{local}` of {context}", "", enum["documentation"], "", "| Value | Description |", "| --- | --- |"]
        lines += [f"| `{value['name']}` | {value['documentation']} |" for value in enum["values"]]
        return lines

    def struct(self, context: str, owner: str | None, struct: dict[str, Any], word: str = "struct") -> list[str]:
        local = f"{owner}.{struct['name']}" if owner else struct["name"]
        lines = ["", f"#### The {word} `{local}` of {context}", "", struct["documentation"], "", "| Field | Type | Description |", "| --- | --- | --- |"]
        lines += [f"| `{field['name']}` | `{field['type']}` | {field['documentation']} |" for field in struct["fields"]]
        return lines
