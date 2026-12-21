# Control system refactor

Status: Ready

## Story

A developer refactors the game's control system. Looking in True Sight, movement, and interacting with world elements, such as picking up sticks, go to `ASolidCharacter`. Looking outside True Sight is non-Captain input. UI interactions go to the UI Manager and are not handled by `ASolidCharacter`. Toggling a HUD element on or off is not interacting with that element, and that toggle is not handled by `ASolidCharacter`. Zoom is non-Captain input and is not handled by `ASolidCharacter`. This is a refactoring, so play stays the same.

## Acceptance

- Looking in True Sight, movement, and interacting with world elements, such as picking up sticks, go to `ASolidCharacter`.
- Looking outside True Sight is non-Captain input and is not handled by `ASolidCharacter`.
- UI interactions go to the UI Manager and are not handled by `ASolidCharacter`.
- Toggling a HUD element on or off is not interacting with that element, and that toggle is not handled by `ASolidCharacter`.
- Zoom is non-Captain input and is not handled by `ASolidCharacter`.
- Play stays the same. The same keys and mouse inputs still do the same things.

## Implementation notes

Today `ASolidCharacter::SetupPlayerInputComponent` in `Source/SolidCore1/Player/SolidCharacter.cpp` binds both kinds of input. Move, jump, and sprint are Captain control. Look is bound there as well. Looking is Captain input in True Sight. Outside True Sight, look is non-Captain input. The same function also binds menu, inventory, overlay, arrange, character-editor, and name-page keys, and the matching gamepad buttons. Those handlers live on `ASolidCharacter` as well, including `MainMenuMoveUp`, `MainMenuConfirm`, `CloseMenuOverlayFromInput`, and `ToggleMainMenuFromInput`. Those binds are UI interactions.

The same function also binds zoom. Zoom is non-Captain input. The wheel currently zooms the camera, scrolls the squad builder, and turns arranged furniture.

The same function also binds battle-plan, sight, and debug keys. Those keys toggle HUD elements on or off. Playshot and quad-split keys are bound there as well.

A left click currently arrives on `ASolidCharacter` in `PollClickMovePress`. That path closes a message, presses character-editor and inventory UI, then later picks a forage pile, opens a stronghold site, opens storage, or click-moves. Picking up a stick is a world interaction. The menu, inventory, and character-editor presses on that same click are UI interactions.

`ASolidPlayerController` already owns pointer mode and mouse-button queries. The game mode owns the UI Manager in `Source/SolidCore1/UI/SolidUiManager.h`. That manager owns each panel's screen life, including `CloseAt` for a panel's own Close button. The manager does not yet take keys or mouse input for those panels.

A HUD Manager may receive the HUD toggle keys and control that visibility. Something other than the Captain, the UI Manager, or a HUD Manager might receive input later.
