#include "SolidTerrainChunk.h"
#include "SolidQuadSplit.h"
#include "SolidTerrainFog.h"
#include "SolidTerrainMap.h"
#include "SolidTerrainNoise.h"
#include "SolidCore1.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "Components/StaticMeshComponent.h"
#if WITH_EDITOR
#include "StaticMeshCompiler.h"
#endif

namespace SolidTerrainChunkPrivate
{
	static void ConfigureCollision(UStaticMeshComponent* Mesh)
	{
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Mesh->SetCollisionObjectType(ECC_WorldStatic);
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Mesh->SetCollisionResponseToAllChannels(ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
		Mesh->SetGenerateOverlapEvents(false);
	}

	static UStaticMesh* BuildRuntimeMesh(
		UObject* Outer,
		const TArray<FVector>& Positions,
		const TArray<FVector>& Normals,
		const TArray<FVector>& Tangents,
		const TArray<FVector2D>& UVs,
		const TArray<FLinearColor>& Colors,
		const TArray<FLinearColor>& CornerColors,
		const TArray<int32>& Triangles,
		const TArray<UMaterialInterface*>& Materials,
		const TArray<int32>& TriMaterialIndices,
		bool bBuildCollision)
	{
		if (Positions.Num() == 0 || Triangles.Num() < 3 || Materials.Num() == 0)
		{
			return nullptr;
		}

		FMeshDescription MeshDescription;
		FStaticMeshAttributes Attributes(MeshDescription);
		Attributes.Register();

		TVertexAttributesRef<FVector3f> VertexPositions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> InstanceNormals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> InstanceTangents = Attributes.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> InstanceBinormalSigns = Attributes.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector2f> InstanceUVs = Attributes.GetVertexInstanceUVs();
		TVertexInstanceAttributesRef<FVector4f> InstanceColors = Attributes.GetVertexInstanceColors();
		TPolygonGroupAttributesRef<FName> PolygonGroupNames = Attributes.GetPolygonGroupMaterialSlotNames();

		InstanceUVs.SetNumChannels(1);

		TArray<FPolygonGroupID> PolygonGroups;
		PolygonGroups.Reserve(Materials.Num());
		for (int32 MatIndex = 0; MatIndex < Materials.Num(); ++MatIndex)
		{
			const FPolygonGroupID PolygonGroupID = MeshDescription.CreatePolygonGroup();
			PolygonGroupNames[PolygonGroupID] = FName(*FString::Printf(TEXT("Slot%d"), MatIndex));
			PolygonGroups.Add(PolygonGroupID);
		}

		TArray<FVertexID> VertexIDs;
		VertexIDs.Reserve(Positions.Num());
		for (const FVector& Position : Positions)
		{
			const FVertexID VertexID = MeshDescription.CreateVertex();
			VertexPositions[VertexID] = FVector3f(Position);
			VertexIDs.Add(VertexID);
		}

		const int32 TriCount = Triangles.Num() / 3;
		for (int32 TriIndex = 0; TriIndex < TriCount; ++TriIndex)
		{
			const int32 I0 = Triangles[TriIndex * 3 + 0];
			const int32 I1 = Triangles[TriIndex * 3 + 1];
			const int32 I2 = Triangles[TriIndex * 3 + 2];
			const int32 MatIndex = TriMaterialIndices.IsValidIndex(TriIndex)
				? FMath::Clamp(TriMaterialIndices[TriIndex], 0, PolygonGroups.Num() - 1)
				: 0;

			TArray<FVertexInstanceID, TInlineAllocator<3>> InstanceIDs;
			const int32 CornerIndices[3] = { I0, I1, I2 };
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				const int32 VertIndex = CornerIndices[Corner];
				const FVertexInstanceID InstanceID = MeshDescription.CreateVertexInstance(VertexIDs[VertIndex]);
				InstanceNormals[InstanceID] = FVector3f(Normals[VertIndex]);
				InstanceTangents[InstanceID] = FVector3f(Tangents[VertIndex]);
				InstanceBinormalSigns[InstanceID] = 1.f;
				InstanceUVs.Set(InstanceID, 0, FVector2f(UVs.IsValidIndex(VertIndex) ? UVs[VertIndex] : FVector2D::ZeroVector));
				const int32 CornerColorIndex = TriIndex * 3 + Corner;
				const FLinearColor InstanceColor = CornerColors.IsValidIndex(CornerColorIndex)
					? CornerColors[CornerColorIndex]
					: (Colors.IsValidIndex(VertIndex) ? Colors[VertIndex] : FLinearColor::White);
				InstanceColors[InstanceID] = FVector4f(InstanceColor);
				InstanceIDs.Add(InstanceID);
			}

			MeshDescription.CreatePolygon(PolygonGroups[MatIndex], InstanceIDs);
		}

		UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer, NAME_None, RF_Transient);
		Mesh->bAllowCPUAccess = true;
		Mesh->NeverStream = true;
#if WITH_EDITORONLY_DATA
		{
			FMeshNaniteSettings NaniteSettings = Mesh->GetNaniteSettings();
			NaniteSettings.bEnabled = false;
			Mesh->SetNaniteSettings(NaniteSettings);
		}
#endif

