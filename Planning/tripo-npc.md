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

## Draft implementation plan

Draft. Not acceptance criteria. The product steps are for the coding agent on the Windows checkout. This cloud session keeps the story.

Product owner:

1. In Tripo Studio, generate one H2.5 character, rig it with the UE5 Mannequin preset, and export the FBX. A free account can download H2.5. The look of the character is this step.
2. Put that FBX in the project and say where it is.
3. Choose the compiled value of `NPC_MODEL_VERSION`: 1 shows the MakeHuman figure, 2 shows the Tripo figure.
4. If the engine install has no Third Person mannequin content, add that content pack so `MM_Idle` is on the machine.
5. After the build is on this checkout, play the stand ten metres south of the Dragongate mark. Say whether the figure, the idle, and the north facing are right.

Coding agent, after the FBX is in the tree and the compiled value is chosen:

1. Import the FBX to a skeletal mesh. Bring `MM_Idle` into the project from `Content/Characters/Mannequins/Animations/Manny/MM_Idle`. The clip is not in the tree.
2. Add `ASolidNpc2`. It loads that mesh, stands on `ASolidNpc::Place`, uses yaw `ASolidNpc::FacesCaptainYawDeg`, and loops `MM_Idle`. `ASolidNpc`, `mh21`, and the Viking idle retarget stay.
3. At the Dragongate spawn in `SolidGameMode`, `NPC_MODEL_VERSION` chooses the actor. 1 spawns `ASolidNpc`. 2 spawns `ASolidNpc2`. One spawn. The captain stays on `SK_Viking`. Companions stay on the generated body.
4. Add the three Tripo lines in `SolidCredits::CollectLines`.
5. Cover the place, the yaw, the constant, the clip, and the credit lines with tests. Bump the build id, build, test, and push `main`.

The coding agent does not generate the Tripo model, choose its look, choose the compiled value, or decide the story is done.
