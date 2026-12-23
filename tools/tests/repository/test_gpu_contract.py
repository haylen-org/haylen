import re

from tests.support.engine_sources import EngineSources


class GpuContractTest:
    """A GPU device reaches the platform only through the guard of the entries that code of another language calls, so a device of a port builds on the public parts of the engine alone."""

    GPU = re.compile(r"engine/(?:src|include/haylen)/gpu/")
    PLATFORM_INCLUDE = re.compile(r'#\s*(?:include|import)\s*"(?:haylen/)?(platform/[\w/]+\.hpp)"')

    def test_gpu_sources_include_no_platform_header_but_the_boundary_guard(self):
        including = []
        for name, text in EngineSources.read().items():
            if GpuContractTest.GPU.match(name):
                including += [f"{name}: {header}" for header in GpuContractTest.PLATFORM_INCLUDE.findall(text) if header != "platform/BoundaryGuard.hpp"]
        assert including == []