		TArray<FStaticMaterial> StaticMaterials;
		StaticMaterials.Reserve(Materials.Num());
		for (int32 MatIndex = 0; MatIndex < Materials.Num(); ++MatIndex)
		{
			const FName SlotName(*FString::Printf(TEXT("Slot%d"), MatIndex));
			FStaticMaterial Slot(Materials[MatIndex], SlotName);
			Slot.ImportedMaterialSlotName = SlotName;
			StaticMaterials.Add(Slot);
		}
		Mesh->SetStaticMaterials(StaticMaterials);

		UStaticMesh::FBuildMeshDescriptionsParams BuildParams;
		BuildParams.bBuildSimpleCollision = false;
		// Fog overlays skip collision — fast build avoids the expensive path.
		BuildParams.bFastBuild = !bBuildCollision;
#if !WITH_EDITOR
		// The Game target can only build a mesh on the fast path.
		BuildParams.bFastBuild = true;
#endif
		BuildParams.bAllowCpuAccess = bBuildCollision;
		BuildParams.bCommitMeshDescription = true;
		BuildParams.bMarkPackageDirty = false;

		const TArray<const FMeshDescription*> Descriptions = { &MeshDescription };
		if (!Mesh->BuildFromMeshDescriptions(Descriptions, BuildParams))
		{
			return nullptr;
		}

#if WITH_EDITOR
		// The full build fills the corner-colour buffer and leaves it unmarked,
		// so the GPU keeps the default white. Mark that buffer and upload it.
		if (Mesh->IsCompiling())
		{
			UStaticMesh* const Compiling[] = { Mesh };
			FStaticMeshCompilingManager::Get().FinishCompilation(Compiling);
		}
		if (FStaticMeshRenderData* RenderData = Mesh->GetRenderData())
		{
			bool bUploadColors = false;
			for (FStaticMeshLODResources& LOD : RenderData->LODResources)
			{
				if (LOD.VertexBuffers.ColorVertexBuffer.GetNumVertices() > 0 && !LOD.bHasColorVertexData)
				{
					LOD.bHasColorVertexData = true;
					bUploadColors = true;
				}
			}
			if (bUploadColors)
			{
				Mesh->ReleaseResources();
				Mesh->ReleaseResourcesFence.Wait();
				Mesh->InitResources();
			}
		}
#endif

#if WITH_EDITORONLY_DATA
		{
			FMeshNaniteSettings NaniteSettings = Mesh->GetNaniteSettings();
			NaniteSettings.bEnabled = false;
			Mesh->SetNaniteSettings(NaniteSettings);
		}
#endif

		if (bBuildCollision)
		{
			if (!Mesh->GetBodySetup())
			{
				Mesh->CreateBodySetup();
			}
			if (UBodySetup* BodySetup = Mesh->GetBodySetup())
			{
				BodySetup->CollisionTraceFlag = CTF_UseComplexAsSimple;
				BodySetup->bDoubleSidedGeometry = true;
				BodySetup->InvalidatePhysicsData();
				BodySetup->CreatePhysicsMeshes();
			}
		}

		return Mesh;
	}
}

