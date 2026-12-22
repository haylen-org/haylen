import json
from collections.abc import Mapping
from dataclasses import dataclass
from enum import StrEnum

from haylen.core.frozen import Frozen
from haylen.core.schema_validator import SchemaValidator
from haylen.model.plugin_parameter import PluginParameter


@dataclass(frozen=True)
class ContributionCondition:
    """The condition `when` of a contribution of a plugin on its parameters: one test of a parameter, or the tests of `all`, which all hold, or of `any`, of which one holds. A test holds when the parameter has a value, when its value equals one value or when its value is one of a list. The resolution takes the contribution only where the condition holds with the values of the app, the defaults included."""

    class Join(StrEnum):
        ALL = "all"
        ANY = "any"

    @dataclass(frozen=True)
    class Test:
        """The test of one parameter: it has a value, or its value is one of `choices`."""

        parameter: str
        choices: tuple[object, ...] | None

        @staticmethod
        def parse(entry: Mapping[str, object]) -> ContributionCondition.Test:
            if "equals" in entry:
                return ContributionCondition.Test(str(entry["parameter"]), (Frozen.freeze(entry["equals"]),))
            if "in" in entry:
                return ContributionCondition.Test(str(entry["parameter"]), tuple(Frozen.freeze(entry["in"])))
            return ContributionCondition.Test(str(entry["parameter"]), None)

        def holds(self, values: Mapping[str, object]) -> bool:
            if self.parameter not in values:
                return False
            if self.choices is None:
                return True
            value = ContributionCondition.canonical(values[self.parameter])
            return any(ContributionCondition.canonical(choice) == value for choice in self.choices)

        def problems(self, subject: str, parameters: Mapping[str, PluginParameter], platforms: tuple[str, ...]) -> list[str]:
            """Checks that the test names a parameter that "parameters" declares, whose value the tooling knows on every platform of the contribution, and that every value it compares with is of the type of the parameter."""
            parameter = parameters.get(self.parameter)
            if parameter is None:
                return [f'{subject} names the parameter "{self.parameter}" in "when", which "parameters" does not declare.']
            if parameter.secret:
                return [f'{subject} names the secret parameter "{self.parameter}" in "when", whose value reaches only the tool extensions of the plugin. Name another parameter.']
            problems = []
            missing = sorted(platform for platform in platforms if not parameter.applies_to(platform))
            if missing:
                problems.append(f'{subject} names the parameter "{self.parameter}" in "when", which does not apply to {SchemaValidator.choices(missing, "and")}. Name the same platforms in both.')
            if self.choices is not None and not all(parameter.accepts(choice) for choice in self.choices):
                problems.append(f'{subject} compares the parameter "{self.parameter}" in "when" with a value that is not {parameter.type_words}.')
            return problems

        def clause(self) -> str:
            """The test in words, without a capital or a period, so the clauses of a join read as one sentence."""
            if self.choices is None:
                return f'the parameter "{self.parameter}" has a value'
            choices = SchemaValidator.choices(Frozen.thaw(self.choices))
            if len(self.choices) == 1:
                return f'the parameter "{self.parameter}" is {choices}'
            return f'the parameter "{self.parameter}" is one of {choices}'

    join: Join
    tests: tuple[Test, ...]

    @staticmethod
    def parse(entry: Mapping[str, object]) -> ContributionCondition:
        for join in ContributionCondition.Join:
            if join.value in entry:
                return ContributionCondition(join, tuple(ContributionCondition.Test.parse(test) for test in entry[join.value]))
        return ContributionCondition(ContributionCondition.Join.ALL, (ContributionCondition.Test.parse(entry),))

    @staticmethod
    def canonical(value: object) -> str:
        """The JSON text of a value with sorted keys, so `true` never equals `1` and two objects equal each other whatever the order of their keys."""
        return json.dumps(Frozen.thaw(value), sort_keys=True)

    def holds(self, values: Mapping[str, object]) -> bool:
        results = (test.holds(values) for test in self.tests)
        return all(results) if self.join is ContributionCondition.Join.ALL else any(results)

    def problems(self, subject: str, parameters: Mapping[str, PluginParameter], platforms: tuple[str, ...]) -> list[str]:
        """Checks every test of the condition, as `Test.problems` describes."""
        return [problem for test in self.tests for problem in test.problems(subject, parameters, platforms)]

    def describe(self) -> str:
        """The condition in words, which `project inspect` shows."""
        word = " and " if self.join is ContributionCondition.Join.ALL else " or "
        text = word.join(test.clause() for test in self.tests)
        return f"{text[0].upper()}{text[1:]}."
