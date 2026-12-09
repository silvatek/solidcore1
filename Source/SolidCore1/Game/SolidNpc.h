#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SolidNpc.generated.h"

class UAnimSequence;
class UIKRetargeter;
class UIKRigDefinition;
class UPoseableMeshComponent;
class USkeletalMesh;

/** One chain the Viking idle retargets onto the figure. */
struct FSolidNpcRetargetChain
{
	const TCHAR* Name;
	const TCHAR* StartBone;
	const TCHAR* EndBone;
};

/**
 * The MakeHuman person.
 * The mesh is the solidnpc import, at the scale that import wrote.
 * The Viking idle is retargeted onto the spine, both arms, both legs, and the head.
 */
UCLASS()
class SOLIDCORE1_API ASolidNpc : public AActor
{
	GENERATED_BODY()

public:
	ASolidNpc();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Choose the figure BuildVisuals loads. A null path keeps the center figure. */
	void UseFigure(const TCHAR* MeshPath);

	/** Load the chosen figure onto the body. */
	void BuildVisuals();

	/** Skeletal mesh imported from Content/Characters/MH3/solidnpc.fbx. */
	static const TCHAR* FigureMeshPath;

	/** The shorter figure, on the captain's left. */
	static const TCHAR* LeftFigureMeshPath;

	/** The MakeHuman 2 figure, on the captain's right. */
	static const TCHAR* RightFigureMeshPath;

	/** Ten metres. South of the Dragongate mark is negative Y. */
	static constexpr float SouthOfDragongateCm = 1000.f;

	/**
	 * One point eight metres. World +X is west, so the captain's left,
	 * facing south, is negative X.
	 */
	static constexpr float BesideTheStandCm = 180.f;

	/**
	 * Actor yaw. The MakeHuman mesh looks along +Y, so 0 turns that face north,
	 * toward a captain standing on the north side of this spot.
	 */
	static constexpr float FacesCaptainYawDeg = 0.f;

	/** The stand, ten metres south of the mark. */
	static FVector2D Place(const FVector2D& MarkXY)
	{
		return FVector2D(MarkXY.X, MarkXY.Y - SouthOfDragongateCm);
	}

	/** East of the stand. The captain, facing south, sees this person on the left. */
	static FVector2D PlaceOnCaptainLeft(const FVector2D& MarkXY)
	{
		const FVector2D Stand = Place(MarkXY);
		return FVector2D(Stand.X - BesideTheStandCm, Stand.Y);
	}

	/** West of the stand. The captain, facing south, sees this person on the right. */
	static FVector2D PlaceOnCaptainRight(const FVector2D& MarkXY)
	{
		const FVector2D Stand = Place(MarkXY);
		return FVector2D(Stand.X + BesideTheStandCm, Stand.Y);
	}

	/** Spine, both arms, both legs, and the head. */
	static constexpr int32 RetargetChainCount = 6;

	static const FSolidNpcRetargetChain& RetargetChain(int32 Index);

	/**
	 * An IK rig whose chains are the six retarget chains.
	 * A MakeHuman skeleton is rooted at the pelvis. A MakeHuman 2 skeleton is rooted at root.
	 */
	static UIKRigDefinition* MakeRetargetRig(USkeletalMesh* Mesh);

#if WITH_EDITOR
	/**
	 * Retarget the Viking idle onto the figure.
	 * All six chains copy rotation with match scaled chain.
	 * Pelvis translation stays on the figure's standing pose.
	 */
	static UIKRetargeter* MakeIdleRetargeter(USkeletalMesh* Viking, USkeletalMesh* Figure);
#endif

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Npc")
	TObjectPtr<UPoseableMeshComponent> Body;

	const TCHAR* FigureMesh = nullptr;

	/** Eyes and clothes on the MakeHuman 2 figure. They follow the body's pose. */
	UPROPERTY()
	TArray<TObjectPtr<UPoseableMeshComponent>> WornMeshes;

	void WearMakeHuman2Clothes();

	/** The MakeHuman 2 mesh is centred on the actor. Raise it so the lowest vertex is on the ground. */
	void StandMakeHuman2OnTheGround();

#if WITH_EDITOR
	void CopyPoseToWornMeshes();

	bool ApplyRetargetedIdle(
		UPoseableMeshComponent* BodyMesh,
		USkeletalMesh* Figure,
		UAnimSequence* Idle,
		float TimeSeconds);
#endif
};