ASolidTerrainChunk::ASolidTerrainChunk()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);

	FogMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FogMeshComponent"));
	FogMeshComponent->SetupAttachment(MeshComponent);
	FogOuterMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FogOuterMeshComponent"));
	FogOuterMeshComponent->SetupAttachment(MeshComponent);

	SolidTerrainChunkPrivate::ConfigureCollision(MeshComponent);
	SolidTerrainFog::ConfigureOverlayComponent(FogMeshComponent);
	SolidTerrainFog::ConfigureOverlayComponent(FogOuterMeshComponent, true);
	MeshComponent->SetCastShadow(true);
	MeshComponent->SetVisibility(true);
	MeshComponent->SetHiddenInGame(false);
	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->bUseAsOccluder = false;
	MeshComponent->bTreatAsBackgroundForOcclusion = true;
	MeshComponent->LDMaxDrawDistance = 0.f;
	MeshComponent->bAllowCullDistanceVolume = false;
	MeshComponent->SetCanEverAffectNavigation(false);
}

void ASolidTerrainChunk::BuildChunk(
	FIntPoint InChunkCoord,
	float InChunkWorldSize,
	int32 InQuadsPerSide,
	int32 InSeed,
	float InFrequencyScale,
	float InAmplitude,
	float InBaseHeight,
	float InCollisionHeightBias,
	UMaterialInterface* FallbackMaterial,
	UMaterialInterface* FogHalfMaterial,
	UMaterialInterface* FogFullMaterial,
	UMaterialInterface* FogOuterMaterial,
	const USolidTerrainMap* TerrainMap,
	const TMap<ESolidBiome, UMaterialInterface*>* BiomeMaterials,
	int32 InFogQuadsPerSide,
	float InFogVolumeHeightCm,
	float InFogVolumeHeightHalfCm)
{
	ChunkCoord = InChunkCoord;
	InQuadsPerSide = FMath::Clamp(InQuadsPerSide, 1, 256);
	InChunkWorldSize = FMath::Max(InChunkWorldSize, 100.f);
	InCollisionHeightBias = FMath::Max(InCollisionHeightBias, 0.f);
	CachedChunkWorldSize = InChunkWorldSize;
	CachedCollisionHeightBias = InCollisionHeightBias;
	CachedFogQuadsPerSide = FMath::Clamp(InFogQuadsPerSide, 1, 64);
	CachedFogVolumeHeightCm = FMath::Max(InFogVolumeHeightCm, 200.f);
	CachedFogVolumeHeightHalfCm = FMath::Max(InFogVolumeHeightHalfCm, 200.f);

	const int32 VertsPerSide = InQuadsPerSide + 1;
	const float Step = InChunkWorldSize / static_cast<float>(InQuadsPerSide);
	const float OriginX = static_cast<float>(InChunkCoord.X) * InChunkWorldSize;
	const float OriginY = static_cast<float>(InChunkCoord.Y) * InChunkWorldSize;

	SetActorLocation(FVector(OriginX, OriginY, 0.f));

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector> Tangents;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<int32> Triangles;

	Positions.Reserve(VertsPerSide * VertsPerSide);
	Normals.Reserve(VertsPerSide * VertsPerSide);
	Tangents.Reserve(VertsPerSide * VertsPerSide);
	UVs.Reserve(VertsPerSide * VertsPerSide);
	Colors.Reserve(VertsPerSide * VertsPerSide);
	Triangles.Reserve(InQuadsPerSide * InQuadsPerSide * FSolidQuadTriangles::Capacity * 3);

	TArray<float> Heights;
	Heights.SetNumUninitialized(VertsPerSide * VertsPerSide);

	const bool bUseBiomeMaterials = TerrainMap && TerrainMap->IsBuilt() && BiomeMaterials != nullptr;
	TArray<ESolidBiome> VertexBiomes;
	if (bUseBiomeMaterials)
	{
		VertexBiomes.SetNumUninitialized(VertsPerSide * VertsPerSide);
	}

	float MinZ = TNumericLimits<float>::Max();
	float MaxZ = TNumericLimits<float>::Lowest();

	for (int32 Y = 0; Y < VertsPerSide; ++Y)
	{
		for (int32 X = 0; X < VertsPerSide; ++X)
		{
			const float WorldX = OriginX + static_cast<float>(X) * Step;
			const float WorldY = OriginY + static_cast<float>(Y) * Step;
			const float Height = (TerrainMap && TerrainMap->IsBuilt())
				? TerrainMap->SampleHeight(WorldX, WorldY)
				: SolidTerrainNoise::SampleHeight(
					WorldX, WorldY, InSeed, InFrequencyScale, InAmplitude, InBaseHeight);
			Heights[Y * VertsPerSide + X] = Height;
			if (bUseBiomeMaterials)
			{
				VertexBiomes[Y * VertsPerSide + X] = TerrainMap->SamplePoint(WorldX, WorldY).Biome;
			}

			const float SurfaceZ = Height + InCollisionHeightBias;
			MinZ = FMath::Min(MinZ, SurfaceZ);
			MaxZ = FMath::Max(MaxZ, SurfaceZ);

			Positions.Add(FVector(static_cast<float>(X) * Step, static_cast<float>(Y) * Step, SurfaceZ));

			const float GrassTone = SolidTerrainNoise::SampleGrassTone(WorldX, WorldY, InSeed);
			const float UVScale = 0.01f;
			UVs.Add(FVector2D(WorldX * UVScale, WorldY * UVScale));

			const float HeightT = FMath::Clamp((Height - InBaseHeight) / FMath::Max(InAmplitude, 1.f), 0.f, 1.f);
			const FLinearColor DarkGrass(0.04f, 0.10f, 0.02f);
			const FLinearColor MidGrass(0.30f, 0.52f, 0.12f);
			const FLinearColor DryGrass(0.36f, 0.38f, 0.12f);
			const float Speckle = FMath::SmoothStep(0.30f, 0.70f, GrassTone);
			FLinearColor Grass = FLinearColor::LerpUsingHSV(DarkGrass, MidGrass, Speckle);
			Grass = FLinearColor::LerpUsingHSV(Grass, DryGrass, HeightT * 0.30f);
			Colors.Add(Grass);
		}
	}

	auto SampleSurfaceAt = [&](int32 X, int32 Y) -> float
	{
		X = FMath::Clamp(X, 0, InQuadsPerSide);
		Y = FMath::Clamp(Y, 0, InQuadsPerSide);
		return Heights[Y * VertsPerSide + X] + InCollisionHeightBias;
	};

	for (int32 Y = 0; Y < VertsPerSide; ++Y)
	{
		for (int32 X = 0; X < VertsPerSide; ++X)
		{
			const float HLft = SampleSurfaceAt(X - 1, Y);
			const float HRgt = SampleSurfaceAt(X + 1, Y);
			const float HDn = SampleSurfaceAt(X, Y - 1);
			const float HUp = SampleSurfaceAt(X, Y + 1);

			const FVector Normal = FVector(HLft - HRgt, HDn - HUp, Step * 2.f).GetSafeNormal();
			Normals.Add(Normal);

			FVector Tangent = FVector::CrossProduct(FVector::UpVector, Normal).GetSafeNormal();
			if (Tangent.IsNearlyZero())
			{
				Tangent = FVector::RightVector;
			}
			Tangents.Add(Tangent);
		}
	}

	TMap<ESolidBiome, int32> BiomeToSlot;
	TArray<UMaterialInterface*> Materials;
	TArray<int32> TriMatIndices;
	TArray<FLinearColor> CornerColors;
	TriMatIndices.Reserve(InQuadsPerSide * InQuadsPerSide * FSolidQuadTriangles::Capacity);
	CornerColors.Reserve(InQuadsPerSide * InQuadsPerSide * FSolidQuadTriangles::Capacity * 3);

	auto EnsureMaterialSlot = [&](const ESolidBiome Biome) -> int32
	{
		if (const int32* Existing = BiomeToSlot.Find(Biome))
		{
			return *Existing;
		}

		UMaterialInterface* Mat = nullptr;
		if (BiomeMaterials)
		{
			if (UMaterialInterface* const* Found = BiomeMaterials->Find(Biome))
			{
				Mat = *Found;
			}
		}
		if (!Mat)
		{
			Mat = FallbackMaterial;
		}

		const int32 Slot = Materials.Num();
		Materials.Add(Mat);
		BiomeToSlot.Add(Biome, Slot);
		return Slot;
	};

	TArray<int32> HorizontalMids;
	TArray<int32> VerticalMids;
	TArray<int32> Centres;
	HorizontalMids.Init(INDEX_NONE, VertsPerSide * InQuadsPerSide);
	VerticalMids.Init(INDEX_NONE, InQuadsPerSide * VertsPerSide);
	Centres.Init(INDEX_NONE, InQuadsPerSide * InQuadsPerSide);
	auto SharedMidpoint = [&](const int32 GridA, const int32 GridB, TArray<int32>& Slots, const int32 Slot) -> int32
	{
		if (Slots[Slot] != INDEX_NONE)
		{
			return Slots[Slot];
		}

		const int32 NewIndex = Positions.Num();
		Positions.Add((Positions[GridA] + Positions[GridB]) * 0.5f);
		Normals.Add((Normals[GridA] + Normals[GridB]).GetSafeNormal());
		FVector Tangent = (Tangents[GridA] + Tangents[GridB]).GetSafeNormal();
		if (Tangent.IsNearlyZero())
		{
			Tangent = FVector::RightVector;
		}
		Tangents.Add(Tangent);
		UVs.Add((UVs[GridA] + UVs[GridB]) * 0.5f);
		Colors.Add((Colors[GridA] + Colors[GridB]) * 0.5f);
		Slots[Slot] = NewIndex;
		return NewIndex;
	};
	auto SharedCentre = [&](const int32 QuadX, const int32 QuadY, const int32* Corners) -> int32
	{
		const int32 Slot = QuadY * InQuadsPerSide + QuadX;
		if (Centres[Slot] != INDEX_NONE)
		{
			return Centres[Slot];
		}

		FVector Position = FVector::ZeroVector;
		FVector Normal = FVector::ZeroVector;
		FVector TangentSum = FVector::ZeroVector;
		FVector2D UV = FVector2D::ZeroVector;
		FLinearColor Color = FLinearColor(0.f, 0.f, 0.f, 0.f);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const int32 Grid = Corners[Index];
			Position += Positions[Grid];
			Normal += Normals[Grid];
			TangentSum += Tangents[Grid];
			UV += UVs[Grid];
			Color += Colors[Grid];
		}
		const int32 NewIndex = Positions.Num();
		Positions.Add(Position * 0.25f);
		Normals.Add(Normal.GetSafeNormal());
		FVector Tangent = TangentSum.GetSafeNormal();
		if (Tangent.IsNearlyZero())
		{
			Tangent = FVector::RightVector;
		}
		Tangents.Add(Tangent);
		UVs.Add(UV * 0.25f);
		Colors.Add(Color * 0.25f);
		Centres[Slot] = NewIndex;
		return NewIndex;
	};
	auto VertexFor = [&](const int32 Corner, const int32 QuadX, const int32 QuadY, const int32* Corners) -> int32
	{
		if (Corner == FSolidQuadTriangle::Centre)
		{
			return SharedCentre(QuadX, QuadY, Corners);
		}
		int32 End0 = 0;
		int32 End1 = 0;
		if (!FSolidQuadTriangle::MidpointEnds(Corner, End0, End1))
		{
			return Corners[FMath::Clamp(Corner, 0, 3)];
		}

		const int32 GridA = Corners[End0];
		const int32 GridB = Corners[End1];
		if (End0 == 0 && End1 == 1)
		{
			return SharedMidpoint(GridA, GridB, HorizontalMids, QuadY * InQuadsPerSide + QuadX);
		}
		if (End0 == 2 && End1 == 3)
		{
			return SharedMidpoint(GridA, GridB, HorizontalMids, (QuadY + 1) * InQuadsPerSide + QuadX);
		}
		if (End0 == 0 && End1 == 2)
		{
			return SharedMidpoint(GridA, GridB, VerticalMids, QuadY * VertsPerSide + QuadX);
		}
		if (End0 == 1 && End1 == 3)
		{
			return SharedMidpoint(GridA, GridB, VerticalMids, QuadY * VertsPerSide + (QuadX + 1));
		}
		return Corners[0];
	};

	for (int32 Y = 0; Y < InQuadsPerSide; ++Y)
	{
		for (int32 X = 0; X < InQuadsPerSide; ++X)
		{
			const int32 I00 = Y * VertsPerSide + X;
			const int32 I10 = I00 + 1;
			const int32 I01 = I00 + VertsPerSide;
			const int32 I11 = I01 + 1;
			const int32 CornerVertex[4] = { I00, I10, I01, I11 };

			ESolidBiome Preferred = ESolidBiome::Grassland;
			ESolidBiome B00 = Preferred;
			ESolidBiome B10 = Preferred;
			ESolidBiome B01 = Preferred;
			ESolidBiome B11 = Preferred;
			if (bUseBiomeMaterials)
			{
				const float WorldX = OriginX + (static_cast<float>(X) + 0.5f) * Step;
				const float WorldY = OriginY + (static_cast<float>(Y) + 0.5f) * Step;
				Preferred = TerrainMap->SamplePoint(WorldX, WorldY).Biome;
				B00 = VertexBiomes[I00];
				B10 = VertexBiomes[I10];
				B01 = VertexBiomes[I01];
				B11 = VertexBiomes[I11];
			}
			ESolidBiome WestOfNorthWest = B11;
			ESolidBiome SouthWestOfNorthWest = B11;
			if (bUseBiomeMaterials && TerrainMap && TerrainMap->IsBuilt())
			{
				const int32 WestX = X + 2;
				if (WestX < VertsPerSide)
				{
					WestOfNorthWest = VertexBiomes[(Y + 1) * VertsPerSide + WestX];
					SouthWestOfNorthWest = VertexBiomes[Y * VertsPerSide + WestX];
				}
				else
				{
					const float WestWorldX = OriginX + static_cast<float>(WestX) * Step;
					WestOfNorthWest = TerrainMap->SamplePoint(
						WestWorldX, OriginY + static_cast<float>(Y + 1) * Step).Biome;
					SouthWestOfNorthWest = TerrainMap->SamplePoint(
						WestWorldX, OriginY + static_cast<float>(Y) * Step).Biome;
				}
			}
			const FSolidQuadTriangles Picked = FSolidQuadSplit::Of(FSolidQuadSplit::QuadSplit).Triangles(
				Preferred, B00, B10, B01, B11,
				WestOfNorthWest, SouthWestOfNorthWest);
			for (int32 TriangleIndex = 0; TriangleIndex < Picked.Count; ++TriangleIndex)
			{
				const FSolidQuadTriangle& Triangle = Picked.Triangles[TriangleIndex];
				const int32 V0 = VertexFor(Triangle.Corner0, X, Y, CornerVertex);
				const int32 V1 = VertexFor(Triangle.Corner1, X, Y, CornerVertex);
				const int32 V2 = VertexFor(Triangle.Corner2, X, Y, CornerVertex);
				Triangles.Add(V0);
				Triangles.Add(V1);
				Triangles.Add(V2);
				CornerColors.Add(Colors[V0]);
				CornerColors.Add(Colors[V1]);
				CornerColors.Add(Colors[V2]);
				TriMatIndices.Add(EnsureMaterialSlot(Triangle.Material));
			}
		}
	}

	if (Materials.Num() == 0)
	{
		Materials.Add(FallbackMaterial);
	}

	RuntimeStaticMesh = SolidTerrainChunkPrivate::BuildRuntimeMesh(
		this, Positions, Normals, Tangents, UVs, Colors, CornerColors, Triangles, Materials, TriMatIndices,
		/*bBuildCollision=*/true);

	MeshComponent->SetStaticMesh(nullptr);
	MeshComponent->SetStaticMesh(RuntimeStaticMesh);
	for (int32 MatIndex = 0; MatIndex < Materials.Num(); ++MatIndex)
	{
		if (Materials[MatIndex])
		{
			MeshComponent->SetMaterial(MatIndex, Materials[MatIndex]);
		}
	}
	SolidTerrainChunkPrivate::ConfigureCollision(MeshComponent);
	MeshComponent->BodyInstance.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	MeshComponent->BodyInstance.SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetVisibility(true);
	MeshComponent->SetHiddenInGame(false);
	MeshComponent->bUseAsOccluder = false;
	MeshComponent->UpdateBounds();
	MeshComponent->MarkRenderStateDirty();
	MeshComponent->RecreatePhysicsState();

	RebuildExplorationFog(
		FogHalfMaterial,
		FogFullMaterial,
		FogOuterMaterial,
		TerrainMap,
		CachedFogQuadsPerSide,
		CachedFogVolumeHeightCm,
		CachedFogVolumeHeightHalfCm);

	const int32 RenderTris = RuntimeStaticMesh ? RuntimeStaticMesh->GetNumTriangles(0) : 0;
	UE_LOG(LogSolid, Warning,
		TEXT("StaticMesh chunk (%d,%d) renderTris=%d actor=(%.0f,%.0f) Z=[%.0f,%.0f] materials=%d biomes=%d"),
		InChunkCoord.X, InChunkCoord.Y, RenderTris, OriginX, OriginY, MinZ, MaxZ,
		Materials.Num(), BiomeToSlot.Num());
}

