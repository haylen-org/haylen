from dataclasses import dataclass


@dataclass(frozen=True, kw_only=True)
class DeviceGroup:
    """A group of the listing of `haylen devices`, which a backend that lists devices declares: its title and the systems of the devices it holds, such as "iOS and iPadOS" with "iOS" and "iPadOS"."""

    title: str
    systems: tuple[str, ...]
