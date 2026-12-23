# Player-provided names for companies and strongholds

Status: New

## Story

A player-provided name is the free-text name a player gives a company or a stronghold. The API is the check that matters. The game patches that name through the API, and the API rejects a name that is not valid.

The name is trimmed at both ends. After that trim it is not empty, and it is at most 24 characters. The characters are letters, digits, spaces, hyphens, and apostrophes. `Bob's Stronghold` is one of those names.

A company starts with an empty name. That empty name is valid. The player cannot set the company name back to empty in the game. This story introduces a company-name page for naming the company.

The stronghold name page accepts those characters, so the player can type the same names the API accepts. That page may check the rules itself. That check is a convenience only. A companion name stays on the game's fixed list of companion names. That list is a separate check.

## Acceptance

- A player-provided name is trimmed at both ends. The kept name is not empty, is at most 24 characters, and contains only letters, digits, spaces, hyphens, and apostrophes.
- `Bob's Stronghold` passes that check. A hyphenated name passes it. A name with a character outside that set fails it. A name that is empty after the trim fails it.
- A kept player-provided name is at most 24 characters.
- The API rejects a company name or a stronghold name that is not valid. The game patches that name through the API.
- A new company has an empty name. That empty name is valid. The player cannot set the company name to empty in the game.
- This story introduces a company-name page. The player names the company there, and the game patches that name through the API.
- The stronghold name page accepts letters, digits, spaces, hyphens, and apostrophes. Enter keeps a name the API accepts. The page may check the rules itself. That check is a convenience. The API's validation is the one that matters.
- A companion name is not a player-provided name. Adding a companion still uses the game's fixed list of companion names.

## Implementation notes

- The stronghold name page today types letters, digits, and spaces. Hyphen and apostrophe are not typed there yet.
- `POST /strongholds` and `PATCH /strongholds/:id` today check a stronghold name with the companion-name letters, spaces, and hyphens. Digits and apostrophes fail that check.
- A new company today stores an empty `companyName`. The game creates a company with that empty name. `PATCH /companies/:id` today accepts `playerTitle` and `captainLocation`.
- How the company-name page opens is not chosen yet.
