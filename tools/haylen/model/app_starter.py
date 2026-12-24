from enum import StrEnum


class AppStarter(StrEnum):
    """What a new app starts as: an app with a first screen and the native code of its local plugin, or the server where the players of a game meet, whose folder of `templates` has the name of the starter."""

    APP = "app"
    LOBBY_SERVER = "lobby-server"
