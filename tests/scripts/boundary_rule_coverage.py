"""Rules no contract case fires, each with its reason (RFC-BPR-0135, AC03).

When the Python checker runs a boundary contract (``BPR_BOUNDARY_CHECKER``
``python`` or ``compare``), the contract's full run ends by listing every
registered rule that no case fired. Each must be fired by a case or named
here with a nonempty reason; a rule added without either, or an exemption
naming a rule that does not exist, fails the contract.
"""

EXEMPTIONS: dict[str, dict[str, str]] = {
    "architecture": {},
    "core": {},
}
