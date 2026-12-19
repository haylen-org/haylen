import re

from haylen.core.repository import Repository
from haylen.model.capability import Capability


class PortContractTest:
    """The engine, its CMake and its tooling name the capabilities of a platform with the one table of the `EnumNames` of `port::Contract::Capability`, which `haylen_port` reads too, so the capabilities that the engine ports of the tooling declare and that the backends need are exactly the names that the engine knows."""

    CONTRACT = Repository.ENGINE / "include" / "haylen" / "port" / "Contract.hpp"

    @staticmethod
    def capability_names() -> frozenset[str]:
        text = PortContractTest.CONTRACT.read_text(encoding="utf-8")
        table = re.search(r"kNames\{\{(.*)\}\};", text)
        return frozenset(re.findall(r'"([A-Za-z]+)"', table.group(1)))

    def test_the_tooling_names_the_capabilities_of_the_contract(self):
        assert sorted(capability.value for capability in Capability) == sorted(PortContractTest.capability_names())
