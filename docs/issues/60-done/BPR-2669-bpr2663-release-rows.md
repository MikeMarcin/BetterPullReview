---
schema: "implement-rfc.card.v1"
id: "BPR-2669"
title: "0.6.0 build 180 macOS: the Changes session chat's Copy and expand keys trip the thread-words and shortcut-catalogue courses"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["macos", "windows", "linux"]
metadata: {"kind":"defect","found_by":"0.6.0 release build 180 (4b44f6ba1), macOS Release qualification","related_cards":["BPR-2663","BPR-2664","BPR-1355","BPR-1567"],"related_rfcs":["RFC-BPR-0130"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this branch","evidence":{"kind":"command","command":"ctest --preset dev -R '^application_thread_words_public_path$'","detail":"Passes: the Changes session chat's Copy conversation keeps the agent-chat word every other chat's Copy has, and the course's exemption is checked both ways (accepted on changeSessionChatCopy, rejected elsewhere and with extra thread wording)."}},{"criterion":"AC2","outcome":"pass","revision":"this branch","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_keyboard_shortcuts_scale_(100|125|200)$|^qt_chat_expansion_scale_'","detail":"Passes at 100, 125 and 200 percent: the catalogue's expand-chat and restore-chat rows name changeSessionChatExpandKey and changeSessionChatExpandEscape; the chat-expansion course finds both bound in their chat, never window-wide."}},{"criterion":"AC3","outcome":"pass","revision":"this branch","evidence":{"kind":"command","command":"cmake --build --preset dev --target coding-format-check; ctest --preset dev -R 'composition_contract|^test_waits_contract$|^core_change_session_chat$|^core_feedback_fix_product$|^qt_drawer_surfaces_fit_scale_|^application_feedback_fix_desktop_public_path$'; python3 scripts/verify_documentation.py --root .","detail":"Format check passes with clang-format 22; the composition contracts, the waits contract and the BPR-2663/2664 courses pass; no src/app source changed, so the app digest is unchanged."}}]
---

# BPR-2669: The Changes session chat's words and keys on the release rows

## Finding

0.6.0 build 180 (`4b44f6ba1`) failed four macOS Release rows, all on the
Changes session chat [[BPR-2663]] added beside Feedback's report:

- `application_thread_words_public_path`: `overview: QToolButton
  changeSessionChatCopy` says "Copy conversation" and "Copy this
  conversation as text", and the course found no review thread called a
  conversation allowed for it.
- `qt_keyboard_shortcuts_scale_100`, `_125`, `_200`: the window binds
  `changeSessionChatExpandKey` (Ctrl+Shift+M) and
  `changeSessionChatExpandEscape` (Esc), and the catalogue named neither.

## Cause

The session wears the shared chat header (`chat_header_view`, RFC-BPR-0130).
The header names its Copy tool and its two expansion shortcuts from the
chat's object names, so a new chat gets new names. The earlier chats (the
Agent tab, the tour and item side chats) are listed by name in both the
thread-words course's agent-chat exemption and the catalogue's expand-chat
and restore-chat rows; the new chat was added to neither.

## Decision

The wording stays. [[BPR-1355]]'s rule is that a *review thread* is never
called a conversation; agent chats keep the word ("AI conversations",
"Agent conversations"). The Changes session is an agent chat, one
conversation with no History, and its Copy is the same tool with the same
words as every other chat header's Copy. Renaming only this one would make
the chats disagree. So the course's agent-chat Copy exemption now includes
`QToolButton changeSessionChatCopy`, with a positive check and two
negative checks (the words on another control, and extra thread wording on
this one).

The keys are the shared expand-chat and restore-chat commands, scoped to
their chat (`Qt::WidgetWithChildrenShortcut`), so the catalogue's existing
rows list the two new objects rather than adding rows.

## Change

- `src/adapters/qt/src/keyboard_shortcuts.cpp`: the expand-chat and
  restore-chat rows list `changeSessionChatExpandKey` and
  `changeSessionChatExpandEscape`.
- `tests/end_to_end/setup_destination_public_path_tests.cpp`: the
  agent-chat Copy exemption covers `changeSessionChatCopy`, with its checks.
- `tests/adapters_qt/chat_expansion_tests.cpp`: the chat's two keys are
  bound in their chat.

No other [[BPR-2663]] or [[BPR-2664]] string reached either course: the
thread-words course reported only the Copy tool's three strings, and the
catalogue only the two keys.
