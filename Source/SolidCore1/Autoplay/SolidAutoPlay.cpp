#include "SolidAutoPlay.h"

#include "SolidCharacter.h"
#include "SolidCore1.h"
#include "SolidClickMove.h"
#include "SolidGameMode.h"
#include "UI/SolidUiManager.h"
#include "UI/SolidUiPanel.h"
#include "Menus/SolidConfirmation.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "HUD/SolidPointer.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputKeyEventArgs.h"
#include "Sight/SolidSightManager.h"
#include "SolidGameInstance.h"
#include "SolidGameState.h"
#include "Journal/SolidJournal.h"
#include "SolidWorldTime.h"
#include "HAL/PlatformTime.h"
#include "Company/SolidCaptain.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Events/SolidMessages.h"
#include "HUD/SolidHUD.h"
#include "Inventory/SolidInventory.h"
#include "Lairs/SolidLair.h"
#include "Lairs/SolidLairEntrance.h"
#include "Lairs/SolidLairInterior.h"
#include "Events/SolidEncounter.h"
#include "Strongholds/Actors/SolidStrongholdInterior.h"
#include "Strongholds/Dungeon/SolidDungeonLevel.h"
#include "Strongholds/Furnishings/SolidStrongholdGrid.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "Strongholds/Furnishings/SolidFurnishings.h"
#include "Terrain/SolidTerrainMap.h"
#include "Terrain/SolidTerrainStreamer.h"
#include "Terrain/SolidWorldChart.h"
#include "Company/SolidSquad.h"
#include "Company/SolidCompany.h"
#include "BattlePlans/SolidBattlePlan.h"
#include "Company/SolidSquadBuilder.h"
#include "Menus/SolidPortal.h"
#include "Company/SolidCompanionCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Towns/SolidTowns.h"
#include "Strongholds/Sites/SolidStrongholdSite.h"
#include "Algo/Reverse.h"
#include "Misc/Parse.h"

using FStep = FSolidAutoPlay::FStep;
using EWalk = FSolidAutoPlay::EWalk;

const FSolidAutoPlay::FScript FSolidAutoPlay::Scripts[FSolidAutoPlay::ScriptsCount] = {
	{ TEXT("Full-playthrough"), Script, ScriptCount, true, true },
	{ TEXT("Companion parade"), Parade, ParadeCount, false, false },
	{ TEXT("Dragongate look"), DragongateLook, DragongateLookCount, false, false },
	{ TEXT("Playshot"), Playshot, PlayshotCount, false, false },
	{ TEXT("Cave-stop"), CaveStop, CaveStopCount, false, false },
	{ TEXT("Stronghold-resume"), StrongholdResume, StrongholdResumeCount, false, false },
	{ TEXT("MenuTest"), MenuTest, MenuTestCount, false, false },
	{ TEXT("Exit click"), ExitClick, ExitClickCount, false, false },
	{ TEXT("Furniture management"), Furniture, FurnitureCount, false, false },
	{ TEXT("Squad builder"), SquadBuilder, SquadBuilderCount, false, false },
};

namespace
{
	constexpr float ProgressCm = 1.f;
	/** Right-button drag, degrees per second. A hitch cannot spend more than one slice. */
	constexpr float TurnDegreesPerSecond = 180.f;
	constexpr float MaxTurnSliceSeconds = 0.05f;
	/** Inside one tunnel cell. The next center, a full cell away, stays ahead. */
	constexpr float LairArriveCm = SolidLair::CellCm * 0.45f;
	/**
	 * The walk stops within FSolidAutoPlay::ArriveCm of the chart mark.
	 * The opening stands on the grass side of that mark.
	 */
	constexpr float MouthReachCm = 600.f;

	/** Center of the mesh bounds. The component origin is the ground at the lip. */
	FVector MeshCenter(const UStaticMeshComponent& Mesh)
	{
		return Mesh.CalcBounds(Mesh.GetComponentTransform()).GetBox().GetCenter();
	}

	bool SameItem(const FSolidItem& Item, const TCHAR* Id)
	{
		return Item.Id() && Id && FCString::Strcmp(Item.Id(), Id) == 0;
	}

	SolidInventory::FSlotHit ChestCell(const int32 Index)
	{
		SolidInventory::FSlotHit Hit;
		Hit.bHit = true;
		Hit.bChest = true;
		Hit.Index = Index;
		return Hit;
	}

	SolidInventory::FSlotHit CraftSlot(const int32 Index)
	{
		SolidInventory::FSlotHit Hit;
		Hit.bHit = true;
		Hit.bCraft = true;
		Hit.Index = Index;
		Hit.Column = Index;
		return Hit;
	}

	SolidInventory::FSlotHit PackCell(const int32 Column, const int32 Row)
	{
		SolidInventory::FSlotHit Hit;
		Hit.bHit = true;
		Hit.bPack = true;
		Hit.Column = Column;
		Hit.Row = Row;
		Hit.Index = SolidInventory::PackIndex(Column, Row);
		return Hit;
	}

	SolidInventory::FSlotHit WornSlot(const SolidInventory::ESlot Slot)
	{
		SolidInventory::FSlotHit Hit;
		Hit.bHit = true;
		Hit.Slot = Slot;
		Hit.Index = SolidInventory::WornIndex(Slot);
		return Hit;
	}

	ASolidHUD* HudOf(const ASolidCharacter& Captain)
	{
		const APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController());
		return PlayerController ? Cast<ASolidHUD>(PlayerController->GetHUD()) : nullptr;
	}

	ASolidStrongholdInterior* FindInterior(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<ASolidStrongholdInterior> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** The chest is on the page, and a message is not covering it. */
	bool InventoryPageCanDraw(const ASolidGameMode& Mode, const ASolidCharacter& Captain)
	{
		const ASolidHUD* HUD = HudOf(Captain);
		USolidGameState* State = Mode.GetConfiguration();
		const USolidCompany* Company = Mode.GetCompany();
		const FSolidStronghold* Hold = Company ? Company->GetStronghold() : nullptr;
		return HUD
			&& !Mode.GetUiManager().GetMessagePopup().IsOpen()
			&& State
			&& Hold
			&& SolidStrongholdTransition::CompanyChestOpen(*State, Hold, Mode.IsInStronghold());
	}

	const FSolidWorldChartMark* FindChartMark(
		const USolidWorldChart& Chart,
		const ESolidWorldChartMarkKind Kind,
		const TCHAR* Name)
	{
		if (!Name)
		{
			return nullptr;
		}
		ESolidStrongholdSize SiteSize = ESolidStrongholdSize::Meagre;
		const bool bSiteSize = Kind == ESolidWorldChartMarkKind::StrongholdSite
			&& SolidStronghold::SizeFromToken(Name, SiteSize);
		for (const FSolidWorldChartMark& Mark : Chart.Marks)
		{
			if (Mark.Kind != Kind)
			{
				continue;
			}
			if (bSiteSize)
			{
				if (Mark.StrongholdSize == SiteSize)
				{
					return &Mark;
				}
				continue;
			}
			if (Mark.Name.Equals(Name, ESearchCase::IgnoreCase))
			{
				return &Mark;
			}
		}
		return nullptr;
	}

	bool IsIglinTunnels(const TCHAR* LairId)
	{
		return SolidLair::FindById(LairId) == &SolidLair::IglinTunnels;
	}

	bool LairSessionEnd(const USolidGameInstance& Instance, const TCHAR End)
	{
		return Instance.HasSession() && Instance.GetSession().LairEnd == FChar::ToUpper(End);
	}

	/**
	 * True sight, then the right-button drag, until the view is on this mesh.
	 * True while that turn is still running.
	 */
	bool StillTurningToward(const float DeltaSeconds, ASolidCharacter& Captain, const UStaticMeshComponent* Mesh)
	{
		if (!Mesh)
		{
			return false;
		}
		if (!Captain.IsTrueSight())
		{
			Captain.SetSight(ESolidSight::True);
		}

		const FVector Here = Captain.GetActorLocation();
		const FVector At = MeshCenter(*Mesh);
		float Yaw = 0.f;
		if (!FSolidAutoPlay::TrailYawDeg(FVector2D(At.X - Here.X, At.Y - Here.Y), 0.f, Yaw))
		{
			return false;
		}

		const float YawError = FMath::FindDeltaAngleDegrees(Captain.GetControlRotation().Yaw, Yaw);
		if (FMath::Abs(YawError) < 0.05f)
		{
			return false;
		}

		const float MaxDegrees = TurnDegreesPerSecond * FMath::Min(DeltaSeconds, MaxTurnSliceSeconds);
		if (USolidGameInstance* Instance = Captain.GetGameInstance<USolidGameInstance>())
		{
			Instance->GetAutoPlay().DragRightMouse(Captain, Yaw, MaxDegrees);
		}
		return true;
	}

	/** Aim the pointer at this mesh and press the left button. The click handler runs. */
	bool ClickMesh(ASolidCharacter& Captain, const UStaticMeshComponent* Target)
	{
		if (USolidGameInstance* Instance = Captain.GetGameInstance<USolidGameInstance>())
		{
			Instance->GetAutoPlay().ReleaseRightMouse(Captain);
		}
		APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController());
		if (!Target || !PlayerController)
		{
			return false;
		}

		FVector2D Screen = FVector2D::ZeroVector;
		if (!PlayerController->ProjectWorldLocationToScreen(MeshCenter(*Target), Screen))
		{
			return false;
		}
		if (USolidGameInstance* Instance = Captain.GetGameInstance<USolidGameInstance>())
		{
			Instance->GetAutoPlay().SimulateLeftClick(Captain, Screen.X, Screen.Y);
		}
		return true;
	}

	ASolidLairInterior* FindLairInterior(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<ASolidLairInterior> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	ASolidLairEntrance* FindMouthActor(UWorld* World, const TCHAR End)
	{
		if (!World || !SolidLair::IsEndMarker(End))
		{
			return nullptr;
		}
		const TCHAR Marker = FChar::ToUpper(End);
		for (TActorIterator<ASolidLairEntrance> It(World); It; ++It)
		{
			if (It->IsLairMouth() && It->GetEndMarker() == Marker)
			{
				return *It;
			}
		}
		return nullptr;
	}

	SolidStrongholdFurniture::FPlacedFurnishing* CompanyChest(ASolidGameMode& Mode)
	{
		USolidCompany* Company = Mode.GetCompany();
		FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
		return Stronghold ? Stronghold->StorageAt(0) : nullptr;
	}

}

bool FSolidAutoPlay::CraftTorch(SolidInventory::FLoadout& Loadout, SolidStorage::FContainer& Chest)
{
	const int32 Stick = SolidStorage::Index(1, 1);
	const int32 Pitch = SolidStorage::Index(0, 2);
	if (Stick == INDEX_NONE || Pitch == INDEX_NONE)
	{
		return false;
	}
	if (!SolidInventory::Move(&Chest, Loadout, ChestCell(Stick), CraftSlot(0)))
	{
		return false;
	}
	if (!SolidInventory::Move(&Chest, Loadout, ChestCell(Pitch), CraftSlot(1)))
	{
		return false;
	}
	if (!SolidInventory::Craft(Loadout))
	{
		return false;
	}
	if (!SolidInventory::Move(&Chest, Loadout, CraftSlot(0), ChestCell(Stick)))
	{
		return false;
	}
	return SolidInventory::Move(&Chest, Loadout, CraftSlot(1), ChestCell(Pitch));
}

