#include "SolidGameMode.h"
#include "SolidBuildId.h"
#include "SolidCharacter.h"
#include "SolidContentPaths.h"
#include "UObject/SoftObjectPath.h"
#include "HUD/SolidHUD.h"
#include "SolidPlayerController.h"
#include "SolidCore1.h"
#include "Company/SolidCompanionCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "SolidBodyMesh.h"
#include "SolidBodyParams.h"
#include "BattlePlans/SolidBattlePlan.h"
#include "Company/SolidCompany.h"
#include "Company/SolidSquad.h"
#include "Terrain/SolidBridge.h"
#include "SolidGroundMove.h"
#include "Terrain/SolidTerrainMap.h"
#include "Terrain/SolidTerrainStreamer.h"
#include "Terrain/SolidWorldChart.h"
#include "Towns/SolidTowns.h"
#include "Menus/SolidDebugShot.h"
#include "Menus/SolidExit.h"
#include "Menus/SolidPortal.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "Towns/SolidBuilding.h"
#include "Towns/SolidWallgate.h"
#include "Towns/SolidTownBuildings.h"
#include "Towns/SolidTownSign.h"
#include "SolidNpc.h"
#include "Strongholds/SolidNameSign.h"
#include "Strongholds/SolidNameSigns.h"
#include "Towns/SolidTownSigns.h"
#include "Lairs/SolidLair.h"
#include "Lairs/SolidLairEntrance.h"
#include "Lairs/SolidLairInterior.h"
#include "Strongholds/Sites/SolidStrongholdSite.h"
#include "SolidTravel.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Strongholds/Actors/SolidStrongholdInterior.h"
#include "Strongholds/Furnishings/Actors/SolidFurnishing.h"
#include "Components/CapsuleComponent.h"
#include "Strongholds/Furnishings/SolidStrongholdGrid.h"
#include "Strongholds/SolidStronghold.h"
#include "Strongholds/Actors/SolidStrongholdExterior.h"
#include "Strongholds/Fortress/SolidFortress.h"
#include "SolidGameInstance.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Vegetation/SolidForage.h"
#include "Vegetation/SolidForagePile.h"
#include "Events/SolidEncounter.h"
#include "Events/SolidEncounters.h"
#include "Inventory/SolidItem.h"
#include "Vegetation/SolidForestTrees.h"
#include "Vegetation/SolidTree.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace
{
	TSoftObjectPtr<USkeletalMesh> ResolveFieldedMesh(USolidCompany* Company, const FSolidCompanion& Companion)
	{
		return Company
			? Company->GetMeshForCompanion(Companion)
			: TSoftObjectPtr<USkeletalMesh>();
	}

	void CopyBodyControls(ASolidCompanionCharacter* Companion, const FSolidCompanion* Record, const FString& DisplayName)
	{
		if (!Companion)
		{
			return;
		}
		FSolidBodyControls Controls = SolidBodyControls::FromSeed(
			FSolidBodyParams::FromSeed(SolidBodyMesh::SeedForName(DisplayName)));
		if (Record)
		{
			Controls.Height = Record->BodyHeight;
			Controls.Build = Record->BodyBuild;
			Controls.Gender = Record->BodyGender;
		}
		Companion->SetBodyControls(Controls.Height, Controls.Build, Controls.Gender);
	}

	ASolidCharacter* FindCaptain(UWorld* World)
	{
		APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		return Controller ? Cast<ASolidCharacter>(Controller->GetPawn()) : nullptr;
	}

	int32 TownIdForEvent(const TCHAR* EventName)
	{
		if (!EventName)
		{
			return INDEX_NONE;
		}
		for (int32 Index = 0; Index < SolidEvents::DefinitionCount; ++Index)
		{
			if (FCString::Strcmp(SolidEvents::StoryEvents[Index].Name, EventName) == 0)
			{
				return SolidEvents::StoryEvents[Index].Parameter;
			}
		}
		return INDEX_NONE;
	}
}

static_assert(
	ASolidGameMode::DefaultCompanionCount <= SolidEvents::RosterCount,
	"The default companion count cannot be larger than the event roster.");

ASolidGameMode::ASolidGameMode()
{
	// Full object path. The cooker follows this finder because the pointer is stored.
	static ConstructorHelpers::FObjectFinder<USolidWorldChart> ChartAsset(
		TEXT("/Game/World/WorldChart.WorldChart"));
	if (ChartAsset.Succeeded())
	{
		WorldChart = ChartAsset.Object;
	}

	PlayerControllerClass = ASolidPlayerController::StaticClass();
	HUDClass = ASolidHUD::StaticClass();
	UiManager = CreateDefaultSubobject<USolidUiManager>(TEXT("UiManager"));
	HudManager = CreateDefaultSubobject<USolidHudManager>(TEXT("HudManager"));
	SightManager = CreateDefaultSubobject<USolidSightManager>(TEXT("SightManager"));
	bAutoSpawnTerrainStreamer = true;
	bAutoSpawnCompanion = true;
	CompanionClass = ASolidCompanionCharacter::StaticClass();

	if (UClass* PawnClass = SolidContentPaths::LoadFirstClass<APawn>(SolidContentPaths::PawnBlueprintClasses()))
	{
		DefaultPawnClass = PawnClass;
		UE_LOG(LogSolid, Warning, TEXT("SolidGameMode using pawn class: %s"), *PawnClass->GetPathName());
	}
	else
	{
		DefaultPawnClass = ASolidCharacter::StaticClass();
		UE_LOG(LogSolid, Warning,
			TEXT("SolidGameMode falling back to C++ SolidCharacter. "
				 "Expected /Game/Characters/BP_SolidCharacter (parent SolidCharacter)."));
	}

	EnsureCompanyAndSquad();
}

USolidCompany* ASolidGameMode::GetCompany() const
{
	if (USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>())
	{
		return Instance->GetCompany();
	}
	// Unit tests construct the mode with the instance as Outer (no World yet).
	if (USolidGameInstance* Instance = Cast<USolidGameInstance>(GetOuter()))
	{
		return Instance->GetCompany();
	}
	return nullptr;
}

USolidGameState* ASolidGameMode::GetConfiguration() const
{
	if (USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>())
	{
		return Instance->GetConfiguration();
	}
	// Unit tests construct the mode with the instance as Outer (no World yet).
	if (USolidGameInstance* Instance = Cast<USolidGameInstance>(GetOuter()))
	{
		return Instance->GetConfiguration();
	}
	return nullptr;
}

int32 ASolidGameMode::GetMaxSquadSize() const
{
	const USolidGameState* State = GetConfiguration();
	return State ? State->MaxSquadSize : 0;
}

bool ASolidGameMode::MoveCarriedItem(
	const SolidInventory::FSlotHit& From,
	const SolidInventory::FSlotHit& To,
	const bool bChestOpen,
	const int32 ContainerIndex)
{
	USolidGameState* State = GetConfiguration();
	if (!State)
	{
		return false;
	}
	SolidStrongholdFurniture::FPlacedFurnishing* Piece = nullptr;
	if (bChestOpen)
	{
		if (USolidCompany* Company = GetCompany())
		{
			if (FSolidStronghold* Stronghold = Company->GetStronghold())
			{
				Piece = Stronghold->StorageAt(ContainerIndex);
			}
		}
	}
	if (!Piece)
	{
		return SolidInventory::Move(nullptr, State->Inventory, From, To);
	}
	SolidStorage::FContainer Chest = Piece->Container();
	const bool bMoved = SolidInventory::Move(&Chest, State->Inventory, From, To);
	Piece->SetContainer(Chest);
	return bMoved;
}

bool ASolidGameMode::CraftFromInventory()
{
	USolidGameState* State = GetConfiguration();
	return State && SolidInventory::Craft(State->Inventory);
}

void ASolidGameMode::HideWorld()
{
	if (bWorldHidden)
	{
		return;
	}
	bWorldHidden = true;

	APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = Player ? Cast<ASolidCharacter>(Player->GetPawn()) : nullptr;
	if (Captain)
	{
		if (USkeletalMeshComponent* CaptainMesh = Captain->GetMesh())
		{
			CaptainMesh->SetVisibility(false, true);
		}
		if (USceneComponent* NameLabelRoot = Captain->GetNameLabelRoot())
		{
			NameLabelRoot->SetVisibility(false, true);
		}
		if (!bWorldCameraLocked)
		{
			bWorldCameraLocked = true;
			if (USpringArmComponent* CameraBoom = Captain->GetCameraBoom())
			{
				bWorldSavedBoomCollision = CameraBoom->bDoCollisionTest;
				CameraBoom->bDoCollisionTest = false;
			}
			if (Player)
			{
				WorldSavedControlRotation = Player->GetControlRotation();
				FRotator Level = WorldSavedControlRotation;
				Level.Pitch = 0.f;
				Level.Roll = 0.f;
				Player->SetControlRotation(Level);
			}
		}
	}

	for (const TObjectPtr<ASolidCompanionCharacter>& Companion : SpawnedCompanions)
	{
		ASolidCompanionCharacter* Actor = Companion.Get();
		if (Actor && !Actor->IsStagePreview())
		{
			Actor->SetActorHiddenInGame(true);
		}
	}
}

void ASolidGameMode::ShowWorld()
{
	if (!bWorldHidden)
	{
		return;
	}
	bWorldHidden = false;

	APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = Player ? Cast<ASolidCharacter>(Player->GetPawn()) : nullptr;
	if (Captain)
	{
		if (USkeletalMeshComponent* CaptainMesh = Captain->GetMesh())
		{
			CaptainMesh->SetVisibility(true, true);
		}
		Captain->UpdateNameLabelVisibility();
		if (bWorldCameraLocked)
		{
			bWorldCameraLocked = false;
			if (USpringArmComponent* CameraBoom = Captain->GetCameraBoom())
			{
				CameraBoom->bDoCollisionTest = bWorldSavedBoomCollision;
			}
			if (Player)
			{
				Player->SetControlRotation(WorldSavedControlRotation);
			}
		}
	}

	for (const TObjectPtr<ASolidCompanionCharacter>& Companion : SpawnedCompanions)
	{
		ASolidCompanionCharacter* Actor = Companion.Get();
		if (Actor && !Actor->IsStagePreview())
		{
			Actor->SetActorHiddenInGame(false);
		}
	}
}

void ASolidGameMode::EnsureCompanyAndSquad()
{
	USolidCompany* Company = GetCompany();
	if (!Company)
	{
		return;
	}
	// Battle plans and the Viking mesh are seeded with the company.
	// Companions stay empty until an event adds one.
	Company->InitializeDefaultBattlePlans();
	Company->InitializeDefaultCharacterMeshes();
	Company->InitializeDefaultCompanions();

	if (!Squad)
	{
		Squad = NewObject<USolidSquad>(this, TEXT("Squad"));
		// Bind once. InitializeFromCompany activates F1 and leaves the squad
		// boxes empty, and the enter-town timer calls this every 0.1s.
		Squad->InitializeFromCompany(Company);
		SyncBattlePlans();
	}
}

void ASolidGameMode::SyncBattlePlans()
{
	USolidGameState* State = GetConfiguration();
	if (Squad && State)
	{
		Squad->SyncEnabledBattlePlans(*State);
	}
}

namespace
{
	void RequestSquadProxyBuild()
	{
		TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
		Request->SetURL(TEXT("http://127.0.0.1:8080/build"));
		Request->SetVerb(TEXT("GET"));
		Request->SetTimeout(2.0f);
		Request->OnProcessRequestComplete().BindLambda(
			[](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
			{
				if (!bConnectedSuccessfully || !Response.IsValid())
				{
					UE_LOG(LogSolid, Warning, TEXT("Squad proxy build request failed"));
					return;
				}

				UE_LOG(
					LogSolid,
					Warning,
					TEXT("Squad proxy build %d %s"),
					Response->GetResponseCode(),
					*Response->GetContentAsString());
			});

		if (!Request->ProcessRequest())
		{
			UE_LOG(LogSolid, Warning, TEXT("Squad proxy build request failed"));
		}
	}
}

void ASolidGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UiManager)
	{
		UiManager->UnbindInput();
		UiManager->Hide();
	}
	if (HudManager)
	{
		HudManager->UnbindInput();
	}
	if (SightManager)
	{
		SightManager->UnbindInput();
	}
	Super::EndPlay(EndPlayReason);
}

void ASolidGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (UiManager)
	{
		UiManager->BindInput(GetWorld());
	}
	if (HudManager)
	{
		HudManager->BindInput(GetWorld());
	}
	if (SightManager)
	{
		SightManager->BindInput(GetWorld());
	}
	const FString Bar = FString::ChrN(80, TEXT('='));
	UE_LOG(LogSolid, Warning, TEXT("%s"), *Bar);
	UE_LOG(LogSolid, Warning, TEXT("%s"), *Bar);
	UE_LOG(LogSolid, Warning, TEXT("%s"), *Bar);
	UE_LOG(LogSolid, Warning, TEXT("Build %s"), SOLID_BUILD_ID);
	RequestSquadProxyBuild();
	EnsureCompanyAndSquad();
	RestoreTravelSession();

	if (IsInStronghold())
	{
		if (USolidGameInstance* Game = GetGameInstance<USolidGameInstance>())
		{
			Game->ClearSquadPlaceWait();
		}
		BeginStrongholdInterior();
		FinishTravelArrival();
		TryLaunchAutoplay();
		return;
	}

	if (IsInLair())
	{
		BeginLairInterior();
		FinishTravelArrival();
		return;
	}

	FinishTravelArrival();
	EnsureTerrainStreamer();

	// Player pawn / terrain may not be ready on the first PIE frame — keep sampling.
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			EventRefreshTimer, this, &ASolidGameMode::RefreshEvents, 0.1f, true);
		World->GetTimerManager().SetTimer(
			VegetationSpawnTimer, this, &ASolidGameMode::EnsureVegetation, 0.5f, false);
	}
	RefreshEvents();
	EnsureVegetation();
}

