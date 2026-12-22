# Furnishings panel

Status: New

## Story

A developer migrates `FSolidFurnishingColumn` to `FSolidFurnishings`. That panel stays visible while furniture arrange mode is on. It lists the current candidate furniture, and a piece can be dragged from that list onto a hex tile. The panel answers `LaunchPanelFromClick` for the arrange sign. `HandleWorldUiClick` then drops the code that change makes unnecessary.

## Acceptance

- `FSolidFurnishingColumn` is replaced by `FSolidFurnishings`.
- `FSolidFurnishings` stays visible while furniture arrange mode is on.
- The panel lists the current candidate furniture.
- A piece can be dragged from that list and dropped onto a hex tile.
- The panel answers `LaunchPanelFromClick` for the arrange sign.
- `HandleWorldUiClick` no longer keeps code that this change makes unnecessary.

## Implementation notes

`FSolidFurnishingColumn` lives in `Source/SolidCore1/Menus/SolidFurnishingColumn.h`. It is not an overlay. It opens when the furnishing browser opens, and its widget is hit-test invisible. `HandleWorldUiClick` still hits the arrange plate, and while arranging it lifts a catalog row or confirms the placement.