bool FSolidAutoPlay::EquipItem(
	SolidInventory::FLoadout& Loadout,
	SolidStorage::FContainer* Chest,
	const TCHAR* ItemId,
	const SolidInventory::ESlot Slot)
{
	const int32 Worn = SolidInventory::WornIndex(Slot);
	if (Worn == INDEX_NONE || !ItemId)
	{
		return false;
	}
	if (SameItem(Loadout.Worn[Worn], ItemId))
	{
		return true;
	}

	SolidInventory::FSlotHit From;
	for (int32 Index = 0; Index < SolidInventory::WornCount; ++Index)
	{
		if (SameItem(Loadout.Worn[Index], ItemId))
		{
			From = WornSlot(static_cast<SolidInventory::ESlot>(Index));
			return From.Index != INDEX_NONE
				&& SolidInventory::Move(Chest, Loadout, From, WornSlot(Slot));
		}
	}
	for (int32 Row = 0; Row < SolidInventory::PackRows; ++Row)
	{
		for (int32 Column = 0; Column < SolidInventory::PackColumns; ++Column)
		{
			const int32 Index = SolidInventory::PackIndex(Column, Row);
			if (Index != INDEX_NONE && SameItem(Loadout.Pack[Index], ItemId))
			{
				return SolidInventory::Move(Chest, Loadout, PackCell(Column, Row), WornSlot(Slot));
			}
		}
	}
	if (Chest)
	{
		for (int32 Row = 0; Row < SolidStorage::Rows; ++Row)
		{
			for (int32 Column = 0; Column < SolidStorage::Columns; ++Column)
			{
				const int32 Index = SolidStorage::Index(Column, Row);
				if (Index != INDEX_NONE && SameItem(Chest->Slots[Index], ItemId))
				{
					return SolidInventory::Move(Chest, Loadout, ChestCell(Index), WornSlot(Slot));
				}
			}
		}
	}
	return false;
}

bool FSolidAutoPlay::CanStart(const USolidGameState& State)
{
	return CanStart(State, 0);
}

bool FSolidAutoPlay::CanStart(const USolidGameState& State, const int32 ScriptIndex)
{
	if (ScriptIndex < 0 || ScriptIndex >= ScriptsCount)
	{
		return false;
	}
	if (!Scripts[ScriptIndex].bDisableAfterMove)
	{
		return true;
	}
	return !State.bAutoPlayDim;
}

void FSolidAutoPlay::Start(USolidGameState& State)
{
	Start(State, 0);
}

void FSolidAutoPlay::Start(USolidGameState&, const int32 ScriptIndex)
{
	RunningScript = 0;
	if (ScriptIndex >= 0 && ScriptIndex < ScriptsCount)
	{
		RunningScript = ScriptIndex;
	}
	bRunning = true;
	StepIndex = 0;
	LoggedStep = INDEX_NONE;
	bAimRavenHeld = false;
	if (bQuitOnStop)
	{
		bQuitOnStop = false;
		UE_LOG(LogSolid, Warning, TEXT("Autoplay quit on stop cleared"));
	}
	ClearQuit();
	ReleaseQuitHold();
	ResetWalk();
	NoteStepStart();
}

bool FSolidAutoPlay::LaunchName(const TCHAR* CommandLine, FString& OutName)
{
	OutName.Reset();
	if (!CommandLine)
	{
		return false;
	}
	return FParse::Value(CommandLine, TEXT("Autoplay="), OutName) && !OutName.IsEmpty();
}

int32 FSolidAutoPlay::FindScript(const TCHAR* Name)
{
	if (!Name)
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < ScriptsCount; ++Index)
	{
		if (Scripts[Index].Name && FCString::Strcmp(Scripts[Index].Name, Name) == 0)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

const TCHAR* FSolidAutoPlay::RunningName() const
{
	return Running().Name;
}

bool FSolidAutoPlay::BeginLaunch(USolidGameState& State, const int32 ScriptIndex)
{
	if (bLaunchHandled)
	{
		return false;
	}
	bLaunchHandled = true;
	if (ScriptIndex < 0 || ScriptIndex >= ScriptsCount)
	{
		return false;
	}
	Start(State, ScriptIndex);
	bQuitOnStop = true;
	UE_LOG(LogSolid, Warning, TEXT("Autoplay quit on stop set"));
	return true;
}

void FSolidAutoPlay::RequestQuit()
{
	if (bQuitRequested)
	{
		return;
	}
	bQuitRequested = true;
	UE_LOG(LogSolid, Warning, TEXT("Autoplay quit requested"));
}

void FSolidAutoPlay::ClearQuit()
{
	if (!bQuitRequested)
	{
		return;
	}
	bQuitRequested = false;
	UE_LOG(LogSolid, Warning, TEXT("Autoplay quit cleared"));
}

void FSolidAutoPlay::HoldQuitUntilPlayshotWritten()
{
	if (bHoldQuitForPlayshot)
	{
		return;
	}
	bHoldQuitForPlayshot = true;
	UE_LOG(LogSolid, Warning, TEXT("Autoplay playshot hold set"));
}

void FSolidAutoPlay::SimulateKey(ASolidCharacter& Captain, FKey Key)
{
	Captain.EnsureRuntimeInputAssets();
	const UInputAction* Action = nullptr;
	FVector2D Stick = FVector2D::ZeroVector;
	if (!Captain.ValueForMappedKey(Key, Action, Stick) || Stick.IsNearlyZero())
	{
		BeginScriptInput();
		BeginScriptKey();
		if (APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController()))
		{
			const FInputKeyEventArgs Press = FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f);
			PlayerController->InputKey(Press);
			const FInputKeyEventArgs Release = FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f);
			PlayerController->InputKey(Release);
		}
		EndScriptInput();
		return;
	}

	BeginScriptInput();
	if (Action == Captain.GetMoveAction())
	{
		Captain.Move(FInputActionValue(Stick));
	}
	else if (Action == Captain.GetLookAction())
	{
		if (Captain.IsTrueSight())
		{
			Captain.Look(FInputActionValue(Stick));
		}
		else if (UWorld* LiveWorld = Captain.GetWorld())
		{
			if (ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetSightManager().ApplyScriptLook(&Captain, Stick);
			}
		}
	}
	EndScriptInput();
	if (Action == Captain.GetLookAction())
	{
		Captain.FlushScriptLook();
	}
}

void FSolidAutoPlay::SimulateLeftClick(ASolidCharacter& Captain, const float ScreenX, const float ScreenY)
{
	if (APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController()))
	{
		PlayerController->SetMouseLocation(static_cast<int32>(ScreenX), static_cast<int32>(ScreenY));
	}

	BeginScriptInput();
	SetScriptClickDown(true);
	if (APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController()))
	{
		const FInputKeyEventArgs Press = FInputKeyEventArgs::CreateSimulated(
			EKeys::LeftMouseButton, IE_Pressed, 1.f);
		PlayerController->InputKey(Press);
	}
	auto PollScriptClick = [&Captain]()
	{
		Captain.PollClickMovePress();
		if (UWorld* World = Captain.GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().PollOverlayClick();
			}
		}
	};
	PollScriptClick();
	SetScriptClickDown(false);
	if (APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController()))
	{
		const FInputKeyEventArgs Release = FInputKeyEventArgs::CreateSimulated(
			EKeys::LeftMouseButton, IE_Released, 0.f);
		PlayerController->InputKey(Release);
	}
	PollScriptClick();
	EndScriptInput();
}

void FSolidAutoPlay::ReleaseRightMouse(ASolidCharacter& Captain)
{
	if (!IsScriptRightMouseHeld())
	{
		return;
	}
	SetScriptRightMouse(false);
	if (APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController()))
	{
		const FInputKeyEventArgs Release = FInputKeyEventArgs::CreateSimulated(
			EKeys::RightMouseButton, IE_Released, 0.f);
		PlayerController->InputKey(Release);
	}
}

void FSolidAutoPlay::DragRightMouse(ASolidCharacter& Captain, const float YawDegrees, const float MaxDegrees)
{
	APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController());
	if (!PlayerController || MaxDegrees <= 0.f)
	{
		return;
	}

	const FRotator View = PlayerController->GetControlRotation();
	const float YawError = FMath::FindDeltaAngleDegrees(View.Yaw, YawDegrees);
	const float PitchError = FMath::FindDeltaAngleDegrees(View.Pitch, 0.f);
	if (FMath::Abs(YawError) < 0.05f && FMath::Abs(PitchError) < 0.05f)
	{
		ReleaseRightMouse(Captain);
		return;
	}

	if (!IsScriptRightMouseHeld())
	{
		SetScriptRightMouse(true);
		const FInputKeyEventArgs Press = FInputKeyEventArgs::CreateSimulated(
			EKeys::RightMouseButton, IE_Pressed, 1.f);
		PlayerController->InputKey(Press);
	}

	const UInputSettings* Settings = GetDefault<UInputSettings>();
	const bool bLegacy = Settings && Settings->bEnableLegacyInputScales;
	const float YawScale = bLegacy ? PlayerController->InputYawScale_DEPRECATED : 1.f;
	const float PitchScale = bLegacy ? PlayerController->InputPitchScale_DEPRECATED : 1.f;
	const float YawStep = FMath::Clamp(YawError, -MaxDegrees, MaxDegrees);
	const float PitchStep = FMath::Clamp(PitchError, -MaxDegrees, MaxDegrees);
	const FVector2D Pixels = SolidPointer::MouseDragPixels(YawStep, PitchStep, YawScale, PitchScale);
	const FVector2D LookAxis = SolidPointer::MouseLookDelta(Pixels.X, Pixels.Y);
	if (LookAxis.IsNearlyZero())
	{
		return;
	}

	if (!Captain.IsTrueSight())
	{
		if (UWorld* LiveWorld = Captain.GetWorld())
		{
			if (ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetSightManager().ApplyScriptLook(&Captain, LookAxis);
			}
		}
		return;
	}

	Captain.AddControllerYawInput(LookAxis.X);
	Captain.AddControllerPitchInput(LookAxis.Y);
	Captain.FlushScriptLook();
}

bool FSolidAutoPlay::ConsumeScriptKey()
{
	const bool bFromScript = bScriptInput || bScriptKey;
	bScriptKey = false;
	return bFromScript;
}

void FSolidAutoPlay::ReleaseQuitHold()
{
	if (!bHoldQuitForPlayshot)
	{
		return;
	}
	bHoldQuitForPlayshot = false;
	UE_LOG(LogSolid, Warning, TEXT("Autoplay playshot hold cleared"));
}

const FSolidAutoPlay::FScript& FSolidAutoPlay::Running() const
{
	if (RunningScript < 0 || RunningScript >= ScriptsCount || !Scripts[RunningScript].Steps)
	{
		return Scripts[0];
	}
	return Scripts[RunningScript];
}

