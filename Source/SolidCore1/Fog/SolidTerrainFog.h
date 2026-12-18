#pragma once

#include "CoreMinimal.h"

class AActor;
class AExponentialHeightFog;
class UMaterialInterface;
class USolidTerrainMap;
class UStaticMesh;
class UStaticMeshComponent;
class UObject;
class UWorld;

/**
 * Exploration fog-of-war helpers: distance bands, trail sampling, overlay mesh build,
 * materials, and (legacy) height-fog control.
 *
 * Visual FoW is world-space boundary curtains on fog=0 | fog>0 edges — not height fog
 * and not a dense lattice of volume cells.
 */
namespace SolidTerrainFog
{
	/** Points closer than this to origin (init) or player trail (runtime) are fully clear. */
	constexpr float ClearRadiusMeters = 25.f;
	/** Half fog starts at this distance from origin on the initial map fill. */
	constexpr float HalfFogStartMeters = 25.f;
	/** Full fog beyond this distance from origin on the initial map fill. */
	constexpr float FullFogStartMeters = 50.f;
	/** Samples at or below this count as clear (fog=0 side of a boundary). */
	constexpr float ClearFogEpsilon = 0.05f;
	/**
	 * Both curtains rise this far from the ground they stand on (cm). Above Eagle Sight,
	 * the tallest camera. The sheet is the same quads at any height.
	 */
	constexpr float InnerCurtainHeightCm = 600000.f;
	/** Outer half|full curtain (cm). Same height as the inner curtain. */
	constexpr float OuterCurtainHeightCm = 600000.f;
	/** Isocontour between half fog (0.5) and full fog (1.0). */
	constexpr float HalfFullFogThreshold = 0.75f;

	FORCEINLINE float MetersToCm(float Meters) { return Meters * 100.f; }

	/** Initial exploration fog from distance to world origin (meters). */
	float FogFromDistanceMeters(float DistM);

	struct FMeshBuildParams
	{
		FIntPoint ChunkCoord = FIntPoint::ZeroValue;
		float ChunkWorldSize = 6400.f;
		/** Cells along one chunk edge. 32 on the default 64 m chunk is the 2 m terrain grid. */
		int32 FogQuadsPerSide = 32;
		float VolumeHeightCm = OuterCurtainHeightCm;
		float VolumeHeightHalfCm = InnerCurtainHeightCm;
		float CollisionHeightBias = 0.f;
		bool bEmitInnerCurtain = true;
		bool bEmitOuterCurtain = true;
	};

	struct FHeightFogStyle
	{
		float DensityAtHalf = 0.12f;
		float DensityAtFull = 0.35f;
		float MaxOpacityAtHalf = 0.75f;
		float MaxOpacityAtFull = 0.95f;
		FLinearColor MistColor = FLinearColor(0.72f, 0.78f, 0.82f);
	};

	UMaterialInterface* CreateVolumeMaterial(
		UObject* Outer,
		const FLinearColor& Color,
		float Opacity,
		const TCHAR* DebugName);

	UMaterialInterface* CreateHalfMaterial(UObject* Outer);
	UMaterialInterface* CreateFullMaterial(UObject* Outer);
	/** Translucent white curtain at the half→full fog boundary (~50m). */
	UMaterialInterface* CreateOuterMaterial(UObject* Outer);

	void ConfigureOverlayComponent(UStaticMeshComponent* Mesh, bool bWriteDepth = false);

	/**
	 * Build a non-colliding fog overlay mesh: marching-squares isocontour curtains
	 * at fog≈0 | fog>0 and at fog 0.5 | fog 1.0 (white outer ring).
	 */
	UStaticMesh* BuildChunkFogMesh(
		UObject* Outer,
		const USolidTerrainMap* TerrainMap,
		const FMeshBuildParams& Params,
		UMaterialInterface* HalfMaterial,
		UMaterialInterface* FullMaterial,
		UMaterialInterface* OuterMaterial = nullptr);

	/** Legacy height-fog amount: max TerrainPoint.Fog on a pawn-centered ring (no camera). */
	float SampleMistAmountAround(const USolidTerrainMap* Map, const FVector& WorldLocation);

	void SilenceHeightFog(UWorld* World);
	AExponentialHeightFog* EnsureHeightFog(UWorld* World, AActor* Owner, const FLinearColor& MistColor);
	void ApplyHeightFogAmount(AExponentialHeightFog* FogActor, float Amount, const FHeightFogStyle& Style);
}
