import json
from collections.abc import Iterator, Mapping
from typing import Any

from haylen.engine.api_fact import ApiFact


class SchemaApi:
    """The facts of a manifest, read from its JSON Schema: every key by its path, such as `window.position.x`, with each type and each value that it takes. A key of any name counts as `*`, and the items of a list as `[]`. The bounds of numbers and the patterns of texts are no facts, since a wider one breaks nobody and the tests of the manifest check them."""

    # The keywords whose schemas describe the same value as the schema that holds them.
    ALTERNATIVES = ("anyOf", "oneOf", "allOf")
    BRANCHES = ("then", "else")

    def __init__(self, file: str, schema: str, schemas: Mapping[str, dict[str, Any]], left_out: frozenset[str]) -> None:
        """The manifest `file`, which the schema of the name `schema` describes, where `schemas` holds every schema that it refers to by its file name and `left_out` names the keys at its top that stay out."""
        self.file = file
        self.schema = schema
        self.schemas = schemas
        self.left_out = left_out

    def facts(self) -> Iterator[ApiFact]:
        # Several alternatives of a value may hold the same key, whose facts count once.
        yield from dict.fromkeys(self.value(self.definition(f"{self.schema}#"), "", None, ()))

    def value(self, schema: dict[str, Any], path: str, parent: str | None, open_references: tuple[str, ...]) -> Iterator[ApiFact]:
        """The facts of the value at a path, where `open_references` holds the definitions that it lies in, so one that holds itself ends."""
        reference = schema.get("$ref")
        if reference is not None:
            if reference in open_references:
                yield ApiFact(f"{self.key(path)} holds {reference.rsplit('/', 1)[-1]}", parent)
                return
            yield from self.value(self.definition(reference), path, parent, (*open_references, reference))

        kinds = schema.get("type", [])
        for kind in [kinds] if isinstance(kinds, str) else kinds:
            yield ApiFact(f"{self.key(path)} type {kind}", parent)
        for allowed in [*schema.get("enum", []), *([schema["const"]] if "const" in schema else [])]:
            yield ApiFact(f"{self.key(path)} value {json.dumps(allowed)}", parent)

        for keyword in SchemaApi.ALTERNATIVES:
            for alternative in schema.get(keyword, []):
                yield from self.value(alternative, path, parent, open_references)
        for keyword in SchemaApi.BRANCHES:
            if keyword in schema:
                yield from self.value(schema[keyword], path, parent, open_references)

        required = schema.get("required", [])
        for name, inner in schema.get("properties", {}).items():
            if path or name not in self.left_out:
                yield from self.member(inner, f"{path}.{name}" if path else name, parent, open_references, required=name in required)
        for inner in [*schema.get("patternProperties", {}).values(), schema.get("additionalProperties")]:
            if isinstance(inner, dict):
                yield from self.member(inner, f"{path}.*" if path else "*", parent, open_references, required=False)
        if isinstance(schema.get("items"), dict):
            yield from self.member(schema["items"], f"{path}[]", parent, open_references, required=False)

    def member(self, schema: dict[str, Any], path: str, parent: str | None, open_references: tuple[str, ...], *, required: bool) -> Iterator[ApiFact]:
        base = ApiFact(self.key(path), parent)
        yield base
        if required:
            yield base.needed()
        yield from self.value(schema, path, base.text, open_references)

    def key(self, path: str) -> str:
        return f"{self.file} {path}" if path else self.file

    def definition(self, reference: str) -> dict[str, Any]:
        """The schema that a reference such as `haylen.schema.json#/$defs/color` names, whose own references name their file too."""
        file, _, place = reference.partition("#")
        found: Any = self.schemas[file]
        for name in place.strip("/").split("/") if place else ():
            found = found[name]
        return SchemaApi.with_files(found, file)

    @staticmethod
    def with_files(value: Any, file: str) -> Any:
        if isinstance(value, list):
            return [SchemaApi.with_files(item, file) for item in value]
        if not isinstance(value, dict):
            return value
        return {key: f"{file}{inner}" if key == "$ref" and isinstance(inner, str) and inner.startswith("#") else SchemaApi.with_files(inner, file) for key, inner in value.items()}
