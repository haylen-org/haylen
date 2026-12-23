import re
from pathlib import Path


class ContractBoundary:
    """The hand-written headers that every engine part of a plugin compiles in: the boundary header of the contract, the headers of the C++ layer that the generated clients and providers build on, and every hand-written header that these include. A prebuilt part carries their inline code and their layouts, so a change of one of them grows the version of the contract."""

    HEADER = "haylen/contract/HaylenContract.h"
    LAYER = "haylen/core/Contract*.hpp"
    INCLUDE = re.compile(r'^#include "(haylen/[^"]+)"', re.MULTILINE)
    GENERATED = '// The command "haylen engine contract" generates this file from '

    @staticmethod
    def headers(include: Path) -> list[Path]:
        """The headers under the folder of the public headers of the core, in the order of their paths, without the generated ones, which follow the description."""
        pending = [include / ContractBoundary.HEADER, *include.glob(ContractBoundary.LAYER)]
        found: set[Path] = set()
        while pending:
            header = pending.pop()
            if header in found:
                continue
            text = header.read_text(encoding="utf-8")
            if text.startswith(ContractBoundary.GENERATED):
                continue
            found.add(header)
            pending += [include / name for name in ContractBoundary.INCLUDE.findall(text)]
        return sorted(found)
