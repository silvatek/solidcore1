#pragma once

#include "CoreMinimal.h"
#include "SolidSight.h"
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
	ESolidSight GetSight() const { return Sight; }
	bool IsTrueSight() const { return SolidSight::IsTrueSight(Sight); }
	bool IsFalconSight() const { return SolidSight::IsFalconSight(Sight); }
	bool IsEagleSight() const { return SolidSight::IsEagleSight(Sight); }
	void SetSight(ESolidSight NewSight) { Sight = NewSight; }
	void ClearTerrainLift() { CameraTerrainLiftCm = 0.f; }
	float GetUserZoomArmLength() const { return UserZoomArmLength; }
	float GetCameraZoomMin() const { return CameraZoomMin; }
	float GetCameraZoomMax() const { return CameraZoomMax; }
	void SetUserZoomArmLength(float ArmCm);
	void ApplyWheelZoom(float Axis);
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
	/** Squad camera, unless the open panel freezes camera movement. */
	void UpdateSquadCameraFraming(ASolidCharacter* Captain, float DeltaTime);
	/** Raven sight. Frame the captain and the companions who are out. */
	void FrameRavenSquad(ASolidCharacter* Captain, float DeltaTime);
	/** Terrain clamp, unless the open panel freezes camera movement. */
	void ClampCameraAboveTerrain(ASolidCharacter* Captain, float DeltaTime);
	void ApplyTrueSightCamera(ASolidCharacter* Captain);
	void ApplyRavenSightCamera(ASolidCharacter* Captain);
	void ApplyFalconSightCamera(ASolidCharacter* Captain);
	void ApplyEagleSightCamera(ASolidCharacter* Captain, float DeltaSeconds);
	/** Falcon Sight. The view stays on the captain. */
	void AimFalconAtCaptain(ASolidCharacter* Captain);
	/** Drop the eagle camera when another sight is on. */
	void HideEagleSight(ASolidCharacter* Captain);
	void ShowEagleSea(ASolidCharacter* Captain, const FVector2D& WorldMin, const FVector2D& WorldMax);

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableWhenPaused() const override;
	virtual bool IsTickableInEditor() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

	/** When true, camera frames the Squad (Captain + Companions currently in the world). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing")
	bool bFrameCompanions = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing", meta = (ClampMin = "200.0"))
	float FramingMinArmLength = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing", meta = (ClampMin = "400.0"))
	float FramingMaxArmLength = 4000.f;

	/** Extra world centimeters outside the projected Squad extents. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing", meta = (ClampMin = "0.0"))
	float FramingPadding = 280.f;

	/** A companion farther than this is left out of the frame. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing", meta = (ClampMin = "200.0"))
	float FramingMaxMemberCm = 2500.f;

	/** Zoom-out speed when the Squad needs a wider shot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing", meta = (ClampMin = "0.1"))
	float FramingZoomOutSpeed = 8.f;

	/** Zoom-in speed (kept low so terrain boom-collision / brief gaps do not pop Companions out). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing", meta = (ClampMin = "0.1"))
	float FramingZoomInSpeed = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing", meta = (ClampMin = "0.1"))
	float FramingOffsetInterpSpeed = 6.f;

	/**
	 * Spring-arm collision against hills collapses TargetArmLength and clips Companions.
	 * When true, collision probes are disabled while any Companion is in the Squad frame.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing")
	bool bDisableBoomCollisionWhileFraming = true;

	/** Assumed viewport aspect when computing horizontal FOV fit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing", meta = (ClampMin = "1.0"))
	float FramingAspectRatio = 16.f / 9.f;

	/**
	 * When true, Squad framing may lengthen the boom past zoom.
	 * When false (default), mouse-wheel zoom fully controls arm length; framing only recenters.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Framing")
	bool bFramingCanOverrideZoom = false;

	/** Minimum camera height above sampled terrain surface (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Terrain", meta = (ClampMin = "0.0"))
	float CameraTerrainClearance = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Terrain", meta = (ClampMin = "0.1"))
	float CameraTerrainLiftSpeed = 10.f;

	/** Hard cap on terrain lift so hill samples cannot fling the boom (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Terrain", meta = (ClampMin = "0.0"))
	float CameraTerrainLiftMax = 280.f;

	/** Player-chosen boom length (cm); mouse wheel adjusts this. Framing may only pull farther out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Zoom", meta = (ClampMin = "100.0"))
	float UserZoomArmLength = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Zoom", meta = (ClampMin = "100.0"))
	float CameraZoomMin = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Zoom", meta = (ClampMin = "300.0"))
	float CameraZoomMax = 2000.f;

	/** Arm cm change per mouse-wheel notch (MouseWheelAxis is typically ±1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Zoom", meta = (ClampMin = "1.0"))
	float CameraZoomStep = 80.f;

private:
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UInputComponent> Input;
	TWeakObjectPtr<APlayerController> InputOwner;
	uint64 LastStickLookFrame = 0;
	/** True sight until an event enables raven sight. */
	ESolidSight Sight = ESolidSight::True;
	/** Smoothed world-Z lift applied via spring-arm SocketOffset (keeps camera above terrain). */
	float CameraTerrainLiftCm = 0.f;
};
