from dataclasses import dataclass

from haylen.model.contribution_condition import ContributionCondition


@dataclass(frozen=True)
class EvaluatedCondition:
    """The condition `when` of a contribution of a plugin with its result for one target, which `project inspect` shows, so a developer sees why a contribution of a plugin reached the project or stayed out of it."""

    type: str
    owner: str
    origin: str
    condition: ContributionCondition
    holds: bool

    def describe(self) -> dict[str, object]:
        return {"type": self.type, "owner": self.owner, "origin": self.origin, "when": self.condition.describe(), "holds": self.holds}