bool ASolidGameMode::IsInStronghold() const
{
	if (SolidTravel::RequestsStronghold(OptionsString))
	{
		return true;
	}
	const USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>();
	return Instance && Instance->IsInStronghold();
}

bool ASolidGameMode::IsInLair() const
{
	if (SolidLair::RequestsVisit(OptionsString))
	{
		return true;
	}
	const USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>();
	return Instance && Instance->IsInLair();
}

bool ASolidGameMode::AreTunnelsOpen() const
{
	const USolidGameState* State = GetConfiguration();
	return State && SolidLair::TunnelsOpen(*State);
}

void ASolidGameMode::SaveTravelSession(
	const bool bInStronghold,
	const bool bInLair,
	const bool bReturnToLairMouth,
	const TCHAR LairEnd,
	const bool bExitStronghold)
{
	USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>();
	if (!Instance)
	{
		UE_LOG(LogSolid, Error, TEXT("Closed-visit travel needs USolidGameInstance."));
		return;
	}

	FSolidTravelSession Session;
	Session.bInStronghold = bInStronghold;
	Session.bInLair = bInLair;
	Session.bReturnToLairMouth = bReturnToLairMouth;
	Session.LairEnd = LairEnd;
	Session.bExitStronghold = bExitStronghold;
	if (Squad)
	{
		Session.SelectedCompanionIndices = Squad->GetSelectedCompanionIndices();
		Session.AssignedBattlePlanIndices = Squad->GetAssignedCompanyPlanIndices();
		Session.ActiveBattlePlanSlot = Squad->GetActiveAssignedSlot();
		Session.bBattlePlanActive = Session.ActiveBattlePlanSlot != INDEX_NONE;
		Session.HeldFormation = static_cast<uint8>(Squad->GetActiveFormation());
		Session.HeldSpacing = static_cast<uint8>(Squad->GetActiveSpacing());
	}
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* Controller = World->GetFirstPlayerController())
		{
			if (const ASolidCharacter* Captain = Cast<ASolidCharacter>(Controller->GetPawn()))
			{
				Session.Sight = Captain->GetSight();
			}
		}
		// Leaving the open world: keep the trail fog across OpenLevel.
		if (!IsInClosedVisit() && (bInStronghold || bInLair))
		{
			if (const ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World))
			{
				if (const USolidTerrainMap* Map = Streamer->GetTerrainMap())
				{
					TArray<float> Fog;
					Map->CopyExplorationFog(Fog);
					Instance->StoreExplorationFog(Fog);
				}
			}
		}
	}
	Instance->Capture(Session);
}

void ASolidGameMode::RestoreTravelSession()
{
	const USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>();
	if (!Instance || !Instance->HasSession())
	{
		return;
	}

	const FSolidTravelSession& Session = Instance->GetSession();
	EnsureCompanyAndSquad();
	if (Squad)
	{
		Squad->SetSelectedCompanions(Session.SelectedCompanionIndices);
		if (USolidGameState* State = GetConfiguration())
		{
			SolidEvents::RestoreAssignedBattlePlans(
				*Squad,
				*State,
				Session.AssignedBattlePlanIndices,
				Session.ActiveBattlePlanSlot,
				Session.bBattlePlanActive,
				Session.HeldFormation,
				Session.HeldSpacing);
		}
	}
}

void ASolidGameMode::ApplyCaptainFromSession()
{
	if (bCaptainTravelApplied)
	{
		return;
	}

	const USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>();
	if (!Instance || !Instance->HasSession())
	{
		bCaptainTravelApplied = true;
		return;
	}

	ASolidCharacter* Captain = FindCaptain(GetWorld());
	if (!Captain)
	{
		return;
	}

	const FSolidTravelSession& Session = Instance->GetSession();
	USolidCaptain* SessionCaptain = GetCompany() ? GetCompany()->GetCaptain() : nullptr;
	if (SessionCaptain && IsSightEnabled(Session.Sight))
	{
		Captain->SetSight(Session.Sight);
	}
	if (SessionCaptain)
	{
		Captain->SetCharacterDisplayName(CaptainTitleName(SessionCaptain->Title));
	}
	bCaptainTravelApplied = true;
}

void ASolidGameMode::PlaceCaptainInStronghold()
{
	if (bCaptainPlacedInStronghold || !StrongholdInterior)
	{
		return;
	}

	ASolidCharacter* Captain = FindCaptain(GetWorld());
	if (!Captain)
	{
		return;
	}

	float HalfHeight = 96.f;
	if (const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent())
	{
		HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	}
	FVector Spawn = StrongholdInterior->GetCaptainSpawnWorld();
	Spawn.Z += HalfHeight + 4.f;
	const FRotator View = StrongholdInterior->GetCaptainView();
	Captain->ArriveByPortal(Spawn, View.Yaw, View.Pitch);
	// The pawn can exist a frame before it is possessed. Wait, or the old tilt sticks.
	bCaptainPlacedInStronghold = Captain->GetController() != nullptr;
}

void ASolidGameMode::FinishTravelArrival()
{
	ApplyCaptainFromSession();
	if (IsInStronghold())
	{
		HideTemplateProps();
		PlaceCaptainInStronghold();
	}
	else if (IsInLair())
	{
		HideTemplateProps();
		PlaceCaptainInLair();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const bool bDone = bCaptainTravelApplied
		&& (!IsInStronghold() || bCaptainPlacedInStronghold)
		&& (!IsInLair() || bCaptainPlacedInLair);
	if (bDone)
	{
		World->GetTimerManager().ClearTimer(CaptainArrivalTimer);
		return;
	}

	if (!World->GetTimerManager().IsTimerActive(CaptainArrivalTimer))
	{
		World->GetTimerManager().SetTimer(
			CaptainArrivalTimer, this, &ASolidGameMode::FinishTravelArrival, 0.1f, true);
	}
}

void ASolidGameMode::BeginStrongholdInterior()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!StrongholdInterior)
	{
		const USolidCompany* Company = GetCompany();
		const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
		UClass* InteriorClass = Stronghold ? Stronghold->InteriorClass() : nullptr;
		if (!InteriorClass)
		{
			UE_LOG(LogSolid, Error, TEXT("This stronghold has no interior."));
			return;
		}

		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector Origin = FVector::ZeroVector;
		const FRotator Rotation = FRotator::ZeroRotator;
		AActor* Spawned = World->SpawnActor(InteriorClass, &Origin, &Rotation, Params);
		StrongholdInterior = Cast<ASolidStrongholdInterior>(Spawned);
		if (StrongholdInterior)
		{
			Stronghold->ConfigureInterior(StrongholdInterior);
		}
	}

	HideTemplateProps();
	PlaceCaptainInStronghold();
	UE_LOG(LogSolid, Warning, TEXT("Stronghold interior loaded. Companions return when the captain leaves."));
}

void ASolidGameMode::BeginLairInterior()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!LairInterior)
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		LairInterior = World->SpawnActor<ASolidLairInterior>(
			ASolidLairInterior::StaticClass(),
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			Params);
		if (LairInterior)
		{
			LairInterior->BuildVisuals();
		}
	}

	HideTemplateProps();
	PlaceCaptainInLair();
	UE_LOG(LogSolid, Warning, TEXT("Iglin tunnels loaded. Companions return when the captain leaves."));
}

void ASolidGameMode::PlaceCaptainInLair()
{
	if (bCaptainPlacedInLair || !LairInterior)
	{
		return;
	}

	ASolidCharacter* Captain = FindCaptain(GetWorld());
	if (!Captain)
	{
		return;
	}

	TCHAR End = SolidLair::RequestedEnd(OptionsString);
	if (!SolidLair::IsEndMarker(End))
	{
		if (const USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>())
		{
			if (Instance->HasSession())
			{
				End = Instance->GetSession().LairEnd;
			}
		}
	}
	if (!SolidLair::IsEndMarker(End))
	{
		End = SolidLair::Entrance;
	}

	float HalfHeight = 96.f;
	if (const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent())
	{
		HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	}
	FVector Spawn = LairInterior->GetCaptainSpawnWorld(End);
	Spawn.Z += HalfHeight + 4.f;
	const FRotator View = LairInterior->GetCaptainView(End);
	Captain->ArriveByPortal(Spawn, View.Yaw, View.Pitch);
	bCaptainPlacedInLair = Captain->GetController() != nullptr;
}

void ASolidGameMode::HideTemplateProps()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Lvl_ThirdPerson still contains its playground. The colorway blocks
	// (several of them green) stand inside the room we build at the origin.
	int32 Hidden = 0;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		AStaticMeshActor* Prop = *It;
		if (!IsValid(Prop) || Prop->IsHidden())
		{
			continue;
		}
		Prop->SetActorHiddenInGame(true);
		Prop->SetActorEnableCollision(false);
		++Hidden;
	}
	if (Hidden > 0)
	{
		UE_LOG(LogSolid, Warning, TEXT("Hid %d template blocks in this visit."), Hidden);
	}
}

FSolidWorldTime::FStamp ASolidGameMode::WorldStamp() const
{
	if (const USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>())
	{
		return Instance->GetWorldTime().Stamp(FPlatformTime::Seconds());
	}
	return FSolidWorldTime().Stamp(0.0);
}

void ASolidGameMode::TravelToLair(const TCHAR EndMarker)
{
	if (!AreTunnelsOpen() || !SolidLair::IsEndMarker(EndMarker))
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World || IsInClosedVisit())
	{
		return;
	}
	const TCHAR End = FChar::ToUpper(EndMarker);
	const FSolidWorldTime::FStamp When = WorldStamp();
	GetConfiguration()->GetJournal()->RememberLair(When, /*bEnter=*/true);
	UE_LOG(LogSolid, Warning, TEXT("Journal: %s  Enter Iglin tunnels"), *FSolidWorldTime().Format(When));
	SaveTravelSession(
		/*bInStronghold=*/false,
		/*bInLair=*/true,
		/*bReturnToLairMouth=*/false,
		End);
	if (USolidGameInstance* Game = GetGameInstance<USolidGameInstance>())
	{
		Game->RecordCaptainLocation(TEXT("Lair"));
	}
	UGameplayStatics::OpenLevel(World, FName(SolidTravel::WorldMapPath), true, SolidLair::EnterOptions(End));
}

void ASolidGameMode::TravelFromLair(const TCHAR EndMarker)
{
	UWorld* World = GetWorld();
	if (!World || !IsInLair())
	{
		return;
	}
	const TCHAR End = SolidLair::IsEndMarker(EndMarker) ? FChar::ToUpper(EndMarker) : SolidLair::Entrance;
	const FSolidWorldTime::FStamp When = WorldStamp();
	GetConfiguration()->GetJournal()->RememberLair(When, /*bEnter=*/false);
	UE_LOG(LogSolid, Warning, TEXT("Journal: %s  Exit Iglin tunnels"), *FSolidWorldTime().Format(When));
	SaveTravelSession(
		/*bInStronghold=*/false,
		/*bInLair=*/false,
		/*bReturnToLairMouth=*/true,
		End);
	if (USolidGameInstance* Game = GetGameInstance<USolidGameInstance>())
	{
		Game->RecordCaptainLocation(TEXT("World"));
	}
	UGameplayStatics::OpenLevel(World, FName(SolidTravel::WorldMapPath), true, SolidTravel::LeaveOptions());
}

void ASolidGameMode::EnterStronghold()
{
	UWorld* World = GetWorld();
	USolidCompany* Company = GetCompany();
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	if (!World || IsInClosedVisit() || !Stronghold || !Stronghold->InteriorClass())
	{
		return;
	}
	// The active stronghold accepts the click once strongholds are open.
	if (!Stronghold->AcceptsEnter(*GetConfiguration(), Stronghold, Stronghold->Cell))
	{
		return;
	}

	const FSolidWorldTime::FStamp When = WorldStamp();
	GetConfiguration()->GetJournal()->RememberStronghold(When, /*bEnter=*/true);
	UE_LOG(LogSolid, Warning, TEXT("Journal: %s  %s"), *FSolidWorldTime().Format(When), SolidStronghold::EnterLabel);
	SaveTravelSession(/*bInStronghold=*/true);
	if (USolidGameInstance* Game = GetGameInstance<USolidGameInstance>())
	{
		Game->DisbandSquad();
		Game->RecordCaptainLocation(TEXT("Stronghold"));
	}
	UGameplayStatics::OpenLevel(World, FName(SolidTravel::WorldMapPath), true, SolidTravel::EnterStrongholdOptions());
}

void ASolidGameMode::ResumeStrongholdVisit()
{
	UWorld* World = GetWorld();
	if (!World || IsInClosedVisit())
	{
		return;
	}

	SaveTravelSession(/*bInStronghold=*/true);
	UE_LOG(LogSolid, Warning, TEXT("Resume stronghold visit"));
	UGameplayStatics::OpenLevel(World, FName(SolidTravel::WorldMapPath), true, SolidTravel::EnterStrongholdOptions());
}

