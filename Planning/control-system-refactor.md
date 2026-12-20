# Control system refactor

Status: Ready

## Story

A developer refactors the game's control system. Looking, movement, and interacting with world elements, such as picking up sticks, go to `ASolidCharacter`. Every other interaction is a UI interaction and is not handled by `ASolidCharacter`. The UI host is the default for handling those UI interactions. This is a refactoring, so play stays the same.

## Acceptance

- Looking, movement, and interacting with world elements, such as picking up sticks, go to `ASolidCharacter`.
- Every other interaction is a UI interaction and is not handled by `ASolidCharacter`.
- The UI host is the default for handling those UI interactions.
- Play stays the same. The same keys and mouse inputs still do the same things.

## Implementation notes

Today `ASolidCharacter::SetupPlayerInputComponent` in `Source/SolidCore1/Player/SolidCharacter.cpp` binds both kinds of input. Move, look, jump, sprint, and zoom are Captain control. The same function also binds menu, inventory, overlay, battle-plan, sight, debug, playshot, arrange, character-editor, and name-page keys, and the matching gamepad buttons. Those handlers live on `ASolidCharacter` as well, including `MainMenuMoveUp`, `MainMenuConfirm`, `CloseMenuOverlayFromInput`, and `ToggleMainMenuFromInput`. Those binds are UI interactions.

A left click currently arrives on `ASolidCharacter` in `PollClickMovePress`. That path closes a message, presses character-editor and inventory UI, then later picks a forage pile, opens a stronghold site, opens storage, or click-moves. Picking up a stick is a world interaction. The menu, inventory, and character-editor presses on that same click are UI interactions.

`ASolidPlayerController` already owns pointer mode and mouse-button queries. The game mode owns the UI host in `Source/SolidCore1/UI/SolidUiHost.h`. That host currently owns the credits panel's screen life, including `CloseAt` for the panel's own Close button. The host does not yet take keys or mouse input for other panels.

Something other than the Captain or the UI host might receive input later. Nothing in the game is in that category yet.
