# Refactor mouse click handling

Status: New

## Story

A developer refactors the remaining mouse click handling. Overlay click and the squad-builder Confirm click already go through the UI Manager. The remaining left clicks are still sampled by several pollers. Those remaining clicks are the inventory, the character editor, world UI clicks, menu hover, journal and credits Close, and the Captain click for a passage, a forage pile, a stronghold site, and click-move. The Captain still samples storage so click-move stays quiet. Squad-builder drag stays in its own story. Play stays the same.

## Acceptance

- Play stays the same. The same mouse inputs still do the same things.
- The remaining UI mouse clicks go to the UI Manager. Those are the inventory, the character editor, world UI clicks, menu hover, and journal and credits Close.
- Captain mouse clicks for a passage, a forage pile, a stronghold site, and click-move stay on the Captain.
- Squad-builder drag stays in its own story.

## Implementation notes

Overlay click, inventory, the squad builder, the character editor, and the Captain each read the left button and keep their own press-edge flag. Nothing marks a click as taken. A handler stays quiet by checking what else is open or under the pointer.

Inventory Press and Release, including drag, still go to the inventory page. Character editor `UpdatePointer` still samples the left button. With no overlay up, the manager still handles the name sign, the arrange sign, the storage chest, arrange confirm, and the furnishing column. The main menu, the confirmation, and the portal still select on hover. Journal and credits do not handle overlay click, so a click there only tries Close.

The Captain still samples the same button. The manager asks the Captain whether a passage, a forage pile, or a stronghold site is under the pointer so the storage click stays quiet.
