import shutil
import subprocess
from pathlib import Path

import pytest

from haylen.core.repository import Repository


@pytest.mark.skipif(shutil.which("cmake") is None, reason="The function runs through CMake.")
class PortOptionsTest:
    """The CMake function `haylen_port`, which describes a port of the engine to a platform."""

    MODULE = Repository.ENGINE / "cmake" / "haylen-port.cmake"

    def test_a_port_names_only_what_the_function_needs(self, tmp_path: Path):
        (tmp_path / "port.cmake").write_text(
            "haylen_port(CONTRACT ${HAYLEN_PORT_CONTRACT_VERSION} PLATFORM console SYSTEM_API posix RUNTIME_SOURCES Runtime.cpp GRAPHICS_APIS vulkan)\n", encoding="utf-8"
        )
        answer = subprocess.run(["cmake", f"-DHAYLEN_PORT_DIR={tmp_path}", "-P", PortOptionsTest.MODULE], check=False, capture_output=True, text=True)
        assert answer.returncode == 0, answer.stderr
