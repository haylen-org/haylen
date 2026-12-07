from haylen.core.errors.haylen_error import HaylenError


class OutdatedContractError(HaylenError):
    """A description of the plugin contract that changed without a new version, or a generated layer of the contract that differs from what its description generates."""

    code = "outdatedContract"