bool ASolidGameMode::EnterChosenStronghold(
	const FIntPoint Cell,
	const ESolidStrongholdSize Size,
	const ESolidStrongholdType Type)
{
	UWorld* World = GetWorld();
	if (!World || IsInClosedVisit())
	{
		return false;
	}
	USolidCompany* Company = GetCompany();
	if (!Company || !SolidStrongholdTransition::Move(*Company, *GetConfiguration(), Cell, Size, Type))
	{
		return false;
	}

	const FSolidStronghold* Next = Company->GetStronghold();
	// Choosing a fortress raises the shell. The gate click starts the visit.
	if (Next
		&& Next->Type != ESolidStrongholdType::Fortress
		&& Next->InteriorClass()
		&& Next->AcceptsEnter(*GetConfiguration(), Next, Next->Cell))
	{
		EnterStronghold();
		return true;
	}

	ShowOpenStronghold();
	return true;
}

void ASolidGameMode::ShowOpenStronghold()
{
	UWorld* World = GetWorld();
	USolidCompany* Company = GetCompany();
	FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	if (!World || !Stronghold)
	{
		return;
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World);
	if (!Streamer || !Streamer->GetTerrainMap() || !Streamer->GetTerrainMap()->IsBuilt())
	{
		return;
	}

	for (int32 Index = SpawnedStrongholdSites.Num() - 1; Index >= 0; --Index)
	{
		ASolidStrongholdSite* Site = SpawnedStrongholdSites[Index];
		if (!IsValid(Site))
		{
			SpawnedStrongholdSites.RemoveAt(Index);
			continue;
		}
		if (Site->GetTerrainPoint() != Stronghold->Cell)
		{
			continue;
		}
		Site->Destroy();
		SpawnedStrongholdSites.RemoveAt(Index);
	}

	bool bDrawn = false;
	for (const TObjectPtr<ASolidStrongholdExterior>& Exterior : SpawnedStrongholdExteriors)
	{
		if (IsValid(Exterior) && Exterior->GetStrongholdCell() == Stronghold->Cell)
		{
			bDrawn = true;
			break;
		}
	}

	USolidTerrainMap* Terrain = Streamer->GetTerrainMap();
	USolidWorldChart* Map = Terrain ? Terrain->GetWorldMap() : nullptr;
	const bool bPlaced = Map && SolidStronghold::Place(
		*Stronghold, *Map, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY());
	if (!bDrawn && bPlaced && Stronghold->ExteriorClass())
	{
		Stronghold->RememberExit(Map, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY());
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		FVector SpawnLoc(Stronghold->Location.X, Stronghold->Location.Y, 0.f);
		const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
		SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;
		const FRotator Rotation(0.f, Stronghold->ExteriorYawDeg(Map, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY()), 0.f);
		AActor* SpawnedActor = World->SpawnActor(Stronghold->ExteriorClass(), &SpawnLoc, &Rotation, SpawnParams);
		if (ASolidStrongholdExterior* Exterior = Cast<ASolidStrongholdExterior>(SpawnedActor))
		{
			Stronghold->ConfigureExterior(Exterior);
			SpawnedStrongholdExteriors.Add(Exterior);
		}
	}

	ASolidCharacter* Captain = FindCaptain(World);
	if (!bPlaced || !Captain || Stronghold->Type != ESolidStrongholdType::Fortress)
	{
		return;
	}

	const FVector2D Stand = static_cast<SolidStronghold::FSolidFortress*>(Stronghold)->OutsideGateXY(
		Map, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY());
	const FVector Delta = SolidPortal::SquadDelta(Captain->GetActorLocation(), Stand);
	const float StandZ = Streamer->GetHeightAt(FVector(Stand.X, Stand.Y, 0.f)) + Streamer->CollisionHeightBias;
	float CapsuleHalf = 96.f;
	if (const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent())
	{
		CapsuleHalf = Capsule->GetScaledCapsuleHalfHeight();
	}
	const FVector NewLoc(Stand.X, Stand.Y, StandZ + CapsuleHalf + Streamer->SnapHeightPadding);
	const FVector2D Toward = Stronghold->Location - Stand;
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X));
	Captain->ArriveByPortal(NewLoc, Yaw);
	Streamer->RelocateCompanionsByDelta(Delta);
}

void ASolidGameMode::ApplyArrangeBody()
{
	if (ASolidCharacter* Captain = FindCaptain(GetWorld()))
	{
		Captain->SetArrangeHidden(GetUiManager().GetFurnishings().DeprecatedArrange().IsOn());
	}
}

void ASolidGameMode::BindArrangeFloor()
{
	ArrangeActors.Reset();
	bArrangeOffFloor = false;
	ArrangeRoom = StrongholdInterior;
	ASolidStrongholdInterior* Interior = StrongholdInterior;
	if (Interior)
	{
		Interior->SetFloorGridVisible(true);
	}
	ASolidCharacter* Captain = FindCaptain(GetWorld());
	UWorld* World = GetWorld();
	if (!Interior || !Captain || !World)
	{
		GetUiManager().GetFurnishings().DeprecatedArrange().Open(
			TArray<SolidStrongholdFurniture::FPlacedFurnishing>(),
			TArray<SolidStrongholdGrid::FHex>(),
			SolidStrongholdGrid::FCell(),
			false,
			SolidStrongholdGrid::FCell(),
			false,
			0.f);
		return;
	}

	const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 0.f;
	const FVector Feet = Captain->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
	const int32 Floor = Interior->ArrangeFloorUnderFeet(Feet);
	TArray<SolidStrongholdGrid::FHex> Cells;
	float FloorZ = 0.f;
	if (Floor == INDEX_NONE || !Interior->CollectArrangeFloor(Floor, Cells) || !Interior->ArrangeFloorZ(Floor, FloorZ))
	{
		GetUiManager().GetFurnishings().DeprecatedArrange().Open(
			TArray<SolidStrongholdFurniture::FPlacedFurnishing>(),
			TArray<SolidStrongholdGrid::FHex>(),
			SolidStrongholdGrid::FCell(),
			false,
			SolidStrongholdGrid::FCell(),
			false,
			0.f);
		return;
	}

	int32 EntranceX = 0;
	int32 EntranceY = 0;
	const bool bEntrance = Interior->ArrangeEntrance(Floor, EntranceX, EntranceY);
	const SolidStrongholdGrid::FCell Entrance{ EntranceX, EntranceY };

	bool bCaptainCell = false;
	SolidStrongholdGrid::FCell CaptainCell;
	const FVector LocalFeet = Interior->GetActorTransform().InverseTransformPosition(Feet);
	const FVector HexFeet = Interior->RoomPointOnHexGrid(LocalFeet);
	const FVector2D Plan(HexFeet.X, HexFeet.Y);
	for (const SolidStrongholdGrid::FHex& Hex : Cells)
	{
		if (SolidStrongholdGrid::PointInHex(Plan, Hex.Center, Hex.YawDeg, Hex.bReflect))
		{
			bCaptainCell = true;
			CaptainCell.Col = Hex.Col;
			CaptainCell.Row = Hex.Row;
			break;
		}
	}

	TArray<SolidStrongholdFurniture::FPlacedFurnishing> Pieces;
	for (TActorIterator<ASolidFurnishing> It(World); It; ++It)
	{
		ASolidFurnishing* Piece = *It;
		if (!Piece || Piece->GetOwner() != Interior || Piece->IsActorBeingDestroyed() || !Piece->HasPlacement())
		{
			continue;
		}
		if (Piece->GetPlacement().Level != Floor)
		{
			continue;
		}
		Pieces.Add(Piece->GetPlacement());
		ArrangeActors.Add(Piece);
	}
	GetUiManager().GetFurnishings().DeprecatedArrange().Open(Pieces, Cells, Entrance, bEntrance, CaptainCell, bCaptainCell, FloorZ, Floor);
	ApplyArrangeActors();
}

void ASolidGameMode::ApplyArrangeActors()
{
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	if (!Interior)
	{
		return;
	}
	const int32 Held = GetUiManager().GetFurnishings().DeprecatedArrange().HeldIndex();
	for (int32 Index = 0; Index < ArrangeActors.Num(); ++Index)
	{
		ASolidFurnishing* Piece = ArrangeActors[Index].Get();
		if (!Piece)
		{
			continue;
		}
		FSolidArrange::FDraw Draw;
		if (!GetUiManager().GetFurnishings().DeprecatedArrange().DrawOf(Index, Draw))
		{
			continue;
		}
		const bool bHeld = Index == Held;
		Piece->SetGhost(bHeld);
		if (bHeld && bArrangeOffFloor)
		{
			Interior->MoveFurnishingTo(Piece, ArrangeOffFloorLocal, Draw.Yaw);
		}
		else
		{
			Interior->MoveFurnishingTo(Piece, Draw.Local, Draw.Yaw);
		}
		if (!bHeld)
		{
			Piece->SetPlacement(GetUiManager().GetFurnishings().DeprecatedArrange().PieceAt(Index));
		}
	}

	TArray<SolidStrongholdGrid::FHex> Highlight;
	GetUiManager().GetFurnishings().DeprecatedArrange().HighlightHexes(Highlight);
	if (Highlight.Num() == 0)
	{
		Interior->HideArrangeHighlight();
	}
	else
	{
		Interior->ShowArrangeHighlight(Highlight, GetUiManager().GetFurnishings().DeprecatedArrange().FloorZ());
	}
}

bool ASolidGameMode::StartArrangeFurniture(const bool bOverlay)
{
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().IsOn())
	{
		ToggleArrangeFurniture(bOverlay);
	}
	return GetUiManager().GetFurnishings().DeprecatedArrange().IsOn();
}

void ASolidGameMode::ToggleArrangeFurniture(const bool bOverlay)
{
	FSolidArrange::FContext Context;
	Context.bInStronghold = IsInStronghold();
	Context.bOverlay = bOverlay;
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().Toggle(Context))
	{
		return;
	}
	if (GetUiManager().GetFurnishings().DeprecatedArrange().IsOn())
	{
		BindArrangeFloor();
		RefreshArrangeSign();
	}
	else
	{
		bArrangeOffFloor = false;
		ApplyArrangeActors();
		if (ASolidStrongholdInterior* Interior = ArrangeRoom.Get())
		{
			Interior->HideArrangeHighlight();
			Interior->SetFloorGridVisible(false);
		}
		RefreshArrangeSign();
		DiscardSpareArrangeActors();
		ArrangeActors.Reset();
		ArrangeRoom = nullptr;
	}
	ApplyArrangeBody();
}

void ASolidGameMode::LeaveArrangeFurniture()
{
	if (UiManager && UiManager->GetFurnishings().IsOpen())
	{
		UiManager->Hide();
		return;
	}
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().IsOn())
	{
		return;
	}
	GetUiManager().GetFurnishings().DeprecatedArrange().Leave();
	bArrangeOffFloor = false;
	ApplyArrangeActors();
	if (ASolidStrongholdInterior* Interior = ArrangeRoom.Get())
	{
		Interior->HideArrangeHighlight();
		Interior->SetFloorGridVisible(false);
	}
	RefreshArrangeSign();
	DiscardSpareArrangeActors();
	ArrangeActors.Reset();
	ArrangeRoom = nullptr;
	ApplyArrangeBody();
}

void ASolidGameMode::RefreshArrangeSign()
{
	if (ASolidStrongholdInterior* Interior = ArrangeRoom.Get())
	{
		Interior->SetArrangeSignDone(GetUiManager().GetFurnishings().DeprecatedArrange().IsOn());
	}
}

void ASolidGameMode::ConfirmArrangeFurniture()
{
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().IsOn())
	{
		return;
	}
	const FSolidArrange::EConfirm Result = GetUiManager().GetFurnishings().DeprecatedArrange().Confirm();
	if (Result == FSolidArrange::EConfirm::Placed)
	{
		USolidCompany* Company = GetCompany();
		FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
		if (!Stronghold || !GetUiManager().GetFurnishings().DeprecatedArrange().WritePlaced(Stronghold->Furnishings))
		{
			UE_LOG(LogSolid, Warning, TEXT("Arrange put a piece down that is not on the stronghold list."));
		}
	}
	ApplyArrangeActors();
}

void ASolidGameMode::ConfirmArrangeBrowser()
{
	if (GetUiManager().GetFurnishings().DeprecatedArrange().IsBrowserOpen() && !GetUiManager().GetFurnishings().DeprecatedArrange().HoverIsPlaced())
	{
		LiftFurnishingCatalog(GetUiManager().GetFurnishings().DeprecatedArrange().CatalogHighlight());
		return;
	}
	ConfirmArrangeFurniture();
}

bool ASolidGameMode::MoveFurnishingBrowser(const int32 Steps)
{
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().IsOn())
	{
		return false;
	}
	const USolidGameState* State = GetConfiguration();
	const int32 Rows = (State && State->FurnishingCatalog.Num() > 0)
		? State->FurnishingCatalog.Num()
		: SolidStrongholdFurniture::FurnitureCatalogue().Num();
	return GetUiManager().GetFurnishings().DeprecatedArrange().MoveCatalog(Steps, Rows);
}

