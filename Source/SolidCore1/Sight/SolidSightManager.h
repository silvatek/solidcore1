#pragma once

#include "CoreMinimal.h"
#include "Tickable.h"
#include "SolidSightManager.generated.h"

class UWorld;
class UInputComponent;
class APlayerController;
class ASolidCharacter;

/**
 * Sight input outside the Captain. F9 and the right stick click cycle sight.
 * The mouse wheel zooms. Outside True Sight the right stick, the right mouse button, and script look.
 * The game mode owns this manager.
 */
UCLASS()
class SOLIDCORE1_API USolidSightManager : public UObject, public FTickableGameObject
{
	GENERATED_BODY()

public:
	~USolidSightManager();

	/** Binds F9 and the right stick click on this manager. */
	void BindInput(UWorld* LiveWorld);
	void UnbindInput();
	/** F9. Cycles the sights the game mode allows. */
	void ToggleSightFromInput();
	/** Mouse wheel. Zooms, or scrolls the squad builder, or turns arranged furniture. */
	void Zoom(float Axis);
	/** Right stick. Looks while the sight is not True Sight. */
	void LookFromStick(float Axis);
	/** Right mouse button. Looks while the sight is not True Sight. */
	void LookFromPointer();
	/** Script look. Applies while the sight is not True Sight. */
	void ApplyScriptLook(ASolidCharacter* Captain, FVector2D LookAxis);

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableWhenPaused() const override;
	virtual bool IsTickableInEditor() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

private:
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UInputComponent> Input;
	TWeakObjectPtr<APlayerController> InputOwner;
	uint64 LastStickLookFrame = 0;
};
