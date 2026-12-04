# The moving head: a side chapter (2026-12-03)

A board about the *form* of Megalovania's intro, not the tune: a one-bar
riff with a **moving head** (its first notes follow a sinking bass) and a
**fixed tail**. The player asked for it guided first, then looser, with UI.
It sits on its own tab (`chapter: "the moving head"`) and is gated by no lesson.

## The UI it needed (built 2026-12-03)

- **The mark** (`mark` / `bassmark`, per step, js/state.js): a note flagged as
  "the part that moves". It isn't a seal and guards nothing. It rides the note
  through `putAt` the way a seal does. **F** in the roll toggles it. It's drawn as a
  gilt underline (column), a gilt rim (roll), and in rust on the block cards.
- **Block transposes** (js/blocks.js): `tr` moves a whole voice by semitones and
  `mtr` moves only its marked notes, both −12…12, added to `oct`. In the strip,
  **T G** step `tr` and **Y H** step `mtr`. The cards say "moved −2" / "marked −2".
- **Side chapters** (js/quests.js): an optional `chapter` string on a drill
  definition makes a tab of that name, between the lessons and the drills.

## The board (seeds: `quests/moving-head.staged.json`)

The riff is original (E minor, 120): two marked repeated notes on home, a leap
to home an octave up, a fall, and a two-note pickup back.

1. **head and tail**: the tail is sealed and the bass already sinks (blocks move
   it 0/−2/−4/−5). The player sets each block's marked notes to follow it.
2. **the sinking floor**: the player writes the floor, with one root outside the key.
3. **your own tail**: the head and floor are given, and the player writes the tail.
4. **another floor**: the floor climbs instead.
5. **inside out**: the head stays and the tail moves. The bass never moves.
6. **the intro**: free. Their own riff, 8+ blocks, a late bass.

Delivery: append the staged array to `drills` only once the player's window
runs this code (rule 1: `mark`, `mtr` and `chapter` are schema-bearing).

## Asked for while playing (2026-12-03, not built)

- **Move a selection as one piece.** Shift a run of notes one step earlier or
  later, or up or down, without re-entering it. This came up while writing the
  intro from memory, when the whole tail after a held note was one step early.
  The open question is how it works on a controller: a "grab" mode where the
  d-pad moves the selection instead of the cursor? Not designed yet.
- **A second-order arranger.** "Place this 4 times: first plain, second with
  modifier K, fourth with modifier Z. Meanwhile, on another row…" Several rows,
  each one a pattern placed over time, and named modifiers you define once and
  reuse, so the bass and the head can share one K instead of carrying matching
  numbers on every card. That would replace or extend blocks, so it needs a
  brief first.

## The floor (built 2026-12-04)

The player picked options I·A and II·1 from `briefs/block-editor-options.html`:
notes are either **floor-relative** (marked, F in the roll; Shift+F the whole
voice) or **home-relative** (unmarked, they stay as written). Each block has a
`floor` (−12…12 semitones), shown as one staircase line under the cards. In
the strip, **U J** step the floor. A marked note takes `floor + mtr`, on top of
`oct` and `tr`. The chord lane has no marks, so it never follows the floor. The
pad doesn't reach the strip yet.
