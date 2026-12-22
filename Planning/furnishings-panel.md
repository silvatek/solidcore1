# Furnishings panel

Status: In Progress

## Story

A developer migrates `FSolidFurnishingColumn` to `FSolidFurnishings`. That panel stays visible while furniture arrange mode is on. The hex grid is displayed on the floor only when the furniture panel is open. It lists the current candidate furniture. A player who is thinking "what can I put here?" clicks an empty hex. A player who is thinking "where can I put this?" drags a piece from the list onto a hex tile. Both stay available. Play continues underneath the panel, as it does now. The panel answers `LaunchPanelFromClick` for the arrange sign. `HandleWorldUiClick` then drops the code that change makes unnecessary. Mouse wheel routing takes whether the furnishings panel is open into account.

## Acceptance

- Done: `FSolidFurnishingColumn` is replaced by `FSolidFurnishings`.
- Done: `FSolidFurnishings` stays visible while furniture arrange mode is on.
- Done: The hex grid is displayed on the floor only when the furniture panel is open.
- Done: The panel lists the current candidate furniture.
- Done: A Close button sits below the furniture list.
- Done: A Selected item panel sits above the furniture list. It starts with Nothing selected, and it shows the name of the piece the player clicks.
- Done: The Battle Plan HUD panel is hidden while in the stronghold.
- Done: Clicking an empty hex still asks what can go there.
- A piece can be dragged from the list and dropped onto a hex tile.
- Done: Play continues underneath the panel.
- Done: The panel answers `LaunchPanelFromClick` for the arrange sign.
- Done: `HandleWorldUiClick` no longer keeps code that this change makes unnecessary.
- Done: Mouse wheel routing takes whether the furnishings panel is open into account.
- Done: The sight manager does not call `FSolidArrange`.
- Done: `FSolidArrange` is gone. The furnishings panel owns the arrange floor.

## Implementation notes

`FSolidFurnishingColumn` lives in `Source/SolidCore1/Menus/SolidFurnishingColumn.h`. It is not an overlay. It opens when the furnishing browser opens, and its widget is hit-test invisible. Play continuing underneath may need more support for a panel that is not an overlay. `HandleWorldUiClick` launches a panel from a sign, then offers the click to the open panel. While arranging, the furnishings panel lifts a catalog row or confirms the placement. Other key handling and autoplay stay as they are until this story is implemented, and those specifics are chosen then. The UI Manager binds `MouseWheelAxis` and takes the wheel while the squad builder or the furnishings panel is open. The sight manager bind is the fallback zoom. `FSolidArrange` is gone. The furnishings panel owns the arrange floor. `IsFurnishingBrowserOpen` needs to die. The furnishings panel is already open for the whole of arrange. That flag only records that an empty hex was clicked, and the hex it remembered.
