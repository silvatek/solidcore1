# HUD

The HUD shows play information over the world. The player does not interact with it. Toggling a HUD element on or off is not interacting with that element.

The look is the translucent rounded chip the sight indicator uses.

Callers reach the HUD through the player controller. The HUD should not be accessed from the player controller. That access will be fixed later. The game mode names the HUD class.

Pointers and tips wait. They are a later category, separate from the HUD and the UI.