bool ASolidGameMode::LiftFurnishingCatalog(const int32 Row)
{
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().IsOn())
	{
		return false;
	}
	USolidCompany* Company = GetCompany();
	FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing> None;
	const TArray<SolidStrongholdFurniture::FPlacedFurnishing>& Counted = Stronghold ? Stronghold->Furnishings : None;
	if (GetUiManager().GetFurnishings().DeprecatedArrange().LiftCatalog(Row, Counted) != FSolidArrange::EConfirm::Lifted)
	{
		return false;
	}
	SpawnHeldFurnishing();
	ApplyArrangeActors();
	return true;
}

void ASolidGameMode::SpawnHeldFurnishing()
{
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	UWorld* World = GetWorld();
	const int32 Held = GetUiManager().GetFurnishings().DeprecatedArrange().HeldIndex();
	if (!Interior || !World || Held == INDEX_NONE)
	{
		return;
	}
	const SolidStrongholdFurniture::FPlacedFurnishing& Used = GetUiManager().GetFurnishings().DeprecatedArrange().PieceAt(Held);
	const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Used.ItemIndex);
	if (!Item || !Item->ActorClass)
	{
		return;
	}
	FSolidArrange::FDraw Draw;
	const bool bDrawn = GetUiManager().GetFurnishings().DeprecatedArrange().DrawOf(Held, Draw);
	const FVector Local = bDrawn ? Draw.Local : FVector::ZeroVector;
	const float Yaw = bDrawn ? Draw.Yaw : Used.RotationDeg;
	const FTransform ActorXf = Interior->GetActorTransform();
	const FVector WorldPos = ActorXf.TransformPosition(Interior->HexPointInRoom(Local));
	const FRotator WorldRot = ActorXf.TransformRotation(
		FRotator(0.f, Interior->HexFacingInRoom(Yaw), 0.f).Quaternion()).Rotator();
	const FTransform SpawnXf(WorldRot, WorldPos);
	ASolidFurnishing* Piece = World->SpawnActorDeferred<ASolidFurnishing>(
		Item->ActorClass,
		SpawnXf,
		Interior,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Piece)
	{
		return;
	}
	Piece->FinishSpawning(SpawnXf);
	Piece->AttachToActor(Interior, FAttachmentTransformRules::KeepWorldTransform);
	ArrangeActors.Add(Piece);
}

void ASolidGameMode::DiscardSpareArrangeActors()
{
	while (ArrangeActors.Num() > GetUiManager().GetFurnishings().DeprecatedArrange().PieceCount())
	{
		if (ASolidFurnishing* Piece = ArrangeActors.Last().Get())
		{
			Piece->Destroy();
		}
		ArrangeActors.Pop(EAllowShrinking::No);
	}
}

void ASolidGameMode::TurnArrangeFurniture(const int32 Steps)
{
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().IsOn() || !GetUiManager().GetFurnishings().DeprecatedArrange().IsHolding() || Steps == 0)
	{
		return;
	}
	GetUiManager().GetFurnishings().DeprecatedArrange().Turn(Steps);
	ApplyArrangeActors();
}

bool ASolidGameMode::PutBackArrangeFurniture()
{
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().PutBack())
	{
		return false;
	}
	bArrangeOffFloor = false;
	DiscardSpareArrangeActors();
	ApplyArrangeActors();
	return true;
}

void ASolidGameMode::UpdateArrangePointer(
	const FVector& Origin,
	const FVector& Direction,
	const bool bPointer)
{
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().IsOn())
	{
		return;
	}
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	if (!bPointer || !Interior)
	{
		bArrangeOffFloor = false;
		GetUiManager().GetFurnishings().DeprecatedArrange().ClearHover();
		ApplyArrangeActors();
		return;
	}

	const FVector LocalOrigin = Interior->GetActorTransform().InverseTransformPosition(Origin);
	const FVector LocalDirection = Interior->GetActorTransform().InverseTransformVector(Direction);
	FSolidArrange::FTrace Hit;
	constexpr float MaxRayCm = 80000.f;
	const bool bFloor = GetUiManager().GetFurnishings().DeprecatedArrange().Trace(
		Interior->RoomPointOnHexGrid(LocalOrigin),
		Interior->RoomDirectionOnHexGrid(LocalDirection),
		MaxRayCm,
		Hit);
	float FloorDistance = 0.f;
	if (bFloor)
	{
		const FVector WorldFloor = Interior->GetActorTransform().TransformPosition(Interior->HexPointInRoom(Hit.Point));
		FloorDistance = FVector::Dist(Origin, WorldFloor);
	}
	int32 PieceX = 0;
	int32 PieceY = 0;
	if (FurnishingInFront(Origin, Direction, FloorDistance, bFloor, PieceX, PieceY))
	{
		bArrangeOffFloor = false;
		GetUiManager().GetFurnishings().DeprecatedArrange().SetHover(PieceX, PieceY);
	}
	else if (!bFloor)
	{
		bArrangeOffFloor = false;
		GetUiManager().GetFurnishings().DeprecatedArrange().ClearHover();
	}
	else if (Hit.bCell)
	{
		bArrangeOffFloor = false;
		GetUiManager().GetFurnishings().DeprecatedArrange().SetHover(Hit.X, Hit.Y);
	}
	else
	{
		GetUiManager().GetFurnishings().DeprecatedArrange().ClearHover();
		bArrangeOffFloor = GetUiManager().GetFurnishings().DeprecatedArrange().IsHolding();
		ArrangeOffFloorLocal = Hit.Point;
	}
	ApplyArrangeActors();
}

bool ASolidGameMode::FurnishingInFront(
	const FVector& Origin,
	const FVector& Direction,
	const float FloorDistance,
	const bool bHasFloor,
	int32& OutX,
	int32& OutY) const
{
	UWorld* World = GetWorld();
	ASolidStrongholdInterior* Interior = ArrangeRoom.Get();
	if (!World || !Interior || Direction.IsNearlyZero())
	{
		return false;
	}

	const FVector Dir = Direction.GetSafeNormal();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ArrangePointer), false);
	const int32 Held = GetUiManager().GetFurnishings().DeprecatedArrange().HeldIndex();
	if (ArrangeActors.IsValidIndex(Held))
	{
		if (AActor* Ghost = ArrangeActors[Held].Get())
		{
			Params.AddIgnoredActor(Ghost);
		}
	}

	FHitResult Hit;
	constexpr float MaxRayCm = 80000.f;
	if (!World->LineTraceSingleByChannel(
		Hit,
		Origin,
		Origin + Dir * MaxRayCm,
		ECC_Visibility,
		Params))
	{
		return false;
	}

	const ASolidFurnishing* Piece = Cast<ASolidFurnishing>(Hit.GetActor());
	if (!Piece || Piece->GetOwner() != Interior || !Piece->HasPlacement())
	{
		return false;
	}
	if (!FSolidArrange::FurnishingIsInFront(Hit.Distance, bHasFloor, FloorDistance))
	{
		return false;
	}

	OutX = Piece->GetPlacement().X;
	OutY = Piece->GetPlacement().Y;
	return true;
}

const TCHAR* ASolidGameMode::ArrangeHoverName() const
{
	return GetUiManager().GetFurnishings().DeprecatedArrange().HoverName();
}

const TCHAR* ASolidGameMode::HeldFurnishingName() const
{
	if (!GetUiManager().GetFurnishings().DeprecatedArrange().IsHolding())
	{
		return TEXT("");
	}
	const SolidStrongholdFurniture::FItem* Item =
		SolidStrongholdFurniture::ItemAt(GetUiManager().GetFurnishings().DeprecatedArrange().PieceAt(GetUiManager().GetFurnishings().DeprecatedArrange().HeldIndex()).ItemIndex);
	return Item ? Item->Name : TEXT("");
}

void ASolidGameMode::ExitStronghold()
{
	LeaveArrangeFurniture();
	UWorld* World = GetWorld();
	if (!World || !IsInStronghold())
	{
		return;
	}

	// Companions spawn again beside him once this world is the open world, facing the same way.
	const FSolidWorldTime::FStamp When = WorldStamp();
	GetConfiguration()->GetJournal()->RememberStronghold(When, /*bEnter=*/false);
	UE_LOG(LogSolid, Warning, TEXT("Journal: %s  %s"), *FSolidWorldTime().Format(When), SolidStronghold::ExitLabel);
	SaveTravelSession(
		/*bInStronghold=*/false,
		/*bInLair=*/false,
		/*bReturnToLairMouth=*/false,
		/*LairEnd=*/0,
		/*bExitStronghold=*/true);
	if (USolidGameInstance* Game = GetGameInstance<USolidGameInstance>())
	{
		Game->RecordCaptainLocation(TEXT("World"));
	}
	UGameplayStatics::OpenLevel(World, FName(SolidTravel::WorldMapPath), true, SolidTravel::LeaveOptions());
}

void ASolidGameMode::TryLaunchAutoplay()
{
	USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>();
	if (!Instance)
	{
		return;
	}
	FSolidAutoPlay& Play = Instance->GetAutoPlay();
	FString AutoplayName;
	if (Play.HasHandledLaunch() || !FSolidAutoPlay::LaunchName(FCommandLine::Get(), AutoplayName))
	{
		return;
	}
	USolidGameState* State = GetConfiguration();
	const int32 ScriptIndex = FSolidAutoPlay::FindScript(*AutoplayName);
	if (State && Play.BeginLaunch(*State, ScriptIndex))
	{
		UE_LOG(LogSolid, Warning, TEXT("Autoplay launch: %s"), *AutoplayName);
	}
	else if (ScriptIndex == INDEX_NONE)
	{
		UE_LOG(LogSolid, Warning, TEXT("Autoplay launch: no script named %s"), *AutoplayName);
	}
}

void ASolidGameMode::RefreshEvents()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (QuitIfRequested())
	{
		return;
	}

	if (IsInClosedVisit())
	{
		return;
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World);
	if (!Streamer && bAutoSpawnTerrainStreamer)
	{
		Streamer = ASolidTerrainStreamer::EnsureExists(World);
	}
	// The captain is moved onto location 0 once. Sampling earlier would
	// treat the map PlayerStart as the town they "entered".
	if (!Streamer || !Streamer->HasAttemptedStartTownRelocate())
	{
		return;
	}

	USolidTerrainMap* Terrain = Streamer->GetTerrainMap();
	USolidWorldChart* WorldMap = Terrain ? Terrain->GetWorldMap() : nullptr;
	APlayerController* PC = World->GetFirstPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	if (!Terrain || !WorldMap || !WorldMap->IsLoaded() || !PlayerPawn)
	{
		return;
	}

	const FVector Location = PlayerPawn->GetActorLocation();
	const int32 TownId = WorldMap->SampleLocationId(
		Location.X,
		Location.Y,
		Terrain->GetWorldMinXY(),
		Terrain->GetWorldMaxXY());
	NoteTownEntry(TownId);
	if (USolidGameState* State = GetConfiguration())
	{
		if (USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>())
		{
			Instance->GetAutoPlay().NoteCaptainPlace(*State, Location);
		}
	}
	EnsureCompanion();
	TryLaunchAutoplay();
	if (!bCommandDebugShotStarted && SolidDebugShot::RequestsLaunch(FCommandLine::Get()))
	{
		bCommandDebugShotStarted = true;
		bQuitAfterDebugShot = true;
		RunDebugShot();
	}
}

bool ASolidGameMode::QuitIfRequested()
{
	USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>();
	if (!Instance || !Instance->GetAutoPlay().ShouldQuit())
	{
		return false;
	}
	Instance->GetAutoPlay().ClearQuit();
	APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	SolidExit::Perform(this, Player);
	return true;
}

void ASolidGameMode::NotePlayshotWritten()
{
	if (USolidGameInstance* Instance = GetGameInstance<USolidGameInstance>())
	{
		Instance->GetAutoPlay().ReleaseQuitHold();
		QuitIfRequested();
	}
	if (!bQuitAfterDebugShot)
	{
		return;
	}
	bQuitAfterDebugShot = false;
	APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	SolidExit::Perform(this, Player);
}

void ASolidGameMode::NoteTownEntry(const int32 TownId)
{
	USolidCaptain* SessionCaptain = GetCompany() ? GetCompany()->GetCaptain() : nullptr;
	if (!GetConfiguration() || !SessionCaptain)
	{
		return;
	}
	const SolidEvents::FResult Result = SolidEvents::NotifyOccupiedTown(
		*GetConfiguration(), *SessionCaptain, TownId, WorldStamp());
	if (Result.bFired)
	{
		UE_LOG(LogSolid, Warning,
			TEXT("Event: entered town %d (%s). Sight %s. Max squad %d. Title %s. Bridge %s."),
			TownId,
			*SolidTowns::NameFor(TownId),
			Result.bSetSight ? SolidSight::Label(Result.Sight) : TEXT("unchanged"),
			GetConfiguration()->MaxSquadSize,
			CaptainTitleName(SessionCaptain->Title),
			Result.bRepairBridge ? TEXT("repaired") : TEXT("unchanged"));
		SyncBattlePlans();
	}

	if (Result.bRepairBridge)
	{
		RepairBrokenBridges();
	}

	if (Result.bClearAllFog)
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World))
			{
				Streamer->ClearAllExplorationFog();
			}
		}
	}

	if (ASolidCharacter* Captain = FindCaptain(GetWorld()))
	{
		if (Result.bSetSight)
		{
			Captain->SetSight(Result.Sight);
		}
		if (Result.bSetTitle)
		{
			Captain->SetCharacterDisplayName(CaptainTitleName(Result.CaptainTitle));
		}
	}
	PresentEventResult(Result);
}

