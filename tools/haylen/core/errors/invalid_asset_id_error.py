from haylen.core.errors.haylen_error import HaylenError


class InvalidAssetIdError(HaylenError):
    """A file `<asset>.id` of an app or a plugin whose id breaks the rule of ids, whose asset does not exist or whose id another asset already has."""

    code = "invalidAssetId"
