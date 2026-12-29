import json
from graphlib import CycleError, TopologicalSorter
from typing import Any, ClassVar

from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_entry import ContractEntry
from haylen.contract.contract_type import ContractType


class ContractRules:
    """The rules that every entry of the description follows so the contract seldom changes, each broken one as a sentence that names the file and the entry: a creation or configuration function takes an options struct, a function that takes a struct fails with `unsupported` for a required struct that it does not know, a function that takes an object fails with `invalid` without it, a function that registers something under an owner says whether that belongs to the service or to the object of its first parameter, a stage has one name, only a function of an interface may be left out and says what a call of it does then, a capability of a function is a field of the struct that its interface names, a service that answers without a provider lists `unsupported` in the errors of every function that can fail, a boolean is only the one switch of a function, a kernel is only a parameter of an entry that stays out of Lua, only an object is marked as one that may be missing, only an object that its receiver releases is marked as taken, a function that returns any other object can fail, scripts call every object that they receive and have to release, an enum names its values, every function declares its thread and its errors, and every type names a kind of the contract and an entry that exists."""

    # The categories that each kind with an argument names.
    TARGETS: ClassVar[dict[str, tuple[str, ...]]] = {
        "enum": ("enum",),
        "struct": ("struct", "event"),
        "object": ("interface",),
        "callback": ("struct", "event"),
        "sink": ("struct", "event"),
    }
    # The names of members that the C forms of structs use themselves.
    RESERVED: ClassVar[frozenset[str]] = frozenset({"header", "next", "self", "error", "result"})
    CLIENT_LOCALS: ClassVar[frozenset[str]] = frozenset({"failure", "code"})
    # The names of the functions that every generated client and provider gives itself.
    OWN_FUNCTIONS: ClassVar[frozenset[str]] = frozenset({"getObject", "getClient", "isPresent", "getKnownChains", "getInner", "getInnerObject", "findMissing", "findMismatch"})
    CREATING: ClassVar[tuple[str, ...]] = ("create", "configure")
    # The keys whose text becomes a comment, a cell of the reference or a message, by what each one says.
    SENTENCES: ClassVar[dict[str, str]] = {"documentation": "documentation", "absent": "answer without a provider", "zero": "meaning of zero", "fails": "failure without the function"}
    # The kinds of numbers, by the Python types of a value of each.
    NUMBERS: ClassVar[dict[str, type]] = {**dict.fromkeys(("i32", "u32", "i64", "u64"), int), **dict.fromkeys(("f32", "f64"), (int, float))}
    # The kinds of the first parameter that names the object of a registration, a handle or the number of a node tree.
    OBJECTS: ClassVar[frozenset[str]] = frozenset({"handle", "u64"})
    # The kinds of the fields of an event, which the type registry holds as the values of its properties.
    EVENT_KINDS: ClassVar[frozenset[str]] = frozenset({"bool", "i32", "u32", "i64", "u64", "f32", "f64", "string", "vec2", "vec3", "vec4", "dvec3", "quat", "color"})

    def __init__(self, description: ContractDescription) -> None:
        self.description = description

    def problems(self) -> list[str]:
        found: list[str] = []
        found += self.unique_problems()
        found += self.zero_problems()
        found += self.cycle_problems()
        found += self.growth_problems()
        for file, document in self.description.contexts:
            found += self.type_problems(file, document)
            found += self.kernel_problems(file, document)
            found += ContractRules.optional_problems(file, document, document["context"])
            found += self.taken_problems(file, document)
            found += self.received_problems(file, document)
            found += self.enum_problems(file, document)
            found += self.member_problems(file, document)
            found += self.failure_problems(file, document)
            found += ContractRules.event_problems(file, document)
            found += ContractRules.stage_problems(file, document)
            found += ContractRules.documentation_problems(file, document, document["context"])
            found += ContractRules.absent_problems(file, document)
            found += self.left_out_problems(file, document)
            found += self.capability_problems(file, document)
            for _, holder in self.description.holders(document):
                for function in holder.get("functions", []):
                    found += ContractRules.function_problems(file, holder["name"], function)
                    found += self.result_problems(file, document["context"], holder["name"], function)
                    found += self.argument_problems(file, document["context"], holder["name"], function)
                    found += self.owner_problems(file, document["context"], holder["name"], function)
                    found += self.registration_problems(file, document["context"], holder["name"], function)
        return found

    def cycle_problems(self) -> list[str]:
        """The C header of a context includes the headers of the contexts whose entries it takes, so no two contexts take entries of each other."""
        taken = {document["context"]: self.description.referenced_contexts(document) for _, document in self.description.contexts}
        try:
            TopologicalSorter(taken).prepare()
        except CycleError as error:
            path = " needs ".join(f"`{context}.json`" for context in reversed(error.args[1]))
            return [f"The files of the description need each other, {path}, so their C headers would include each other. Describe what they share in the one that the others need already."]
        return []

    def type_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        found = []
        context = document["context"]
        for parsed, text, holder, place in self.description.types_of(document):
            if parsed is None:
                found.append(f'The file `{file}` gives {place} the type "{text}", which is no kind of the contract. Use one of the kinds that `docs/tools/contract.md` lists.')
                continue
            named = parsed.item if parsed.item is not None else parsed
            targets = ContractRules.TARGETS.get(named.kind)
            if targets is None or named.argument is None:
                continue
            entry = self.description.resolve(context, holder, named.argument)
            if entry is None or entry.category not in targets:
                wanted = " or ".join(targets)
                found.append(f'The file `{file}` gives {place} the type "{text}", but "{named.argument}" names no {wanted} of the description. Describe it, or name one that exists.')
        return found

    def kernel_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        """A kernel reaches every service of a scope, which no script holds, so it is only a parameter of a function of an entry that stays out of Lua."""
        found = []
        allowed = set()
        for _, holder in self.description.holders(document):
            if holder.get("lua", {}).get("reason") is None:
                continue
            for function in holder.get("functions", []):
                allowed.update(f'the parameter "{parameter["name"]}" of the function "{holder["name"]}.{function["name"]}"' for parameter in function["parameters"])
        for parsed, _, _, place in self.description.types_of(document):
            if parsed is not None and parsed.kind == "kernel" and place not in allowed:
                found.append(
                    f'The file `{file}` gives {place} the kind "kernel", which only a parameter of a function of an entry that stays out of Lua takes. Pass the kernel as such a parameter, and give the entry the reason it stays out of Lua.'
                )
        return found

    @staticmethod
    def optional_problems(file: str, node: Any, place: str) -> list[str]:
        """A value of every other kind has an empty value of its own, so only an object says that it may be missing."""
        found = []
        if isinstance(node, list):
            for item in node:
                found += ContractRules.optional_problems(file, item, place)
            return found
        if not isinstance(node, dict):
            return found
        named = f"{place}.{node['name']}" if isinstance(node.get("name"), str) else place
        parsed = ContractType.parse(node["type"]) if "optional" in node and "type" in node else None
        if parsed is not None and parsed.kind != "object":
            found.append(
                f'The file `{file}` marks "{named}" of the type "{node["type"]}" as "optional", which only an object is. Remove the mark, and say in the documentation which value stands for none.'
            )
        for value in node.values():
            found += ContractRules.optional_problems(file, value, named)
        return found

    def taken_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        """The receiver releases a taken object with the `release` of its interface, and only a call hands one over, itself or in a field of the struct that it takes, so a list, a callback, a sink and a result carry none."""
        found = []
        context = document["context"]
        values = [(None, f'the field "{field["name"]}" of "{struct["name"]}"', field) for struct in document.get("structs", []) for field in struct["fields"]]
        for _, holder in self.description.holders(document):
            name = holder["name"]
            for struct in holder.get("structs", []) + holder.get("events", []):
                values += [(name, f'the field "{field["name"]}" of "{name}.{struct["name"]}"', field) for field in struct["fields"]]
            for function in holder.get("functions", []):
                values += [(name, f'the parameter "{parameter["name"]}" of the function "{name}.{function["name"]}"', parameter) for parameter in function["parameters"]]
        for owner, place, value in values:
            parsed = ContractType.parse(value["type"])
            if "taken" in value and not self.is_released(context, owner, parsed):
                found.append(
                    f'The file `{file}` marks {place} of the type "{value["type"]}" as "taken", which only an object of an interface with the function "release" is. Remove the mark, or give the interface the function.'
                )
        for _, holder in self.description.holders(document):
            for function in holder.get("functions", []):
                returned = function.get("returns", {})
                if "borrowed" in returned and not self.is_released(context, holder["name"], ContractType.parse(returned["type"])):
                    found.append(
                        f'The file `{file}` marks the result of the function "{holder["name"]}.{function["name"]}" of the type "{returned["type"]}" as "borrowed", which only an object of an interface with the function "release" is. Remove the mark, since such a result stays with its provider anyway.'
                    )
        for parsed, text, owner, place in self.description.types_of(document):
            if parsed is None or (parsed.kind in ("object", "struct") and not place.startswith("the result")):
                continue
            carried = parsed.item if parsed.item is not None else parsed
            if self.hands_over(context, owner, carried.argument):
                found.append(
                    f'The file `{file}` gives {place} the type "{text}", whose struct has a field marked as "taken", while only the parameters of a call hand an object over. Remove the mark, or take the struct as a parameter.'
                )
        return found

    def is_released(self, context: str, owner: str | None, parsed: ContractType | None) -> bool:
        """Whether a value is an object that its holder lets go of with `release`."""
        entry = self.description.resolve(context, owner, parsed.argument or "") if parsed is not None and parsed.kind == "object" else None
        return entry is not None and any(function["name"] == "release" for function in entry.data["functions"])

    def hands_over(self, context: str, owner: str | None, struct: str | None) -> bool:
        """Whether a struct has a field marked as taken, itself or in the structs of its fields."""
        entry = self.description.resolve(context, owner, struct) if struct is not None else None
        if entry is None or entry.category != "struct":
            return False
        for field in entry.data["fields"]:
            parsed = ContractType.parse(field["type"])
            if "taken" in field or (parsed is not None and parsed.kind == "struct" and self.hands_over(entry.context, entry.owner, parsed.argument)):
                return True
        return False

    def received_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        """A script releases an object that a function answers it, or that a table of the script receives in a call, through the client of its interface, which an interface that stays out of Lua lacks."""
        found = []
        for _, holder in self.description.holders(document):
            reach = holder.get("lua", {})
            if "reason" in reach:
                continue
            functions = holder.get("functions", [])
            implemented = "called" not in reach and all(function.get("thread") == "frame" for function in functions)
            for function in functions:
                received = [function["returns"]] if "returns" in function and function.get("thread") in ("frame", "any") else []
                received += function["parameters"] if implemented else []
                for value in received:
                    for entry in self.objects_of(document["context"], holder["name"], ContractType.parse(value["type"])):
                        if "reason" in entry.data.get("lua", {}) and any(function["name"] == "release" for function in entry.data["functions"]):
                            found.append(
                                f'The file `{file}` hands scripts an object of "{entry.qualified()}" in the function "{holder["name"]}.{function["name"]}", which they have to release, while the interface stays out of Lua. Give the interface the key "called" with the sentence that says why scripts implement none.'
                            )
        return found

    def objects_of(self, context: str, owner: str | None, parsed: ContractType | None) -> list[ContractEntry]:
        """The interfaces whose objects a value holds, itself or in the fields of its struct."""
        entry = self.description.resolve(context, owner, parsed.argument or "") if parsed is not None and parsed.kind in ("object", "struct") else None
        if entry is None:
            return []
        if entry.category == "interface":
            return [entry]
        return [found for field in entry.data["fields"] for found in self.objects_of(entry.context, entry.owner, ContractType.parse(field["type"]))]

    def enum_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        found = []
        enums = [(None, item) for item in document.get("enums", [])]
        for _, holder in self.description.holders(document):
            enums += [(holder["name"], item) for item in holder.get("enums", [])]
        for owner, enum in enums:
            local = f"{owner}.{enum['name']}" if owner else enum["name"]
            names = [value["name"] for value in enum.get("values", [])]
            if not names:
                found.append(f'The file `{file}` describes the enum "{local}" without the names of its values. Add "values" with the name and the documentation of each value.')
            elif len(set(names)) != len(names):
                found.append(f'The file `{file}` gives the enum "{local}" a value name twice. Give every value its own name.')
        return found

    def member_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        found = []
        structs = [(None, item) for item in document.get("structs", [])]
        for _, holder in self.description.holders(document):
            structs += [(holder["name"], item) for key in ("structs", "events") for item in holder.get(key, [])]
        for owner, struct in structs:
            local = f"{owner}.{struct['name']}" if owner else struct["name"]
            for field in struct["fields"]:
                if field["name"] in ContractRules.RESERVED:
                    found.append(f'The file `{file}` names a field of the struct "{local}" "{field["name"]}", which the C form of every struct keeps for itself. Give the field another name.')
        return found

    def failure_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        """A struct says in the key `failure` how it answers a call that failed, by the names of its fields, so the generated providers of Lua turn a promise that rejects into that answer: a code and a message that are texts, the state with the states of a failure, which are values of its enum, and the field that takes the data of the failure, or the field of the answer that it wraps."""
        found = []
        context = document["context"]
        structs = [(None, item) for item in document.get("structs", [])]
        for _, holder in self.description.holders(document):
            structs += [(holder["name"], item) for item in holder.get("structs", [])]
        for owner, struct in structs:
            failure = struct.get("failure")
            if failure is None:
                continue
            place = f'the key "failure" of the struct "{owner + "." if owner else ""}{struct["name"]}"'
            kinds = {field["name"]: ContractType.parse(field["type"]) for field in struct["fields"]}
            for key in ("answer", "state", "code", "message", "data"):
                if key in failure and failure[key] not in kinds:
                    found.append(f'The file `{file}` names the field "{failure[key]}" in {place}, which the struct does not have. Name one of its fields.')
            if ("answer" in failure) == ("message" in failure):
                found.append(f'The file `{file}` gives {place} no field for the sentence of the failure, or two. Name the text in "message", or in "answer" the field of the answer that holds it.')
            for key in ("code", "message"):
                text = kinds.get(failure.get(key, ""))
                if text is not None and text.kind != "string":
                    found.append(f'The file `{file}` gives {place} the {key} "{failure[key]}", which is no text. Name a field of the type "string".')
            state = kinds.get(failure.get("state", ""))
            if state is not None:
                entry = self.description.resolve(context, owner, state.argument or "") if state.kind == "enum" else None
                names = [value["name"] for value in entry.data["values"]] if entry is not None else []
                states = failure.get("states", [])
                if not states:
                    found.append(
                        f'The file `{file}` gives {place} the state "{failure["state"]}" without the states of a failure. List them in "states", first the one of a failure without a code of its own.'
                    )
                for name in states:
                    if name not in names:
                        found.append(f'The file `{file}` gives {place} the state "{name}", which is no value of the field "{failure["state"]}". Name values of its enum.')
            answer = kinds.get(failure.get("answer", ""))
            if answer is not None:
                entry = self.description.resolve(context, owner, answer.argument or "") if answer.kind == "struct" else None
                if entry is None or "message" not in entry.data.get("failure", {}):
                    found.append(f'The file `{file}` gives {place} the answer "{failure["answer"]}", whose type does not say how it fails. Name a field of a struct with a key "failure" of its own.')
        return found

    @staticmethod
    def event_problems(file: str, document: dict[str, Any]) -> list[str]:
        """Every field of an event is a property of its type in the type registry, which the inspector, the bus and the scripts read, so it takes a kind that a property holds."""
        found = []
        for service in document.get("services", []):
            for event in service.get("events", []):
                for field in event["fields"]:
                    parsed = ContractType.parse(field["type"])
                    if parsed is not None and parsed.kind not in ContractRules.EVENT_KINDS:
                        kinds = ", ".join(f'"{kind}"' for kind in sorted(ContractRules.EVENT_KINDS))
                        found.append(
                            f'The file `{file}` gives the field "{field["name"]}" of the event "{service["name"]}.{event["name"]}" the type "{field["type"]}", which no property of the type registry holds. Use one of {kinds}.'
                        )
        return found

    def unique_problems(self) -> list[str]:
        """The type registry names an event by its name alone and a Lua module binds one context, so no two events share a name and no two contexts name one Lua module."""
        found = []
        events: dict[str, str] = {}
        for entry in self.description.events():
            local = f"{entry.owner}.{entry.name}"
            if entry.name in events:
                found.append(
                    f'The events "{events[entry.name]}" and "{local}" of the description share the name "{entry.name}", which names one type of the type registry. Give one of them another name.'
                )
            events.setdefault(entry.name, local)
        modules: dict[str, str] = {}
        for file, document in self.description.contexts:
            for module in document.get("luaModules", []):
                if module in modules:
                    found.append(f'The files `{modules[module]}` and `{file}` both name the Lua module "{module}". Name it in the description of the one context that it binds.')
                modules.setdefault(module, file)
        return found

    @staticmethod
    def absent_problems(file: str, document: dict[str, Any]) -> list[str]:
        """The client of a service that answers without a provider throws `unsupported` from every function that can fail, so each one declares it, while a function that cannot fail returns at once."""
        found = []
        for service in document.get("services", []):
            if "absent" not in service:
                continue
            for function in service["functions"]:
                if function.get("errors") and "unsupported" not in function["errors"]:
                    found.append(
                        f'The file `{file}` describes the function "{service["name"]}.{function["name"]}" of a service that answers without a provider, without the error "unsupported", which its client throws where no plugin provides the service. Add "unsupported" to its errors.'
                    )
        return found

    def left_out_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        """The description of a function that a provider may leave out gives what a call of it does then, and what an app sees when that is a value, and the lists `requiresOne` and `together` hold optional functions of the interface."""
        found = []
        for _, holder in self.description.holders(document):
            optional = {function["name"] for function in holder.get("functions", []) if "optional" in function}
            for function in holder.get("functions", []):
                if "optional" in function:
                    place = f'the function "{holder["name"]}.{function["name"]}"'
                    problem = self.left_out_problem(document["context"], holder["name"], function)
                    found += [f"The file `{file}` lets a provider leave out {place}, {problem}"] if problem is not None else []
            for key in ("requiresOne", "together"):
                for group in holder.get(key, []):
                    found += [
                        f'The file `{file}` names "{name}" in "{key}" of the interface "{holder["name"]}", which is no function that a provider may leave out. Name functions with the key "optional".'
                        for name in group
                        if name not in optional
                    ]
        return found

    def zero_problems(self) -> list[str]:
        """A plugin that does not know a field that joined a struct later leaves it at zero, so each such field says what its zero means, which is what the struct meant without the field."""
        return [
            f'The file `{entry.file}` adds the field "{field["name"]}" to {entry.described()}, which plugins that do not know the field leave at zero, without the key "zero". Give the zero the meaning that the struct has without the field, and say it in "zero" with a sentence, such as "With 0, the sound keeps its own pitch.".'
            for name, first in self.description.first_fields().items()
            for entry in [self.description.entries[name]]
            for field in entry.data["fields"][first:]
            if "zero" not in field
        ]

    def growth_problems(self) -> list[str]:
        """The source of a provider goes on as it is, so a function that joins a service or an interface later is one that providers may leave out, and a function that they give never leaves."""
        found = []
        for name, first in self.description.first_functions().items():
            entry = self.description.entries[name]
            functions = {function["name"]: function for function in entry.data.get("functions", [])}
            found += [
                f'The file `{entry.file}` adds the function "{joined}" to {entry.described()}, which the plugins that give {entry.described()} do not have, without the key "optional". Say in "optional" what a call does without the function.'
                for joined, function in functions.items()
                if joined not in first and "optional" not in function
            ]
            found += [
                f'The file `{entry.file}` takes the function "{left}" out of {entry.described()}, which plugins call and give. Keep the function, and give what replaces it a name of its own.'
                for left in first
                if left not in functions
            ]
        return found

    def capability_problems(self, file: str, document: dict[str, Any]) -> list[str]:
        """A capability is a boolean field of the struct that its interface names, with the words that say what a backend without it lacks."""
        found = []
        for _, holder in self.description.holders(document):
            capabilities = {field["name"]: field for field in self.description.capabilities_of(document["context"], holder)}
            found += [
                f'The file `{file}` describes the capability "{name}" of "{holder["name"]}" without the type "bool" or without the key "lacks". Give both, such as "simulates no joints".'
                for name, field in capabilities.items()
                if field["type"] != "bool" or "lacks" not in field
            ]
            for function in holder.get("functions", []):
                found += [
                    f'The file `{file}` gives the function "{holder["name"]}.{function["name"]}" the capability "{name}", which is no field of the struct that the key "capabilities" of its interface names. Name one of its fields.'
                    for name in ContractDescription.capabilities_named(function)
                    if name not in capabilities
                ]
        return found

    def left_out_problem(self, context: str, holder: str, function: dict[str, Any]) -> str | None:
        """What is wrong with the key `optional` of a function, or nothing."""
        optional = function["optional"]
        if function["name"] == "release":
            return 'which ends the object. Remove "optional", so every object lets go of what it holds.'
        if "fails" in optional:
            return None if "unsupported" in function.get("errors", []) else 'whose call then fails, without the error "unsupported". Add "unsupported" to its errors.'
        answer = optional["answers"]
        if "returns" not in function:
            return None if answer is None else f"and gives the answer {json.dumps(answer)}, while it returns nothing. Give the answer null."
        returned = ContractType.parse(function["returns"]["type"])
        if returned is None:
            return None
        if returned.kind in ContractType.VARIANTS:
            return 'which returns a variant that its provider keeps. Remove "optional", or give the sentence of the failure in "fails".'
        if self.description.required_objects(context, holder, function["returns"]):
            return 'and its answer then lacks an object that the description does not mark as one that may be missing. Mark the object as "optional", or give the sentence of the failure in "fails".'
        if "documentation" not in optional:
            return 'but does not say what an app sees then. Add "documentation" to "optional" with a sentence.'
        return self.answer_problem(context, holder, returned, answer)

    def answer_problem(self, context: str, holder: str, returned: ContractType, answer: Any) -> str | None:
        """Why a value is no answer of a type, or nothing for one that is. A boolean, a number and an enum write their value out, and every other kind answers its empty value."""
        named = f'and gives the answer {json.dumps(answer)}, which is no value of the type "{returned.text()}".'
        if returned.kind == "bool":
            return None if isinstance(answer, bool) else f"{named} Give true or false."
        if returned.kind in ContractRules.NUMBERS:
            return None if isinstance(answer, ContractRules.NUMBERS[returned.kind]) and not isinstance(answer, bool) else f"{named} Give a number."
        if returned.kind == "enum":
            entry = self.description.resolve(context, holder, returned.argument or "")
            names = [value["name"] for value in entry.data.get("values", [])] if entry is not None else []
            return None if answer in names else f"{named} Name one of its values."
        return None if answer is None else f"{named} Give null, the empty value of its kind."

    @staticmethod
    def stage_problems(file: str, document: dict[str, Any]) -> list[str]:
        names = [stage["name"] for stage in document.get("stages", [])]
        repeated = sorted({name for name in names if names.count(name) > 1})
        return [f'The file `{file}` describes the stage "{name}" twice. Give every stage its own name.' for name in repeated]

    @staticmethod
    def documentation_problems(file: str, node: Any, place: str) -> list[str]:
        """Every documentation of the description becomes a comment of the generated headers and a cell of the reference, so each one is a sentence that starts with a capital letter or a reserved expression and ends with a period."""
        found = []
        if isinstance(node, list):
            for item in node:
                found += ContractRules.documentation_problems(file, item, place)
            return found
        if not isinstance(node, dict):
            return found
        named = f"{place}.{node['name']}" if isinstance(node.get("name"), str) and node.get("name") != place else place
        for key in ContractRules.SENTENCES:
            text = node.get(key)
            sentence = isinstance(text, str) and (text[:1].isupper() or text.startswith("`")) and text.endswith(".")
            if isinstance(text, str) and not sentence:
                found.append(f'The file `{file}` gives "{named}" the {ContractRules.SENTENCES[key]} "{text}", which is no sentence. Start it with a capital letter and end it with a period.')
        for key, value in node.items():
            if key not in ContractRules.SENTENCES:
                found += ContractRules.documentation_problems(file, value, named)
        return found

    def result_problems(self, file: str, context: str, holder: str, function: dict[str, Any]) -> list[str]:
        found = []
        place = f'the function "{holder}.{function["name"]}"'
        returned = ContractType.parse(function["returns"]["type"]) if "returns" in function else None
        if returned is not None and returned.kind in ("list", "sink", "callback"):
            found.append(f'The file `{file}` makes {place} return "{returned.text()}". A function writes many items into a sink parameter and returns one value or one struct.')
        types = [ContractType.parse(parameter["type"]) for parameter in function["parameters"]] + [returned]
        if not function.get("errors") and "errors" in function and any(self.description.holds(context, holder, parsed, ContractType.VARIANTS) for parsed in types):
            found.append(
                f'The file `{file}` describes {place} without errors, but it carries a variant, whose conversion fails with "invalid" for a value that a language cannot hold. Add "invalid" to its errors.'
            )
        if function.get("errors") == [] and "returns" in function and self.description.required_objects(context, holder, function["returns"]):
            found.append(
                f'The file `{file}` describes {place} without errors, but it returns an object, and its client fails with "failed" for a call that succeeds without one. Add "failed" to its errors, or mark the object as "optional" when it may be missing.'
            )
        return found

    def argument_problems(self, file: str, context: str, holder: str, function: dict[str, Any]) -> list[str]:
        """A provider refuses a call without an object that the description does not mark as one that may be missing with "invalid", and one that keeps an object whose table lacks a function, unless the function cannot fail."""
        if not function.get("errors") or "invalid" in function["errors"]:
            return []
        required = any(self.description.required_objects(context, holder, parameter, lists=True) for parameter in function["parameters"])
        kept = any(parameter["type"].startswith("object<") and ("taken" in parameter or "registration" in function) for parameter in function["parameters"])
        if not required and not kept:
            return []
        return [
            f'The file `{file}` describes the function "{holder}.{function["name"]}", which takes an object, without the error "invalid". A call without the object fails with it, so add "invalid" to its errors, or mark the object as "optional" when it may be missing.'
        ]

    def owner_problems(self, file: str, context: str, holder: str, function: dict[str, Any]) -> list[str]:
        """A provider refuses a call whose owner has ended with "stale", in an argument or in a field of a struct, unless the function cannot fail."""
        if not function.get("errors") or "stale" in function["errors"]:
            return []
        if not any(self.description.holds(context, holder, ContractType.parse(parameter["type"]), frozenset({"owner"})) for parameter in function["parameters"]):
            return []
        return [
            f'The file `{file}` describes the function "{holder}.{function["name"]}", which takes an owner, without the error "stale". A call with an owner that has ended fails with it, so add "stale" to its errors.'
        ]

    def registration_problems(self, file: str, context: str, holder: str, function: dict[str, Any]) -> list[str]:
        """A registration in a service refuses the owner 0 with "invalid", since nothing else would end it, and one in an object that its first parameter names lasts for the life of the object without an owner. So every registration says which one it is, and lists what a call without an owner or with one that has ended fails with."""
        kind = function.get("registration")
        place = f'the function "{holder}.{function["name"]}"'
        if not self.description.registers(context, holder, function):
            if kind is None:
                return []
            return [
                f'The file `{file}` gives {place} the key "registration", but it takes no owner under the name of a registration. Remove the key, or name the function `add`, `listen` or `replace` and take the owner.'
            ]
        if kind is None:
            return [
                f'The file `{file}` describes {place}, which registers something under an owner, without the key "registration". Add it with "object" for something that belongs to the object that the first parameter names and ends with it, or with "service" for something that only its owner ends.'
            ]
        first = ContractType.parse(function["parameters"][0]["type"])
        named = first is not None and first.kind in ContractRules.OBJECTS
        if kind == "object" and not named:
            return [f'The file `{file}` gives {place} the registration "object", but its first parameter names no object. Take the handle of the object first, or give the registration "service".']
        if kind == "service" and first is not None and first.kind == "handle":
            return [
                f'The file `{file}` gives {place} the registration "service", but its first parameter "{function["parameters"][0]["name"]}" names the object that it belongs to. Give the registration "object".'
            ]
        if not {"invalid", "stale"} <= set(function.get("errors", [])):
            return [
                f'The file `{file}` describes {place}, which registers something under an owner, without the errors "invalid" and "stale". A call without an owner that it needs fails with the first and one with an owner that has ended with the second, so add both to its errors.'
            ]
        return []

    @staticmethod
    def function_problems(file: str, holder: str, function: dict[str, Any]) -> list[str]:
        found = []
        place = f'the function "{holder}.{function["name"]}"'
        if "thread" not in function:
            found.append(f'The file `{file}` describes {place} without its thread. Add "thread" with "frame", "any", "worker" or "realtime".')
        if "errors" not in function:
            found.append(f'The file `{file}` describes {place} without its errors. Add "errors" with the codes it fails with, or an empty list when it cannot fail.')
        if function["name"] in ContractRules.OWN_FUNCTIONS:
            found.append(f"The file `{file}` names {place}, which every generated client and provider keeps for itself. Give the function another name.")
        parameters = function["parameters"]
        kinds = [ContractType.parse(parameter["type"]) for parameter in parameters]
        if function["name"].startswith(ContractRules.CREATING):
            last = kinds[-1] if kinds else None
            if last is None or last.kind != "struct" or parameters[-1]["name"] != "options":
                found.append(
                    f'The file `{file}` describes {place}, which creates or configures something, without an options struct. Take its options in a last parameter "options" of a struct type, so options grow without a new function.'
                )
        if "errors" in function and "unsupported" not in function["errors"] and any(kind is not None and kind.kind == "struct" for kind in kinds):
            found.append(
                f'The file `{file}` describes {place}, which takes a struct, without the error "unsupported". A plugin may chain a struct that the provider does not know and mark it as required, which fails the call, so add "unsupported" to its errors.'
            )
        for parameter, kind in zip(parameters, kinds, strict=True):
            if kind is not None and kind.kind == "bool" and len(parameters) > 1:
                found.append(
                    f'The file `{file}` gives {place} the boolean parameter "{parameter["name"]}" next to other parameters. A boolean is only the one switch of a function, so move it into an options struct or make it an enum.'
                )
            if parameter["name"] in ContractRules.RESERVED:
                found.append(f'The file `{file}` names a parameter of {place} "{parameter["name"]}", which the C form of every function keeps for itself. Give the parameter another name.')
            if function.get("errors") and parameter["name"] in ContractRules.CLIENT_LOCALS:
                found.append(
                    f'The file `{file}` names a parameter of {place} "{parameter["name"]}", which the generated client of a function that fails keeps for its own values. Give the parameter another name.'
                )
        return found