void ASolidGameMode::PresentEventResult(const SolidEvents::FResult& Result)
{
	if (Result.bFired)
	{
		PlaceFiredEncounters();
	}
	if (Result.bShowMessage && Result.MessageId && Result.MessageId[0])
	{
		if (UWorld* World = GetWorld())
		{
			const TCHAR* Text = SolidMessages::TextFor(Result.MessageId);
			UiManager->GetMessagePopup().Show(Result.MessageId, Text ? Text : TEXT(""), World);
			if (UiManager->GetMessagePopup().IsOpen())
			{
				UiManager->PerformUiAction(ESolidUiAction::ShowMessagePopup);
			}
		}
	}
	if (Result.bEnterStronghold)
	{
		EnterStronghold();
	}
}

void ASolidGameMode::WakeFromBattleDeath()
{
	if (bWokeFromBattleDeath)
	{
		return;
	}
	USolidGameState* State = GetConfiguration();
	USolidCaptain* Captain = GetCompany() ? GetCompany()->GetCaptain() : nullptr;
	if (!State || !Captain)
	{
		return;
	}

	bWokeFromBattleDeath = true;
	const SolidEvents::FResult Result = SolidEvents::NotifyCaptainKilled(*State, *Captain, WorldStamp());
	UE_LOG(LogSolid, Warning, TEXT("Event: battle death. Killed by monsters %s."),
		Result.bFired ? TEXT("fired") : TEXT("already recorded"));
	if (Result.bFired)
	{
		SyncBattlePlans();
	}
	PresentEventResult(Result);
}

void ASolidGameMode::NoteMessageClosed(const TCHAR* MessageId)
{
	USolidCaptain* SessionCaptain = GetCompany() ? GetCompany()->GetCaptain() : nullptr;
	if (!GetConfiguration() || !SessionCaptain)
	{
		return;
	}
	const SolidEvents::FResult Result = SolidEvents::NotifyMessageClosed(
		*GetConfiguration(), *SessionCaptain, MessageId, WorldStamp());
	if (Result.bFired)
	{
		UE_LOG(LogSolid, Warning, TEXT("Event: message %s closed. Stronghold %s."),
			MessageId ? MessageId : TEXT(""),
			Result.bEnterStronghold ? TEXT("entered") : TEXT("unchanged"));
		SyncBattlePlans();
	}
	PresentEventResult(Result);
}

void ASolidGameMode::FireParadeEvents()
{
	USolidCaptain* SessionCaptain = GetCompany() ? GetCompany()->GetCaptain() : nullptr;
	if (!SessionCaptain)
	{
		return;
	}
	const int32 Stay = SessionCaptain->OccupiedTown;
	auto Visit = [this, SessionCaptain](const int32 TownId)
	{
		if (TownId == INDEX_NONE)
		{
			return;
		}
		// A repeat visit to the town the captain is already on does not fire.
		if (SessionCaptain->OccupiedTown == TownId)
		{
			SessionCaptain->OccupiedTown = INDEX_NONE;
		}
		NoteTownEntry(TownId);
	};
	Visit(TownIdForEvent(TEXT("Enter Iglin")));
	Visit(TownIdForEvent(TEXT("Enter Relion")));
	Visit(TownIdForEvent(TEXT("Enter Dragongate")));
	SessionCaptain->OccupiedTown = Stay;
	EnsureCompanion();
}

bool ASolidGameMode::IsSightEnabled(const ESolidSight Sight) const
{
	if (IsInStronghold() && !SolidSight::AllowedInStronghold(Sight))
	{
		return false;
	}
	USolidCompany* Company = GetCompany();
	USolidCaptain* Captain = Company ? Company->GetCaptain() : nullptr;
	return Captain && SolidEvents::IsSightEnabled(*Captain, Sight);
}

void ASolidGameMode::RepairBrokenBridges()
{
	for (const TObjectPtr<ASolidBridge>& Actor : SpawnedBridges)
	{
		ASolidBridge* Bridge = Actor.Get();
		if (Bridge && Bridge->HasBridge() && Bridge->GetBridge().bBroken)
		{
			Bridge->SetBroken(false);
		}
	}
}

bool ASolidGameMode::SelectBattlePlanSlot(const int32 SlotIndex)
{
	EnsureCompanyAndSquad();
	if (!Squad)
	{
		return false;
	}

	const FSolidBattlePlan* Chosen = Squad->GetAssignedBattlePlan(SlotIndex);
	if (!Chosen)
	{
		return false;
	}
	const FString ChosenName = Chosen->Name;
	const bool bParade = Chosen->IsParade();
	if (!Squad->SelectAssignedSlot(SlotIndex))
	{
		return false;
	}

	if (bParade)
	{
		FireParadeEvents();
	}

	const FSolidBattlePlan* Active = Squad->GetActiveBattlePlan();
	if (!Active || !Active->Is(ChosenName))
	{
		for (int32 Slot = 0; Slot < SolidBattleFormationSlots::MaxAssignedBattlePlans; ++Slot)
		{
			const FSolidBattlePlan* Plan = Squad->GetAssignedBattlePlan(Slot);
			if (Plan && Plan->Is(ChosenName))
			{
				Squad->SelectAssignedSlot(Slot);
				break;
			}
		}
	}

	UE_LOG(LogSolid, Warning, TEXT("%s"), *Squad->GetActiveBattlePlanDebugString());
	return true;
}

bool ASolidGameMode::TeleportSquadToTown(const int32 TownId)
{
	UWorld* World = GetWorld();
	if (!World || !SolidTowns::Find(TownId))
	{
		return false;
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World);
	USolidTerrainMap* Terrain = Streamer ? Streamer->GetTerrainMap() : nullptr;
	USolidWorldChart* WorldMap = Terrain ? Terrain->GetWorldMap() : nullptr;
	APlayerController* PC = World->GetFirstPlayerController();
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	if (!Streamer || !Terrain || !Terrain->IsBuilt() || !WorldMap || !WorldMap->IsLoaded() || !Captain)
	{
		return false;
	}
	if (!Streamer->HasAttemptedStartTownRelocate())
	{
		return false;
	}

	FSolidWorldChartMark Mark;
	if (!WorldMap->FindTownMarker(TownId, Mark))
	{
		return false;
	}

	FVector2D TownXY = FVector2D::ZeroVector;
	if (!WorldMap->TerrainPointToWorld(Mark.TerrainPoint, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY(), TownXY))
	{
		return false;
	}

	const FVector Delta = SolidPortal::SquadDelta(Captain->GetActorLocation(), TownXY);
	const float LandZ = Streamer->GetHeightAt(FVector(TownXY.X, TownXY.Y, 0.f)) + Streamer->CollisionHeightBias;
	float CapsuleHalf = 96.f;
	if (const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent())
	{
		CapsuleHalf = Capsule->GetScaledCapsuleHalfHeight();
	}
	const FVector NewLoc(TownXY.X, TownXY.Y, LandZ + CapsuleHalf + Streamer->SnapHeightPadding);

	Captain->ArriveByPortal(NewLoc, Captain->GetActorRotation().Yaw);
	Streamer->RelocateCompanionsByDelta(Delta);
	NoteTownEntry(TownId);
	RefreshEvents();

	UE_LOG(LogSolid, Warning,
		TEXT("Portal to %s (%d) at (%.0f, %.0f) Z=%.1f"),
		*SolidTowns::NameFor(TownId), TownId, TownXY.X, TownXY.Y, NewLoc.Z);
	return true;
}

void ASolidGameMode::RunDebugShot()
{
	EnsureCompanyAndSquad();
	FireParadeEvents();
	SyncBattlePlans();

	if (Squad)
	{
		for (int32 Slot = 0; Slot < SolidBattleFormationSlots::MaxAssignedBattlePlans; ++Slot)
		{
			const FSolidBattlePlan* Plan = Squad->GetAssignedBattlePlan(Slot);
			if (Plan && Plan->Is(SolidDebugShot::FormationName))
			{
				SelectBattlePlanSlot(Slot);
				break;
			}
		}
		if (USolidCompany* Company = GetCompany())
		{
			TArray<int32> Boxes;
			for (const SolidDebugShot::FWear& Wear : SolidDebugShot::Wear)
			{
				const int32 Companion = Company->FindCompanionIndexByName(Wear.Name);
				if (Companion != INDEX_NONE)
				{
					Boxes.Add(Companion);
				}
			}
			if (Boxes.Num() > 0)
			{
				Squad->SetSelectedCompanions(Boxes);
			}
		}
	}
	EnsureCompanion();

	UWorld* World = GetWorld();
	ASolidTerrainStreamer* Streamer = World ? ASolidTerrainStreamer::FindExisting(World) : nullptr;
	USolidTerrainMap* Terrain = Streamer ? Streamer->GetTerrainMap() : nullptr;
	USolidWorldChart* WorldMap = Terrain ? Terrain->GetWorldMap() : nullptr;
	ASolidCharacter* Captain = FindCaptain(World);
	if (Captain)
	{
		Captain->SetSight(SolidDebugShot::Sight);
	}
	if (Streamer && Terrain && Terrain->IsBuilt() && WorldMap && WorldMap->IsLoaded() && Captain
		&& Streamer->HasAttemptedStartTownRelocate())
	{
		FSolidWorldChartMark Mark;
		FVector2D TownXY = FVector2D::ZeroVector;
		if (WorldMap->FindTownMarker(SolidDebugShot::TownId, Mark)
			&& WorldMap->TerrainPointToWorld(Mark.TerrainPoint, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY(), TownXY))
		{
			TownXY.Y -= SolidDebugShot::SouthOfMarkCm;
			const FVector Delta = SolidPortal::SquadDelta(Captain->GetActorLocation(), TownXY);
			const float LandZ = Streamer->GetHeightAt(FVector(TownXY.X, TownXY.Y, 0.f)) + Streamer->CollisionHeightBias;
			float CapsuleHalf = 96.f;
			if (const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent())
			{
				CapsuleHalf = Capsule->GetScaledCapsuleHalfHeight();
			}
			const FVector NewLoc(TownXY.X, TownXY.Y, LandZ + CapsuleHalf + Streamer->SnapHeightPadding);
			Captain->ArriveByPortal(NewLoc, SolidDebugShot::FacingYawDeg);
			Streamer->RelocateCompanionsByDelta(Delta);
			for (const TObjectPtr<ASolidCompanionCharacter>& Companion : SpawnedCompanions)
			{
				if (Companion)
				{
					Companion->SetActorRotation(FRotator(0.f, SolidDebugShot::FacingYawDeg, 0.f));
				}
			}
		}
	}

	for (const TObjectPtr<ASolidCompanionCharacter>& Companion : SpawnedCompanions)
	{
		if (!Companion)
		{
			continue;
		}
		const SolidDebugShot::FWear* Wear = nullptr;
		for (const SolidDebugShot::FWear& Candidate : SolidDebugShot::Wear)
		{
			if (Companion->GetCharacterDisplayName().Equals(Candidate.Name, ESearchCase::IgnoreCase))
			{
				Wear = &Candidate;
				break;
			}
		}
		if (!Wear)
		{
			continue;
		}
		FLinearColor Torso = FLinearColor::White;
		FLinearColor Legs = FLinearColor::White;
		FLinearColor Skin = FLinearColor::White;
		SolidCompanionColors::ColorsForName(Companion->GetCharacterDisplayName(), Torso, Legs, Skin);
		SolidBodyMesh::ApplyClothingSample(
			Companion->GetMesh(),
			SolidBodyMesh::ShirtMaterialSlot,
			Torso,
			Wear->Shirt.Roughness,
			Wear->Shirt.Specular,
			Wear->Shirt.Metallic,
			Wear->Shirt.bUnlit,
			Wear->Shirt.bFlat);
		SolidBodyMesh::ApplyClothingSample(
			Companion->GetMesh(),
			SolidBodyMesh::TrouserMaterialSlot,
			Legs,
			Wear->Trousers.Roughness,
			Wear->Trousers.Specular,
			Wear->Trousers.Metallic,
			Wear->Trousers.bUnlit,
			Wear->Trousers.bFlat);
	}

	if (!World)
	{
		return;
	}
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(
		Handle,
		FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (UiManager)
			{
				UiManager->TakePlayshot();
			}
		}),
		SolidDebugShot::CaptureDelaySeconds,
		false);
}

