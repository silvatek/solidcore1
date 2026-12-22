# Nested autoplay scripts

Status: New

## Story

A developer writes an autoplay script that launches another script. A new script step starts that child script. When the child script completes, the parent script resumes. Nesting can go several levels: a child script can launch a further script, and each parent resumes when its child completes.

Each act named in `SolidEvents.h` gets its own script. The steps Full-playthrough runs today move into those act scripts. Full-playthrough then launches the act scripts in turn.

This story introduces no new game concept. Autoplay already runs named scripts.

## Acceptance

- A script step can launch another named script.
- When that child script completes, the parent script resumes.
- Nesting works at more than one level. A child script can launch a further script, and each parent resumes when its child completes.
- There is one script for each act named in `SolidEvents.h`: ACT_0, ACT_1, ACT_2, ACT_3, and ACT_4.
- The events in each act are the ones `SolidEvents.h` records:
  - ACT_0: Enter Iglin, Killed by monsters
  - ACT_1: Driven from the village
  - ACT_2: Enter Relion
  - ACT_3: Enter Kanfold
  - ACT_4: Enter Dragongate, Enter Jethan
- The steps Full-playthrough runs today live on those act scripts.
- Full-playthrough launches the act scripts in act order, and it does not keep those steps itself.

## Implementation notes

`FSolidAutoPlay` already runs a named script from `Scripts`. Full-playthrough's steps are `Script` in `Autoplay/scripts/FullPlaythrough.cpp`. Each named script already has its own file under `Autoplay/scripts/`.
