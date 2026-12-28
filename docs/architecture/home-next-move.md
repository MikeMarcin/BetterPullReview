# Home after a change request — Returned or Waiting?

Core's `next_move_for` decides whose turn it is. Qt displays the result.
The change request alone cannot tell the two cases apart.

In [test_waiting_after_response](../../tests/core/home_next_move_tests.cpp),
the author asks both reviewers again after their change requests. With
current facts, complete conversations and no reply owed, Home shows Waiting.
Change only the conversation list to partial and Home shows Returned.
Check [waiting_after_response](../../src/core/src/address_feedback.cpp)
before changing when [Address feedback](product-contract.md#address-feedback)
appears.
