# Squad-builder drag

Status: New

## Story

A developer moves squad-builder drag onto the UI Manager. Press and Release go to the manager. The manager uses the squad builder's `SelectAt`. The manager keeps the held drag between the press and the release. `SelectAt` does not keep that drag.

## Acceptance

- Squad-builder Press and Release go to the UI Manager.
- The manager uses the squad builder's `SelectAt`.
- The manager keeps the held drag between the press and the release.
- `SelectAt` does not keep the held drag.

## Implementation notes

`SelectAt` has no place to keep the held drag between the press and the release. The UI Manager keeps that drag.
