from haylen.contract.contract_description import ContractDescription
from haylen.contract.contract_names import ContractNames


class ProcessServicesWriter:
    """Writes the class of the core that names the services whose `scope` is `process`, which the plugin set reads to refuse a plugin of an engine that provides or wraps one."""

    HEADER = "haylen/core/ProcessServices.hpp"

    def __init__(self, description: ContractDescription) -> None:
        self.description = description

    def names(self) -> list[str]:
        """The qualified names of the services in alphabetical order."""
        return sorted(
            ContractNames.qualified(document["context"], None, service["name"])
            for _, document in self.description.contexts
            for service in document.get("services", [])
            if service.get("scope") == "process"
        )

    def header(self) -> str:
        names = self.names()
        listed = ", ".join(f'"{name}"' for name in names)
        lines = [
            "#pragma once",
            "",
            "#include <algorithm>",
            "#include <array>",
            "#include <string_view>",
            "",
            "namespace haylen::core {",
            "",
            "// The services that the engine takes from the process before the plugins of an engine start, whose providers and wrappers are plugins of the process alone.",
            "class ProcessServices final {",
            "  public:",
            "    ProcessServices() = delete;",
            "",
            "    [[nodiscard]] static constexpr bool contains(std::string_view service) noexcept {",
            "        return std::ranges::find(kNames, service) != kNames.end();",
            "    }",
            "",
            "  private:",
            f"    static constexpr std::array<std::string_view, {len(names)}> kNames{{{listed}}};",
            "};",
            "",
            "} // namespace haylen::core",
        ]
        return "\n".join(lines) + "\n"
