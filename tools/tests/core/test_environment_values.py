import re
from typing import ClassVar

import pytest

from haylen.core.environment_values import EnvironmentValues
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.schema_validator import SchemaValidator


class EnvironmentValuesTest:
    ENVIRONMENT: ClassVar[dict[str, str]] = {"HOST": "api.example.com", "PORT": "8080", "RATE": "0.5", "FAST": "true", "EMPTY": "", "NESTED": "$ENV{HOST}"}

    def values(self) -> EnvironmentValues:
        return EnvironmentValues(self.ENVIRONMENT, "haylen.json")

    @pytest.mark.parametrize(
        ("text", "settled"),
        [
            ("https://$ENV{HOST}:$ENV{PORT}/v1", "https://api.example.com:8080/v1"),
            ("$$ENV{HOST} is $ENV{HOST}", "$ENV{HOST} is api.example.com"),
            ("$ENV{NESTED}", "$ENV{HOST}"),
            ("$5 and ${name}", "$5 and ${name}"),
        ],
    )
    def test_puts_the_values_into_a_text_once(self, text, settled):
        assert self.values().settle({"key": [text]}) == {"key": [settled]}

    def test_a_whole_value_takes_the_type_of_its_key_also_in_an_alternative(self):
        whole = {"type": "integer"}
        schema = {"type": "object", "properties": {"port": whole, "rate": {"type": "number"}, "fast": {"anyOf": [{"type": "boolean"}, {"type": "null"}]}, "host": {"type": "string"}, "other": whole}}
        settled = self.values().settle({"port": "$ENV{PORT}", "rate": "$ENV{RATE}", "fast": "$ENV{FAST}", "host": "$ENV{PORT}", "other": "$ENV{HOST}"})

        typed = EnvironmentValues.typed(settled, SchemaValidator(schema))

        assert typed == {"port": 8080, "rate": 0.5, "fast": True, "host": "8080", "other": "api.example.com"}
        assert SchemaValidator(schema).problems(typed) == ['The key "other" must be a whole number.']

    def test_a_missing_or_empty_variable_names_the_file_the_key_and_the_variable(self):
        values = self.values()
        settled = values.settle({"window": {"title": "$ENV{EMPTY}"}, "links": ["$ENV{ABSENT}"]})

        assert values.problems(settled) == [
            'The key "window.title" of `haylen.json` takes its value from the environment variable "EMPTY", which is not set. Set it before you run the command.',
            'Item 1 of "links" of `haylen.json` takes its value from the environment variable "ABSENT", which is not set. Set it before you run the command.',
        ]

    @pytest.mark.parametrize("text", ["$ENV{}", "$ENV{A-B}", "$ENV{HOST", "$ENV{A{B}}"])
    def test_a_form_without_a_name_is_refused(self, text):
        with pytest.raises(InvalidManifestError, match=re.escape('The key "name" opens "$ENV{" without the name of a variable.')):
            self.values().check({"name": text})

    def test_the_package_writes_the_literal_text_so_that_the_engine_reads_it_back(self):
        assert EnvironmentValues.escaped({"title": self.values().settle("$$ENV{HOST}")}) == {"title": "$$ENV{HOST}"}
