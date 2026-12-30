import json
from typing import Any

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames
from haylen.contract.tool_protocol import ToolProtocol


class ReferenceWriter:
    """Writes `docs/reference/contract.md`, the reference of every context of the description: its stages, each service and interface with its functions, and each enum and struct with its values and fields, and the protocol of tool extensions."""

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
        if self.description.tooling is not None:
            lines += self.tooling(self.description.tooling)
        return "\n".join(lines) + "\n"

    @staticmethod
    def tooling(protocol: ToolProtocol) -> list[str]:
        """The section of the protocol of tool extensions, with each message and each kind of task and the JSON Schema of what it carries."""
        lines = [
            "",
            "## The protocol of tool extensions",
            "",
            protocol.document["documentation"],
            "",
            "The [guide of tool extensions](../tools/extensions.md) explains how a plugin declares and runs them.",
        ]
        lines += ["", "### The messages of tool extensions", "", "| Message | From | Description |", "| --- | --- | --- |"]
        lines += [f"| `{message['name']}` | {'The tooling' if message['from'] == 'tooling' else 'The extension'} | {message['documentation']} |" for message in protocol.document["messages"]]
        for message in protocol.document["messages"]:
            lines += ["", f"#### The message `{message['name']}`", "", *ReferenceWriter.fields(message["schema"])]
        lines += ["", "### The kinds of tool extensions", "", "| Kind | Description |", "| --- | --- |"]
        lines += [f"| `{kind['name']}` | {kind['documentation']} |" for kind in protocol.document["kinds"]]
        for kind in protocol.document["kinds"]:
            lines += ["", f"#### The kind `{kind['name']}`"]
            if "sameAs" in kind:
                lines += ["", f"The kind takes the request and the result of the kind `{kind['sameAs']}`."]
                continue
            lines += ["", "The request:", "", *ReferenceWriter.fields(kind["request"]), "", "The result:", "", *ReferenceWriter.fields(kind["result"])]
        return lines

    @staticmethod
    def fields(schema: dict[str, Any]) -> list[str]:
        """The table of the fields of an object of the protocol, with the fields of the objects that it holds after their parent, such as `plugin.id` and `rows[].name`."""
        if "properties" not in schema:
            return ["It is any object, whose fields the tooling does not read."]
        rows = ReferenceWriter.field_rows(schema, "")
        if not rows:
            return ["It is an empty object."]
        return ["| Field | Type | Required | Description |", "| --- | --- | --- | --- |", *rows]

    @staticmethod
    def field_rows(schema: dict[str, Any], prefix: str) -> list[str]:
        rows = []
        required = set(schema.get("required", ()))
        for name, field in schema["properties"].items():
            path = f"{prefix}{name}"
            description = field.get("description", f"Always `{json.dumps(field.get('const'))}`.")
            rows.append(f"| `{path}` | {ReferenceWriter.field_type(field)} | {'Yes' if name in required else 'No'} | {description} |")
            if "properties" in field:
                rows += ReferenceWriter.field_rows(field, f"{path}.")
            if "properties" in field.get("items", {}):
                rows += ReferenceWriter.field_rows(field["items"], f"{path}[].")
        return rows

    @staticmethod
    def field_type(field: dict[str, Any]) -> str:
        """The type of a field as the reference shows it, such as `string`, `array` of `string` or one of its values."""
        if "const" in field:
            return f"`{json.dumps(field['const'])}`"
        if "enum" in field:
            return ", ".join(f"`{json.dumps(value)}`" for value in field["enum"])
        types = field["type"] if isinstance(field["type"], list) else [field["type"]]
        shown = " or ".join(f"`{kind}`" for kind in types)
        if "items" in field:
            return f"{shown} of {ReferenceWriter.field_type(field['items'])}"
        return shown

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
        if "scope" in holder:
            lines += ["", "Only a plugin of the process provides or wraps it, since the engine takes it from the process before the plugins of an engine start."]
        if "absent" in holder:
            lines += ["", f"Without a provider: {holder['absent']}"]
        reach = holder.get("lua", {})
        if "module" in reach:
            lines += ["", f"In Lua: the module `{reach['module']}` reaches it."]
        if "called" in reach:
            lines += ["", f"In Lua: scripts call its objects and implement none. {reach['called']}"]
        if "reason" in reach:
            lines += ["", f"In Lua: {reach['reason']}"]
        functions = holder.get("functions", [])
        if functions:
            lines += ["", "| Function | Returns | Thread | Errors | Description |", "| --- | --- | --- | --- | --- |"]
            for function in functions:
                parameters = ", ".join(f"{parameter['name']}: {ReferenceWriter.value_type(parameter)}" for parameter in function["parameters"])
                returned = f"`{ReferenceWriter.value_type(function['returns'])}`" if "returns" in function else "Nothing"
                errors = ", ".join(f"`{error}`" for error in function.get("errors", [])) or "None"
                lines.append(f"| `{function['name']}({parameters})` | {returned} | `{function.get('thread', '')}` | {errors} | {function['documentation']}{ReferenceWriter.left_out(function)} |")
            lines += ReferenceWriter.groups(holder)
        for enum in holder.get("enums", []):
            lines += self.enum(context, name, enum)
        for struct in holder.get("structs", []):
            lines += self.struct(context, name, struct)
        for event in holder.get("events", []):
            lines += self.struct(context, name, event, "event")
        return lines

    @staticmethod
    def left_out(function: dict[str, Any]) -> str:
        """What a call does where the provider leaves the function out, for a function that it may leave out."""
        if "optional" not in function:
            return ""
        named = ContractDescription.capabilities_named(function)
        if named:
            return f" **Capability {' or '.join(f'`{name}`' for name in named)}.** A backend that names it gives the function, and every other one leaves it out."
        optional = function["optional"]
        if "fails" in optional:
            return f' **Optional.** Without it, a call fails with `unsupported`: "{optional["fails"]}"'
        if "returns" not in function:
            return " **Optional.** Without it, a call does nothing."
        answer = optional["answers"]
        shown = "an empty value" if answer is None else f"`{answer if isinstance(answer, str) else json.dumps(answer)}`"
        return f" **Optional.** Without it, a call answers {shown}. {optional['documentation']}"

    @staticmethod
    def groups(holder: dict[str, Any]) -> list[str]:
        """The sentences of the functions of an interface of which a provider gives at least one, or all or none."""
        lines = []
        for group in holder.get("requiresOne", []):
            lines += ["", f"A provider gives at least one of {', '.join(f'`{name}`' for name in group)}."]
        for group in holder.get("together", []):
            lines += ["", f"A provider gives all of {', '.join(f'`{name}`' for name in group)} or none of them."]
        return lines

    @staticmethod
    def value_type(value: dict[str, Any]) -> str:
        """The type of a field, a parameter or a return, with `taken` before an object that the receiver of the call takes over, `borrowed` before one that a call returns and its caller never releases, and `or none` after one that may be missing."""
        taken = "taken " if "taken" in value else "borrowed " if "borrowed" in value else ""
        missing = " or none" if "optional" in value else ""
        return f"{taken}{value['type']}{missing}"

    def enum(self, context: str, owner: str | None, enum: dict[str, Any]) -> list[str]:
        local = f"{owner}.{enum['name']}" if owner else enum["name"]
        lines = ["", f"#### The enum `{local}` of {context}", "", enum["documentation"], "", "| Value | Description |", "| --- | --- |"]
        lines += [f"| `{value['name']}` | {value['documentation']} |" for value in enum["values"]]
        return lines

    def struct(self, context: str, owner: str | None, struct: dict[str, Any], word: str = "struct") -> list[str]:
        local = f"{owner}.{struct['name']}" if owner else struct["name"]
        lines = ["", f"#### The {word} `{local}` of {context}", "", struct["documentation"], "", "| Field | Type | Description |", "| --- | --- | --- |"]
        lines += [f"| `{field['name']}` | `{ReferenceWriter.value_type(field)}` | {field['documentation']}{f' {field["zero"]}' if 'zero' in field else ''} |" for field in struct["fields"]]
        return lines