void FSolidAutoPlay::NoteCaptainPlace(USolidGameState& State, const FVector& Location)
{
	if (State.bAutoPlayDim || !State.bAutoPlayPlaced)
	{
		return;
	}
	if (!State.bAutoPlayAnchorValid)
	{
		State.AutoPlayAnchor = Location;
		State.bAutoPlayAnchorValid = true;
		return;
	}
	if (FVector::Dist2D(State.AutoPlayAnchor, Location) > MovedCm)
	{
		State.bAutoPlayDim = true;
	}
}

void FSolidAutoPlay::Stop(const TCHAR* Reason)
{
	if (bRunning)
	{
		UE_LOG(LogSolid, Warning, TEXT("Auto play stop: %s"), Reason ? Reason : TEXT("no reason given"));
	}
	NoteStepEnd();
	bRunning = false;
	bAimRavenHeld = false;
	ResetWalk();
	if (bQuitOnStop)
	{
		RequestQuit();
	}
}

void FSolidAutoPlay::NoteWait(const TCHAR* Reason)
{
	if (WaitReason == Reason)
	{
		return;
	}
	WaitReason = Reason;
	if (Reason)
	{
		UE_LOG(LogSolid, Warning, TEXT("Auto play wait: %s"), Reason);
	}
}

void FSolidAutoPlay::NoteStepStart()
{
	const FScript& ScriptRun = Running();
	if (!bRunning || LoggedStep == StepIndex || StepIndex < 0 || StepIndex >= ScriptRun.StepCount || !ScriptRun.Steps)
	{
		return;
	}
	LoggedStep = StepIndex;
	UE_LOG(LogSolid, Warning, TEXT("Auto play start %d: %s"), StepIndex + 1, ScriptRun.Steps[StepIndex].Name);
}

void FSolidAutoPlay::NoteStepEnd()
{
	const FScript& ScriptRun = Running();
	if (LoggedStep < 0 || LoggedStep >= ScriptRun.StepCount || !ScriptRun.Steps)
	{
		return;
	}
	UE_LOG(LogSolid, Warning, TEXT("Auto play end %d: %s"), LoggedStep + 1, ScriptRun.Steps[LoggedStep].Name);
	LoggedStep = INDEX_NONE;
}

void FSolidAutoPlay::Tick(const float DeltaSeconds, ASolidGameMode& Mode, ASolidCharacter& Captain)
{
	if (!bRunning)
	{
		ReleaseRightMouse(Captain);
		Mode.QuitIfRequested();
		return;
	}

	const FScript& ScriptRun = Running();
	if (StepIndex < 0 || StepIndex >= ScriptRun.StepCount || !ScriptRun.Steps)
	{
		Stop(TEXT("step index is outside the script"));
		ReleaseRightMouse(Captain);
		Mode.QuitIfRequested();
		return;
	}

	const FStep& Step = ScriptRun.Steps[StepIndex];
	const int32 StepAtStart = StepIndex;
	const EStepType StepType = Step.Type;
	const bool bSteering = TickCurrent(DeltaSeconds, Mode, Captain, Step);
	if (!bRunning)
	{
		ReleaseRightMouse(Captain);
		Mode.QuitIfRequested();
		return;
	}
	if (!bSteering)
	{
		ReleaseRightMouse(Captain);
	}
	if (StepIndex == StepAtStart && StepType != EStepType::WalkTo && StepType != EStepType::MoveTo)
	{
		StallAccumulated += DeltaSeconds;
		if (StallAccumulated >= StallSeconds)
		{
			Stop(TEXT("step stall"));
			Mode.QuitIfRequested();
		}
	}
	ApplyAimRaven(DeltaSeconds, Captain);
}

bool FSolidAutoPlay::TickCurrent(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	switch (Step.Type)
	{
	case EStepType::WalkTo:
	case EStepType::MoveTo:
		return TickWalkTo(DeltaSeconds, Mode, Captain, Step);
	case EStepType::CloseMessage:
		return TickCloseMessage(DeltaSeconds, Captain, Step);
	case EStepType::CraftItem:
		return TickCraftItem(Mode, Captain, Step);
	case EStepType::EquipItem:
		return TickEquipItem(DeltaSeconds, Mode, Captain, Step);
	case EStepType::DisableEncounter:
		TickDisableEncounter(Mode, Step);
		return false;
	case EStepType::ExitStronghold:
		return TickExit(DeltaSeconds, Mode, Captain);
	case EStepType::EnterLair:
		return TickEnterLair(DeltaSeconds, Mode, Captain, Step);
	case EStepType::ExitLair:
		return TickExitLair(DeltaSeconds, Mode, Captain, Step);
	case EStepType::WakeInStronghold:
		TickWakeInStronghold(Mode);
		return false;
	case EStepType::SelectBattlePlan:
		return TickSelectBattlePlan(DeltaSeconds, Mode, Step);
	case EStepType::AimRaven:
		return TickAimRaven(DeltaSeconds, Step);
	case EStepType::ChooseStronghold:
		return TickChooseStronghold(DeltaSeconds, Mode, Captain, Step);
	case EStepType::BuildSquad:
		return TickBuildSquad(DeltaSeconds, Mode, Captain, Step);
	case EStepType::PortalToMarker:
		return TickPortal(Mode, Captain, Step);
	case EStepType::Pause:
		return TickPause(DeltaSeconds, Step);
	case EStepType::EnableSight:
		return TickEnableSight(Captain, Step);
	case EStepType::FaceDirection:
		return TickFaceDirection(Mode, Captain, Step);
	case EStepType::TakePlayshot:
		return TickTakePlayshot(Captain);
	case EStepType::OpenMainMenu:
		return TickOpenMainMenu(Mode, Captain);
	case EStepType::ToggleArrange:
		return TickToggleArrange(Mode, Captain);
	case EStepType::OpenFurnishings:
		if (Mode.GetUiManager().GetFurnishings().IsOpen())
		{
			Advance();
			return false;
		}
		return TickToggleArrange(Mode, Captain);
	case EStepType::ClickFurnishingRow:
		return TickClickFurnishingRow(Mode, Captain, Step);
	case EStepType::PlaceFurnishing:
		return TickPlaceFurnishing(Mode, Captain);
	case EStepType::SelectFurniturePiece:
		return TickSelectFurniturePiece(Mode, Captain, Step);
	case EStepType::TurnFurniture:
		return TickTurnFurniture(Mode, Captain);
	case EStepType::MoveFurniture:
		return TickMoveFurniture(Mode, Captain, Step);
	case EStepType::DragFurnishing:
		return TickDragFurnishing(Mode, Captain, Step);
	case EStepType::SelectMenuItem:
		return TickSelectMenuItem(Mode, Captain, Step);
	case EStepType::ClickButton:
		return TickClickButton(Mode, Captain, Step);
	case EStepType::CancelPanel:
		return TickCancelPanel(Mode, Captain);
	case EStepType::AddJournalRecord:
		TickAddJournalRecord(Mode, Step);
		return false;
	case EStepType::Custom:
		TickCustom(Step);
		return false;
	default:
		Stop();
		return false;
	}
}

void FSolidAutoPlay::Advance(const TCHAR* Reason)
{
	UE_LOG(LogSolid, Warning, TEXT("Auto play advance: %s"), Reason ? Reason : TEXT("no reason given"));
	NoteStepEnd();
	++StepIndex;
	ResetWalk();
	if (StepIndex >= Running().StepCount)
	{
		Stop(TEXT("script finished"));
		return;
	}
	NoteStepStart();
}

void FSolidAutoPlay::ResetWalk()
{
	FurnishingHex = 0;
	bWalkReady = false;
	WaitReason = nullptr;
	bPageOpen = false;
	PointIndex = 0;
	Points.Reset();
	bHasBestDistance = false;
	BestDistanceCm = 0.f;
	StallAccumulated = 0.f;
	WaitAccumulated = 0.f;
	bTurnKeySent = false;
	TurnBeforeDeg = 0.f;
	DragPhase = 0;
}

void FSolidAutoPlay::NoteDistance(const float DeltaSeconds, const float DistanceCm)
{
	if (!bHasBestDistance || DistanceCm < BestDistanceCm - ProgressCm)
	{
		BestDistanceCm = DistanceCm;
		bHasBestDistance = true;
		StallAccumulated = 0.f;
		return;
	}

	StallAccumulated += DeltaSeconds;
	if (StallAccumulated >= StallSeconds)
	{
		Stop(TEXT("distance stall"));
	}
}

bool FSolidAutoPlay::BuildWalk(
	const ASolidGameMode& Mode,
	const FVector& CaptainLocation,
	const FStep& Step)
{
	UWorld* World = Mode.GetWorld();
	ASolidTerrainStreamer* Streamer = World ? ASolidTerrainStreamer::FindExisting(World) : nullptr;
	USolidTerrainMap* Terrain = Streamer ? Streamer->GetTerrainMap() : nullptr;
	USolidWorldChart* Chart = Terrain ? Terrain->GetWorldMap() : nullptr;
	if (!Chart)
	{
		NoteWait(TEXT("no chart"));
		return false;
	}
	if (!Chart->IsLoaded())
	{
		NoteWait(TEXT("chart is not loaded"));
		return false;
	}

	const FSolidWorldChartMark* Mark = Step.MarkName
		? FindChartMark(*Chart, Step.MarkKind, Step.MarkName)
		: nullptr;
	if (!Mark)
	{
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("Auto play mark lookup failed: kind %d name %s"),
			static_cast<int32>(Step.MarkKind),
			Step.MarkName ? Step.MarkName : TEXT("(null)"));
		Stop(TEXT("mark lookup failed"));
		return false;
	}

	const FVector2D WorldMin = Terrain->GetWorldMinXY();
	const FVector2D WorldMax = Terrain->GetWorldMaxXY();
	FVector2D WorldXY = FVector2D::ZeroVector;
	if (!Chart->TerrainPointToWorld(Mark->TerrainPoint, WorldMin, WorldMax, WorldXY))
	{
		NoteWait(TEXT("mark has no world position"));
		return false;
	}

	Points.Reset();
	Points.Add(WorldXY);
	PointIndex = 0;
	bWalkReady = true;
	bHasBestDistance = false;
	StallAccumulated = 0.f;
	NoteWait(nullptr);
	UE_LOG(
		LogSolid,
		Warning,
		TEXT("Auto play walk ready: mark (%.0f, %.0f) from (%.0f, %.0f)"),
		WorldXY.X,
		WorldXY.Y,
		CaptainLocation.X,
		CaptainLocation.Y);
	return true;
}

bool FSolidAutoPlay::TickWalk(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	if (!Step.MarkName)
	{
		Stop(TEXT("walk has no mark name"));
		return false;
	}

	const FVector Location = Captain.GetActorLocation();
	const FVector2D Here(Location.X, Location.Y);
	if (!bWalkReady && !BuildWalk(Mode, Location, Step))
	{
		return false;
	}
	if (!Points.IsValidIndex(PointIndex))
	{
		Stop(TEXT("walk has no current point"));
		return false;
	}

	const FVector2D Target = Points[PointIndex];
	if (SolidClickMove::HasArrived(Here, Target, ArriveCm))
	{
		bHasBestDistance = false;
		StallAccumulated = 0.f;
		Advance(TEXT("reached the mark"));
		return false;
	}

	NoteDistance(DeltaSeconds, FVector2D::Distance(Here, Target));
	if (!bRunning)
	{
		return false;
	}

	return Steer(DeltaSeconds, Captain, Target, true);
}