bool ASolidGameMode::TeleportSquadToTunnelMouth(const TCHAR EndMarker)
{
	UWorld* World = GetWorld();
	const TCHAR End = SolidLair::IsEndMarker(EndMarker) ? FChar::ToUpper(EndMarker) : 0;
	if (!World || !End)
	{
		return false;
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World);
	USolidTerrainMap* Terrain = Streamer ? Streamer->GetTerrainMap() : nullptr;
	USolidWorldChart* WorldMap = Terrain ? Terrain->GetWorldMap() : nullptr;
	APlayerController* PC = World->GetFirstPlayerController();
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	if (!Streamer || !Terrain || !Terrain->IsBuilt() || !WorldMap || !WorldMap->IsLoaded() || !Captain)
	{
		return false;
	}
	if (!Streamer->HasAttemptedStartTownRelocate())
	{
		return false;
	}

	TArray<SolidLair::FEntrance> Entrances;
	SolidLair::CollectEntrances(WorldMap, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY(), Entrances);
	const SolidLair::FEntrance* Mouth = nullptr;
	for (const SolidLair::FEntrance& Entrance : Entrances)
	{
		if (Entrance.EndMarker == End)
		{
			Mouth = &Entrance;
			break;
		}
	}
	if (!Mouth)
	{
		return false;
	}

	const FVector2D Landing = SolidPortal::NorthOfEntrance(Mouth->WorldXY);
	const FVector Delta = SolidPortal::SquadDelta(Captain->GetActorLocation(), Landing);
	const float LandZ = Streamer->GetHeightAt(FVector(Landing.X, Landing.Y, 0.f)) + Streamer->CollisionHeightBias;
	float CapsuleHalf = 96.f;
	if (const UCapsuleComponent* Capsule = Captain->GetCapsuleComponent())
	{
		CapsuleHalf = Capsule->GetScaledCapsuleHalfHeight();
	}
	const FVector NewLoc(Landing.X, Landing.Y, LandZ + CapsuleHalf + Streamer->SnapHeightPadding);

	Captain->ArriveByPortal(NewLoc, SolidPortal::YawTowardMouth(Mouth->FacingYawDeg));
	Streamer->RelocateCompanionsByDelta(Delta);

	USolidGameState* PlayState = GetConfiguration();
	USolidCaptain* SessionCaptain = GetCompany() ? GetCompany()->GetCaptain() : nullptr;
	if (PlayState && SessionCaptain)
	{
		const SolidEvents::FResult Result = SolidEvents::MarkComplete(
			*PlayState, *SessionCaptain, SolidEvents::IdDrivenFromVillage, WorldStamp());
		if (Result.bFired)
		{
			UE_LOG(LogSolid, Warning, TEXT("Event: Driven from the village recorded by the tunnel portal."));
			SyncBattlePlans();
		}
		if (ASolidCharacter* Landed = FindCaptain(GetWorld()))
		{
			if (Result.bSetTitle)
			{
				Landed->SetCharacterDisplayName(CaptainTitleName(Result.CaptainTitle));
			}
		}
		PresentEventResult(Result);
	}
	RefreshEvents();

	UE_LOG(LogSolid, Warning,
		TEXT("Portal to %s at (%.0f, %.0f) Z=%.1f"),
		SolidLair::IglinTunnels.Name, Landing.X, Landing.Y, NewLoc.Z);
	return true;
}

void ASolidGameMode::EnsureTerrainStreamer()
{
	if (!bAutoSpawnTerrainStreamer)
	{
		return;
	}

	ASolidTerrainStreamer::EnsureExists(GetWorld());
}

ASolidCompanionCharacter* ASolidGameMode::GetCompanion() const
{
	return SpawnedCompanions.Num() > 0 ? SpawnedCompanions[0].Get() : nullptr;
}

ASolidCompanionCharacter* ASolidGameMode::SpawnCompanion(
	UWorld* World,
	APawn* PlayerPawn,
	UClass* ClassToSpawn,
	const FString& DisplayName,
	const int32 SquadSlotIndex,
	const TSoftObjectPtr<USkeletalMesh>& Mesh,
	const ESolidVocation Vocation)
{
	if (!World || !PlayerPawn || !ClassToSpawn)
	{
		return nullptr;
	}

	EnsureCompanyAndSquad();
	const ESolidBattleFormation Formation = Squad
		? Squad->GetActiveFormation()
		: ESolidBattleFormation::Line;
	const ESolidBattleSpacing Spacing = Squad
		? Squad->GetActiveSpacing()
		: ESolidBattleSpacing::Standard;
	const int32 FormationCount = FMath::Max(SolidEvents::SquadCount(*GetConfiguration()), 1);
	const FVector2D Slot = SolidBattleFormationSlots::SlotOffset(
		Formation, SquadSlotIndex, FormationCount, Spacing);

	const FVector PlayerLoc = PlayerPawn->GetActorLocation();
	const FVector PlayerFwd = PlayerPawn->GetActorForwardVector();
	const FVector PlayerRight = PlayerPawn->GetActorRightVector();
	FVector SpawnLoc = PlayerLoc + PlayerFwd * Slot.X + PlayerRight * Slot.Y;

	float CapsuleHalf = 96.f;
	if (const ACharacter* PlayerCharacter = Cast<ACharacter>(PlayerPawn))
	{
		if (const UCapsuleComponent* Capsule = PlayerCharacter->GetCapsuleComponent())
		{
			CapsuleHalf = Capsule->GetScaledCapsuleHalfHeight();
		}
	}

	if (ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::EnsureExists(World))
	{
		const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
		SpawnLoc.Z = LandZ + CapsuleHalf + Streamer->SnapHeightPadding;
	}

	const FTransform SpawnTransform(PlayerPawn->GetActorRotation(), SpawnLoc);
	ASolidCompanionCharacter* Companion = World->SpawnActorDeferred<ASolidCompanionCharacter>(
		ClassToSpawn,
		SpawnTransform,
		this,
		nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Companion)
	{
		UE_LOG(LogSolid, Error, TEXT("Failed to spawn companion %s."), *DisplayName);
		return nullptr;
	}

	const float Behind = FMath::Abs(Slot.X);
	Companion->FollowDistance = FMath::Max(Behind, 120.f);
	Companion->SideOffset = Slot.Y;
	Companion->CatchUpDistance = FMath::Max(700.f, Behind + 400.f);
	Companion->SetCompanionMesh(Mesh);
	Companion->SetSquadSlotIndex(SquadSlotIndex);
	Companion->SetVocation(Vocation);
	Companion->SetCharacterDisplayName(DisplayName);
	FLinearColor TorsoColor;
	FLinearColor LegColor;
	FLinearColor SkinColor;
	SolidCompanionColors::ColorsForName(DisplayName, TorsoColor, LegColor, SkinColor);
	USolidCompany* Company = GetCompany();
	if (Company)
	{
		if (const FSolidCompanion* Record = Company->GetCompanion(Company->FindCompanionIndexByName(DisplayName)))
		{
			TorsoColor = Record->TorsoColor;
			LegColor = Record->LegColor;
			SkinColor = Record->SkinColor;
		}
	}
	Companion->SetBodyColors(TorsoColor, LegColor, SkinColor);
	CopyBodyControls(
		Companion,
		Company ? Company->GetCompanion(Company->FindCompanionIndexByName(DisplayName)) : nullptr,
		DisplayName);
	Companion->SetFollowTarget(PlayerPawn);
	Companion->FinishSpawning(SpawnTransform);

	UE_LOG(LogSolid, Warning,
		TEXT("Spawned companion %s slot=%d at %s (fwd=%.0f right=%.0f) following %s"),
		*DisplayName, SquadSlotIndex, *SpawnLoc.ToCompactString(), Slot.X, Slot.Y, *PlayerPawn->GetName());
	return Companion;
}

void ASolidGameMode::RefreshFieldedSquad()
{
	EnsureCompanion();
}

void ASolidGameMode::EnsureCompanion()
{
	struct FRefreshCaptainName
	{
		ASolidGameMode* GameMode = nullptr;
		~FRefreshCaptainName()
		{
			if (ASolidCharacter* Captain = FindCaptain(GameMode ? GameMode->GetWorld() : nullptr))
			{
				Captain->UpdateNameLabelVisibility();
			}
		}
	} Refresh{this};

	if (IsInClosedVisit())
	{
		for (const TObjectPtr<ASolidCompanionCharacter>& Companion : SpawnedCompanions)
		{
			if (Companion)
			{
				Companion->Destroy();
			}
		}
		SpawnedCompanions.Reset();
		return;
	}

	if (!bAutoSpawnCompanion)
	{
		return;
	}

	EnsureCompanyAndSquad();

	// Drop stale entries (PIE teardown / destroyed actors).
	SpawnedCompanions.RemoveAll([](const TObjectPtr<ASolidCompanionCharacter>& Companion)
	{
		return !IsValid(Companion);
	});

	const int32 Wanted = SolidEvents::SquadCount(*GetConfiguration());
	TArray<FSolidCompanion> Fielded;
	if (Squad)
	{
		Squad->CollectFieldedCompanions(Wanted, Fielded);
	}
	USolidCompany* Company = GetCompany();

	for (int32 Index = SpawnedCompanions.Num() - 1; Index >= 0; --Index)
	{
		ASolidCompanionCharacter* Companion = SpawnedCompanions[Index];
		const int32 Slot = Companion ? Companion->GetSquadSlotIndex() : INDEX_NONE;
		const bool bKeep = Companion
			&& Fielded.IsValidIndex(Slot)
			&& Companion->GetCharacterDisplayName() == Fielded[Slot].Name;
		if (bKeep)
		{
			const TSoftObjectPtr<USkeletalMesh> Mesh = ResolveFieldedMesh(Company, Fielded[Slot]);
			if (Companion->GetCompanionMesh().ToSoftObjectPath() != Mesh.ToSoftObjectPath())
			{
				Companion->SetCompanionMesh(Mesh);
			}
			if (!Companion->GetTorsoColor().Equals(Fielded[Slot].TorsoColor)
				|| !Companion->GetLegColor().Equals(Fielded[Slot].LegColor)
				|| !Companion->GetSkinColor().Equals(Fielded[Slot].SkinColor))
			{
				Companion->SetBodyColors(
					Fielded[Slot].TorsoColor,
					Fielded[Slot].LegColor,
					Fielded[Slot].SkinColor);
			}
			if (Companion->GetBodyHeight() != Fielded[Slot].BodyHeight
				|| Companion->GetBodyBuild() != Fielded[Slot].BodyBuild
				|| Companion->GetBodyGender() != Fielded[Slot].BodyGender)
			{
				Companion->SetBodyControls(
					Fielded[Slot].BodyHeight,
					Fielded[Slot].BodyBuild,
					Fielded[Slot].BodyGender);
			}
			continue;
		}

		if (Companion)
		{
			UE_LOG(LogSolid, Warning,
				TEXT("Removed companion %s (max squad %d)."),
				*Companion->GetCharacterDisplayName(),
				Wanted);
			Companion->Destroy();
		}
		SpawnedCompanions.RemoveAt(Index);
	}

	if (SpawnedCompanions.Num() >= Fielded.Num())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	// Wait for the streamer to finish the one-shot location-0 relocate so companions
	// spawn next to the Captain at the starting town, not at the map PlayerStart.
	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World);
	if (Streamer && !Streamer->HasAttemptedStartTownRelocate())
	{
		return;
	}

	UClass* ClassToSpawn = CompanionClass
		? CompanionClass.Get()
		: ASolidCompanionCharacter::StaticClass();

	auto HasSlot = [this](const int32 Slot) -> bool
	{
		for (const TObjectPtr<ASolidCompanionCharacter>& Companion : SpawnedCompanions)
		{
			if (Companion && Companion->GetSquadSlotIndex() == Slot)
			{
				return true;
			}
		}
		return false;
	};

	for (int32 Slot = 0; Slot < Fielded.Num(); ++Slot)
	{
		if (HasSlot(Slot))
		{
			continue;
		}
		const TSoftObjectPtr<USkeletalMesh> Mesh = ResolveFieldedMesh(Company, Fielded[Slot]);
		if (ASolidCompanionCharacter* Companion = SpawnCompanion(
			World, PlayerPawn, ClassToSpawn, Fielded[Slot].Name, Slot, Mesh, Fielded[Slot].Vocation))
		{
			SpawnedCompanions.Add(Companion);
		}
	}
}

void ASolidGameMode::ChooseForagePiles(const USolidTerrainMap* Map)
{
	if (bForageChosen || !Map || !Map->IsBuilt())
	{
		return;
	}
	if (!SolidForage::WorldHasPiles(IsInClosedVisit()))
	{
		return;
	}

	SolidForestTrees::FScatterParams Trees;
	Trees.Density = ForestTreeDensity;
	Trees.JitterCm = ForestTreeJitterCm;

	TArray<int32> TreePoints;
	SolidForestTrees::CollectChosenPointIndices(Map->GetPoints(), ForestTreeSeed, Trees, TreePoints);

	SolidForage::FScatterParams Piles;
	Piles.Density = SolidForage::Density;
	Piles.MaxPiles = SolidForage::MaxPiles;
	Piles.JitterCm = ForestTreeJitterCm;
	SolidForage::CollectChoices(
		Map->GetPoints(), TreePoints, SolidForage::Seed, Piles, ForageChoices);

	bForageChosen = true;
	UE_LOG(LogSolid, Warning, TEXT("Chose %d forage piles"), ForageChoices.Num());
}

void ASolidGameMode::SeedForagePiles()
{
	if (!bForageChosen || ForageChoices.Num() == 0)
	{
		return;
	}
	if (!SolidForage::WorldHasPiles(IsInClosedVisit()))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World);
	const USolidTerrainMap* Map = Streamer ? Streamer->GetTerrainMap() : nullptr;
	if (!Map || !Map->IsBuilt())
	{
		return;
	}

	TArray<int32> Ready;
	SolidForage::CollectReadyToSeed(
		Map->GetPoints(), ForageChoices, GetConfiguration()->TakenForagePiles, SeededForage, Ready);
	if (Ready.Num() == 0)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	int32 Spawned = 0;
	for (const int32 Index : Ready)
	{
		const SolidForage::FChoice& Choice = ForageChoices[Index];
		FVector SpawnLoc(Choice.XY.X, Choice.XY.Y, 0.f);
		const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
		SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;

		ASolidForagePile* Pile = World->SpawnActor<ASolidForagePile>(
			ASolidForagePile::StaticClass(), SpawnLoc, FRotator::ZeroRotator, SpawnParams);
		if (!Pile)
		{
			continue;
		}

		Pile->SetChoice(Index, Choice.ItemId);
		Pile->BuildVisuals();
		SpawnedForagePiles.Add(Pile);
		SeededForage.Add(Index);
		++Spawned;
	}

	if (Spawned > 0)
	{
		UE_LOG(LogSolid, Warning, TEXT("Seeded %d forage piles"), Spawned);
	}
}

