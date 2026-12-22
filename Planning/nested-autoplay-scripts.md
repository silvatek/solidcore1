# Nested autoplay scripts

Status: New

## Story

A developer writes an autoplay script that launches another script. A new script step starts that child script. When the child script completes, the parent script resumes. Nesting can go several levels: a child script can launch a further script, and each parent resumes when its child completes.

Each act named in `SolidEvents.h` gets its own script. The files are `act1.cpp`, `act2.cpp`, and so on. Act 1 starts when the captain arrives back in Iglin after waking in the cave. Each later act starts when the captain first enters that act's town. The steps Full-playthrough runs today move into those act scripts. Full-playthrough then launches the act scripts in turn.

The act scripts appear on the F10 menu. An act script can be launched on its own. Portaling to Jethan is not part of the playthrough. Enter Jethan is a way to test eagle sight.

This story introduces no new game concept. Autoplay already runs named scripts.

## Acceptance

- A script step can launch another named script.
- When that child script completes, the parent script resumes.
- Nesting works at more than one level. A child script can launch a further script, and each parent resumes when its child completes.
- There is one script for each act named in `SolidEvents.h`. The files are `act1.cpp`, `act2.cpp`, and so on.
- The events in each act are the ones `SolidEvents.h` records:
  - ACT_0: Enter Iglin, Killed by monsters
  - ACT_1: Driven from the village
  - ACT_2: Enter Relion
  - ACT_3: Enter Kanfold
  - ACT_4: Enter Dragongate, Enter Jethan
- Act 1 starts when the captain arrives back in Iglin after waking in the cave.
- Each later act starts when the captain first enters that act's town.
- The steps Full-playthrough runs today live on those act scripts.
- Full-playthrough launches the act scripts in act order, and it does not keep those steps itself.
- The act scripts appear on the F10 menu.
- An act script can be launched on its own.
- Full-playthrough does not portal to Jethan. Enter Jethan stays a way to test eagle sight.

## Implementation notes

`FSolidAutoPlay` already runs a named script from `Scripts`. Full-playthrough's steps are `Script` in `Autoplay/scripts/FullPlaythrough.cpp`. Each named script already has its own file under `Autoplay/scripts/`. DisableAfterMove for the act scripts, and for a parent launching a child, is still undecided.