bool FSolidAutoPlay::Steer(
	const float DeltaSeconds,
	ASolidCharacter& Captain,
	const FVector2D& Target,
	const bool bLast,
	const float ArriveRadiusCm)
{
	const FVector Location = Captain.GetActorLocation();
	const FVector2D Here(Location.X, Location.Y);
	if (Captain.IsTrueSight())
	{
		const float SteerCm = bLast ? 1.f : ArriveRadiusCm;
		const FVector2D Direction = SolidClickMove::PlanarDirection(Here, Target, SteerCm);
		if (Direction.IsNearlyZero())
		{
			return false;
		}
		const float MaxDegrees = TurnDegreesPerSecond * FMath::Min(DeltaSeconds, MaxTurnSliceSeconds);
		DragRightMouse(
			Captain,
			FVector(Direction.X, Direction.Y, 0.f).Rotation().Yaw,
			MaxDegrees);
		SimulateKey(Captain, EKeys::W);
		return true;
	}

	// A screen click can hit a tree in front of the point. Walk to the point.
	Captain.SetClickMoveDestination(FVector(Target.X, Target.Y, Location.Z));
	return false;
}

bool FSolidAutoPlay::FollowPoints(
	const float DeltaSeconds,
	const FVector2D& Here,
	FVector2D& OutTarget,
	bool& bOutFinished,
	const float ArriveRadiusCm)
{
	bOutFinished = false;
	if (!Points.IsValidIndex(PointIndex))
	{
		bOutFinished = bWalkReady;
		return false;
	}

	const FVector2D Target = Points[PointIndex];
	const bool bLast = PointIndex + 1 >= Points.Num();
	if (SolidClickMove::HasArrived(Here, Target, ArriveRadiusCm))
	{
		bHasBestDistance = false;
		StallAccumulated = 0.f;
		if (!bLast)
		{
			++PointIndex;
			return false;
		}
		PointIndex = Points.Num();
		bOutFinished = true;
		return false;
	}

	NoteDistance(DeltaSeconds, FVector2D::Distance(Here, Target));
	if (!bRunning)
	{
		return false;
	}
	OutTarget = Target;
	return true;
}

bool FSolidAutoPlay::BuildHexWalk(
	const ASolidGameMode& Mode,
	const SolidStrongholdGrid::FCell* Cells,
	const int32 Count)
{
	ASolidStrongholdInterior* Interior = FindInterior(Mode.GetWorld());
	if (!Interior || !Cells || Count <= 0)
	{
		return false;
	}

	Points.Reset();
	Points.Reserve(Count);
	const FTransform& ActorXf = Interior->GetActorTransform();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D Local = SolidStrongholdGrid::HexCenter(
			Cells[Index].Col,
			Cells[Index].Row,
			SolidDungeonLevel::MeagreOrigin());
		const FVector World = ActorXf.TransformPosition(FVector(Local.X, Local.Y, 0.f));
		Points.Add(FVector2D(World.X, World.Y));
	}
	PointIndex = 0;
	bWalkReady = Points.Num() > 0;
	bHasBestDistance = false;
	StallAccumulated = 0.f;
	return bWalkReady;
}

