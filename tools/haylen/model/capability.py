from enum import StrEnum


class Capability(StrEnum):
    """A capability of a system that the engine uses where the system allows it, which the contract of ports names: loading native libraries, mapping executable memory and starting processes. An engine port declares the capabilities of each of its targets, and a backend target names the ones it needs."""

    DYNAMIC_LIBRARIES = "dynamicLibraries"
    EXECUTABLE_MEMORY = "executableMemory"
    PROCESSES = "processes"
