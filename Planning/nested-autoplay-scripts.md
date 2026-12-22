# Nested autoplay scripts

Status: Ready

## Story

A developer writes an autoplay script that launches another script. A new script step starts that child script. When the child script completes, the parent script resumes. Nesting can go several levels: a child script can launch a further script, and each parent resumes when its child completes.

Each act named in `SolidEvents.h` gets its own script. The files are `act0.cpp`, `act1.cpp`, `act2.cpp`, and so on. The menu names are Act 0, Act 1, Act 2, and so on. A script holds its step list and other attributes, including the name the F10 menu shows.

Act 0 starts with the orphan first appearing in Iglin, before the bridge fight. Act 1 starts when the captain arrives back in Iglin after waking in the cave. Each later act starts when the captain first enters that act's town. The steps Full-playthrough runs today move into those act scripts. Full-playthrough then launches the act scripts in turn.

The act scripts appear on the F10 menu. An act script can be launched on its own. Portaling to Jethan is not part of the playthrough. Enter Jethan is a way to test eagle sight.

This story introduces no new game concept. Autoplay already runs named scripts.

## Acceptance

- A script step can launch another named script.
- When that child script completes, the parent script resumes.
- Nesting works at more than one level. A child script can launch a further script, and each parent resumes when its child completes.
- A script holds its step list and other attributes, including the name the F10 menu shows.
- There is one script for each act named in `SolidEvents.h`. The files are `act0.cpp`, `act1.cpp`, `act2.cpp`, `act3.cpp`, and `act4.cpp`. The menu names are Act 0, Act 1, Act 2, Act 3, and Act 4.
- The events in each act are the ones `SolidEvents.h` records:
  - ACT_0: Enter Iglin, Killed by monsters
  - ACT_1: Driven from the village
  - ACT_2: Enter Relion
  - ACT_3: Enter Kanfold
  - ACT_4: Enter Dragongate, Enter Jethan
- Act 0 starts with the orphan first appearing in Iglin, before the bridge fight.
- Act 1 starts when the captain arrives back in Iglin after waking in the cave.
- Each later act starts when the captain first enters that act's town.
- The steps Full-playthrough runs today live on those act scripts:
  - Act 0: Walk to Iglin Bridge encounter, Wake in the cave, Disable the Iglin Bridge encounter, Move to the stand, Craft the torch, Equip the torch, Equip the sword, Move to the entrance, Leave the cave, Take playshot, Walk to Iglin
  - Act 1: Close the driven-out message, Walk to the Iglin tunnels, Enter the Iglin tunnels, Move to the Iglin tunnels exit, Leave the Iglin tunnels, Walk to Relion
  - Act 2: Walk to Kanfold
  - Act 3: Aim raven high behind the squad, Form Line, Form Column, Form Loose mob, Form Tight mob, Walk to Dragongate
  - Act 4: Walk to the Imperious site, Choose Imperious Tower, Wake in the tower, Leave the tower, Build squad Max, Build squad Morgan, Build squad Quinn
- Full-playthrough launches Act 0, then Act 1, then Act 2, then Act 3, then Act 4, and it does not keep those steps itself.
- The act scripts appear on the F10 menu as Act 0, Act 1, Act 2, Act 3, and Act 4.
- An act script can be launched on its own.
- Full-playthrough does not portal to Jethan. Enter Jethan stays a way to test eagle sight.

## Implementation notes

`FSolidAutoPlay::FScript` already holds `Name`, the step list, `bOnMenu`, and `bDisableAfterMove`. The F10 row reads `Name`. Full-playthrough's steps are `Script` in `Autoplay/scripts/FullPlaythrough.cpp`. Each named script already has its own file under `Autoplay/scripts/`. DisableAfterMove for the act scripts, and for a parent launching a child, is still undecided.
