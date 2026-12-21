from dataclasses import dataclass
from typing import Any

from haylen.contract.contract_names import ContractNames


@dataclass(frozen=True)
class ContractEntry:
    """An enum, struct, event, interface or service of the description, with the context and the service or interface that holds it, and the file that describes it."""

    category: str
    context: str
    owner: str | None
    name: str
    data: Any
    file: str

    def qualified(self) -> str:
        return ContractNames.qualified(self.context, self.owner, self.name)

    def described(self) -> str:
        """The entry as a message names it, such as `the struct "Log.Record"`."""
        local = f"{self.owner}.{self.name}" if self.owner else self.name
        return f'the {self.category} "{local}"'

    def c_type(self) -> str:
        return ContractNames.c_type(self.context, self.owner, self.name)

    def c_constant(self) -> str:
        return ContractNames.c_constant(self.context, self.owner, self.name)

    def cpp_type(self, namespace: str) -> str:
        """The C++ type of the entry seen from code in the namespace `haylen::<namespace>`."""
        if self.category in ("service", "interface"):
            local = ContractNames.client(self.name)
        elif self.owner:
            local = f"{ContractNames.client(self.owner)}::{self.name}"
        else:
            local = self.name
        return local if namespace == self.context else ContractNames.scope(namespace, self.context) + local

    def cpp_header(self) -> str:
        """The header of the C++ layer that declares the entry, relative to `engine/include`."""
        holder = ContractNames.client(self.owner or self.name) if self.owner or self.category in ("service", "interface") else self.name
        return f"haylen/{ContractNames.folder(self.context)}/{holder}.hpp"
