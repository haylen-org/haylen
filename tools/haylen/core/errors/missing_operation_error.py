from haylen.core.errors.haylen_error import HaylenError


class MissingOperationError(HaylenError):
    """An operation, such as running or packaging, that the backend or the engine port of a target does not declare."""

    code = "missingOperation"
