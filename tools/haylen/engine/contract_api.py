from collections.abc import Iterator
from typing import Any

from haylen.contract.contract_description import ContractDescription
from haylen.engine.api_fact import ApiFact


class ContractApi:
    """The facts of the plugin contract: its services, interfaces, functions with their parameters, results and errors, structs, enums, events and stages, by the names that plugins use."""

    @staticmethod
    def facts(description: ContractDescription, frozen: frozenset[str]) -> Iterator[ApiFact]:
        """The facts of the contexts whose names stand in `frozen`."""
        for _, document in description.contexts:
            if document["context"] in frozen:
                yield from ContractApi.context(document)

    @staticmethod
    def context(document: dict[str, Any]) -> Iterator[ApiFact]:
        name = f"haylen.{document['context']}"
        yield from ContractApi.types(name, None, document)
        for stage in document.get("stages", []):
            yield ApiFact(f"{name} stage {stage['name']}")
        for kind, key in (("service", "services"), ("interface", "interfaces")):
            for holder in document.get(key, []):
                yield from ContractApi.holder(f"{name}.{holder['name']}", kind, holder)

    @staticmethod
    def holder(name: str, kind: str, holder: dict[str, Any]) -> Iterator[ApiFact]:
        base = ApiFact(f"{name} {kind} {holder['kind']}" if "kind" in holder else f"{name} {kind}")
        yield base
        yield from ContractApi.types(name, base, holder)
        for function in holder.get("functions", []):
            yield from ContractApi.function(name, base, function)
        for event in holder.get("events", []):
            told = ApiFact(f"{name} event {event['name']}", base.text)
            yield told
            for field in event["fields"]:
                yield ApiFact(f"{told.text} field {field['name']} {field['type']}", told.text)

    @staticmethod
    def types(name: str, holder: ApiFact | None, source: dict[str, Any]) -> Iterator[ApiFact]:
        """The structs and enums of a context or of a service or interface."""
        parent = holder.text if holder is not None else None
        for struct in source.get("structs", []):
            base = ApiFact(f"{name} struct {struct['name']}", parent)
            yield base
            for field in struct["fields"]:
                yield ApiFact(f"{base.text} field {field['name']} {field['type']}{ContractApi.absence(field)}", base.text)
        for enum in source.get("enums", []):
            base = ApiFact(f"{name} enum {enum['name']}", parent)
            yield base
            for value in enum["values"]:
                yield ApiFact(f"{base.text} value {value['name']}", base.text)

    @staticmethod
    def function(name: str, holder: ApiFact, function: dict[str, Any]) -> Iterator[ApiFact]:
        """A plugin that provides the service or the interface has to give each function that is not optional, and a call passes every parameter and takes the result, so none of them comes to a function that existed."""
        base = ApiFact(f"{name} function {function['name']} on {function['thread']}", holder.text)
        yield base
        if "optional" not in function:
            yield base.needed()
        for place, parameter in enumerate(function["parameters"], start=1):
            given = ApiFact(f"{base.text} parameter {place} {parameter['name']} {parameter['type']}{ContractApi.absence(parameter)}", base.text)
            yield given
            yield given.needed()
        if "returns" in function:
            result = ApiFact(f"{base.text} returns {function['returns']['type']}{ContractApi.absence(function['returns'])}", base.text)
            yield result
            yield result.needed()
        for error in function["errors"]:
            yield ApiFact(f"{base.text} error {error}", base.text)

    @staticmethod
    def absence(value: dict[str, Any]) -> str:
        """The mark of a value that may be missing."""
        return " or none" if value.get("optional") else ""
