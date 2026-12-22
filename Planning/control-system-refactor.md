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

A left click is sampled independently by several pollers. The UI Manager timer polls overlay clicks, world UI clicks, inventory, the squad builder, menu hover, and the open panel. `ASolidCharacter::PollClickMovePress` samples the same button for world interactions and click-move. Each poller keeps its own press-edge flag. Nothing marks a click as taken. A handler stays quiet by checking what else is open or under the pointer. Picking up a stick is a world interaction. Overlay, inventory, squad-builder, Character Editor, name-sign, arrange, and storage presses are UI interactions.

`ASolidPlayerController` already owns pointer mode and mouse-button queries. The game mode owns the UI Manager in `Source/SolidCore1/UI/SolidUiManager.h`. That manager owns each panel's screen life, including `CloseAt` for a panel's own Close button. The manager does not yet take keys or mouse input for those panels.

`USolidHudHost` puts the HUD chips on screen. A HUD Manager is a new class for HUD toggle input and that visibility. A Sight Manager is a new class for camera control outside True Sight. Sight camera work currently lives on the Captain in `Source/SolidCore1/Sight/`.

Moving input handling off `ASolidCharacter` means the handling itself moves to the class that needs it. A thin shim in that class around the current `ASolidCharacter` code does not count.

## Changes

- ~~Move looking outside True Sight, zoom, and F9 off `ASolidCharacter` to the Sight Manager.~~
  - ~~Move F9 and the sight controller toggle off `ASolidCharacter` to the Sight Manager.~~
  - ~~Move zoom off `ASolidCharacter` to the Sight Manager.~~
  - ~~Move looking outside True Sight off `ASolidCharacter` to the Sight Manager.~~
    - ~~Move gamepad look outside True Sight off `ASolidCharacter` to the Sight Manager.~~
    - ~~Move right-button look outside True Sight off `ASolidCharacter` to the Sight Manager.~~
    - ~~Move script look outside True Sight off `ASolidCharacter` to the Sight Manager.~~
- ~~Move remaining UI interactions off `ASolidCharacter` to the UI Manager. That includes Enter, the number keys, `MainMenuConfirm`, arrange keys, name-page keys, and UI presses on a left click.~~
  - ~~Move Enter and `MainMenuConfirm` off the Captain.~~
    - ~~Move the main menu row confirm off the Captain.~~
    - ~~Move the overlay confirm off the Captain.~~
    - ~~Remove Enter as an arrange confirm. A left click confirms arrange.~~
    - ~~Move the Enter bind off the Captain.~~
  - ~~Move the number keys off the Captain.~~
  - ~~Move the arrange keys off the Captain.~~
  - ~~Move the name-page keys off the Captain.~~
  - ~~Move UI presses on a left click off the Captain.~~
    - ~~Move overlay left clicks off the Captain.~~
    - ~~Move the name-sign and arrange left clicks off the Captain.~~
    - ~~Move inventory and squad-builder left clicks off the Captain.~~
    - ~~Move the storage click that opens the inventory off the Captain.~~
  - ~~Move the menu pointer updates off the Captain.~~
  - ~~Move the Captain tick refresh of the journal, company choice, squad builder, inventory, and furnishing column onto the UI Manager.~~
  - ~~Move `ConfirmStrongholdChoice` off the Captain.~~
  - ~~Remove `ConfirmExitSelection` from the Captain.~~
- ~~Move playshot and quad-split off `ASolidCharacter` to the UI Manager until a better home is chosen.~~
- ~~Move HUD toggles, including F12, off `ASolidCharacter` to the HUD Manager.~~
- ~~Use the viewport mouse for windowed menu hover, click, and the bronze pointer.~~
- ~~Stop using `ASolidCharacter` for Character Editor work. Hide the Captain only as part of hiding the world.~~
  - ~~Remove the tick refresh from `ASolidCharacter`.~~
  - ~~Remove the tick camera level from `ASolidCharacter`.~~
  - ~~Remove the click path that stops while the editor is open.~~
  - ~~Add a Freeze Camera query on the UI Manager. It returns true when the open panel should prevent camera movement.~~
  - ~~Move squad framing and the terrain clamp onto the Sight Manager.~~
  - ~~Have the Sight Manager ask the UI Manager whether the camera should be frozen.~~
  - ~~Move the sight flags onto the Sight Manager. The Captain methods that expose them stay as proxies.~~
  - ~~Move the framing and terrain-clamp values onto the Sight Manager.~~
  - ~~Move the zoom values onto the Sight Manager.~~
  - ~~Move the raven, falcon, eagle, and true-sight camera applies onto the Sight Manager.~~
  - ~~Move `AimFalconAtCaptain`, `HideEagleSight`, and `ShowEagleSea` onto the Sight Manager.~~
  - ~~Move the Character Editor close and stage sync on Captain `EndPlay` off the Captain.~~
  - ~~Move the Character Editor check in `OfferStrongholdSite` off the Captain.~~
- ~~Move `FSolidCharacterEditor` and `ASolidCharacterStage` out of the menus into `Source/SolidCore1/CharacterEditor/`.~~
- ~~Move Character Editor handling off `ASolidCharacter` onto `FSolidCharacterEditor` or `ASolidCharacterStage`.~~
  - ~~Move the stage, keyboard, and mouse handling.~~
  - ~~Move page refresh and camera levelling while the editor is open.~~
