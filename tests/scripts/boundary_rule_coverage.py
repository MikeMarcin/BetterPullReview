"""Rules no contract case fires, each with its reason (RFC-BPR-0135, AC03).

A boundary contract's full run ends by listing every registered rule that
no case fired. Each must be fired by a case or named here with a nonempty
reason; a rule added without either, or an exemption
naming a rule that does not exist, fails the contract.
"""

EXEMPTIONS: dict[str, dict[str, str]] = {
    "architecture": {
        "effect.commoncrypto-sha2.owner-target": (
            "RFC-BPR-0080 r6 left only the two designated live identity sources, "
            "whose target the designated live supervisor rules check, so this rule always passes them"
        ),
    },
    "core": {},
}
