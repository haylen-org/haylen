from collections.abc import Mapping
from dataclasses import dataclass

from haylen.model.app_target import AppTarget
from haylen.model.contribution_type import ContributionType
from haylen.model.device_group import DeviceGroup
from haylen.model.operation import Operation
from haylen.model.override_section import OverrideSection


@dataclass(frozen=True, kw_only=True)
class PlatformDescription:
    """What a backend declares about itself before it does anything: its name, the version of the backend contract it implements, its own version, its targets, its operations, the host tools it needs, the contribution types of plugins, the native parts of plugins that it reads with the platforms of each, the sections of `haylen.json` it reads, the platforms whose Debug runs start the app with the variables of the `developmentEnvironment` contributions of plugins and the groups that `haylen devices` shows its devices in, in the order that developers look for them. The core picks a backend by the targets it declares and checks a request against the operations before it calls the backend."""

    name: str
    contract: int
    version: str
    targets: tuple[AppTarget, ...]
    operations: frozenset[Operation]
    tools: tuple[str, ...]
    contribution_types: Mapping[str, ContributionType]
    plugin_parts: Mapping[str, frozenset[str]]
    override_sections: Mapping[str, OverrideSection]
    development_environment: frozenset[str] = frozenset()
    device_groups: tuple[DeviceGroup, ...] = ()

    def target(self, name: str) -> AppTarget | None:
        return next((target for target in self.targets if target.name == name), None)
