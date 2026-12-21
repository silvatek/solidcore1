# Control system refactor

Status: In Progress

## Story

A developer refactors the game's control system. Input that directly controls the Captain or Squad goes to `ASolidCharacter`. That includes looking in True Sight, movement, interacting with world elements such as picking up sticks, and battle-plan keys that instruct the Squad. The HUD shows Squad and sight state. UI interactions go to the UI Manager. Playshot and quad-split go to the UI Manager until a better home is chosen. A HUD Manager receives HUD toggles. Toggling a HUD element on or off is not interacting with that element. A Sight Manager receives camera control outside True Sight, including look, zoom, and F9. This is a refactoring, so play stays the same.

## Acceptance

- Input that directly controls the Captain or Squad goes to `ASolidCharacter`. That includes looking in True Sight, movement, interacting with world elements such as picking up sticks, and battle-plan keys.
- Looking outside True Sight, zoom, and F9 go to the Sight Manager and are not handled by `ASolidCharacter`.
- UI interactions go to the UI Manager and are not handled by `ASolidCharacter`.
- Playshot and quad-split go to the UI Manager and are not handled by `ASolidCharacter`.
- HUD toggles go to the HUD Manager and are not handled by `ASolidCharacter`. Toggling a HUD element on or off is not interacting with that element.
- Play stays the same. The same keys and mouse inputs still do the same things.

## Implementation notes

Today `ASolidCharacter::SetupPlayerInputComponent` in `Source/SolidCore1/Player/SolidCharacter.cpp` binds Captain, UI, HUD, and camera input together. Move, jump, and sprint are Captain control. Look is bound there as well. Looking is Captain input in True Sight. Outside True Sight, look is Sight Manager input. Battle-plan keys F1–F8, and the matching gamepad face buttons, instruct the Squad and stay on `ASolidCharacter`. The battle-plan chip shows that Squad state.

The same function also binds menu, inventory, overlay, arrange, character-editor, and name-page keys, and the matching gamepad buttons. Those handlers live on `ASolidCharacter` as well, including `MainMenuMoveUp`, `MainMenuConfirm`, `CloseMenuOverlayFromInput`, and `ToggleMainMenuFromInput`. Those binds are UI interactions.

The same function also binds zoom. Zoom is Sight Manager input. The wheel currently zooms the camera, scrolls the squad builder, and turns arranged furniture. Squad-builder scroll is a UI interaction.

The same function also binds F9 and the sight controller toggle. Those keys go to the Sight Manager. F12 toggles the debug panel and goes to the HUD Manager. Playshot and quad-split keys are bound there as well, and they go to the UI Manager for now.

A left click currently arrives on `ASolidCharacter` in `PollClickMovePress`. That path closes a message, presses character-editor and inventory UI, then later picks a forage pile, opens a stronghold site, opens storage, or click-moves. Picking up a stick is a world interaction. The menu, inventory, and character-editor presses on that same click are UI interactions.

`ASolidPlayerController` already owns pointer mode and mouse-button queries. The game mode owns the UI Manager in `Source/SolidCore1/UI/SolidUiManager.h`. That manager owns each panel's screen life, including `CloseAt` for a panel's own Close button. The manager does not yet take keys or mouse input for those panels.

`USolidHudHost` puts the HUD chips on screen. A HUD Manager is a new class for HUD toggle input and that visibility. A Sight Manager is a new class for camera control outside True Sight. Sight camera work currently lives on the Captain in `Source/SolidCore1/Sight/`.

Moving input handling off `ASolidCharacter` means the handling itself moves to the class that needs it. A thin shim in that class around the current `ASolidCharacter` code does not count.

## Changes

- Keep Captain and Squad control on `ASolidCharacter`: True Sight look, movement, jump, sprint, world interaction such as picking up sticks, and battle-plan keys F1–F8.
- Move looking outside True Sight, zoom, and F9 to the Sight Manager. `ASolidCharacter` does not handle those.
- Move remaining UI interactions to the UI Manager. `ASolidCharacter` does not handle those. That includes Enter, the number keys, `MainMenuConfirm`, arrange keys, name-page keys, and UI presses on a left click.
- Move playshot and quad-split to the UI Manager until a better home is chosen.
- Move HUD toggles, including F12, to the HUD Manager. Toggling a HUD element on or off is not interacting with that element.
- Keep `ASolidCharacter` as the Captain. The Character Editor has nothing to do with the Captain, except that the Captain is part of the world the editor hides.
- Keep the Character Editor out of the menus. `FSolidCharacterEditor` and `ASolidCharacterStage` live in `Source/SolidCore1/CharacterEditor/`.
- Move Character Editor handling off `ASolidCharacter` onto `FSolidCharacterEditor` or `ASolidCharacterStage`. That includes the stage, keyboard, mouse, page refresh, and camera levelling while the editor is open.
- The UI Manager opens the Character Editor from the main menu. The Captain does not open it, and `MainMenuConfirm` does not dispatch that open.
- Game Mode owns `HideWorld` and `ShowWorld`. Opening the Character Editor calls `HideWorld`. Closing it calls `ShowWorld`. `HideWorld` currently hides the Captain and the squad, and locks the camera. Opening the Character Editor hides the entire world. The Captain hides because the Captain is part of the world.
- Remove the leftover Character Editor checks from `ASolidCharacter`, including the tick refresh, the tick camera level, and the click path that stops while the editor is open.
- Play stays the same. The same keys and mouse inputs still do the same things.
