# Player-provided names for companies and strongholds

Status: New

## Story

A player-provided name is the free-text name a player gives a company or a stronghold. The API and the game use the same check for that name.

The name is trimmed at both ends. After that trim it is not empty, and it is at most 24 characters. The characters are letters, digits, spaces, hyphens, and apostrophes. `Bob's Stronghold` is one of those names.

The stronghold name page accepts those characters, so the player can type the same names the API accepts. A companion name stays on the game's fixed list of companion names. That list is a separate check.

## Acceptance

- A player-provided name is trimmed at both ends. The kept name is not empty, is at most 24 characters, and contains only letters, digits, spaces, hyphens, and apostrophes.
- `Bob's Stronghold` passes that check. A hyphenated name passes it. A name with a character outside that set fails it. A name that is empty after the trim fails it.
- A kept name is at most 24 characters.
- The API uses that check for a company name and for a stronghold name.
- The game uses that same check for a stronghold name the player types.
- The stronghold name page accepts letters, digits, spaces, hyphens, and apostrophes. Enter keeps a name that passes the check. A name that is empty after the trim is not kept.
- A companion name is not a player-provided name. Adding a companion still uses the game's fixed list of companion names.

## Implementation notes

- The stronghold name page today types letters, digits, and spaces. Hyphen and apostrophe are not typed there yet.
- `POST /strongholds` and `PATCH /strongholds/:id` today check a stronghold name with the companion-name letters, spaces, and hyphens. Digits and apostrophes fail that check.
- A new company today stores an empty `companyName`. The game creates a company with that empty name.
