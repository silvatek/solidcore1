# Control system refactor

Status: New

## Story

A developer refactors the game's control system. Keys and mouse inputs that control the Captain, the player character, can be handled by `ASolidCharacter`. Any other interactions, such as interacting with UI elements, are not handled by `ASolidCharacter`.

## Acceptance

- Keys and mouse inputs that control the Captain can be handled by `ASolidCharacter`.
- Any other interactions, such as interacting with UI elements, are not handled by `ASolidCharacter`.

## Implementation notes

Today `ASolidCharacter::SetupPlayerInputComponent` in `Source/SolidCore1/Player/SolidCharacter.cpp` binds both kinds of input. Move, look, jump, sprint, and zoom are Captain control. The same function also binds menu, inventory, journal-style overlay, battle-plan, sight, debug, playshot, arrange, character-editor, and name-page keys. Those handlers live on `ASolidCharacter` as well, including `MainMenuMoveUp`, `MainMenuConfirm`, `CloseMenuOverlayFromInput`, and `ToggleMainMenuFromInput`.

`ASolidPlayerController` already owns pointer mode and mouse-button queries. The UI host in `Source/SolidCore1/UI/SolidUiHost.h` owns the credits panel's screen life. This story does not name who handles the interactions that leave `ASolidCharacter`.
