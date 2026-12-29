from haylen.core.errors.haylen_error import HaylenError


class ChangedApiError(HaylenError):
    """A change of the public API that breaks the apps and plugins that use it, such as a name that went away or an argument that they have to give now."""

    code = "changedApi"
