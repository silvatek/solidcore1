# Player-provided names for companies and strongholds

Status: Ready

## Story

A player-provided name is the free-text name a player gives a company or a stronghold. The API is the check that matters. The game patches that name through the API, and the API rejects a name that is not valid.

The name is trimmed at both ends. After that trim it is not empty, and it is at most 24 characters. The characters are letters, digits, spaces, hyphens, and apostrophes. `Bob's Stronghold` is one of those names.

A company starts with an empty name. That empty name is valid until the game requires a company name. Once a name is required, it stays required. By the time the company reaches Dragongate, including by portal, the ability to set the company name has been unlocked. Dragongate is not locked by a missing name. Arriving at Dragongate sets a default name when the company has none. The company has a name before it leaves through Dragongate. The API rejects a patch that sets the company name to empty. This story introduces a company-name page for naming the company. In the short term a name panel at the company stronghold opens that page.

The stronghold name page and the company-name page accept those characters, so the player can type the same names the API accepts. Each page may check the rules itself. That check is a convenience only, and the pages share that check. A companion name stays on the game's fixed list of companion names. That list is a separate check.

## Acceptance

- A player-provided name is trimmed at both ends. The kept name is not empty, is at most 24 characters, and contains only letters, digits, spaces, hyphens, and apostrophes.
- `Bob's Stronghold` passes that check. A hyphenated name passes it. A name with a character outside that set fails it. A name that is empty after the trim fails it.
- A kept player-provided name is at most 24 characters.
- The API rejects a company name or a stronghold name that is not valid. The game patches that name through the API.
- A new company has an empty name. That empty name is valid until the game requires a company name. Once a name is required, it stays required.
- By the time the company reaches Dragongate, including by portal, the ability to set the company name has been unlocked.
- Dragongate is not locked by a missing company name. Arriving at Dragongate sets a default name when the company has none. After arriving at Dragongate, the company name exists. Later stories can rely on that name being available. The company has a name before it leaves through Dragongate.
- The API rejects a patch that sets the company name to empty.
- This story introduces a company-name page. A name panel at the company stronghold opens that page. The player names the company there, and the game patches that name through the API. The page may check the rules itself. That check is a convenience, and it uses the same check as the other player-provided names.
- The stronghold name page accepts letters, digits, spaces, hyphens, and apostrophes. Enter keeps a name the API accepts. The page may check the rules itself. That check is a convenience. The API's validation is the one that matters.
- A companion name is not a player-provided name. Adding a companion still uses the game's fixed list of companion names.

## Implementation notes

- The stronghold name page today types letters, digits, and spaces. Hyphen and apostrophe are not typed there yet.
- `POST /strongholds` and `PATCH /strongholds/:id` today check a stronghold name with the companion-name letters, spaces, and hyphens. Digits and apostrophes fail that check.
- A new company today stores an empty `companyName`. The game creates a company with that empty name. `PATCH /companies/:id` today accepts `playerTitle` and `captainLocation`.
- The short-term name panel is at the company stronghold. The exact place does not matter.
- An NPC with a desk in the stronghold, who lets the player name things, is later work. This story does not add that NPC.
- The exact moment the ability to set the company name unlocks does not matter. It is already unlocked when the company reaches Dragongate, including by portal. A company name is not useful until the company has companions.
- The default name set on arrival at Dragongate does not matter. After arriving at Dragongate, the company name exists, so later stories can rely on it being available. The company needs a name before leaving through Dragongate, because that is when a world may start allowing more than one company.
