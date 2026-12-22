# Furnishings panel

Status: In Progress

## Story

A developer migrates `FSolidFurnishingColumn` to `FSolidFurnishings`. That panel stays visible while furniture arrange mode is on. The hex grid is displayed on the floor only when the furniture panel is open. It lists the current candidate furniture. A player who is thinking "what can I put here?" clicks an empty hex. A player who is thinking "where can I put this?" drags a piece from the list onto a hex tile. Both stay available. Play continues underneath the panel, as it does now. The panel answers `LaunchPanelFromClick` for the arrange sign. `HandleWorldUiClick` then drops the code that change makes unnecessary. Mouse wheel routing takes whether the furnishings panel is open into account.

## Acceptance

- `FSolidFurnishingColumn` is replaced by `FSolidFurnishings`.
- `FSolidFurnishings` stays visible while furniture arrange mode is on.
- The hex grid is displayed on the floor only when the furniture panel is open.
- The panel lists the current candidate furniture.
- A Close button sits below the furniture list.
- A Selected item panel sits above the furniture list. It starts with Nothing selected, and it shows the name of the piece the player clicks.
- The Battle Plan HUD panel is hidden while in the stronghold.
- Clicking an empty hex still asks what can go there.
- A piece can be dragged from the list and dropped onto a hex tile.
- Play continues underneath the panel.
- The panel answers `LaunchPanelFromClick` for the arrange sign.
- `HandleWorldUiClick` no longer keeps code that this change makes unnecessary.
- Mouse wheel routing takes whether the furnishings panel is open into account.
- The sight manager does not call `FSolidArrange`.

## Implementation notes

`FSolidFurnishingColumn` lives in `Source/SolidCore1/Menus/SolidFurnishingColumn.h`. It is not an overlay. It opens when the furnishing browser opens, and its widget is hit-test invisible. Play continuing underneath may need more support for a panel that is not an overlay. `HandleWorldUiClick` still hits the arrange plate, and while arranging it lifts a catalog row or confirms the placement. Other key handling and autoplay stay as they are until this story is implemented, and those specifics are chosen then. The sight manager binds `MouseWheelAxis`. While arrange is on, that handler calls `FSolidArrange::WheelSteps` and turns the held piece. `IsFurnishingBrowserOpen` needs to die. The furnishings panel is already open for the whole of arrange. That flag only records that an empty hex was clicked, and the hex it remembered.
