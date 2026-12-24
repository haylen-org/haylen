from dataclasses import dataclass
from typing import Any

from haylen.contract.contract_entry import ContractEntry
from haylen.contract.contract_type import ContractType


@dataclass(frozen=True)
class ContractArgument:
    """An object, a callback or an owner that a call of the contract hands over in its C form: the value that describes it, its type, the expression that reads it, its path as a sentence names it, the loops over the lists that hold it, and the interface of an object."""

    value: dict[str, Any]
    parsed: ContractType
    expression: str
    path: str
    loops: tuple[str, ...] = ()
    interface: ContractEntry | None = None

    def looped(self, *statements: str) -> list[str]:
        """The statements inside the loops over the lists that hold the argument."""
        lines = [f"{'    ' * depth}{loop}" for depth, loop in enumerate(self.loops)]
        lines += [f"{'    ' * len(self.loops)}{statement}" for statement in statements]
        return lines + [f"{'    ' * depth}}}" for depth in reversed(range(len(self.loops)))]
