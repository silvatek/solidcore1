# UI

UI owns interactive screens.

The look is oak-and-bronze.

The game mode owns the UI Manager and provides a reference to it. Code that needs to show or interact with UI gets that manager from the game mode and talks to it.

A panel owns its own page. Migrating a panel off the HUD removes every HUD use of that panel and every HUD reference to or from it.

Pointers and tips wait. They are a later category, separate from the HUD and the UI.