int32 ASolidGameMode::PlaceEncounterMarks(const USolidTerrainMap* Map)
{
	if (!Map || !Map->IsBuilt())
	{
		return 0;
	}
	if (!SolidEncounter::WorldHasEncounters(IsInClosedVisit()))
	{
		return 0;
	}
	if (!bForageChosen)
	{
		ChooseForagePiles(Map);
	}

	SolidForestTrees::FScatterParams Trees;
	Trees.Density = ForestTreeDensity;
	Trees.JitterCm = ForestTreeJitterCm;

	TArray<int32> TreePoints;
	SolidForestTrees::CollectChosenPointIndices(Map->GetPoints(), ForestTreeSeed, Trees, TreePoints);

	TArray<int32> ForagePoints;
	ForagePoints.Reserve(ForageChoices.Num());
	for (const SolidForage::FChoice& Choice : ForageChoices)
	{
		ForagePoints.Add(Choice.PointIndex);
	}

	const USolidWorldChart* WorldMap = Map->GetWorldMap();
	if (!WorldMap)
	{
		return 0;
	}

	const USolidGameState* State = GetConfiguration();
	TArray<FSolidWorldChartMark> EncounterMarks;
	WorldMap->CollectEncounterMarks(EncounterMarks);
	int32 Chosen = 0;
	for (const FSolidWorldChartMark& Mark : EncounterMarks)
	{
		const SolidEncounter::FStaticEncounter* Def = SolidEncounter::FindByName(Mark.Name);
		if (!Def)
		{
			continue;
		}
		const bool bDisabled = State && SolidEncounter::IsDisabled(*State, Def->Name);
		FVector2D Place = FVector2D::ZeroVector;
		if (!WorldMap->TerrainPointToWorld(
			Mark.TerrainPoint, Map->GetWorldMinXY(), Map->GetWorldMaxXY(), Place))
		{
			continue;
		}
		Chosen += SolidEncounter::PlaceMark(
			Encounters,
			*Def,
			bDisabled,
			IsInClosedVisit(),
			State,
			Map->GetPoints(),
			TreePoints,
			ForagePoints,
			Place,
			Map->PointSpacing);
	}
	return Chosen;
}

void ASolidGameMode::PlaceFiredEncounters()
{
	if (!bMonstersChosen)
	{
		return;
	}
	if (!SolidEncounter::WorldHasEncounters(IsInClosedVisit()))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World);
	const USolidTerrainMap* Map = Streamer ? Streamer->GetTerrainMap() : nullptr;
	const int32 Before = Encounters.Num();
	const int32 Chosen = PlaceEncounterMarks(Map);
	if (Encounters.Num() > Before)
	{
		UE_LOG(LogSolid, Warning, TEXT("Placed %d monsters across %d encounters after an event"),
			Chosen, Encounters.Num() - Before);
		SeedMonsters();
	}
}

void ASolidGameMode::ChooseMonsters(const USolidTerrainMap* Map)
{
	if (bMonstersChosen || !Map || !Map->IsBuilt())
	{
		return;
	}
	if (!SolidEncounter::WorldHasEncounters(IsInClosedVisit()))
	{
		return;
	}

	Encounters.Reset();
	const int32 Chosen = PlaceEncounterMarks(Map);
	bMonstersChosen = true;
	UE_LOG(LogSolid, Warning, TEXT("Chose %d monsters across %d encounters"), Chosen, Encounters.Num());
}

void ASolidGameMode::DisableEncounter(const TCHAR* Name)
{
	if (USolidGameState* State = GetConfiguration())
	{
		SolidEncounter::Disable(*State, Name);
	}
	if (!Name || !Name[0])
	{
		return;
	}
	Encounters.RemoveAll([Name](const FSolidEncounter& Encounter)
	{
		return Encounter.Definition.Name
			&& FCString::Stricmp(Encounter.Definition.Name, Name) == 0;
	});
}

void ASolidGameMode::SeedMonsters()
{
	if (!bMonstersChosen || Encounters.Num() == 0)
	{
		return;
	}
	if (!SolidEncounter::WorldHasEncounters(IsInClosedVisit()))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown)
	{
		return;
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World);
	const USolidTerrainMap* Map = Streamer ? Streamer->GetTerrainMap() : nullptr;
	if (!Map || !Map->IsBuilt())
	{
		return;
	}

	int32 Spawned = 0;
	for (FSolidEncounter& Encounter : Encounters)
	{
		for (FSolidMonsterGroup& Group : Encounter.Groups)
		{
			TArray<int32> Ready;
			Group.CollectReadyToSeed(Map->GetPoints(), Group.Seeded, Ready);
			for (const int32 Index : Ready)
			{
				FSolidMonster* Member = Group.Get(Index);
				if (!Member)
				{
					continue;
				}

				FVector Ground(Member->XY.X, Member->XY.Y, 0.f);
				const float LandZ = Streamer->GetHeightAt(Ground) + Streamer->CollisionHeightBias;
				Ground.Z = LandZ + Streamer->SnapHeightPadding;
				if (!Member->Spawn(World, Ground))
				{
					continue;
				}

				Group.Seeded.Add(Index);
				++Spawned;
			}
		}
	}

	if (Spawned > 0)
	{
		UE_LOG(LogSolid, Warning, TEXT("Seeded %d monsters"), Spawned);
	}
}

bool ASolidGameMode::TakeForagePile(ASolidForagePile* Pile)
{
	if (!Pile)
	{
		return false;
	}
	const int32 Index = Pile->GetChoiceIndex();
	if (!ForageChoices.IsValidIndex(Index))
	{
		return false;
	}
	if (!SolidForage::TakePile(*GetConfiguration(), Index, ForageChoices[Index].ItemId))
	{
		return false;
	}

	SpawnedForagePiles.Remove(Pile);
	Pile->Destroy();
	return true;
}