bool FSolidAutoPlay::LairCells(
	const TCHAR* LairId,
	const FIntPoint From,
	const FIntPoint To,
	TArray<FIntPoint>& OutCells)
{
	OutCells.Reset();
	if (!IsIglinTunnels(LairId))
	{
		return false;
	}
	if (!SolidLair::IsOpenCell(From.X, From.Y) || !SolidLair::IsOpenCell(To.X, To.Y))
	{
		return false;
	}
	if (From == To)
	{
		OutCells.Add(From);
		return true;
	}

	const int32 Count = SolidLair::MazeCols * SolidLair::MazeRows;
	TArray<int32> CameFrom;
	CameFrom.Init(INDEX_NONE, Count);
	const auto IndexOf = [](const FIntPoint Cell)
	{
		return Cell.X + Cell.Y * SolidLair::MazeCols;
	};
	TArray<FIntPoint> Queue;
	Queue.Reserve(Count);
	CameFrom[IndexOf(From)] = IndexOf(From);
	Queue.Add(From);
	const FIntPoint Steps[] = {
		{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
	};
	int32 Head = 0;
	while (Head < Queue.Num())
	{
		const FIntPoint Here = Queue[Head++];
		if (Here == To)
		{
			break;
		}
		for (const FIntPoint& Step : Steps)
		{
			const FIntPoint Next(Here.X + Step.X, Here.Y + Step.Y);
			if (!SolidLair::IsOpenCell(Next.X, Next.Y))
			{
				continue;
			}
			const int32 NextIndex = IndexOf(Next);
			if (CameFrom[NextIndex] != INDEX_NONE)
			{
				continue;
			}
			CameFrom[NextIndex] = IndexOf(Here);
			Queue.Add(Next);
		}
	}
	if (CameFrom[IndexOf(To)] == INDEX_NONE)
	{
		return false;
	}

	FIntPoint Walk = To;
	while (Walk != From)
	{
		OutCells.Add(Walk);
		const int32 Previous = CameFrom[IndexOf(Walk)];
		Walk = FIntPoint(Previous % SolidLair::MazeCols, Previous / SolidLair::MazeCols);
	}
	OutCells.Add(From);
	Algo::Reverse(OutCells);
	return OutCells.Num() > 0;
}

bool FSolidAutoPlay::LairCells(
	const TCHAR* LairId,
	const TCHAR FromEnd,
	const TCHAR ToEnd,
	TArray<FIntPoint>& OutCells)
{
	OutCells.Reset();
	if (!SolidLair::IsEndMarker(FromEnd) || !SolidLair::IsEndMarker(ToEnd))
	{
		return false;
	}
	return LairCells(LairId, SolidLair::CellOf(FromEnd), SolidLair::CellOf(ToEnd), OutCells);
}

bool FSolidAutoPlay::TrailYawDeg(
	const FVector2D& Movement,
	const float YawOffsetDeg,
	float& OutYaw)
{
	if (Movement.IsNearlyZero())
	{
		return false;
	}
	OutYaw = FVector(Movement.X, Movement.Y, 0.f).Rotation().Yaw + YawOffsetDeg;
	return true;
}

int32 FSolidAutoPlay::BattlePlanSlot(const USolidSquad& Squad, const TCHAR* PlanName)
{
	if (!PlanName || !PlanName[0])
	{
		return INDEX_NONE;
	}
	for (int32 Slot = 0; Slot < SolidBattleFormationSlots::MaxAssignedBattlePlans; ++Slot)
	{
		const FSolidBattlePlan* Plan = Squad.GetAssignedBattlePlan(Slot);
		if (Plan && Plan->Is(PlanName))
		{
			return Slot;
		}
	}
	return INDEX_NONE;
}

bool FSolidAutoPlay::BuildLairWalk(
	const ASolidGameMode& Mode,
	const FVector& CaptainLocation,
	const FStep& Step)
{
	if (!IsIglinTunnels(Step.LairId) || !SolidLair::IsEndMarker(Step.EndMarker))
	{
		Stop();
		return false;
	}
	if (!Mode.IsInLair() || !Mode.HasPlacedCaptainInLair())
	{
		return false;
	}

	ASolidLairInterior* Interior = FindLairInterior(Mode.GetWorld());
	if (!Interior)
	{
		return false;
	}

	const FVector Local = Interior->GetActorTransform().InverseTransformPosition(CaptainLocation);
	const FIntPoint Here(
		FMath::FloorToInt(Local.X / SolidLair::CellCm),
		FMath::FloorToInt(Local.Y / SolidLair::CellCm));
	TArray<FIntPoint> Cells;
	if (!LairCells(Step.LairId, Here, SolidLair::CellOf(Step.EndMarker), Cells))
	{
		Stop();
		return false;
	}

	Points.Reset();
	Points.Reserve(Cells.Num());
	const FTransform& ActorXf = Interior->GetActorTransform();
	for (const FIntPoint& Cell : Cells)
	{
		const FVector2D Center = SolidLair::CellCenter(Cell.X, Cell.Y);
		const FVector World = ActorXf.TransformPosition(FVector(Center.X, Center.Y, 0.f));
		Points.Add(FVector2D(World.X, World.Y));
	}
	PointIndex = 0;
	bWalkReady = Points.Num() > 0;
	bHasBestDistance = false;
	StallAccumulated = 0.f;
	return bWalkReady;
}

bool FSolidAutoPlay::TickWalkTo(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	switch (Step.Walk)
	{
	case EWalk::Marker:
		return TickWalk(DeltaSeconds, Mode, Captain, Step);
	case EWalk::Hexes:
		return TickHexWalk(DeltaSeconds, Mode, Captain, Step);
	case EWalk::Lair:
		return TickWalkLair(DeltaSeconds, Mode, Captain, Step);
	default:
		Stop();
		return false;
	}
}

bool FSolidAutoPlay::TickHexWalk(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	if (!bWalkReady && !BuildHexWalk(Mode, Step.Cells, Step.CellCount))
	{
		return false;
	}

	const FVector2D Here(Captain.GetActorLocation().X, Captain.GetActorLocation().Y);
	FVector2D Target = FVector2D::ZeroVector;
	bool bFinished = false;
	if (FollowPoints(DeltaSeconds, Here, Target, bFinished))
	{
		return Steer(DeltaSeconds, Captain, Target, false);
	}
	if (bRunning && bFinished)
	{
		Advance();
	}
	return false;
}

void FSolidAutoPlay::TickCustom(const FStep& Step)
{
	// A later custom row switches on Step.CustomId.
	(void)Step;
	Stop();
}

void FSolidAutoPlay::TickWakeInStronghold(const ASolidGameMode& Mode)
{
	if (Mode.HasPlacedCaptainInStronghold())
	{
		bAimRavenHeld = false;
		Advance();
	}
}

bool FSolidAutoPlay::TickCraftItem(
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	if (!Step.ItemId || FCString::Strcmp(Step.ItemId, SolidItemType::IdTorch) != 0)
	{
		Stop();
		return false;
	}

	if (bPageOpen)
	{
		USolidGameState* State = Mode.GetConfiguration();
		if (!State)
		{
			return false;
		}
		SolidStrongholdFurniture::FPlacedFurnishing* Piece = CompanyChest(Mode);
		if (!Piece)
		{
			Stop();
			return false;
		}
		SolidStorage::FContainer Chest = Piece->Container();
		if (!CraftTorch(State->Inventory, Chest))
		{
			Piece->SetContainer(Chest);
			Stop();
			return false;
		}
		Piece->SetContainer(Chest);
		Advance();
		return false;
	}

	if (!InventoryPageCanDraw(Mode, Captain))
	{
		return false;
	}
	FSolidInventory& InventoryPanel = Mode.GetUiManager().GetInventory();
	if (!InventoryPanel.IsOpen())
	{
		if (UWorld* World = Mode.GetWorld())
		{
			Mode.GetUiManager().PerformUiAction(ESolidUiAction::ShowInventory);
			InventoryPanel.Refresh(World);
			Mode.GetUiManager().RefreshShownWidget();
		}
	}
	bPageOpen = InventoryPanel.IsOpen();
	return false;
}

bool FSolidAutoPlay::TickEquipItem(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	USolidGameState* State = Mode.GetConfiguration();
	if (!State || !Step.ItemId)
	{
		Stop();
		return false;
	}
	SolidStrongholdFurniture::FPlacedFurnishing* Piece = CompanyChest(Mode);
	if (!Piece)
	{
		Stop();
		return false;
	}
	SolidStorage::FContainer Chest = Piece->Container();
	if (!EquipItem(State->Inventory, &Chest, Step.ItemId, Step.Slot))
	{
		Piece->SetContainer(Chest);
		Stop();
		return false;
	}
	Piece->SetContainer(Chest);
	if (!Step.bClosePage)
	{
		Advance();
		return false;
	}
	WaitAccumulated += DeltaSeconds;
	if (WaitAccumulated < Step.PauseSeconds)
	{
		return false;
	}
	if (Mode.GetUiManager().GetInventory().IsOpen())
	{
		Mode.GetUiManager().Hide();
	}
	Advance();
	return false;
}

void FSolidAutoPlay::TickDisableEncounter(ASolidGameMode& Mode, const FStep& Step)
{
	if (!Step.EncounterName)
	{
		Stop();
		return;
	}
	Mode.DisableEncounter(Step.EncounterName);
	Advance();
}

bool FSolidAutoPlay::ClickMouth(ASolidGameMode& Mode, ASolidCharacter& Captain)
{
	UWorld* World = Mode.GetWorld();
	ASolidStrongholdInterior* Interior = FindInterior(World);
	if (!ClickMesh(Captain, Interior ? Interior->GetPassageMesh() : nullptr))
	{
		return false;
	}
	const USolidGameInstance* Instance = World ? World->GetGameInstance<USolidGameInstance>() : nullptr;
	return Instance && Instance->WantsStrongholdExit();
}

bool FSolidAutoPlay::TickExit(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain)
{
	// Raven sight aims the squad boom. The passage click needs true sight looking at the opening.
	bAimRavenHeld = false;
	UWorld* World = Mode.GetWorld();
	const ASolidStrongholdInterior* Interior = FindInterior(World);
	const UStaticMeshComponent* Passage = Interior ? Interior->GetPassageMesh() : nullptr;
	if (StillTurningToward(DeltaSeconds, Captain, Passage))
	{
		return true;
	}

	if (Mode.GetUiManager().GetSquadBuilder().IsOpen() && Mode.IsStrongholdLeavePending())
	{
		Mode.GetUiManager().Confirm();
		return false;
	}
	if (Mode.IsInStronghold())
	{
		ClickMouth(Mode, Captain);
		return false;
	}
	Advance();
	return false;
}

bool FSolidAutoPlay::TickWalkLair(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	const FVector Location = Captain.GetActorLocation();
	if (!bWalkReady && !BuildLairWalk(Mode, Location, Step))
	{
		return false;
	}

	const FVector2D Here(Location.X, Location.Y);
	FVector2D Target = FVector2D::ZeroVector;
	bool bFinished = false;
	if (FollowPoints(DeltaSeconds, Here, Target, bFinished, LairArriveCm))
	{
		return Steer(DeltaSeconds, Captain, Target, false, LairArriveCm);
	}
	if (bRunning && bFinished)
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickEnterLair(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	if (!IsIglinTunnels(Step.LairId) || !SolidLair::IsEndMarker(Step.EndMarker))
	{
		Stop();
		return false;
	}

	bAimRavenHeld = false;
	UWorld* World = Mode.GetWorld();
	const ASolidLairEntrance* Entrance = FindMouthActor(World, Step.EndMarker);
	const UStaticMeshComponent* Mouth = Entrance ? Entrance->GetMouthMesh() : nullptr;
	if (!Mouth)
	{
		NoteWait(TEXT("no tunnel mouth"));
		return false;
	}

	const bool bTurning = StillTurningToward(DeltaSeconds, Captain, Mouth);
	if (bTurning)
	{
		WaitAccumulated += DeltaSeconds;
	}
	else
	{
		ClickMesh(Captain, Mouth);
	}

	const USolidGameInstance* Instance = World ? World->GetGameInstance<USolidGameInstance>() : nullptr;
	const bool bInside = Instance && Instance->IsInLair() && LairSessionEnd(*Instance, Step.EndMarker);
	if (bInside)
	{
		Advance();
		return false;
	}
	if (bTurning && WaitAccumulated < StallSeconds)
	{
		return true;
	}
	if (!Mode.AreTunnelsOpen())
	{
		NoteWait(TEXT("tunnels are shut"));
		return false;
	}

	const FVector Center = MeshCenter(*Mouth);
	const float Reach = FVector::Dist2D(Captain.GetActorLocation(), Center);
	if (Reach > MouthReachCm)
	{
		NoteWait(TEXT("tunnel mouth is out of reach"));
		return false;
	}

	Mode.TravelToLair(Step.EndMarker);
	if (Instance && Instance->IsInLair() && LairSessionEnd(*Instance, Step.EndMarker))
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickExitLair(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	if (!IsIglinTunnels(Step.LairId) || !SolidLair::IsEndMarker(Step.EndMarker))
	{
		Stop();
		return false;
	}
	if (!Mode.IsInLair() || !Mode.HasPlacedCaptainInLair())
	{
		return false;
	}

	bAimRavenHeld = false;
	UWorld* World = Mode.GetWorld();
	const ASolidLairInterior* Interior = FindLairInterior(World);
	const UStaticMeshComponent* Mouth = Interior ? Interior->GetEndMouth(Step.EndMarker) : nullptr;
	if (StillTurningToward(DeltaSeconds, Captain, Mouth))
	{
		return true;
	}
	if (!ClickMesh(Captain, Mouth))
	{
		return false;
	}

	const USolidGameInstance* Instance = World ? World->GetGameInstance<USolidGameInstance>() : nullptr;
	if (Instance && Instance->WantsLairMouthSpawn() && LairSessionEnd(*Instance, Step.EndMarker))
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickCloseMessage(
	const float DeltaSeconds,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	ASolidGameMode* Mode = Captain.GetWorld() ? Captain.GetWorld()->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!Mode)
	{
		WaitAccumulated = 0.f;
		return false;
	}
	const FSolidMessagePopup& Message = Mode->GetUiManager().GetMessagePopup();
	if (!Message.IsOpen() || !Step.MessageId || Message.GetId() != Step.MessageId)
	{
		WaitAccumulated = 0.f;
		return false;
	}
	WaitAccumulated += DeltaSeconds;
	if (WaitAccumulated < Step.PauseSeconds)
	{
		return false;
	}
	Mode->GetUiManager().Hide();
	Advance();
	return false;
}

bool FSolidAutoPlay::TickSelectBattlePlan(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	const FStep& Step)
{
	USolidSquad* Squad = Mode.GetSquad();
	if (!Squad || !Step.PlanName)
	{
		Stop();
		return false;
	}

	const FSolidBattlePlan* Active = Squad->GetActiveBattlePlan();
	if (!Active || !Active->Is(Step.PlanName))
	{
		int32 Slot = BattlePlanSlot(*Squad, Step.PlanName);
		if (Slot == INDEX_NONE)
		{
			USolidGameState* State = Mode.GetConfiguration();
			USolidCompany* Company = Mode.GetCompany();
			USolidCaptain* SessionCaptain = Company ? Company->GetCaptain() : nullptr;
			if (!State || !SessionCaptain)
			{
				return false;
			}
			SolidEvents::FResult Result;
			SolidEvents::ApplyChange(
				*State,
				*SessionCaptain,
				SolidEvents::Change::EnableBattlePlan(Step.PlanName),
				Result);
			Slot = BattlePlanSlot(*Squad, Step.PlanName);
		}
		if (Slot == INDEX_NONE || !Mode.SelectBattlePlanSlot(Slot))
		{
			Stop();
			return false;
		}
	}

	WaitAccumulated += DeltaSeconds;
	if (WaitAccumulated < Step.PauseSeconds)
	{
		return false;
	}
	Advance();
	return false;
}

bool FSolidAutoPlay::TickAimRaven(const float DeltaSeconds, const FStep& Step)
{
	bAimRavenHeld = true;
	RavenPitchDeg = Step.PitchDeg;
	RavenArmCm = Step.ArmCm;
	RavenYawOffsetDeg = Step.YawOffsetDeg;
	WaitAccumulated += DeltaSeconds;
	if (WaitAccumulated < Step.PauseSeconds)
	{
		return false;
	}
	Advance();
	return false;
}

void FSolidAutoPlay::ApplyAimRaven(const float DeltaSeconds, ASolidCharacter& Captain)
{
	if (!bAimRavenHeld)
	{
		return;
	}

	float DesiredYaw = Captain.GetActorRotation().Yaw + RavenYawOffsetDeg;
	if (Captain.HasClickMoveDestination())
	{
		const FVector Here = Captain.GetActorLocation();
		const FVector Dest = Captain.GetClickMoveDestination();
		const FVector2D Movement = SolidClickMove::PlanarDirection(
			FVector2D(Here.X, Here.Y),
			FVector2D(Dest.X, Dest.Y));
		TrailYawDeg(Movement, RavenYawOffsetDeg, DesiredYaw);
	}

	float YawDeg = DesiredYaw;
	const float MaxDegrees = TurnDegreesPerSecond * DeltaSeconds;
	if (MaxDegrees > 0.f)
	{
		YawDeg = FMath::FixedTurn(Captain.GetControlRotation().Yaw, DesiredYaw, MaxDegrees);
	}
	Captain.AimRaven(RavenPitchDeg, YawDeg, RavenArmCm);
}

bool FSolidAutoPlay::TickChooseStronghold(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	FSolidStrongholdSite& SitePage = Mode.GetUiManager().GetStrongholdSite();
	if (!SitePage.IsOpen())
	{
		UWorld* World = Mode.GetWorld();
		ASolidTerrainStreamer* Streamer = World ? ASolidTerrainStreamer::FindExisting(World) : nullptr;
		USolidTerrainMap* Terrain = Streamer ? Streamer->GetTerrainMap() : nullptr;
		USolidWorldChart* Chart = Terrain ? Terrain->GetWorldMap() : nullptr;
		const FVector2D Here(Captain.GetActorLocation().X, Captain.GetActorLocation().Y);
		const FSolidWorldChartMark* SiteMark = nullptr;
		FVector2D SiteXY = FVector2D::ZeroVector;
		float Best = TNumericLimits<float>::Max();
		constexpr float SiteRangeCm = 400.f;
		if (Chart && Chart->IsLoaded())
		{
			const FVector2D WorldMin = Terrain->GetWorldMinXY();
			const FVector2D WorldMax = Terrain->GetWorldMaxXY();
			for (const FSolidWorldChartMark& Mark : Chart->Marks)
			{
				if (Mark.Kind != ESolidWorldChartMarkKind::StrongholdSite)
				{
					continue;
				}
				FVector2D WorldXY = FVector2D::ZeroVector;
				if (!Chart->TerrainPointToWorld(Mark.TerrainPoint, WorldMin, WorldMax, WorldXY))
				{
					continue;
				}
				const float Dist = FVector2D::Distance(Here, WorldXY);
				if (Dist <= SiteRangeCm && Dist < Best)
				{
					Best = Dist;
					SiteMark = &Mark;
					SiteXY = WorldXY;
				}
			}
		}
		if (!SiteMark)
		{
			UE_LOG(LogSolid, Error, TEXT("Auto play: no stronghold site within 4m of the captain."));
			Stop(TEXT("no stronghold site within 4m"));
			return false;
		}

		ASolidStrongholdSite* Site = nullptr;
		float BestActor = TNumericLimits<float>::Max();
		for (TActorIterator<ASolidStrongholdSite> It(World); It; ++It)
		{
			const FVector Loc = It->GetActorLocation();
			const float Dist = FVector2D::DistSquared(FVector2D(Loc.X, Loc.Y), SiteXY);
			if (Dist < BestActor)
			{
				BestActor = Dist;
				Site = *It;
			}
		}
		if (!Site)
		{
			return false;
		}
		Captain.OfferStrongholdSite(Site);
		return false;
	}

	WaitAccumulated += DeltaSeconds;
	if (WaitAccumulated < Step.PauseSeconds)
	{
		return false;
	}

	int32 SizeIndex = INDEX_NONE;
	int32 TypeIndex = INDEX_NONE;
	for (int32 Index = 0; Index < SitePage.GetCount(); ++Index)
	{
		SitePage.SetIndex(Index);
		if (SitePage.GetIndex() != Index)
		{
			continue;
		}
		if (SitePage.GetKind() == ESolidStrongholdChoiceKind::Size
			&& SitePage.GetSize() == Step.StrongholdSize)
		{
			SizeIndex = Index;
		}
		if (SitePage.GetKind() == ESolidStrongholdChoiceKind::Type
			&& SitePage.GetType() == Step.StrongholdType)
		{
			TypeIndex = Index;
		}
	}
	if (SizeIndex == INDEX_NONE || TypeIndex == INDEX_NONE)
	{
		Stop();
		return false;
	}
	SitePage.SetIndex(SizeIndex);
	SitePage.SetIndex(TypeIndex);
	if (SitePage.GetSize() != Step.StrongholdSize
		|| SitePage.GetType() != Step.StrongholdType)
	{
		Stop();
		return false;
	}
	SitePage.SelectButton(0);
	SimulateKey(Captain, EKeys::Enter);
	Advance();
	return false;
}

bool FSolidAutoPlay::TickBuildSquad(
	const float DeltaSeconds,
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	if (!Step.CompanionName)
	{
		Stop();
		return false;
	}

	ASolidHUD* HUD = HudOf(Captain);
	USolidSquad* Squad = Mode.GetSquad();
	USolidCompany* Company = Mode.GetCompany();
	USolidGameState* State = Mode.GetConfiguration();
	USolidCaptain* SessionCaptain = Company ? Company->GetCaptain() : nullptr;
	if (!HUD || !Squad || !Company || !State || !SessionCaptain)
	{
		return false;
	}

	const int32 Selected = Squad->GetSelectedCompanionCount();
	int32 Companion = Company->FindCompanionIndexByName(Step.CompanionName);
	const bool bSelected = Companion != INDEX_NONE
		&& Squad->GetSelectedCompanionIndices().Contains(Companion);
	if (!bSelected)
	{
		if (Selected >= State->MaxSquadSize)
		{
			SolidEvents::FResult SizeResult;
			SolidEvents::ApplyChange(
				*State,
				*SessionCaptain,
				SolidEvents::Change::SetMaxSquadSize(Selected + 1),
				SizeResult);
		}
		if (Companion == INDEX_NONE)
		{
			SolidEvents::FResult AddResult;
			SolidEvents::ApplyChange(
				*State,
				*SessionCaptain,
				SolidEvents::Change::AddCompanion(Step.CompanionName),
				AddResult);
		}
	}

	if (!Mode.GetUiManager().GetSquadBuilder().IsOpen())
	{
		if (UWorld* World = Mode.GetWorld())
		{
			Mode.GetUiManager().GetSquadBuilder().Refresh(World);
			Mode.GetUiManager().PerformUiAction(ESolidUiAction::ShowSquad);
			if (USolidGameInstance* Game = World->GetGameInstance<USolidGameInstance>())
			{
				Game->RequestCompanyCompanions();
			}
		}
		return false;
	}

	Companion = Company->FindCompanionIndexByName(Step.CompanionName);
	if (Companion == INDEX_NONE)
	{
		Stop();
		return false;
	}

	const TArray<int32>& Slots = Squad->GetSelectedCompanionIndices();
	bool bAlready = false;
	int32 Empty = INDEX_NONE;
	const int32 MaxSquad = Mode.GetMaxSquadSize();
	for (int32 Slot = 0; Slot < MaxSquad; ++Slot)
	{
		const int32 Chosen = Slots.IsValidIndex(Slot) ? Slots[Slot] : INDEX_NONE;
		if (Chosen == Companion)
		{
			bAlready = true;
			break;
		}
		if (Empty == INDEX_NONE && Chosen == INDEX_NONE)
		{
			Empty = Slot;
		}
	}
	if (!bAlready)
	{
		if (Empty == INDEX_NONE)
		{
			Stop();
			return false;
		}
		SolidSquadBuilder::FDrag Drag;
		Drag.Kind = SolidSquadBuilder::EDrag::Companion;
		Drag.Index = Companion;
		Drag.Slot = INDEX_NONE;
		SolidSquadBuilder::FHit Hit;
		Hit.Kind = SolidSquadBuilder::EHit::SquadBox;
		Hit.Index = Empty;
		if (!SolidSquadBuilder::Drop(Squad, MaxSquad, Drag, Hit))
		{
			Stop();
			return false;
		}
	}

	WaitAccumulated += DeltaSeconds;
	if (WaitAccumulated < Step.PauseSeconds)
	{
		return false;
	}
	if (Step.bClosePage)
	{
		SimulateKey(Captain, EKeys::Enter);
	}
	Advance();
	return false;
}

bool FSolidAutoPlay::TickPortal(
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	UWorld* World = Mode.GetWorld();
	ASolidTerrainStreamer* Streamer = World ? ASolidTerrainStreamer::FindExisting(World) : nullptr;
	USolidTerrainMap* Terrain = Streamer ? Streamer->GetTerrainMap() : nullptr;
	USolidWorldChart* Chart = Terrain ? Terrain->GetWorldMap() : nullptr;
	if (!Streamer || !Terrain || !Terrain->IsBuilt() || !Chart || !Chart->IsLoaded()
		|| !Streamer->HasAttemptedStartTownRelocate())
	{
		NoteWait(TEXT("portal waiting for the world"));
		return false;
	}

	const FSolidWorldChartMark* Mark = Step.MarkName
		? FindChartMark(*Chart, Step.MarkKind, Step.MarkName)
		: nullptr;
	if (!Mark)
	{
		Stop(TEXT("portal mark lookup failed"));
		return false;
	}

	FVector2D WorldXY = FVector2D::ZeroVector;
	if (!Chart->TerrainPointToWorld(Mark->TerrainPoint, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY(), WorldXY))
	{
		NoteWait(TEXT("portal mark has no world position"));
		return false;
	}
	WorldXY.X += Step.OffsetXCm;
	WorldXY.Y += Step.OffsetYCm;

	const FVector Delta = SolidPortal::SquadDelta(Captain.GetActorLocation(), WorldXY);
	const float LandZ = Streamer->GetHeightAt(FVector(WorldXY.X, WorldXY.Y, 0.f)) + Streamer->CollisionHeightBias;
	float CapsuleHalf = 96.f;
	if (const UCapsuleComponent* Capsule = Captain.GetCapsuleComponent())
	{
		CapsuleHalf = Capsule->GetScaledCapsuleHalfHeight();
	}
	const FVector NewLoc(WorldXY.X, WorldXY.Y, LandZ + CapsuleHalf + Streamer->SnapHeightPadding);
	Captain.ArriveByPortal(NewLoc, Captain.GetActorRotation().Yaw);
	Streamer->RelocateCompanionsByDelta(Delta);
	if (Step.MarkKind == ESolidWorldChartMarkKind::Town && Step.MarkName)
	{
		if (const SolidTowns::FTownInfo* Town = SolidTowns::FindByName(FString(Step.MarkName)))
		{
			Mode.NoteTownEntry(Town->Id);
		}
	}
	Advance();
	return false;
}

bool FSolidAutoPlay::TickPause(const float DeltaSeconds, const FStep& Step)
{
	WaitAccumulated += DeltaSeconds;
	if (WaitAccumulated < Step.PauseSeconds)
	{
		return false;
	}
	Advance();
	return false;
}

bool FSolidAutoPlay::TickEnableSight(ASolidCharacter& Captain, const FStep& Step)
{
	Captain.SetSight(Step.Sight);
	Advance();
	return false;
}

bool FSolidAutoPlay::TickFaceDirection(
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	const FRotator Facing(0.f, Step.FacingYawDeg, 0.f);
	Captain.SetActorRotation(Facing);
	if (AController* Controller = Captain.GetController())
	{
		Controller->SetControlRotation(Facing);
	}
	if (UCharacterMovementComponent* Move = Captain.GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	for (const TObjectPtr<ASolidCompanionCharacter>& Companion : Mode.GetCompanions())
	{
		if (Companion)
		{
			Companion->SetActorRotation(Facing);
		}
	}
	Advance();
	return false;
}

bool FSolidAutoPlay::TickTakePlayshot(ASolidCharacter& Captain)
{
	HoldQuitUntilPlayshotWritten();
	if (UWorld* LiveWorld = Captain.GetWorld())
	{
		if (ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->GetUiManager().TakePlayshot();
		}
	}
	Advance();
	return false;
}

bool FSolidAutoPlay::TickOpenMainMenu(ASolidGameMode& Mode, ASolidCharacter& Captain)
{
	if (Mode.GetUiManager().GetMainMenu().IsOpen())
	{
		Advance();
		return false;
	}
	SimulateKey(Captain, EKeys::F10);
	if (Mode.GetUiManager().GetMainMenu().IsOpen())
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickToggleArrange(ASolidGameMode& Mode, ASolidCharacter& Captain)
{
	const bool bWasOn = Mode.GetUiManager().GetFurnishings().IsOpen();
	if (Mode.GetUiManager().GetFurnishings().IsOpen())
	{
		Mode.GetUiManager().Hide();
	}
	else
	{
		Mode.GetUiManager().PerformUiAction(ESolidUiAction::ShowFurnishing);
	}
	UE_LOG(LogSolid, Warning,
		TEXT("Auto play arrange: was %s, now %s."),
		bWasOn ? TEXT("on") : TEXT("off"),
		Mode.GetUiManager().GetFurnishings().IsOpen() ? TEXT("on") : TEXT("off"));
	if (Mode.GetUiManager().GetFurnishings().IsOpen() != bWasOn)
	{
		Advance();
	}
	return false;
}

namespace
{
	bool ClickScreen(ASolidCharacter& Captain, const FVector2D& Screen)
	{
		if (USolidGameInstance* Instance = Captain.GetGameInstance<USolidGameInstance>())
		{
			Instance->GetAutoPlay().SimulateLeftClick(Captain, Screen.X, Screen.Y);
		}
		return true;
	}

	bool ClickFloorHex(
		ASolidGameMode& Mode,
		ASolidCharacter& Captain,
		const int32 HexIndex)
	{
		ASolidStrongholdInterior* Interior = FindInterior(Mode.GetWorld());
		APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController());
		if (!Interior || !PlayerController)
		{
			UE_LOG(LogSolid, Warning,
				TEXT("Auto play floor hex %d: interior %s, controller %s."),
				HexIndex,
				Interior ? TEXT("found") : TEXT("missing"),
				PlayerController ? TEXT("found") : TEXT("missing"));
			return false;
		}
		TArray<SolidStrongholdGrid::FHex> Cells;
		float FloorZ = 0.f;
		const bool bFloor = Interior->CollectArrangeFloor(0, Cells);
		const bool bFloorZ = Interior->ArrangeFloorZ(0, FloorZ);
		if (!bFloor || !bFloorZ || !Cells.IsValidIndex(HexIndex))
		{
			UE_LOG(LogSolid, Warning,
				TEXT("Auto play floor hex %d: collect %s, floor Z %s, hexes %d."),
				HexIndex,
				bFloor ? TEXT("ok") : TEXT("failed"),
				bFloorZ ? TEXT("ok") : TEXT("failed"),
				Cells.Num());
			return false;
		}
		const FVector Local = Interior->HexPointInRoom(FVector(Cells[HexIndex].Center.X, Cells[HexIndex].Center.Y, FloorZ));
		const FVector World = Interior->GetActorTransform().TransformPosition(Local);
		FVector2D Screen = FVector2D::ZeroVector;
		if (!PlayerController->ProjectWorldLocationToScreen(World, Screen))
		{
			UE_LOG(LogSolid, Warning,
				TEXT("Auto play floor hex %d: world (%.0f, %.0f, %.0f) is off screen."),
				HexIndex, World.X, World.Y, World.Z);
			return false;
		}
		UE_LOG(LogSolid, Warning,
			TEXT("Auto play floor hex %d: click (%.0f, %.0f) world (%.0f, %.0f, %.0f)."),
			HexIndex, Screen.X, Screen.Y, World.X, World.Y, World.Z);
		return ClickScreen(Captain, Screen);
	}
}

bool FSolidAutoPlay::TickSelectFurniturePiece(
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	FSolidFurnishings& FurnishingsPanel = Mode.GetUiManager().GetFurnishings();
	if (FurnishingsPanel.IsHoldingFurnishing()
		&& Step.ItemId
		&& FString(FurnishingsPanel.HeldFurnishingName()).Equals(Step.ItemId))
	{
		Advance();
		return false;
	}

	int32 PieceX = 0;
	int32 PieceY = 0;
	bool bFound = false;
	for (int32 Index = 0; Index < FurnishingsPanel.PieceCount(); ++Index)
	{
		if (Index == FurnishingsPanel.HeldIndex())
		{
			continue;
		}
		const SolidStrongholdFurniture::FPlacedFurnishing& Piece = FurnishingsPanel.PieceAt(Index);
		const SolidStrongholdFurniture::FItem* Item = SolidStrongholdFurniture::ItemAt(Piece.ItemIndex);
		if (Item && Step.ItemId && FString(Item->Name).Equals(Step.ItemId))
		{
			PieceX = Piece.X;
			PieceY = Piece.Y;
			bFound = true;
			break;
		}
	}
	if (!bFound)
	{
		UE_LOG(LogSolid, Warning,
			TEXT("Auto play select furniture: no %s on the floor."),
			Step.ItemId ? Step.ItemId : TEXT(""));
		return false;
	}

	ASolidStrongholdInterior* Interior = FindInterior(Mode.GetWorld());
	TArray<SolidStrongholdGrid::FHex> Cells;
	if (!Interior || !Interior->CollectArrangeFloor(0, Cells))
	{
		return false;
	}
	int32 HexIndex = INDEX_NONE;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		if (Cells[Index].Col == PieceX && Cells[Index].Row == PieceY)
		{
			HexIndex = Index;
			break;
		}
	}
	if (HexIndex == INDEX_NONE)
	{
		UE_LOG(LogSolid, Warning,
			TEXT("Auto play select furniture: %s cell (%d, %d) is not on the floor."),
			Step.ItemId, PieceX, PieceY);
		return false;
	}

	APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController());
	float FloorZ = 0.f;
	if (!PlayerController || !Interior->ArrangeFloorZ(0, FloorZ))
	{
		return false;
	}
	const FVector Local = Interior->HexPointInRoom(
		FVector(Cells[HexIndex].Center.X, Cells[HexIndex].Center.Y, FloorZ));
	const FVector World = Interior->GetActorTransform().TransformPosition(Local);
	FVector2D Screen = FVector2D::ZeroVector;
	int32 SizeX = 0;
	int32 SizeY = 0;
	PlayerController->GetViewportSize(SizeX, SizeY);
	const bool bProjected = PlayerController->ProjectWorldLocationToScreen(World, Screen);
	const bool bOnScreen = bProjected
		&& Screen.X >= 0.f
		&& Screen.Y >= 0.f
		&& Screen.X < static_cast<float>(SizeX)
		&& Screen.Y < static_cast<float>(SizeY);
	if (!bOnScreen)
	{
		const float YawDeg = (World - Captain.GetActorLocation()).Rotation().Yaw;
		Captain.AimRaven(
			Captain.GetControlRotation().Pitch,
			YawDeg,
			Mode.GetSightManager().GetUserZoomArmLength());
		UE_LOG(LogSolid, Warning,
			TEXT("Auto play select furniture: %s is off screen, aiming yaw %.0f."),
			Step.ItemId, YawDeg);
		return false;
	}

	ClickFloorHex(Mode, Captain, HexIndex);
	if (FurnishingsPanel.IsHoldingFurnishing()
		&& FString(FurnishingsPanel.HeldFurnishingName()).Equals(Step.ItemId))
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickTurnFurniture(ASolidGameMode& Mode, ASolidCharacter& Captain)
{
	FSolidFurnishings& FurnishingsPanel = Mode.GetUiManager().GetFurnishings();
	if (!FurnishingsPanel.IsHoldingFurnishing())
	{
		UE_LOG(LogSolid, Warning, TEXT("Auto play turn furniture: nothing is held."));
		return false;
	}

	if (!bTurnKeySent)
	{
		TurnBeforeDeg = FurnishingsPanel.HeldFurnishingRotationDeg();
		SimulateKey(Captain, EKeys::Q);
		bTurnKeySent = true;
		return false;
	}

	const float AfterDeg = FurnishingsPanel.HeldFurnishingRotationDeg();
	const float TurnedDeg = FMath::Abs(FMath::FindDeltaAngleDegrees(TurnBeforeDeg, AfterDeg));
	if (FMath::IsNearlyEqual(TurnedDeg, FSolidFurnishings::FacingDeg, 0.1f))
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickMoveFurniture(
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	FSolidFurnishings& FurnishingsPanel = Mode.GetUiManager().GetFurnishings();
	if (!FurnishingsPanel.IsHoldingFurnishing())
	{
		Advance();
		return false;
	}

	const int32 Hexes = Step.MenuNumber;
	if (Hexes <= 0)
	{
		UE_LOG(LogSolid, Warning, TEXT("Auto play move furniture: hex count %d."), Hexes);
		return false;
	}

	const SolidStrongholdFurniture::FPlacedFurnishing& Home =
		FurnishingsPanel.PieceAt(FurnishingsPanel.HeldIndex());
	ASolidStrongholdInterior* Interior = FindInterior(Mode.GetWorld());
	TArray<SolidStrongholdGrid::FHex> Cells;
	if (!Interior || !Interior->CollectArrangeFloor(0, Cells))
	{
		return false;
	}

	int32 DestX = 0;
	int32 DestY = 0;
	int32 HexIndex = INDEX_NONE;
	const int32 EvenStepCol[] = { 1, -1, 0, -1, 0, -1 };
	const int32 EvenStepRow[] = { 0, 0, 1, 1, -1, -1 };
	const int32 OddStepCol[] = { 1, -1, 1, 0, 1, 0 };
	const int32 OddStepRow[] = { 0, 0, 1, 1, -1, -1 };
	for (int32 Dir = 0; Dir < 6 && HexIndex == INDEX_NONE; ++Dir)
	{
		int32 Col = Home.X;
		int32 Row = Home.Y;
		bool bOnFloor = true;
		for (int32 HexStep = 0; HexStep < Hexes; ++HexStep)
		{
			const bool bOdd = (Row & 1) != 0;
			Col += bOdd ? OddStepCol[Dir] : EvenStepCol[Dir];
			Row += bOdd ? OddStepRow[Dir] : EvenStepRow[Dir];
			if (!SolidStrongholdFurniture::FindCell(Cells, Col, Row))
			{
				bOnFloor = false;
				break;
			}
		}
		if (!bOnFloor)
		{
			continue;
		}
		SolidStrongholdFurniture::FPlacedFurnishing Candidate = Home;
		Candidate.X = Col;
		Candidate.Y = Row;
		Candidate.RotationDeg = FurnishingsPanel.HeldFurnishingRotationDeg();
		if (!FurnishingsPanel.CanPlace(Candidate))
		{
			continue;
		}
		for (int32 Index = 0; Index < Cells.Num(); ++Index)
		{
			if (Cells[Index].Col == Col && Cells[Index].Row == Row)
			{
				DestX = Col;
				DestY = Row;
				HexIndex = Index;
				break;
			}
		}
	}
	if (HexIndex == INDEX_NONE)
	{
		UE_LOG(LogSolid, Warning,
			TEXT("Auto play move furniture: no free cell %d hexes from (%d, %d)."),
			Hexes, Home.X, Home.Y);
		return false;
	}

	APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController());
	float FloorZ = 0.f;
	if (!PlayerController || !Interior->ArrangeFloorZ(0, FloorZ))
	{
		return false;
	}
	const FVector Local = Interior->HexPointInRoom(
		FVector(Cells[HexIndex].Center.X, Cells[HexIndex].Center.Y, FloorZ));
	const FVector World = Interior->GetActorTransform().TransformPosition(Local);
	FVector2D Screen = FVector2D::ZeroVector;
	int32 SizeX = 0;
	int32 SizeY = 0;
	PlayerController->GetViewportSize(SizeX, SizeY);
	const bool bProjected = PlayerController->ProjectWorldLocationToScreen(World, Screen);
	const bool bOnScreen = bProjected
		&& Screen.X >= 0.f
		&& Screen.Y >= 0.f
		&& Screen.X < static_cast<float>(SizeX)
		&& Screen.Y < static_cast<float>(SizeY);
	if (!bOnScreen)
	{
		const float YawDeg = (World - Captain.GetActorLocation()).Rotation().Yaw;
		Captain.AimRaven(
			Captain.GetControlRotation().Pitch,
			YawDeg,
			Mode.GetSightManager().GetUserZoomArmLength());
		UE_LOG(LogSolid, Warning,
			TEXT("Auto play move furniture: cell (%d, %d) is off screen, aiming yaw %.0f."),
			DestX, DestY, YawDeg);
		return false;
	}

	ClickFloorHex(Mode, Captain, HexIndex);
	if (!FurnishingsPanel.IsHoldingFurnishing())
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickDragFurnishing(
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	FSolidFurnishings& FurnishingsPanel = Mode.GetUiManager().GetFurnishings();
	APlayerController* PlayerController = Cast<APlayerController>(Captain.GetController());
	if (!PlayerController)
	{
		return false;
	}

	int32 ItemIndex = INDEX_NONE;
	const TArray<SolidStrongholdFurniture::FItem>& Catalog = SolidStrongholdFurniture::FurnitureCatalogue();
	for (int32 Index = 0; Index < Catalog.Num(); ++Index)
	{
		if (Step.ItemId && FString(Catalog[Index].Name).Equals(Step.ItemId))
		{
			ItemIndex = Index;
			break;
		}
	}
	if (ItemIndex == INDEX_NONE)
	{
		UE_LOG(LogSolid, Warning,
			TEXT("Auto play drag furnishing: no %s in the catalogue."),
			Step.ItemId ? Step.ItemId : TEXT(""));
		return false;
	}

	if (DragPhase == 0)
	{
		FVector2D Absolute = FVector2D::ZeroVector;
		if (!FurnishingsPanel.RowAbsoluteCenter(ItemIndex, Absolute))
		{
			return false;
		}
		UWorld* World = Mode.GetWorld();
		UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
		TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
		if (!ViewportWidget.IsValid())
		{
			return false;
		}
		const FVector2D Local = ViewportWidget->GetCachedGeometry().AbsoluteToLocal(Absolute);
		PlayerController->SetMouseLocation(static_cast<int32>(Local.X), static_cast<int32>(Local.Y));
		BeginScriptInput();
		SetScriptClickDown(true);
		const FInputKeyEventArgs Press = FInputKeyEventArgs::CreateSimulated(
			EKeys::LeftMouseButton, IE_Pressed, 1.f);
		PlayerController->InputKey(Press);
		Mode.GetUiManager().PollOverlayClick();
		DragPhase = 1;
		return false;
	}

	if (!FurnishingsPanel.IsHoldingFurnishing())
	{
		UE_LOG(LogSolid, Warning, TEXT("Auto play drag furnishing: the row did not lift."));
		return false;
	}

	ASolidStrongholdInterior* Interior = FindInterior(Mode.GetWorld());
	TArray<SolidStrongholdGrid::FHex> Cells;
	float FloorZ = 0.f;
	if (!Interior || !Interior->CollectArrangeFloor(0, Cells) || !Interior->ArrangeFloorZ(0, FloorZ))
	{
		return false;
	}

	int32 HexIndex = INDEX_NONE;
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		SolidStrongholdFurniture::FPlacedFurnishing Candidate;
		Candidate.ItemIndex = ItemIndex;
		Candidate.X = Cells[Index].Col;
		Candidate.Y = Cells[Index].Row;
		Candidate.RotationDeg = FurnishingsPanel.HeldFurnishingRotationDeg();
		if (FurnishingsPanel.CanPlace(Candidate))
		{
			HexIndex = Index;
			break;
		}
	}
	if (HexIndex == INDEX_NONE)
	{
		UE_LOG(LogSolid, Warning, TEXT("Auto play drag furnishing: no free hex."));
		return false;
	}

	const FVector Local = Interior->HexPointInRoom(
		FVector(Cells[HexIndex].Center.X, Cells[HexIndex].Center.Y, FloorZ));
	const FVector World = Interior->GetActorTransform().TransformPosition(Local);
	FVector2D Screen = FVector2D::ZeroVector;
	int32 SizeX = 0;
	int32 SizeY = 0;
	PlayerController->GetViewportSize(SizeX, SizeY);
	const bool bProjected = PlayerController->ProjectWorldLocationToScreen(World, Screen);
	const bool bOnScreen = bProjected
		&& Screen.X >= 0.f
		&& Screen.Y >= 0.f
		&& Screen.X < static_cast<float>(SizeX)
		&& Screen.Y < static_cast<float>(SizeY);
	if (!bOnScreen)
	{
		const float YawDeg = (World - Captain.GetActorLocation()).Rotation().Yaw;
		Captain.AimRaven(
			Captain.GetControlRotation().Pitch,
			YawDeg,
			Mode.GetSightManager().GetUserZoomArmLength());
		return false;
	}

	PlayerController->SetMouseLocation(static_cast<int32>(Screen.X), static_cast<int32>(Screen.Y));
	if (DragPhase == 1)
	{
		DragPhase = 2;
		return false;
	}

	SetScriptClickDown(false);
	const FInputKeyEventArgs Release = FInputKeyEventArgs::CreateSimulated(
		EKeys::LeftMouseButton, IE_Released, 0.f);
	PlayerController->InputKey(Release);
	Mode.GetUiManager().PollOverlayClick();
	EndScriptInput();
	if (!FurnishingsPanel.IsHoldingFurnishing())
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickClickFurnishingRow(
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	if (Mode.GetUiManager().GetFurnishings().IsHoldingFurnishing())
	{
		Advance();
		return false;
	}
	FVector2D Absolute = FVector2D::ZeroVector;
	if (!Mode.GetUiManager().GetFurnishings().RowAbsoluteCenter(Step.MenuNumber - 1, Absolute))
	{
		return false;
	}
	UWorld* World = Mode.GetWorld();
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
	if (!ViewportWidget.IsValid())
	{
		return false;
	}
	const FVector2D Local = ViewportWidget->GetCachedGeometry().AbsoluteToLocal(Absolute);
	ClickScreen(Captain, Local);
	if (Mode.GetUiManager().GetFurnishings().IsHoldingFurnishing())
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickPlaceFurnishing(ASolidGameMode& Mode, ASolidCharacter& Captain)
{
	if (!Mode.GetUiManager().GetFurnishings().IsHoldingFurnishing())
	{
		Advance();
		return false;
	}
	ClickFloorHex(Mode, Captain, FurnishingHex);
	++FurnishingHex;
	if (!Mode.GetUiManager().GetFurnishings().IsHoldingFurnishing())
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickSelectMenuItem(
	ASolidGameMode& Mode,
	ASolidCharacter& Captain,
	const FStep& Step)
{
	static const FKey NumberKeys[] = {
		EKeys::One,
		EKeys::Two,
		EKeys::Three,
		EKeys::Four,
		EKeys::Five,
		EKeys::Six,
		EKeys::Seven,
		EKeys::Eight,
	};
	if (!Mode.GetUiManager().GetMainMenu().IsOpen())
	{
		Advance();
		return false;
	}
	if (Step.MenuNumber < 1 || Step.MenuNumber > UE_ARRAY_COUNT(NumberKeys))
	{
		Stop(TEXT("menu number is outside 1 to 8"));
		return false;
	}
	SimulateKey(Captain, NumberKeys[Step.MenuNumber - 1]);
	if (!Mode.GetUiManager().GetMainMenu().IsOpen())
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickClickButton(ASolidGameMode& Mode, ASolidCharacter& Captain, const FStep& Step)
{
	FSolidUiPanel* Panel = Mode.GetUiManager().GetPanel();
	if (!Panel || !Step.ButtonText)
	{
		return false;
	}
	if (Mode.GetUiManager().GetConfirmation().IsOpen())
	{
		const ESolidConfirmationButton Choice =
			FCString::Strcmp(Step.ButtonText, FSolidConfirmation::Label(ESolidConfirmationButton::Cancel)) == 0
			? ESolidConfirmationButton::Cancel
			: ESolidConfirmationButton::Ok;
		FVector2D Absolute = FVector2D::ZeroVector;
		if (!Mode.GetUiManager().GetConfirmation().ButtonAbsoluteCenter(Choice, Absolute))
		{
			return false;
		}
		UWorld* World = Mode.GetWorld();
		UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
		TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
		if (!ViewportWidget.IsValid())
		{
			return false;
		}
		const FVector2D Local = ViewportWidget->GetCachedGeometry().AbsoluteToLocal(Absolute);
		if (FSlateApplication::IsInitialized())
		{
			TSharedPtr<SWindow> Window = Viewport->GetWindow();
			TSharedPtr<FGenericWindow> NativeWindow = Window.IsValid() ? Window->GetNativeWindow() : nullptr;
			FSlateApplication::Get().SetCursorPos(Absolute);
			TSet<FKey> Pressed;
			Pressed.Add(EKeys::LeftMouseButton);
			const FPointerEvent Down(
				0,
				0,
				Absolute,
				Absolute,
				Pressed,
				EKeys::LeftMouseButton,
				0.f,
				FModifierKeysState());
			FSlateApplication::Get().ProcessMouseButtonDownEvent(NativeWindow, Down);
			SimulateLeftClick(Captain, Local.X, Local.Y);
			const FPointerEvent Up(
				0,
				0,
				Absolute,
				Absolute,
				TSet<FKey>(),
				EKeys::LeftMouseButton,
				0.f,
				FModifierKeysState());
			FSlateApplication::Get().ProcessMouseButtonUpEvent(Up);
		}
		else
		{
			SimulateLeftClick(Captain, Local.X, Local.Y);
		}
		if (!Mode.GetUiManager().GetConfirmation().IsOpen())
		{
			Advance();
		}
		return false;
	}
	if (Panel->ClickButton(Step.ButtonText))
	{
		Advance();
	}
	return false;
}

bool FSolidAutoPlay::TickCancelPanel(ASolidGameMode& Mode, ASolidCharacter& Captain)
{
	if (!Mode.GetUiManager().IsOverlaid())
	{
		Advance();
		return false;
	}
	SimulateKey(Captain, EKeys::Escape);
	if (!Mode.GetUiManager().IsOverlaid())
	{
		Advance();
	}
	return false;
}

void FSolidAutoPlay::TickAddJournalRecord(ASolidGameMode& Mode, const FStep& Step)
{
	USolidGameState* State = Mode.GetConfiguration();
	if (!State || !Step.RecordText)
	{
		Stop();
		return;
	}
	FSolidWorldTime::FStamp When;
	if (UWorld* World = Mode.GetWorld())
	{
		if (const USolidGameInstance* Instance = World->GetGameInstance<USolidGameInstance>())
		{
			When = Instance->GetWorldTime().Stamp(FPlatformTime::Seconds());
		}
	}
	State->GetJournal()->Remember(When, EJournalType::Event, FString(Step.RecordText));
	Advance();
}
