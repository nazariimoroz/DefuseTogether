# Defuse Together — security / spoiler audit

The server is the only source of truth: every random configuration is
generated server-side and only the role-specific projection of the
state is sent to each client. This document records the per-side
audit so a future change reviewer can re-verify quickly.

## Side 3 — Wires

`Side3Wires::viewFor(role)` emits:

- **Player A (cutter):** `wires[].{index, color, cut}` and `completed`.
- **Player B (manual):** `rules[].{id, if, then}`, `rules_order`,
  `completed`.

`correct_index` is **never** included in either payload. The unit test
`Side3Wires.viewFor does not leak the correct index` enforces this.

Even though B knows the rule that selects the wire, B does *not* know
the color of any wire (those are only in A's payload), so B can only
verify A's intent through voice. ✓

## Side 1 — Simon

`Side1Simon::viewFor(role)` emits `sequence_to_show` (the full canonical
color sequence so far) to both players. This is **by design**: the
sequence is the puzzle, and both players need to be able to read it so
they can coordinate. The anti-cheat mechanic is the per-player,
per-round shuffled `buttons[]` mapping — even though both clients see
the same colors, "the third button" is not stable between players or
between rounds. ✓

No future colors are leaked (the canonical sequence only grows after a
round completes). ✓

## Side 2 — Wall maze

`Side2Maze::viewFor(role)`:

- **Walker (A):** `walls_current` for the active config + `player_pos`.
- **Switcher (B):** `walls_next` for the *next* config + `config_count`
  + no `player_pos`.

`active_config_` is not exposed as an index. The walker cannot see the
next config until B toggles, and the switcher cannot see the current
config nor the avatar position. Both sides see the same `start_pos`
and `goal_pos`, which are public. ✓

## Side 4 — Quantum maze

`Side4Quantum::viewFor(role)` emits **only the receiver's own
dimension**: `walls`, `portals`, `start_pos` (relevant only for the dim
A view), and `goal_pos` (rendered only when receiver's dim matches the
goal dim). `player_pos` is set to `null` whenever the avatar is in the
*other* dimension — so each player can only see the avatar when it is
physically in their map.

Portal destinations are *not* pre-disclosed: when the avatar steps onto
a portal, the server picks a uniformly random portal in the destination
dimension at that moment. Even the destination dim's owner cannot
predict where the avatar will appear because the choice happens in the
RNG path inside `Side4Quantum::teleportLocked`. ✓

## Cross-cutting

- All `extra_broadcast` envelopes carry only error metadata (code +
  message), not state, so a rejected message cannot leak side state.
- HTTP create/join responses include `player_token`; tokens are 32 url-
  safe chars from `random_device`, scoped to a single session, and
  cannot be reused across sessions (token -> session lookup is
  enforced).
- `state_update` and `partner_view` always run through `viewFor(role)`
  for the recipient, so a coding mistake that asks for the wrong role
  would produce a wrong-but-still-safe payload (e.g. A would see A's
  view rather than B's).

## Known not-secret data

The following are intentionally shared between both clients:

- Current timer value (`timer_seconds_left`).
- Active side number (`active_side`) and `sides_completed`.
- Round number and full `sequence_to_show` on Side 1.
- Grid dimensions, start cell, and goal cell on Sides 2 and 4.
- `partner_status` (which player is connected/disconnected).
