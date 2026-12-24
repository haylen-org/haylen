from enum import StrEnum


class Operation(StrEnum):
    """An operation that a backend or an engine port declares. Every backend prepares, builds and verifies, and every engine port builds its SDK, while the other operations are optional, so a backend without a device launcher or signing still builds apps."""

    PREPARE = "prepare"
    BUILD = "build"
    VERIFY = "verify"
    RUN = "run"
    DEVICES = "devices"
    PACKAGE = "package"
    SIGN = "sign"
    TEST = "test"
    CHECK = "check"
    PREBUILD = "prebuild"
    JOIN = "join"
    SLICES_ONLY = "slicesOnly"
    DYNAMIC_RUNTIME = "dynamicRuntime"
