import re
from pathlib import PurePosixPath

from tests.support.engine_sources import EngineSources


class GpuContractTest:
    """Every GPU device keeps one contract: the rule classes of `engine/src/gpu` alone refuse a call that breaks it, the table of `gpu::Api`, which the contract generates from `engine/contract/gpu.json`, alone names the graphics APIs, and a device reaches the platform only through the guard of the entries that code of another language calls."""

    GPU = re.compile(r"engine/(?:src|include/haylen)/gpu/")
    PLATFORM_INCLUDE = re.compile(r'#\s*(?:include|import)\s*"(?:haylen/)?(platform/[\w/]+\.hpp)"')
    CONTRACT_THROW = re.compile(r"\bthrow\s+(?:gpu::)?ContractError\s*\(")
    TABLE = "engine/include/haylen/gpu/Api.hpp"
    # The rows of the table of the names of the graphics APIs, whose names that are common words, "none" and "port", other tables use too.
    ROW = re.compile(r'\{"(\w+)", Value::\w+\}')
    COMMON_WORDS = frozenset({"none", "port"})
    # The headers that the command "haylen engine contract" generates from the description of the contract, which repeat its enums.
    GENERATED = '// The command "haylen engine contract" generates this file'

    @staticmethod
    def is_rule_class(name: str) -> bool:
        """Whether a source of the GPU layer holds a rule class of the contract."""
        stem = PurePosixPath(name).stem
        return stem.endswith("Rules") or stem == "ProgramSlots"

    @staticmethod
    def api_names() -> list[str]:
        source = EngineSources.read()[GpuContractTest.TABLE]
        table = source[source.index("EnumNames<haylen::gpu::Api>") :]
        return [name for name in GpuContractTest.ROW.findall(table[: table.index("}};")]) if name not in GpuContractTest.COMMON_WORDS]

    def test_gpu_sources_include_no_platform_header_but_the_boundary_guard(self):
        including = []
        for name, text in EngineSources.read().items():
            if GpuContractTest.GPU.match(name):
                including += [f"{name}: {header}" for header in GpuContractTest.PLATFORM_INCLUDE.findall(text) if header != "platform/BoundaryGuard.hpp"]
        assert including == []

    def test_only_the_table_of_the_device_names_a_graphics_api(self):
        literal = re.compile(r'"(?:' + "|".join(GpuContractTest.api_names()) + r')"')
        naming = []
        for name, text in EngineSources.read().items():
            if name == GpuContractTest.TABLE or not name.startswith(("engine/src/", "engine/include/", "engine/lua/src/", "engine/lua/include/")) or text.startswith(GpuContractTest.GENERATED):
                continue
            naming += [f"{name}: {found}" for found in literal.findall(text)]
        assert naming == []

    def test_only_the_rule_classes_throw_contract_errors(self):
        throwing = [name for name, text in EngineSources.read().items() if GpuContractTest.GPU.match(name) and not GpuContractTest.is_rule_class(name) and GpuContractTest.CONTRACT_THROW.search(text)]
        assert throwing == []