void ASolidGameMode::EnsureVegetation()
{
	if (!bAutoSpawnVegetation)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	SpawnedForestTrees.RemoveAll([](const TObjectPtr<ASolidTree>& Tree)
	{
		return !IsValid(Tree);
	});
	SpawnedTownBuildings.RemoveAll([](const TObjectPtr<ASolidBuilding>& Building)
	{
		return !IsValid(Building);
	});
	SpawnedTownSigns.RemoveAll([](const TObjectPtr<ASolidTownSign>& Sign)
	{
		return !IsValid(Sign);
	});
	SpawnedNameSigns.RemoveAll([](const TObjectPtr<ASolidNameSign>& Sign)
	{
		return !IsValid(Sign);
	});
	SpawnedLairEntrances.RemoveAll([](const TObjectPtr<ASolidLairEntrance>& Entrance)
	{
		return !IsValid(Entrance);
	});
	SpawnedBridges.RemoveAll([](const TObjectPtr<ASolidBridge>& Bridge)
	{
		return !IsValid(Bridge);
	});

	if (SpawnedForestTrees.Num() == 0)
	{
		for (TActorIterator<ASolidTree> It(World); It; ++It)
		{
			SpawnedForestTrees.Add(*It);
		}
	}

	if (SpawnedTownBuildings.Num() == 0)
	{
		for (TActorIterator<ASolidBuilding> It(World); It; ++It)
		{
			SpawnedTownBuildings.Add(*It);
		}
	}

	if (SpawnedTownSigns.Num() == 0)
	{
		for (TActorIterator<ASolidTownSign> It(World); It; ++It)
		{
			SpawnedTownSigns.Add(*It);
		}
	}

	if (SpawnedNpcs.Num() == 0)
	{
		for (TActorIterator<ASolidNpc> It(World); It; ++It)
		{
			SpawnedNpcs.Add(*It);
		}
	}

	if (SpawnedNameSigns.Num() == 0)
	{
		for (TActorIterator<ASolidNameSign> It(World); It; ++It)
		{
			SpawnedNameSigns.Add(*It);
		}
	}

	if (SpawnedLairEntrances.Num() == 0)
	{
		for (TActorIterator<ASolidLairEntrance> It(World); It; ++It)
		{
			SpawnedLairEntrances.Add(*It);
		}
	}

	if (SpawnedBridges.Num() == 0)
	{
		for (TActorIterator<ASolidBridge> It(World); It; ++It)
		{
			SpawnedBridges.Add(*It);
		}
	}

	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::EnsureExists(World);
	if (!Streamer || !Streamer->GetTerrainMap() || !Streamer->GetTerrainMap()->IsBuilt())
	{
		World->GetTimerManager().SetTimer(
			VegetationSpawnTimer, this, &ASolidGameMode::EnsureVegetation, 0.25f, false);
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (SpawnedForestTrees.Num() == 0)
	{
		SolidForestTrees::FScatterParams Scatter;
		Scatter.Density = ForestTreeDensity;
		Scatter.JitterCm = ForestTreeJitterCm;

		TArray<FVector2D> Positions;
		SolidForestTrees::CollectSpawnPositions(
			Streamer->GetTerrainMap(), ForestTreeSeed, Scatter, Positions);

		FRandomStream Rng(ForestTreeSeed != 0 ? ForestTreeSeed : 1337);
		int32 Spawned = 0;
		for (const FVector2D& XY : Positions)
		{
			FVector SpawnLoc(XY.X, XY.Y, 0.f);
			const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
			SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;

			const float Yaw = Rng.FRandRange(0.f, 360.f);
			ASolidTree* Tree = World->SpawnActor<ASolidTree>(
				ASolidTree::StaticClass(), SpawnLoc, FRotator(0.f, Yaw, 0.f), SpawnParams);
			if (!Tree)
			{
				continue;
			}

			Tree->ApplyRandomVariation(Rng);
			Tree->BuildVisuals();
			SpawnedForestTrees.Add(Tree);
			++Spawned;
		}

		UE_LOG(LogSolid, Warning,
			TEXT("Spawned %d forest trees (density=%.2f)"),
			Spawned, ForestTreeDensity);
	}

	TArray<SolidTownSigns::FPlacement> SignPlacements;
	TArray<SolidLair::FEntrance> TunnelEntrances;
	if (const USolidWorldChart* WorldMap = Streamer->GetTerrainMap()->GetWorldMap())
	{
		const FVector2D WorldMin = Streamer->GetTerrainMap()->GetWorldMinXY();
		const FVector2D WorldMax = Streamer->GetTerrainMap()->GetWorldMaxXY();
		SolidTownSigns::CollectPlacements(WorldMap, WorldMin, WorldMax, SignPlacements);
		SolidLair::CollectEntrances(WorldMap, WorldMin, WorldMax, TunnelEntrances);
	}

	if (SpawnedTownBuildings.Num() == 0)
	{
		SolidTownBuildings::FScatterParams BuildingParams;
		BuildingParams.Density = TownBuildingDensity;
		BuildingParams.MinSeparationCm = TownBuildingMinSeparationCm;

		TArray<SolidTownBuildings::FPlacement> Placements;
		SolidTownBuildings::CollectPlacements(
			Streamer->GetTerrainMap(), TownBuildingSeed, BuildingParams, Placements, SignPlacements);

		int32 Spawned = 0;
		for (const SolidTownBuildings::FPlacement& Placement : Placements)
		{
			FVector SpawnLoc(Placement.CenterXY.X, Placement.CenterXY.Y, 0.f);
			const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
			SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;

			ASolidBuilding* Building = World->SpawnActor<ASolidBuilding>(
				ASolidBuilding::StaticClass(),
				SpawnLoc,
				FRotator(0.f, Placement.YawDeg, 0.f),
				SpawnParams);
			if (!Building)
			{
				continue;
			}

			Building->FootprintXCm = Placement.FootprintXCm;
			Building->FootprintYCm = Placement.FootprintYCm;
			Building->BodyHeightCm = Placement.BodyHeightCm;
			Building->RoofHeightCm = Placement.RoofHeightCm;
			Building->BuildVisuals();
			SpawnedTownBuildings.Add(Building);
			++Spawned;
		}

		if (const USolidWorldChart* GateMap = Streamer->GetTerrainMap()->GetWorldMap())
		{
			TArray<SolidWallgate::FPiece> GatePieces;
			SolidWallgate::CollectPieces(
				GateMap,
				Streamer->GetTerrainMap()->GetWorldMinXY(),
				Streamer->GetTerrainMap()->GetWorldMaxXY(),
				GatePieces);
			for (const SolidWallgate::FPiece& Piece : GatePieces)
			{
				FVector SpawnLoc(Piece.CenterXY.X, Piece.CenterXY.Y, 0.f);
				// The centre of a long curtain can sit on the slope. The top is measured
				// from the marker, so both sides of the gate share one level.
				const FVector Ground(Piece.MarkerXY.X, Piece.MarkerXY.Y, 0.f);
				const float LandZ = Streamer->GetHeightAt(Ground) + Streamer->CollisionHeightBias;
				SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;

				ASolidBuilding* Building = World->SpawnActor<ASolidBuilding>(
					ASolidBuilding::StaticClass(),
					SpawnLoc,
					FRotator(0.f, Piece.YawDeg, 0.f),
					SpawnParams);
				if (!Building)
				{
					continue;
				}

				Building->FootprintXCm = Piece.FootprintXCm;
				Building->FootprintYCm = Piece.FootprintYCm;
				Building->BodyHeightCm = Piece.BodyHeightCm;
				Building->RoofHeightCm = Piece.RoofHeightCm;
				if (Piece.bStoneWall)
				{
					Building->BodyColor = SolidWallgate::StoneColor();
				}
				Building->BuildVisuals();
				SpawnedTownBuildings.Add(Building);
				++Spawned;
			}
		}

		UE_LOG(LogSolid, Warning,
			TEXT("Spawned %d town buildings (density=%.2f)"),
			Spawned, TownBuildingDensity);
	}

	if (SpawnedTownSigns.Num() == 0)
	{
		int32 Spawned = 0;
		for (const SolidTownSigns::FPlacement& Placement : SignPlacements)
		{
			FVector SpawnLoc(Placement.WorldXY.X, Placement.WorldXY.Y, 0.f);
			const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
			SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;

			ASolidTownSign* Sign = World->SpawnActor<ASolidTownSign>(
				ASolidTownSign::StaticClass(),
				SpawnLoc,
				FRotator(0.f, Placement.YawDeg, 0.f),
				SpawnParams);
			if (!Sign)
			{
				continue;
			}

			Sign->SetTownName(Placement.Name);
			Sign->BuildVisuals();
			SpawnedTownSigns.Add(Sign);
			++Spawned;
		}

		UE_LOG(LogSolid, Warning, TEXT("Spawned %d town signs"), Spawned);
	}

	if (SpawnedNpcs.Num() == 0)
	{
		const USolidWorldChart* NpcMap = Streamer->GetTerrainMap()->GetWorldMap();
		FSolidWorldChartMark Dragongate;
		FVector2D MarkXY = FVector2D::ZeroVector;
		if (NpcMap
			&& NpcMap->FindTownMarker(SolidTowns::Dragongate, Dragongate)
			&& NpcMap->TerrainPointToWorld(
				Dragongate.TerrainPoint,
				Streamer->GetTerrainMap()->GetWorldMinXY(),
				Streamer->GetTerrainMap()->GetWorldMaxXY(),
				MarkXY))
		{
			struct FPerson
			{
				const TCHAR* Mesh;
				FVector2D Place;
			};
			const FPerson People[] = {
				{ ASolidNpc::LeftFigureMeshPath, ASolidNpc::PlaceOnCaptainLeft(MarkXY) },
				{ ASolidNpc::FigureMeshPath, ASolidNpc::Place(MarkXY) },
				{ ASolidNpc::RightFigureMeshPath, ASolidNpc::PlaceOnCaptainRight(MarkXY) },
			};
			for (const FPerson& Person : People)
			{
				FVector SpawnLoc(Person.Place.X, Person.Place.Y, 0.f);
				const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
				SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;
				const FTransform SpawnTransform(
					FRotator(0.f, ASolidNpc::FacesCaptainYawDeg, 0.f),
					SpawnLoc);

				ASolidNpc* Npc = World->SpawnActorDeferred<ASolidNpc>(
					ASolidNpc::StaticClass(),
					SpawnTransform,
					this,
					nullptr,
					ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
				if (!Npc)
				{
					continue;
				}

				Npc->UseFigure(Person.Mesh);
				Npc->FinishSpawning(SpawnTransform);
				Npc->BuildVisuals();
				SpawnedNpcs.Add(Npc);
				UE_LOG(
					LogSolid,
					Warning,
					TEXT("Spawned the person %s at (%.0f, %.0f, %.0f)"),
					Person.Mesh,
					SpawnLoc.X,
					SpawnLoc.Y,
					SpawnLoc.Z);
			}
		}
	}

	if (SpawnedLairEntrances.Num() == 0)
	{
		int32 TunnelMouths = 0;
		for (const SolidLair::FEntrance& Entrance : TunnelEntrances)
		{
			FVector SpawnLoc(Entrance.WorldXY.X, Entrance.WorldXY.Y, 0.f);
			const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
			SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;

			ASolidLairEntrance* Mouth = World->SpawnActor<ASolidLairEntrance>(
				ASolidLairEntrance::StaticClass(),
				SpawnLoc,
				FRotator(0.f, Entrance.FacingYawDeg, 0.f),
				SpawnParams);
			if (!Mouth)
			{
				continue;
			}

			Mouth->SetLairEnd(Entrance.EndMarker);
			Mouth->BuildVisuals();
			SpawnedLairEntrances.Add(Mouth);
			++TunnelMouths;
		}

		UE_LOG(LogSolid, Warning, TEXT("Spawned %d tunnel mouths"), TunnelMouths);
	}

	TArray<FSolidStronghold*> Owned;
	if (USolidCompany* Company = GetCompany())
	{
		if (FSolidStronghold* Active = Company->GetStronghold())
		{
			Owned.Add(Active);
		}
	}
	for (const TUniquePtr<FSolidStronghold>& Previous : GetConfiguration()->PreviousStrongholds)
	{
		if (Previous)
		{
			Owned.Add(Previous.Get());
		}
	}
	SolidStronghold::SpawnStrongholds(
		World,
		Streamer,
		Owned,
		SpawnParams,
		SpawnedStrongholdExteriors);

	if (SpawnedNameSigns.Num() == 0)
	{
		const USolidCompany* Company = GetCompany();
		const FSolidStronghold* Active = Company ? Company->GetStronghold() : nullptr;
		USolidTerrainMap* Terrain = Streamer->GetTerrainMap();
		const USolidWorldChart* Map = Terrain ? Terrain->GetWorldMap() : nullptr;
		if (SolidNameSigns::StandsFor(Active, Active))
		{
			const SolidNameSigns::FWorldPlace Place = Terrain
				? SolidNameSigns::WorldPlace(*Active, Map, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY())
				: SolidNameSigns::WorldPlace(*Active, Map);
			FVector SpawnLoc(Place.XY.X, Place.XY.Y, 0.f);
			const float LandZ = Streamer->GetHeightAt(SpawnLoc) + Streamer->CollisionHeightBias;
			SpawnLoc.Z = LandZ + Streamer->SnapHeightPadding;

			ASolidNameSign* Sign = World->SpawnActor<ASolidNameSign>(
				ASolidNameSign::StaticClass(),
				SpawnLoc,
				FRotator(0.f, Place.YawDeg, 0.f),
				SpawnParams);
			if (Sign)
			{
				Sign->SetStrongholdName(Active->Name);
				Sign->BuildVisuals();
				SpawnedNameSigns.Add(Sign);
				UE_LOG(LogSolid, Warning, TEXT("Spawned the stronghold name sign"));
			}
		}
	}
	TArray<const FSolidStronghold*> SiteCompany;
	SiteCompany.Reserve(Owned.Num());
	for (FSolidStronghold* Stronghold : Owned)
	{
		SiteCompany.Add(Stronghold);
	}
	ASolidStrongholdSite::Spawn(
		World,
		Streamer,
		SiteCompany,
		SpawnParams,
		SpawnedStrongholdSites,
		bSpawnedStrongholdSites);

	if (SpawnedBridges.Num() == 0)
	{
		USolidTerrainMap* Terrain = Streamer->GetTerrainMap();
		USolidWorldChart* BridgeMap = Terrain ? Terrain->GetWorldMap() : nullptr;
		if (BridgeMap && BridgeMap->IsLoaded())
		{
			const FVector2D TerrainMin = Terrain->GetWorldMinXY();
			const FVector2D TerrainMax = Terrain->GetWorldMaxXY();
			const APawn* Pawn = World->GetFirstPlayerController()
				? World->GetFirstPlayerController()->GetPawn()
				: nullptr;
			const FVector PawnAt = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
			UE_LOG(LogSolid, Warning,
				TEXT("Bridge frame terrain (%.0f, %.0f)-(%.0f, %.0f) pawn (%.0f, %.0f, %.0f)"),
				TerrainMin.X, TerrainMin.Y, TerrainMax.X, TerrainMax.Y,
				PawnAt.X, PawnAt.Y, PawnAt.Z);
			for (const FSolidWorldChartMark& Mark : BridgeMap->Marks)
			{
				if (Mark.Kind != ESolidWorldChartMarkKind::Bridge)
				{
					continue;
				}
				FVector2D Shifted = FVector2D::ZeroVector;
				if (!BridgeMap->TerrainPointToWorld(Mark.TerrainPoint, TerrainMin, TerrainMax, Shifted))
				{
					continue;
				}
				UE_LOG(LogSolid, Warning,
					TEXT("Bridge mark '%s' terrain (%d, %d) world (%.0f, %.0f)"),
					*Mark.Name, Mark.TerrainPoint.X, Mark.TerrainPoint.Y, Shifted.X, Shifted.Y);
			}

			TArray<SolidBridge::FBridge> Bridges;
			SolidBridge::FromMarkers(
				*BridgeMap,
				[Streamer](const float X, const float Y)
				{
					return Streamer->GetHeightAt(FVector(X, Y, 0.f));
				},
				Bridges,
				TerrainMin,
				TerrainMax);

			int32 Spawned = 0;
			for (const SolidBridge::FBridge& Bridge : Bridges)
			{
				ASolidBridge* Actor = World->SpawnActor<ASolidBridge>(
					ASolidBridge::StaticClass(),
					FVector::ZeroVector,
					FRotator::ZeroRotator,
					SpawnParams);
				if (!Actor)
				{
					UE_LOG(LogSolid, Warning, TEXT("Bridge actor failed to spawn"));
					continue;
				}
				SolidBridge::FBridge Spec = Bridge;
				if (Spec.bIglinRelion && GetConfiguration()->bIglinBridgeRepaired)
				{
					Spec.bBroken = false;
				}
				Actor->SetBridge(Spec);
				SpawnedBridges.Add(Actor);
				++Spawned;
				const FVector At = Actor->GetActorLocation();
				const float PawnDist = Pawn ? FVector::Dist2D(At, PawnAt) : -1.f;
				UE_LOG(LogSolid, Warning,
					TEXT("Bridge actor at (%.0f, %.0f, %.0f) pawn distance %.0f"),
					At.X, At.Y, At.Z, PawnDist);
			}
			UE_LOG(LogSolid, Warning, TEXT("Spawned %d bridges"), Spawned);
		}
		else
		{
			UE_LOG(LogSolid, Warning, TEXT("Bridge spawn skipped: %s"),
				BridgeMap ? TEXT("chart not loaded") : TEXT("no chart"));
		}
	}
	else
	{
		UE_LOG(LogSolid, Warning, TEXT("Bridge spawn skipped: %d already present"), SpawnedBridges.Num());
	}

	ChooseForagePiles(Streamer->GetTerrainMap());
	SeedForagePiles();
	ChooseMonsters(Streamer->GetTerrainMap());
	SeedMonsters();
}

namespace
{
	/** True while the copied kit still has armour on the body. */
	bool CaptainStillStanding(const SolidInventory::FLoadout& Loadout)
	{
		const int32 Body = SolidInventory::WornIndex(SolidInventory::ESlot::Body);
		if (Body == INDEX_NONE)
		{
			return false;
		}
		const FSolidItem& Worn = Loadout.Worn[Body];
		return Worn.IsArmour() && Worn.Armour.Strength > 0.f;
	}

	FSolidMonsterGroup* GroupThatDetects(TArray<FSolidEncounter>& Encounters, const FVector2D& Here)
	{
		for (FSolidEncounter& Encounter : Encounters)
		{
			for (FSolidMonsterGroup& Group : Encounter.Groups)
			{
				for (int32 Index = 0; Index < Group.Num(); ++Index)
				{
					const FSolidMonster* Monster = Group.Get(Index);
					if (Monster && Monster->Detects(Here))
					{
						return &Group;
					}
				}
			}
		}
		return nullptr;
	}
}

void ASolidGameMode::AdvanceBattle(const float DeltaSeconds, const FVector& CaptainLocation)
{
	if (IsInClosedVisit())
	{
		return;
	}
	if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds < 0.f)
	{
		return;
	}

	if (!Battle)
	{
		if (!Squad)
		{
			return;
		}
		FSolidMonsterGroup* Detected = GroupThatDetects(Encounters, FVector2D(CaptainLocation.X, CaptainLocation.Y));
		if (!Detected)
		{
			return;
		}
		if (const USolidGameState* State = GetConfiguration())
		{
			BattleLoadout = State->Inventory;
		}
		else
		{
			BattleLoadout = SolidInventory::StartingLoadout();
		}
		Battle = MakeUnique<FSolidBattle>(Squad, Detected);
		Battle->Inventory = &BattleLoadout;
	}

	if (const USolidGameState* State = GetConfiguration())
	{
		Battle->FieldedCount = SolidEvents::SquadCount(*State);
	}
	else
	{
		Battle->FieldedCount = 0;
	}

	if (!CaptainStillStanding(BattleLoadout))
	{
		WakeFromBattleDeath();
		return;
	}
	Battle->Advance(DeltaSeconds);
	if (!CaptainStillStanding(BattleLoadout))
	{
		WakeFromBattleDeath();
	}
}
