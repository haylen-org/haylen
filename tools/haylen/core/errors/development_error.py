from haylen.core.errors.haylen_error import HaylenError


class DevelopmentError(HaylenError):
    """A server of the development tools that cannot start, such as on a port that something else uses or on a machine without a network, a folder or an app that it cannot serve, a running app that it cannot reach, or a message of an editor that the protocol of the debugger cannot read."""

    code = "developmentFailed"