void ASolidTerrainChunk::RebuildExplorationFog(
	UMaterialInterface* FogHalfMaterial,
	UMaterialInterface* FogFullMaterial,
	UMaterialInterface* FogOuterMaterial,
	const USolidTerrainMap* TerrainMap,
	int32 InFogQuadsPerSide,
	float InFogVolumeHeightCm,
	float InFogVolumeHeightHalfCm)
{
	CachedFogQuadsPerSide = FMath::Clamp(
		InFogQuadsPerSide > 0 ? InFogQuadsPerSide : CachedFogQuadsPerSide, 1, 64);
	CachedFogVolumeHeightCm = FMath::Max(
		InFogVolumeHeightCm > 0.f ? InFogVolumeHeightCm : CachedFogVolumeHeightCm, 200.f);
	CachedFogVolumeHeightHalfCm = FMath::Max(
		InFogVolumeHeightHalfCm > 0.f ? InFogVolumeHeightHalfCm : CachedFogVolumeHeightHalfCm, 200.f);

	SolidTerrainFog::FMeshBuildParams Params;
	Params.ChunkCoord = ChunkCoord;
	Params.ChunkWorldSize = CachedChunkWorldSize;
	Params.FogQuadsPerSide = CachedFogQuadsPerSide;
	Params.VolumeHeightCm = CachedFogVolumeHeightCm;
	Params.VolumeHeightHalfCm = CachedFogVolumeHeightHalfCm;
	Params.CollisionHeightBias = CachedCollisionHeightBias;

	auto AssignFogMesh = [&](
		UStaticMeshComponent* Component,
		TObjectPtr<UStaticMesh>& RuntimeMesh,
		UStaticMesh* Built,
		bool bWriteDepth)
	{
		Component->SetStaticMesh(nullptr);
		RuntimeMesh = Built;
		if (Built)
		{
			Component->SetStaticMesh(Built);
			const int32 NumMaterials = Built->GetStaticMaterials().Num();
			for (int32 MatIndex = 0; MatIndex < NumMaterials; ++MatIndex)
			{
				if (UMaterialInterface* Mat = Built->GetMaterial(MatIndex))
				{
					Component->SetMaterial(MatIndex, Mat);
				}
			}
			SolidTerrainFog::ConfigureOverlayComponent(Component, bWriteDepth);
			Component->SetVisibility(true);
			Component->SetHiddenInGame(false);
			Component->UpdateBounds();
			Component->MarkRenderStateDirty();
		}
		else
		{
			Component->SetVisibility(false);
		}
	};

	Params.bEmitInnerCurtain = true;
	Params.bEmitOuterCurtain = false;
	AssignFogMesh(
		FogMeshComponent,
		RuntimeFogStaticMesh,
		SolidTerrainFog::BuildChunkFogMesh(
			this, TerrainMap, Params, FogHalfMaterial, FogFullMaterial, nullptr),
		false);

	Params.bEmitInnerCurtain = false;
	Params.bEmitOuterCurtain = true;
	AssignFogMesh(
		FogOuterMeshComponent,
		RuntimeFogOuterStaticMesh,
		SolidTerrainFog::BuildChunkFogMesh(
			this, TerrainMap, Params, nullptr, nullptr, FogOuterMaterial),
		true);
}
