# Code/Control: conversations from source (closes #86)

## Done

- `src/Code/Control/conversations.cpp`: 24 of 25 functions match, `CPedToPlayerConversations::Update` (4.7 KB)
  included. `CConversations::DoneSettingUpConversation` is the same size; three hoisted array addresses get their
  registers rotated (`config/nonmatching.csv`).
- `src/Code/Control/conversations.h` from the reference header.
- `PedIntelligence.h`: `CPed` is a friend of `CPedIntelligence` (`PedIsReadyForConversation` reads `m_eventGroup`).

## Learned

- Four new symptoms:
  - `docs/symptoms/same-stores-both-arms-sunk-into-phi.md`.
  - `docs/symptoms/switch-case-zero-break-pool-order.md`.
  - `docs/symptoms/loop-reloads-pool-pointer.md`.
  - `docs/symptoms/bool-returns-merged-into-register.md`.
- The original's line table (`tools/lines.py`, or a listing with line comments) shows which source lines a shared
  machine tail belongs to. That's how the state stores in `CPedToPlayerConversations::Update` were found to come from
  four separate statements.
- `CConversations::SetUpConversationNode` upper-cases the "no" link it copies, but not the "yes" one. For the "yes"
  link it upper-cases the empty string it writes when there's no link, so a mixed-case "yes" link name stays as
  written. That's the original's behaviour; `conversations.cpp` keeps it, with a comment.
- `CConversations::IsConversationAtNode` doesn't check `FindConversationForPed`'s result for `NULL`. It reads
  through the pointer at once.
- Ped-to-player conversation topics, from the code:
  - 0 to 7: random peds.
  - 8 and 9: gang members (the gang ped types' mask `0x1fe80`).
  - Their positive and negative opening says are listed in the code.
- `PedIsReadyForConversation` checks two things:
  - `TASK_COMPLEX_PARTNER_CHAT` (1204).
  - `EVENT_CHAT_PARTNER` (19).

## Next

- Other chunks.
