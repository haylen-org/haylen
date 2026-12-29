import argparse
from collections.abc import Callable, Mapping
from functools import cached_property

from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.extensions.backend_registry import BackendRegistry
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.sdk.sdk_catalog import SdkCatalog


class CommandSession:
    """What a running command shares with the operations it calls: the context of the tooling, whether the result prints as JSON, the registry of backends and engine ports, which it discovers once, when a command first needs it, and the parsers of every command by its words, which the check of the public API reads."""

    def __init__(self, context: ToolingContext, structured: bool, parsers: Callable[[], Mapping[tuple[str, ...], argparse.ArgumentParser]] = dict) -> None:
        self.context = context
        self.structured = structured
        self.parsers = parsers

    @property
    def terminal(self) -> Terminal:
        return self.context.terminal

    @cached_property
    def registry(self) -> BackendRegistry:
        return BackendRegistry.discover(self.context)

    @cached_property
    def pipeline(self) -> AppPipeline:
        return AppPipeline(self.context, self.registry)

    @cached_property
    def sdks(self) -> SdkCatalog:
        return SdkCatalog(self.context.environment)
