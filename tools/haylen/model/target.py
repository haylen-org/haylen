from collections.abc import Mapping
from dataclasses import dataclass, replace
from types import MappingProxyType

from haylen.core.schema_validator import SchemaValidator
from haylen.model.target_environment import TargetEnvironment


@dataclass(frozen=True, kw_only=True)
class Target:
    """A target of builds: the name that commands take, such as `ios-simulator`, its operating system, where it runs, its architectures with the binary interface of each, the toolchain that compiles it and the oldest version of its system that it runs on. Backends and engine ports declare their targets with it, and the target of a resolved project holds the one architecture it builds with the oldest system version that the resolution settled. A target of a backend and a target of an engine port serve each other when their system, environment, toolchain and binary interfaces match, whatever their names."""

    name: str
    system: str
    environment: TargetEnvironment
    architectures: Mapping[str, str]
    toolchain: str
    minimum_system_version: str

    def __hash__(self) -> int:
        return hash((self.name, self.system, self.environment, frozenset(self.architectures.items()), self.toolchain, self.minimum_system_version))

    @property
    def architecture(self) -> str:
        """The architecture of a target that builds one, such as the target of a resolved project."""
        (architecture,) = self.architectures
        return architecture

    @property
    def abi(self) -> str:
        """The binary interface of a target that builds one architecture."""
        return self.architectures[self.architecture]

    @property
    def text(self) -> str:
        """The target in one word, such as `ios-arm64-simulator`, which logs and checks name it by."""
        return f"{self.system}-{'-'.join(self.architectures)}-{self.environment.value}"

    def of_architecture(self, architecture: str, minimum_system_version: str | None = None) -> Target:
        """The target of one of its architectures, with the oldest system version of a resolution when it names one."""
        architectures = MappingProxyType({architecture: self.architectures[architecture]})
        return replace(self, architectures=architectures, minimum_system_version=minimum_system_version or self.minimum_system_version)

    def mismatch(self, other: Target) -> str | None:
        """Returns why another target, such as one that an engine port builds the engine for, does not serve this one, or nothing when it does."""
        if (self.system, self.environment, self.toolchain) != (other.system, other.environment, other.toolchain):
            return f'It builds for "{other.system}" on "{other.environment.value}" with "{other.toolchain}".'
        differing = [architecture for architecture, abi in self.architectures.items() if other.architectures.get(architecture) != abi]
        if differing:
            return f"It does not build the architectures {SchemaValidator.choices(differing, 'and')} with the binary interfaces of the backend."
        return None

    def describe(self) -> dict[str, object]:
        return {
            "name": self.name,
            "system": self.system,
            "environment": self.environment.value,
            "architectures": dict(self.architectures),
            "toolchain": self.toolchain,
            "minimumSystemVersion": self.minimum_system_version,
        }

    @staticmethod
    def parse(entry: Mapping[str, object]) -> Target:
        return Target(
            name=str(entry["name"]),
            system=str(entry["system"]),
            environment=TargetEnvironment(entry["environment"]),
            architectures=MappingProxyType({str(architecture): str(abi) for architecture, abi in dict(entry["architectures"]).items()}),
            toolchain=str(entry["toolchain"]),
            minimum_system_version=str(entry["minimumSystemVersion"]),
        )
