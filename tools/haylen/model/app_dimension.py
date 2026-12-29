from enum import StrEnum


class AppDimension(StrEnum):
    """What a new app draws in: 2D alone, whose `haylen.json` leaves the plugins of 3D out of the app, or 3D and 2D together."""

    TWO = "2d"
    THREE = "3d"
