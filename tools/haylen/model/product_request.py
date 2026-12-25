from dataclasses import dataclass
from pathlib import Path

from haylen.model.configuration import Configuration


@dataclass(frozen=True)
class ProductRequest:
    """What a command asks to build: the app folder, the target by name, the configuration of the app and of the engine SDK, the architectures, or the default ones of the target when it names none, the protected release that a Release build follows, such as the release that shipped last, which continuous integration keeps, or none to follow the last release of the build folder, the build profile of `haylen.json`, or none for the plugins of the app, whether the product goes into its spare folder, which `app run` builds in while the app of the other folder runs, and whether a site takes the runtime of the web player of its SDK instead of linking one of its own, which the checks of the web ask for."""

    app_folder: Path
    target: str
    configuration: Configuration
    engine_configuration: Configuration
    architectures: tuple[str, ...] | None
    previous_release: Path | None = None
    profile: str | None = None
    spare: bool = False
    player_runtime: bool = False
