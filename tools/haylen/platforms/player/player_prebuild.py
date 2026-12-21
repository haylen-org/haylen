from haylen.core.tooling_context import ToolingContext
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.native.shared_engine_part import SharedEnginePart


class PlayerPrebuild:
    """Builds the engine part of a plugin as the shared library of this machine that the desktop player and `haylen-headless` load from the list that `--plugins` names, as they load the engine part that the player builds from source."""

    def __init__(self, context: ToolingContext) -> None:
        self.shared = SharedEnginePart(context)

    def build(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
        return tuple(self.shared.build(request, target, sdk) for target, sdk in request.architectures)