- ~~Move opening the Character Editor from the main menu onto the UI Manager.~~
  - ~~Move the Character Editor open onto the UI Manager.~~
  - ~~Stop the Captain opening the Character Editor, and stop `MainMenuConfirm` dispatching that open.~~
  - ~~Move Enter for that Character Editor row off the Captain.~~
  - ~~Move the number key for that Character Editor row off the Captain.~~
  - ~~Move the `MainMenuConfirm` check for that Character Editor row off the Captain.~~
  - ~~Move the ordinary left click for that Character Editor row off the Captain.~~
  - ~~Move the script left click for that Character Editor row off the Captain.~~
- ~~Move `HideWorld` and `ShowWorld` onto Game Mode.~~
  - ~~Move `HideWorld` and `ShowWorld` onto Game Mode.~~
  - ~~Call `HideWorld` when the Character Editor opens, and `ShowWorld` when it closes.~~
  - ~~Hide the Captain and the squad, and lock the camera, in `HideWorld`.~~
- ~~Move script execution state, including the script flags, from `ASolidCharacter` to `FSolidAutoPlay`.~~
  - ~~Move the script flags from `ASolidCharacter` to `FSolidAutoPlay`.~~
  - ~~Move script key, click, and right-mouse simulation from `ASolidCharacter` to `FSolidAutoPlay`.~~
    - ~~Move script key simulation from `ASolidCharacter` to `FSolidAutoPlay`.~~
    - ~~Move script left-click simulation from `ASolidCharacter` to `FSolidAutoPlay`.~~
    - ~~Move script right-mouse simulation from `ASolidCharacter` to `FSolidAutoPlay`.~~
- ~~Refactor `USolidUiManager` so handling that belongs to one panel lives on that panel. The manager keeps the work shared by the panels.~~
  - ~~Stronghold site confirm goes through `Confirm`.~~
  - ~~Overlay click uses `SelectAt` on the open panel, then `Confirm` when that panel took the click.~~
  - ~~Squad-builder Confirm click uses `SelectAt` and `Confirm`.~~
  - ~~Remaining character-editor work on the manager moves onto the character editor.~~
    - ~~The character editor handles its own keys.~~
    - ~~The character editor polls its page, camera, and pointer.~~
    - ~~The character editor ensures the company and squad, refreshes the page, and syncs the stage when it is shown.~~
    - ~~`Show` takes the panel widget after `AfterShow`.~~
    - ~~The manager shows the character editor through `ShowCharacterEditor`.~~
  - ~~Inventory pointer handling moves onto the inventory.~~
  - ~~The inventory container cycle moves onto the inventory.~~
  - ~~Squad-builder pointer handling moves onto the squad builder. Squad-builder drag stays in its own story.~~
  - ~~Menu hover moves onto the open panel. The manager still names the main menu, the confirmation, the portal, and the stronghold site.~~
  - ~~Name-page keys move onto the stronghold name page.~~
  - ~~Open-panel refresh moves onto the panel. `RefreshOpenPanels` still names the journal, company choice, squad builder, inventory, and furnishing column.~~
  - ~~`ToggleInventory` and `OpenSquad` leave the page refresh to the panel.~~
  - ~~The storage click leaves opening, the container, and the page refresh to the inventory.~~
  - ~~A panel answers `IsLaunchClick`. The manager asks every panel and opens the first that says yes.~~
  - ~~`AllUiPanels` lists every panel the manager owns.~~
  - ~~`HandleWorldUiClick` returns at the top when an overlay is up or a squad formation drill is active.~~
  - ~~The inventory leaves a storage click alone while furniture is being arranged.~~
  - ~~`LaunchPanelFromClick` opens the first panel that says the world click launches it.~~
  - ~~The name-sign click moves onto the stronghold name panel through `IsLaunchClick`. That click still opens the name panel while furniture is being arranged.~~
  - ~~`HandleWorldUiClick` leaves the overlay check to the caller.~~
  - ~~`HandleWorldUiClick` leaves a passage, a forage pile, and a stronghold site to the Captain.~~
  - ~~`PollInventoryPointer` leaves the left-button sample to the shared pointer poll. `PollPointer` polls the open panel while the inventory is open.~~
  - ~~`ToggleInventory` still opens and closes the inventory, and still hides the journal first.~~
  - ~~`SetHandlers` sets a panel close handler and number handler.~~
  - ~~`PerformUiAction` takes the action first, then the world.~~
  - ~~Callers of `Show` use `PerformUiAction` where that show is an action.~~
  - ~~`Show` is private.~~
  - ~~Public manager methods read the stored world. `BindInput` still receives it.~~

## Line counts

The chart counts lines in `Source/SolidCore1/Player/SolidCharacter.cpp` and `Source/SolidCore1/UI/SolidUiManager.cpp` after each commit. It starts at `e8436c4f` (SC1-1091), when SolidUiManager was introduced, and runs through `1d9a7505`, after SC1-1193. The two solid lines are those files. The dotted line is their sum. The count includes blank lines.

At SC1-1091, `SolidCharacter.cpp` had 3,324 lines and `SolidUiManager.cpp` had 351. After SC1-1193 those files have 1,756 and 1,466 lines. The sum fell from 3,675 to 3,222.

`SolidCharacter.cpp` rose to 3,575 lines around SC1-1135, then fell as Captain input and Character Editor work left that file. `SolidUiManager.cpp` rose as panels and their handling moved onto the manager, peaked at 2,200 lines after SC1-1170, then fell as handling that belongs to one panel moved onto that panel.

![Lines in SolidCharacter.cpp and SolidUiManager.cpp](control-system-line-counts.png)
