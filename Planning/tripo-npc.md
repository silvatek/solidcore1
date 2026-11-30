# Tripo NPC

Status: New

## Story

The player meets one NPC, `ASolidNpc2`, whose body is a Tripo H2.5 character. The skeleton is the Unreal Mannequin, and the NPC plays `MM_Idle`. `ASolidNpc2` is the name for the moment. `ASolidNpc`, the MakeHuman figure, stays. That approach is not working out at the moment, and this story does not remove it. `ASolidNpc2` stands in the same place as `ASolidNpc`, and faces north. `NPC_MODEL_VERSION` 1 shows `ASolidNpc`. `NPC_MODEL_VERSION` 2 shows `ASolidNpc2`. The Credits page attributes Tripo. The project is non-commercial. The lines are:

```
Tripo character  Tripo
  Free plan, public output
  https://studio.tripo3d.ai/
```

## Acceptance

Not written yet.

## Implementation notes

Outline from the chat, to discuss before this is Ready. These are not acceptance criteria.

- The body is Tripo H2.5, the version a free account can download. That generator can emit quads from 500 to 50,000 faces. The chat settled that this game does not need a high-poly model.
- The rig is Tripo's UE5 Mannequin preset. This story plays `MM_Idle`, the Manny idle on `SK_Mannequin`. The other template clips are not this story. Mixamo was discussed and is not this character. `Content/Characters` does not contain the mannequin clips. `MM_Idle` lives in the Third Person template at `Content/Characters/Mannequins/Animations/Manny/MM_Idle`.
- The captain in the world stays on `SK_Viking`. Companions stay on the generated body. This outline is the NPC.
- `ASolidNpc` is the MakeHuman import at `/Game/Characters/MH2/mh21`, standing ten metres south of the Dragongate mark, facing north. That yaw is `ASolidNpc::FacesCaptainYawDeg`, 0. `ASolidNpc2` stands on that same spot and faces north. `NPC_MODEL_VERSION` is a compile-time constant. 1 shows `ASolidNpc`. 2 shows `ASolidNpc2`. Nothing in the tree has that name yet.
- [basic-npcs.md](basic-npcs.md) is a separate story. Its acceptance is not written.
- The project is non-commercial. The Credits page attributes Tripo, because that costs nothing. The lines are added in `SolidCredits::CollectLines`, with the Fab assets: `Tripo character  Tripo`, then `Free plan, public output`, then `https://studio.tripo3d.ai/`.
