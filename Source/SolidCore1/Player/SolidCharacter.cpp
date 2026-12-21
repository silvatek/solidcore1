#include "SolidCharacter.h"
#include "SolidPlayshot.h"
#include "SolidBuildId.h"
#include "UnrealClient.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Company/SolidCompanionCharacter.h"
#include "HUD/SolidPointer.h"
#include "SolidClickMove.h"
#include "SolidGroundMove.h"
#include "Lairs/SolidLairInterior.h"
#include "Lairs/SolidLairEntrance.h"
#include "Strongholds/Sites/SolidStrongholdSite.h"
#include "Strongholds/SolidNameSign.h"
#include "Strongholds/SolidNameSigns.h"
#include "Strongholds/Actors/SolidStrongholdExterior.h"
#include "Strongholds/Actors/SolidStrongholdInterior.h"
#include "Strongholds/Furnishings/Actors/SolidFurnishing.h"
#include "Vegetation/SolidForage.h"
#include "SolidStronghold.h"
#include "Terrain/SolidTerrainStreamer.h"
#include "Terrain/SolidQuadSplit.h"
#include "Terrain/SolidTerrainMap.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/SkeletalMesh.h"
#include "Components/InputComponent.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "SolidPlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "SolidClipLocomotion.h"
#include "SolidCore1.h"
#include "BattlePlans/SolidBattlePlan.h"
#include "Company/SolidCaptain.h"
#include "Company/SolidCompany.h"
#include "SolidGameMode.h"
#include "SolidGameInstance.h"
#include "Autoplay/SolidAutoPlay.h"
#include "Character/SolidCharacterStage.h"
#include "HUD/SolidHUD.h"
#include "Inventory/SolidInventory.h"
#include "Inventory/SolidItemType.h"
#include "Vegetation/SolidForage.h"
#include "Vegetation/SolidForagePile.h"
#include "Menus/SolidCharacterEditor.h"
#include "Menus/SolidMainMenu.h"
#include "SolidBodyParams.h"
#include "Company/SolidSquadBuilder.h"
#include "Menus/SolidConfirmation.h"
#include "Menus/SolidCompanySelect.h"
#include "Menus/SolidExit.h"
#include "Menus/SolidPortal.h"
#include "SolidNameLabel.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/GameModeBase.h"
#include "UObject/SoftObjectPath.h"

// Captain core: construction, lifecycle, movement / look / zoom / sprint.
// Input factory → SolidCharacterInput.cpp
// Visuals / clip selection → SolidCharacterVisuals.cpp (shared play via SolidClipLocomotion)
// Sight cameras → Sight/SolidSight.cpp

ASolidCharacter::ASolidCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	GetCharacterMovement()->JumpZVelocity = 700.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;

	// Mesh sits in the capsule. Yaw -90 aligns mesh forward with character forward.
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, MeshGroundZOffset), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	GetMesh()->SetVisibility(true);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// Default mesh/clips are Fab Viking; Captain may override DefaultSkeletalMesh later.
	DefaultSkeletalMesh = TSoftObjectPtr<USkeletalMesh>(
		FSoftObjectPath(SolidClipLocomotion::DefaultMeshPath));
	IdleAnim = TSoftObjectPtr<UAnimSequence>(
		FSoftObjectPath(SolidClipLocomotion::DefaultIdlePath));
	WalkAnim = TSoftObjectPtr<UAnimSequence>(
		FSoftObjectPath(SolidClipLocomotion::DefaultWalkPath));
	RunAnim = TSoftObjectPtr<UAnimSequence>(
		FSoftObjectPath(SolidClipLocomotion::DefaultRunPath));
	JumpAnim = TSoftObjectPtr<UAnimSequence>(
		FSoftObjectPath(SolidClipLocomotion::DefaultJumpPath));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = UserZoomArmLength;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;
	CameraBoom->bDoCollisionTest = true;
	CameraBoom->ProbeSize = 12.f;
	CameraBoom->ProbeChannel = ECC_Camera;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	EagleSea = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EagleSea"));
	EagleSea->SetupAttachment(RootComponent);
	EagleSea->SetUsingAbsoluteLocation(true);
	EagleSea->SetUsingAbsoluteRotation(true);
	EagleSea->SetUsingAbsoluteScale(true);
	EagleSea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EagleSea->SetCastShadow(false);
	EagleSea->SetVisibility(false);

	NameLabelRoot = CreateDefaultSubobject<USceneComponent>(TEXT("NameLabelRoot"));
	NameLabelRoot->SetupAttachment(RootComponent);
	NameLabelBorder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NameLabelBorder"));
	NameLabelBorder->SetupAttachment(NameLabelRoot);
	NameLabelBackground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NameLabelBackground"));
	NameLabelBackground->SetupAttachment(NameLabelRoot);
	NameLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("NameLabel"));
	NameLabel->SetupAttachment(NameLabelRoot);
	ApplyNameLabel();
	ApplySightPresentation();
}

void ASolidCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ApplyCharacterVisuals();
}

void ASolidCharacter::ApplyMeshGroundOffset()
{
	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	{
		FVector Rel = CharacterMesh->GetRelativeLocation();
		Rel.Z = MeshGroundZOffset;
		CharacterMesh->SetRelativeLocation(Rel);
	}
}

void ASolidCharacter::ApplyNameLabel()
{
	const float CapsuleHalf = GetCapsuleComponent()
		? GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()
		: 96.f;
	SolidNameLabel::Configure(
		NameLabelRoot,
		NameLabelBorder,
		NameLabelBackground,
		NameLabel,
		CharacterDisplayName,
		SolidNameLabel::EStyle::Captain,
		CapsuleHalf,
		this);
}

void ASolidCharacter::SetCharacterDisplayName(const FString& NewName)
{
	CharacterDisplayName = NewName;
	ApplyNameLabel();
}

void ASolidCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyCharacterVisuals();
	ApplyNameLabel();
	CacheLocomotionAnims();
	UpdateLocomotionAnim();
	EnsureRuntimeInputAssets();
	ApplyWalkSpeed();
	AddMappingContext();
	ApplyMeshGroundOffset();
	ApplySightPresentation();
}

void ASolidCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (CharacterStage)
	{
		CharacterStage->Destroy();
		CharacterStage = nullptr;
	}
	SetEditorWorldHidden(false);
	SetEditorCameraLocked(false);
	Super::EndPlay(EndPlayReason);
}

void ASolidCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	EnsureRuntimeInputAssets();
	AddMappingContext();
	ApplyMeshGroundOffset();
	if (ASolidGameMode* GameMode = Cast<ASolidGameMode>(GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr))
	{
		if (USolidCompany* Company = GameMode->GetCompany())
		{
			if (USolidCaptain* Captain = Company->GetCaptain())
			{
				Captain->SetActor(this);
			}
		}
	}
}

void ASolidCharacter::UnPossessed()
{
	if (ASolidGameMode* GameMode = Cast<ASolidGameMode>(GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr))
	{
		if (USolidCompany* Company = GameMode->GetCompany())
		{
			if (USolidCaptain* Captain = Company->GetCaptain())
			{
				if (Captain->GetActor() == this)
				{
					Captain->SetActor(nullptr);
				}
			}
		}
	}
	Super::UnPossessed();
}

void ASolidCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	EnsureRuntimeInputAssets();
	AddMappingContext();
}

void ASolidCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (IsAutoPlayRunning())
	{
		if (bIsSprinting)
		{
			bIsSprinting = false;
			ApplyWalkSpeed();
		}
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				if (USolidGameInstance* Instance = World->GetGameInstance<USolidGameInstance>())
				{
					Instance->GetAutoPlay().Tick(DeltaTime, *GameMode, *this);
					if (!Instance->IsAutoPlayRunning())
					{
						ClearClickMove();
						ReleaseRightMouse();
					}
				}
			}
		}
	}
	if (!IsMenuOverlayOpen())
	{
		if (ASolidGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ASolidGameMode>() : nullptr)
		{
			GameMode->AdvanceBattle(DeltaTime, GetActorLocation());
		}
	}
	TickSquadFormationDrill(DeltaTime);
	if (UWorld* ArrangeWorld = GetWorld())
	{
		if (ASolidGameMode* ArrangeMode = ArrangeWorld->GetAuthGameMode<ASolidGameMode>())
		{
			FSolidUiManager& Ui = ArrangeMode->GetUiManager();
			if (Ui.GetJournal().IsOpen() && Ui.GetJournal().RefreshRows(ArrangeWorld))
			{
				Ui.RefreshShownWidget(ArrangeWorld);
			}
			USolidGameInstance* ChoiceGame = ArrangeWorld->GetGameInstance<USolidGameInstance>();
			if (ChoiceGame && ChoiceGame->IsCompanyChoiceOpen())
			{
				if (!Ui.GetCompanySelect().IsOpen())
				{
					Ui.GetCompanySelect().LoadRows(ArrangeWorld);
					Ui.Show(ArrangeWorld, Ui.GetCompanySelect());
				}
				else if (Ui.GetCompanySelect().RefreshRows(ArrangeWorld))
				{
					Ui.RefreshShownWidget(ArrangeWorld);
				}
			}
			else if (Ui.GetCompanySelect().IsOpen())
			{
				Ui.Hide();
			}
			if (Ui.GetSquadBuilder().IsOpen() && Ui.GetSquadBuilder().Refresh(ArrangeWorld))
			{
				Ui.RefreshShownWidget(ArrangeWorld);
			}
			if (Ui.GetInventory().IsOpen() && Ui.GetInventory().Refresh(ArrangeWorld))
			{
				Ui.RefreshShownWidget(ArrangeWorld);
			}
			if (Ui.GetCharacterEditor().IsOpen() && Ui.GetCharacterEditor().Refresh(ArrangeWorld))
			{
				Ui.RefreshShownWidget(ArrangeWorld);
			}
			if (!Ui.IsOverlaid())
			{
				if (ArrangeMode->IsFurnishingBrowserOpen())
				{
					if (Ui.GetPanel() != &Ui.GetFurnishingColumn())
					{
						Ui.Show(ArrangeWorld, Ui.GetFurnishingColumn());
					}
					Ui.GetFurnishingColumn().SetIndex(ArrangeMode->FurnishingBrowserHighlight());
				}
				else if (Ui.GetFurnishingColumn().IsOpen())
				{
					Ui.Hide();
				}
			}
		}
	}
	UpdatePointerMouseLook();
	UpdateMenuPointerHover();
	UpdateCavePassageHover();
	TickClickMove();
	SolidGroundMove::Hold(this);
	UpdateBodyShadow();
	UpdateCharacterEditorPointer();
	UpdateInventoryPointer();
	UpdateSquadBuilderPointer();
	UpdateLocomotionAnim();
	bool bEditorOpen = false;
	if (UWorld* EditorWorld = GetWorld())
	{
		if (const ASolidGameMode* EditorMode = EditorWorld->GetAuthGameMode<ASolidGameMode>())
		{
			bEditorOpen = EditorMode->GetUiManager().GetCharacterEditor().IsOpen();
		}
	}
	if (bEditorOpen)
	{
		if (Controller)
		{
			FRotator Level = Controller->GetControlRotation();
			Level.Pitch = 0.f;
			Level.Roll = 0.f;
			Controller->SetControlRotation(Level);
		}
	}
	else
	{
		UpdateSquadCameraFraming(DeltaTime);
		ClampCameraAboveTerrain(DeltaTime);
	}
	SolidNameLabel::FaceViewCamera(NameLabelRoot, GetWorld());
}

void ASolidCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	EnsureRuntimeInputAssets();

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (JumpAction)
		{
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ASolidCharacter::StartJump);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ASolidCharacter::StopJumpFromInput);
		}

		if (MoveAction)
		{
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASolidCharacter::Move);
		}

		if (LookAction)
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASolidCharacter::Look);
		}

		if (SprintAction)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &ASolidCharacter::StartSprint);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &ASolidCharacter::StopSprint);
		}

		if (ZoomAction)
		{
			EnhancedInputComponent->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &ASolidCharacter::Zoom);
		}
	}
	else
	{
		UE_LOG(LogSolid, Error,
			TEXT("SolidCharacter requires an Enhanced Input Component. Check DefaultInput.ini DefaultInputComponentClass."));
	}

	// Battle-plan hotkeys (F1–F8) via classic key binds on the same input component.
	PlayerInputComponent->BindKey(EKeys::F1, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanSlot1);
	PlayerInputComponent->BindKey(EKeys::F2, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanSlot2);
	PlayerInputComponent->BindKey(EKeys::F3, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanSlot3);
	PlayerInputComponent->BindKey(EKeys::F4, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanSlot4);
	PlayerInputComponent->BindKey(EKeys::F5, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanSlot5);
	PlayerInputComponent->BindKey(EKeys::F6, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanSlot6);
	PlayerInputComponent->BindKey(EKeys::F7, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanSlot7);
	PlayerInputComponent->BindKey(EKeys::F8, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanSlot8);
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Right, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanFaceRight);
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanFaceLeft);
	PlayerInputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &ASolidCharacter::SelectBattlePlanFaceTop);
	PlayerInputComponent->BindKey(EKeys::F9, IE_Pressed, this, &ASolidCharacter::ToggleSightFromInput);
	PlayerInputComponent->BindKey(SolidSight::ControllerToggleKey(), IE_Pressed, this, &ASolidCharacter::ToggleSightFromInput);
	PlayerInputComponent->BindKey(EKeys::F10, IE_Pressed, this, &ASolidCharacter::ToggleMainMenuFromInput);
	PlayerInputComponent->BindKey(SolidMainMenu::ControllerKey(), IE_Pressed, this, &ASolidCharacter::ToggleMainMenuFromInput);
	PlayerInputComponent->BindKey(SolidInventory::ControllerToggleKey(), IE_Pressed, this, &ASolidCharacter::ToggleInventoryFromController);
	PlayerInputComponent->BindKey(EKeys::F12, IE_Pressed, this, &ASolidCharacter::ToggleDebugPanelFromInput);
	{
		FInputKeyBinding Playshot(FInputChord(EKeys::P, false, false, true, false), IE_Pressed);
		Playshot.bConsumeInput = true;
		Playshot.KeyDelegate.BindDelegate(this, &ASolidCharacter::TakePlayshot);
		PlayerInputComponent->KeyBindings.Add(MoveTemp(Playshot));
	}
	{
		FInputKeyBinding CycleSplit(FInputChord(EKeys::M, true, true, false, false), IE_Pressed);
		CycleSplit.bConsumeInput = true;
		CycleSplit.KeyDelegate.BindDelegate(this, &ASolidCharacter::CycleQuadSplit);
		PlayerInputComponent->KeyBindings.Add(MoveTemp(CycleSplit));
	}
	PlayerInputComponent->BindKey(EKeys::Slash, IE_Pressed, this, &ASolidCharacter::ToggleInventoryFromSlash);
	PlayerInputComponent->BindKey(EKeys::Backslash, IE_Pressed, this, &ASolidCharacter::ToggleArrangeFromInput);
	PlayerInputComponent->BindKey(EKeys::Q, IE_Pressed, this, &ASolidCharacter::TurnArrangeClockwise);
	PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &ASolidCharacter::TurnArrangeAnticlockwise);
	PlayerInputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASolidCharacter::CloseMenuOverlayFromInput);
	PlayerInputComponent->BindKey(EKeys::Up, IE_Pressed, this, &ASolidCharacter::MainMenuMoveUp);
	PlayerInputComponent->BindKey(EKeys::Up, IE_Repeat, this, &ASolidCharacter::MainMenuMoveUp);
	PlayerInputComponent->BindKey(EKeys::Down, IE_Pressed, this, &ASolidCharacter::MainMenuMoveDown);
	PlayerInputComponent->BindKey(EKeys::Down, IE_Repeat, this, &ASolidCharacter::MainMenuMoveDown);
	PlayerInputComponent->BindKey(EKeys::Left, IE_Pressed, this, &ASolidCharacter::CharacterEditorNudgeLeft);
	PlayerInputComponent->BindKey(EKeys::Left, IE_Repeat, this, &ASolidCharacter::CharacterEditorNudgeLeft);
	PlayerInputComponent->BindKey(EKeys::Right, IE_Pressed, this, &ASolidCharacter::CharacterEditorNudgeRight);
	PlayerInputComponent->BindKey(EKeys::Right, IE_Repeat, this, &ASolidCharacter::CharacterEditorNudgeRight);
	PlayerInputComponent->BindKey(EKeys::PageUp, IE_Pressed, this, &ASolidCharacter::CharacterEditorPrevious);
	PlayerInputComponent->BindKey(EKeys::PageUp, IE_Repeat, this, &ASolidCharacter::CharacterEditorPrevious);
	PlayerInputComponent->BindKey(EKeys::PageDown, IE_Pressed, this, &ASolidCharacter::CharacterEditorNext);
	PlayerInputComponent->BindKey(EKeys::PageDown, IE_Repeat, this, &ASolidCharacter::CharacterEditorNext);
	PlayerInputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &ASolidCharacter::InventoryContainerPrevious);
	PlayerInputComponent->BindKey(EKeys::Gamepad_LeftShoulder, IE_Repeat, this, &ASolidCharacter::InventoryContainerPrevious);
	PlayerInputComponent->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &ASolidCharacter::InventoryContainerNext);
	PlayerInputComponent->BindKey(EKeys::Gamepad_RightShoulder, IE_Repeat, this, &ASolidCharacter::InventoryContainerNext);
	PlayerInputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ASolidCharacter::ToggleCharacterEditorSkeleton);
	PlayerInputComponent->BindKey(EKeys::Home, IE_Pressed, this, &ASolidCharacter::TurnCharacterEditorClockwise);
	PlayerInputComponent->BindKey(EKeys::Home, IE_Repeat, this, &ASolidCharacter::TurnCharacterEditorClockwise);
	PlayerInputComponent->BindKey(EKeys::End, IE_Pressed, this, &ASolidCharacter::TurnCharacterEditorAnticlockwise);
	PlayerInputComponent->BindKey(EKeys::End, IE_Repeat, this, &ASolidCharacter::TurnCharacterEditorAnticlockwise);
	PlayerInputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASolidCharacter::MainMenuConfirm);
	PlayerInputComponent->BindKey(EKeys::One, IE_Pressed, this, &ASolidCharacter::MainMenuChoose1);
	PlayerInputComponent->BindKey(EKeys::Two, IE_Pressed, this, &ASolidCharacter::MainMenuChoose2);
	PlayerInputComponent->BindKey(EKeys::Three, IE_Pressed, this, &ASolidCharacter::MainMenuChoose3);
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &ASolidCharacter::MainMenuChoose4);
	PlayerInputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ASolidCharacter::MainMenuChoose5);
	PlayerInputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ASolidCharacter::MainMenuChoose6);
	PlayerInputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &ASolidCharacter::MainMenuChoose7);
	PlayerInputComponent->BindKey(EKeys::Eight, IE_Pressed, this, &ASolidCharacter::MainMenuChoose8);
	PlayerInputComponent->BindKey(EKeys::NumPadOne, IE_Pressed, this, &ASolidCharacter::MainMenuChoose1);
	PlayerInputComponent->BindKey(EKeys::NumPadTwo, IE_Pressed, this, &ASolidCharacter::MainMenuChoose2);
	PlayerInputComponent->BindKey(EKeys::NumPadThree, IE_Pressed, this, &ASolidCharacter::MainMenuChoose3);
	PlayerInputComponent->BindKey(EKeys::NumPadFour, IE_Pressed, this, &ASolidCharacter::MainMenuChoose4);
	PlayerInputComponent->BindKey(EKeys::NumPadFive, IE_Pressed, this, &ASolidCharacter::MainMenuChoose5);
	PlayerInputComponent->BindKey(EKeys::NumPadSix, IE_Pressed, this, &ASolidCharacter::MainMenuChoose6);
	PlayerInputComponent->BindKey(EKeys::NumPadSeven, IE_Pressed, this, &ASolidCharacter::MainMenuChoose7);
	PlayerInputComponent->BindKey(EKeys::NumPadEight, IE_Pressed, this, &ASolidCharacter::MainMenuChoose8);

	// The name page. Shift is its own chord, so a capital still arrives as the letter.
	// Alt stays up. Alt-P is the playshot chord beside F12, and NameSignKey drops it.
	// The binding does not consume the key. Enter, Esc, and F10 keep their own handlers.
	const EInputEvent Events[] = { IE_Pressed, IE_Repeat };
	const bool Shifts[] = { false, true };
	for (const EInputEvent Event : Events)
	{
		for (const bool bShift : Shifts)
		{
			FInputKeyBinding Binding(FInputChord(EKeys::AnyKey, bShift, false, false, false), Event);
			Binding.bConsumeInput = false;
			Binding.KeyDelegate.BindDelegate(this, &ASolidCharacter::NameSignKey);
			PlayerInputComponent->KeyBindings.Add(MoveTemp(Binding));
		}
	}
}

ASolidHUD* ASolidCharacter::GetSolidHUD() const
{
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		return Cast<ASolidHUD>(PC->GetHUD());
	}
	return nullptr;
}

bool ASolidCharacter::IsMenuOverlayOpen() const
{
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().IsOverlaid())
			{
				return true;
			}
		}
	}
	return false;
}

void ASolidCharacter::ApplySightPresentation()
{
	const bool bTrue = IsTrueSight();

	bUseControllerRotationYaw = bTrue;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		if (!IsSquadFormationDrillActive())
		{
			Move->bOrientRotationToMovement = !bTrue;
		}
	}

	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	{
		CharacterMesh->SetOwnerNoSee(bTrue);
	}
	UpdateBodyShadow();

	UpdateNameLabelVisibility();

	if (bTrue)
	{
		ApplyTrueSightCamera();
	}
	else if (IsFalconSight())
	{
		ApplyFalconSightCamera();
	}
	else if (IsEagleSight())
	{
		ApplyEagleSightCamera(0.f);
	}
	else
	{
		ApplyRavenSightCamera();
	}
}

void ASolidCharacter::UpdateBodyShadow()
{
	USkeletalMeshComponent* CharacterMesh = GetMesh();
	if (!CharacterMesh)
	{
		return;
	}

	bool bInLair = false;
	if (const UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* Mode = World->GetAuthGameMode<ASolidGameMode>())
		{
			bInLair = Mode->IsInLair();
		}
	}

	const bool bCast = SolidLair::BodyCastsShadow(bInLair);
	if (CharacterMesh->CastShadow != static_cast<uint8>(bCast))
	{
		CharacterMesh->SetCastShadow(bCast);
	}
	const bool bHiddenShadow = bCast && IsTrueSight();
	if (CharacterMesh->bCastHiddenShadow != static_cast<uint8>(bHiddenShadow))
	{
		CharacterMesh->SetCastHiddenShadow(bHiddenShadow);
	}
}

void ASolidCharacter::UpdateNameLabelVisibility()
{
	if (!NameLabelRoot)
	{
		return;
	}

	bool bInStronghold = false;
	int32 CompanionCount = 0;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			bInStronghold = GameMode->IsInClosedVisit();
			for (const TObjectPtr<ASolidCompanionCharacter>& Companion : GameMode->GetCompanions())
			{
				if (IsValid(Companion))
				{
					++CompanionCount;
				}
			}
		}
	}

	const bool bShow = SolidNameLabel::ShowsCaptainName(IsTrueSight(), bInStronghold, CompanionCount);
	NameLabelRoot->SetVisibility(bShow, /*bPropagateToChildren=*/true);
}

void ASolidCharacter::SetSight(const ESolidSight NewSight)
{
	if (Sight == NewSight)
	{
		return;
	}

	Sight = NewSight;
	if (SolidSight::IsTrueSight(NewSight))
	{
		ClearClickMove();
		if (Controller)
		{
			Controller->SetControlRotation(
				SolidSight::ViewForSight(NewSight, Controller->GetControlRotation()));
		}
	}
	ApplySightPresentation();
	if (SolidSight::IsFalconSight(NewSight))
	{
		AimFalconAtCaptain();
	}
	UE_LOG(LogSolid, Warning, TEXT("Sight: %s"), SolidSight::Label(Sight));
}

void ASolidCharacter::AimRaven(const float PitchDeg, const float YawDeg, const float ArmCm)
{
	if (IsTrueSight())
	{
		SetSight(ESolidSight::Raven);
	}
	UserZoomArmLength = FMath::Clamp(ArmCm, CameraZoomMin, CameraZoomMax);
	ApplyRavenSightCamera();
	if (Controller)
	{
		Controller->SetControlRotation(FRotator(PitchDeg, YawDeg, 0.f));
	}
}

void ASolidCharacter::ToggleSight()
{
	SetSight(SolidSight::Toggle(Sight));
}

void ASolidCharacter::ToggleSightFromInput()
{
	if (IsMenuOverlayOpen() || IsSquadFormationDrillActive())
	{
		return;
	}

	SolidSight::FAvailable Available;
	Available.bRaven = true;
	Available.bFalcon = true;
	Available.bEagle = true;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			Available.bTrue = GameMode->IsSightEnabled(ESolidSight::True);
			Available.bRaven = GameMode->IsSightEnabled(ESolidSight::Raven);
			Available.bFalcon = GameMode->IsSightEnabled(ESolidSight::Falcon);
			Available.bEagle = GameMode->IsSightEnabled(ESolidSight::Eagle);
		}
	}

	const ESolidSight Next = SolidSight::Cycle(Sight, Available);
	if (Next == Sight)
	{
		UE_LOG(LogSolid, Warning, TEXT("Sight locked: %s"), SolidSight::Label(Sight));
		return;
	}
	SetSight(Next);
}

void ASolidCharacter::ToggleInventoryFromController()
{
	if (IsArrangingFurniture())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetMessagePopup().IsOpen())
			{
				return;
			}
			if (GameMode->GetUiManager().GetJournal().IsOpen())
			{
				GameMode->GetUiManager().Hide();
			}
		}
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetInventory().IsOpen())
			{
				GameMode->GetUiManager().Hide();
			}
			else
			{
				GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetInventory());
				GameMode->GetUiManager().GetInventory().Refresh(World);
				GameMode->GetUiManager().RefreshShownWidget(World);
			}
			SyncCharacterStage();
		}
	}
}

bool ASolidCharacter::IsAutoPlayRunning() const
{
	const UWorld* World = GetWorld();
	const USolidGameInstance* Instance = World ? World->GetGameInstance<USolidGameInstance>() : nullptr;
	return Instance && Instance->IsAutoPlayRunning();
}

bool ASolidCharacter::StopAutoPlay(const TCHAR* Reason)
{
	UWorld* World = GetWorld();
	USolidGameInstance* Instance = World ? World->GetGameInstance<USolidGameInstance>() : nullptr;
	if (!Instance || !Instance->IsAutoPlayRunning())
	{
		return false;
	}
	Instance->GetAutoPlay().Stop(Reason);
	ClearClickMove();
	ReleaseRightMouse();
	return true;
}

void ASolidCharacter::ToggleMainMenuFromInput()
{
	const bool bFromScript = bScriptInput || bScriptKey;
	bScriptKey = false;
	if (!bFromScript && StopAutoPlay(TEXT("main menu key")))
	{
		return;
	}
	if (IsArrangingFurniture())
	{
		return;
	}
	if (IsMenuOverlayOpen())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->GetUiManager().GetMainMenu().SetAvailability(
				GameMode->GetMaxSquadSize(),
				GameMode->GetConfiguration());
			GameMode->GetUiManager().GetMainMenu().SetIndex(0);
			GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetMainMenu());
			SyncCharacterStage();
		}
	}
}

void ASolidCharacter::ToggleInventoryFromSlash()
{
	if (IsArrangingFurniture())
	{
		return;
	}
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const bool bShift = PC
		&& (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
	if (!SolidInventory::IsToggleKey(EKeys::Slash, bShift))
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetMessagePopup().IsOpen())
			{
				return;
			}
			if (GameMode->GetUiManager().GetJournal().IsOpen())
			{
				GameMode->GetUiManager().Hide();
			}
		}
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetInventory().IsOpen())
			{
				GameMode->GetUiManager().Hide();
			}
			else
			{
				GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetInventory());
				GameMode->GetUiManager().GetInventory().Refresh(World);
				GameMode->GetUiManager().RefreshShownWidget(World);
			}
			SyncCharacterStage();
		}
	}
}

void ASolidCharacter::ToggleDebugPanelFromInput()
{
	if (ASolidHUD* HUD = GetSolidHUD())
	{
		HUD->ToggleDebugPanel();
	}
}

void ASolidCharacter::CycleQuadSplit()
{
	FSolidQuadSplit::Cycle();
	if (ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(GetWorld()))
	{
		Streamer->RebuildLoadedChunks();
	}
}

void ASolidCharacter::TakePlayshot()
{
	const FString Directory = FPaths::ProjectSavedDir() / TEXT("Playshots");
	IFileManager::Get().MakeDirectory(*Directory, true);

	TArray<FString> Existing;
	IFileManager::Get().FindFiles(Existing, *(Directory / TEXT("*.png")), true, false);

	TArray<FString> ForBuild;
	const FString FileName = SolidPlayshot::FileName(FString(SOLID_BUILD_ID), FDateTime::Now(), Existing, ForBuild);
	const FString Path = FPaths::ConvertRelativePathToFull(Directory / FileName);
	UWorld* World = GetWorld();
	TWeakObjectPtr<ASolidCharacter> Self(this);
	TWeakObjectPtr<USolidGameInstance> Instance(World ? World->GetGameInstance<USolidGameInstance>() : nullptr);
	TWeakObjectPtr<ASolidGameMode> Mode(World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr);
	TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
	*Handle = FScreenshotRequest::OnScreenshotRequestProcessed().AddLambda([Self, Path, Handle, Instance, Mode]()
	{
		UE_LOG(LogSolid, Warning, TEXT("Playshot callback"));
		USolidGameInstance* Game = Instance.Get();
		ASolidGameMode* PlayshotMode = Mode.Get();
		UE_LOG(LogSolid, Warning, TEXT("Playshot callback game instance %s"),
			Game ? TEXT("present") : TEXT("missing"));
		// Unbind destroys this lambda, so the path and the lines are copied first.
		const FString FilePath = Path;
		const FDelegateHandle Stamp = *Handle;
		FString Text;
		ASolidHUD* PlayshotHUD = nullptr;
		if (ASolidCharacter* Captain = Self.Get())
		{
			if (ASolidHUD* HUD = Captain->GetSolidHUD())
			{
				Text = FString::Join(HUD->GetDebugPanelLines(), TEXT("\n"));
				PlayshotHUD = HUD;
			}
		}
		FScreenshotRequest::OnScreenshotRequestProcessed().Remove(Stamp);
		if (PlayshotHUD)
		{
			PlayshotHUD->NotePlayshotCaptured();
		}
		const bool bStamped = Text.IsEmpty() || SolidPlayshot::StampHudFile(FilePath, Text);
		if (Game)
		{
			Game->GetAutoPlay().ReleaseQuitHold();
		}
		if (PlayshotMode)
		{
			PlayshotMode->NotePlayshotWritten();
		}
		if (bStamped)
		{
			return;
		}
		UE_LOG(LogSolid, Warning, TEXT("Playshot left the HUD lines out of %s"), *FilePath);
	});
	FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
}

void ASolidCharacter::CloseMenuOverlayFromInput()
{
	const bool bFromScript = bScriptInput || bScriptKey;
	bScriptKey = false;
	if (!bFromScript && StopAutoPlay(TEXT("close menu overlay")))
	{
		return;
	}
	if (!IsMenuOverlayOpen() && IsArrangingFurniture())
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				if (!GameMode->PutBackArrangeFurniture())
				{
					GameMode->LeaveArrangeFurniture();
				}
			}
		}
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().IsOverlaid())
			{
				GameMode->GetUiManager().Hide();
				SyncCharacterStage();
				return;
			}
		}
	}
	SyncCharacterStage();
}

void ASolidCharacter::ToggleArrangeFromInput()
{
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->ToggleArrangeFurniture(IsMenuOverlayOpen());
		}
	}
}

void ASolidCharacter::TurnArrangeClockwise()
{
	if (!IsArrangingFurniture() || IsMenuOverlayOpen())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->TurnArrangeFurniture(1);
		}
	}
}

void ASolidCharacter::TurnArrangeAnticlockwise()
{
	if (!IsArrangingFurniture() || IsMenuOverlayOpen())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->TurnArrangeFurniture(-1);
		}
	}
}

bool ASolidCharacter::IsArrangingFurniture() const
{
	const UWorld* World = GetWorld();
	const ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	return GameMode && GameMode->IsArrangingFurniture();
}

void ASolidCharacter::SetArrangeHidden(const bool bHide)
{
	if (bHide == bArrangeHidden)
	{
		return;
	}
	bArrangeHidden = bHide;
	SetActorHiddenInGame(bHide);

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	USkeletalMeshComponent* Body = GetMesh();
	if (bHide)
	{
		ClearClickMove();
		bIsSprinting = false;
		ApplyWalkSpeed();
		if (UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
		if (Capsule)
		{
			SavedCapsuleVisibility = Capsule->GetCollisionResponseToChannel(ECC_Visibility);
			Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		}
		if (Body)
		{
			SavedMeshVisibility = Body->GetCollisionResponseToChannel(ECC_Visibility);
			Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		}
		bArrangeCollisionSaved = true;
	}
	else if (bArrangeCollisionSaved)
	{
		if (Capsule)
		{
			Capsule->SetCollisionResponseToChannel(ECC_Visibility, SavedCapsuleVisibility);
		}
		if (Body)
		{
			Body->SetCollisionResponseToChannel(ECC_Visibility, SavedMeshVisibility);
		}
		bArrangeCollisionSaved = false;
	}
}

bool ASolidCharacter::ArrangeSignUnderPointer() const
{
	if (IsMenuOverlayOpen() || IsSquadFormationDrillActive())
	{
		return false;
	}

	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	if (!ReadPointerRay(Origin, Direction))
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	for (TActorIterator<ASolidStrongholdInterior> Interior(World); Interior; ++Interior)
	{
		const int32 Count = Interior->ArrangeSignCount();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const UStaticMeshComponent* Plate = Interior->GetArrangeSignPlate(Index);
			if (!Plate)
			{
				continue;
			}
			const FBox Box = Plate->CalcBounds(Plate->GetComponentTransform()).GetBox();
			if (SolidPointer::RayHitsBox(Origin, Direction, Box, SolidClickMove::MaxRayCm))
			{
				return true;
			}
		}
	}
	return false;
}

void ASolidCharacter::CharacterEditorPrevious()
{
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetInventory().IsOpen())
			{
				CycleInventoryContainer(-1);
				return;
			}
		}
	}
	MoveCharacterEditor(-1);
}

void ASolidCharacter::CharacterEditorNext()
{
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetInventory().IsOpen())
			{
				CycleInventoryContainer(1);
				return;
			}
		}
	}
	MoveCharacterEditor(1);
}

void ASolidCharacter::InventoryContainerPrevious()
{
	CycleInventoryContainer(-1);
}

void ASolidCharacter::InventoryContainerNext()
{
	CycleInventoryContainer(1);
}

void ASolidCharacter::CycleInventoryContainer(const int32 Delta)
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	FSolidInventory& Page = GameMode->GetUiManager().GetInventory();
	if (!Page.IsOpen() || Delta == 0)
	{
		return;
	}
	const USolidGameState* State = GameMode->GetConfiguration();
	const USolidCompany* Company = GameMode->GetCompany();
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	const bool bShowChest = State
		&& SolidStrongholdTransition::CompanyChestOpen(
			*State,
			Stronghold,
			GameMode->IsInStronghold());
	const int32 Count = bShowChest && Stronghold ? Stronghold->StorageCount() : 0;
	Page.CycleContainer(Delta, Count);
	Page.Refresh(World);
	GameMode->GetUiManager().RefreshShownWidget(World);
}

void ASolidCharacter::CharacterEditorNudgeLeft()
{
	if (UWorld* OverlayWorld = GetWorld())
	{
		if (ASolidGameMode* GameMode = OverlayWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().MoveGroup(-1))
			{
				return;
			}
		}
	}
	NudgeCharacterEditorSlider(-1);
}

void ASolidCharacter::CharacterEditorNudgeRight()
{
	if (UWorld* OverlayWorld = GetWorld())
	{
		if (ASolidGameMode* GameMode = OverlayWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().MoveGroup(1))
			{
				return;
			}
		}
	}
	NudgeCharacterEditorSlider(1);
}

void ASolidCharacter::MoveCharacterEditor(const int32 Delta)
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->GetUiManager().GetCharacterEditor().IsOpen())
	{
		return;
	}
	const USolidCompany* Company = GameMode->GetCompany();
	const int32 Count = Company ? Company->GetCompanionCount() : 0;
	GameMode->GetUiManager().GetCharacterEditor().MoveCompanion(Delta, Count);
	GameMode->GetUiManager().GetCharacterEditor().Refresh(World);
	GameMode->GetUiManager().RefreshShownWidget(World);
	SyncCharacterStage();
}

void ASolidCharacter::NudgeCharacterEditorSlider(const int32 Direction)
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->GetUiManager().GetCharacterEditor().IsOpen())
	{
		return;
	}
	USolidCompany* Company = GameMode->GetCompany();
	const int32 Index = GameMode->GetUiManager().GetCharacterEditor().GetCompanionIndex();
	const FSolidCompanion* Record = Company ? Company->GetCompanion(Index) : nullptr;
	if (!Record)
	{
		return;
	}

	const FString Name = Record->Name;
	FSolidBodyControls Controls;
	Controls.Height = Record->BodyHeight;
	Controls.Build = Record->BodyBuild;
	Controls.Gender = Record->BodyGender;
	SolidBodyControls::Nudge(Controls, GameMode->GetUiManager().GetCharacterEditor().GetSlider(), Direction);
	if (!Company->SetCompanionBodyControls(Index, Controls.Height, Controls.Build, Controls.Gender))
	{
		return;
	}
	PushEditorBodyToSquad(Name, Controls.Height, Controls.Build, Controls.Gender);
	SyncCharacterStage();
}

void ASolidCharacter::ApplyEditorSliderFraction(const int32 Slider, const float Fraction)
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->GetUiManager().GetCharacterEditor().IsOpen())
	{
		return;
	}
	USolidCompany* Company = GameMode->GetCompany();
	const int32 Index = GameMode->GetUiManager().GetCharacterEditor().GetCompanionIndex();
	const FSolidCompanion* Record = Company ? Company->GetCompanion(Index) : nullptr;
	if (!Record)
	{
		return;
	}

	const FString Name = Record->Name;
	FSolidBodyControls Controls;
	Controls.Height = Record->BodyHeight;
	Controls.Build = Record->BodyBuild;
	Controls.Gender = Record->BodyGender;
	SolidBodyControls::SetFraction(Controls, Slider, Fraction);
	if (!Company->SetCompanionBodyControls(Index, Controls.Height, Controls.Build, Controls.Gender))
	{
		return;
	}
	PushEditorBodyToSquad(Name, Controls.Height, Controls.Build, Controls.Gender);
	SyncCharacterStage();
}

void ASolidCharacter::PushEditorBodyToSquad(
	const FString& Name,
	const float Height,
	const float Build,
	const float Gender)
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	for (const TObjectPtr<ASolidCompanionCharacter>& Companion : GameMode->GetCompanions())
	{
		ASolidCompanionCharacter* Actor = Companion.Get();
		if (!Actor || Actor->IsStagePreview())
		{
			continue;
		}
		if (Actor->GetCharacterDisplayName() != Name)
		{
			continue;
		}
		Actor->SetBodyControls(Height, Build, Gender);
	}
}

void ASolidCharacter::SetEditorWorldHidden(const bool bHideWorld)
{
	if (bHideWorld == bEditorWorldHidden)
	{
		return;
	}
	bEditorWorldHidden = bHideWorld;

	if (USkeletalMeshComponent* CaptainMesh = GetMesh())
	{
		CaptainMesh->SetVisibility(!bHideWorld, true);
	}
	if (bHideWorld)
	{
		if (NameLabelRoot)
		{
			NameLabelRoot->SetVisibility(false, true);
		}
	}
	else
	{
		UpdateNameLabelVisibility();
	}

	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	for (const TObjectPtr<ASolidCompanionCharacter>& Companion : GameMode->GetCompanions())
	{
		ASolidCompanionCharacter* Actor = Companion.Get();
		if (Actor && !Actor->IsStagePreview())
		{
			Actor->SetActorHiddenInGame(bHideWorld);
		}
	}
}

void ASolidCharacter::SetEditorCameraLocked(const bool bLocked)
{
	if (bLocked == bEditorCameraLocked)
	{
		return;
	}
	bEditorCameraLocked = bLocked;
	if (bLocked)
	{
		if (CameraBoom)
		{
			bEditorSavedBoomCollision = CameraBoom->bDoCollisionTest;
			CameraBoom->bDoCollisionTest = false;
		}
		if (Controller)
		{
			EditorSavedControlRotation = Controller->GetControlRotation();
			FRotator Level = EditorSavedControlRotation;
			Level.Pitch = 0.f;
			Level.Roll = 0.f;
			Controller->SetControlRotation(Level);
		}
		return;
	}

	if (CameraBoom)
	{
		CameraBoom->bDoCollisionTest = bEditorSavedBoomCollision;
	}
	if (Controller)
	{
		Controller->SetControlRotation(EditorSavedControlRotation);
	}
}

void ASolidCharacter::SyncCharacterStage()
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	const bool bOpen = GameMode && GameMode->GetUiManager().GetCharacterEditor().IsOpen();
	if (!bOpen)
	{
		SetEditorCameraLocked(false);
		SetEditorWorldHidden(false);
		if (CharacterStage)
		{
			CharacterStage->Destroy();
			CharacterStage = nullptr;
		}
		return;
	}

	SetEditorWorldHidden(true);
	SetEditorCameraLocked(true);

	if (!World)
	{
		return;
	}
	if (!CharacterStage)
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		CharacterStage = World->SpawnActor<ASolidCharacterStage>(
			ASolidCharacterStage::StaticClass(),
			GetActorTransform(),
			Params);
	}
	if (!CharacterStage || !GameMode)
	{
		return;
	}

	const USolidCompany* Company = GameMode->GetCompany();
	const FSolidCharacterEditor& Editor = GameMode->GetUiManager().GetCharacterEditor();
	const FSolidCompanion* Companion = Company
		? Company->GetCompanion(Editor.GetCompanionIndex())
		: nullptr;
	if (Companion)
	{
		CharacterStage->ShowCompanion(*Companion);
	}
	CharacterStage->SetSkeletonLines(Editor.IsSkeleton());
}

void ASolidCharacter::ToggleCharacterEditorSkeleton()
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->GetUiManager().GetCharacterEditor().IsOpen())
	{
		return;
	}
	FSolidCharacterEditor& Editor = GameMode->GetUiManager().GetCharacterEditor();
	Editor.SetSkeleton(!Editor.IsSkeleton());
	Editor.Refresh(World);
	GameMode->GetUiManager().RefreshShownWidget(World);
	if (CharacterStage)
	{
		CharacterStage->SetSkeletonLines(Editor.IsSkeleton());
	}
}

void ASolidCharacter::TurnCharacterEditorClockwise()
{
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetCharacterEditor().IsOpen() && CharacterStage)
			{
				CharacterStage->AddPreviewYaw(SolidCharacterEditor::TurnYawDelta(true));
			}
		}
	}
}

void ASolidCharacter::TurnCharacterEditorAnticlockwise()
{
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetCharacterEditor().IsOpen() && CharacterStage)
			{
				CharacterStage->AddPreviewYaw(SolidCharacterEditor::TurnYawDelta(false));
			}
		}
	}
}

void ASolidCharacter::MainMenuMoveUp()
{
	if (IsArrangingFurniture() && !IsMenuOverlayOpen())
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				if (GameMode->MoveFurnishingBrowser(-1))
				{
					return;
				}
			}
		}
	}
	if (UWorld* OverlayWorld = GetWorld())
	{
		if (ASolidGameMode* GameMode = OverlayWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().Move(-1))
			{
				return;
			}
		}
	}
}

void ASolidCharacter::MainMenuMoveDown()
{
	if (IsArrangingFurniture() && !IsMenuOverlayOpen())
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				if (GameMode->MoveFurnishingBrowser(1))
				{
					return;
				}
			}
		}
	}
	if (UWorld* OverlayWorld = GetWorld())
	{
		if (ASolidGameMode* GameMode = OverlayWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().Move(1))
			{
				return;
			}
		}
	}
}

void ASolidCharacter::MainMenuChoose1()
{
	ChooseMainMenuIndex(0);
}

void ASolidCharacter::MainMenuChoose2()
{
	ChooseMainMenuIndex(1);
}

void ASolidCharacter::MainMenuChoose3()
{
	ChooseMainMenuIndex(2);
}

void ASolidCharacter::MainMenuChoose4()
{
	ChooseMainMenuIndex(3);
}

void ASolidCharacter::MainMenuChoose5()
{
	ChooseMainMenuIndex(4);
}

void ASolidCharacter::MainMenuChoose6()
{
	ChooseMainMenuIndex(5);
}

void ASolidCharacter::MainMenuChoose7()
{
	ChooseMainMenuIndex(6);
}

void ASolidCharacter::MainMenuChoose8()
{
	ChooseMainMenuIndex(7);
}

void ASolidCharacter::ChooseMainMenuIndex(const int32 Index)
{
	if (UWorld* CompanyWorld = GetWorld())
	{
		if (ASolidGameMode* GameMode = CompanyWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetCompanySelect().IsOpen())
			{
				GameMode->GetUiManager().GetCompanySelect().SelectNumber(Index);
				GameMode->GetUiManager().RefreshShownWidget(CompanyWorld);
				return;
			}
		}
	}
	ASolidHUD* HUD = GetSolidHUD();
	if (!HUD)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetConfirmation().IsOpen())
			{
				if (Index < 0 || Index >= FSolidConfirmation::ButtonCount)
				{
					return;
				}
				GameMode->GetUiManager().GetConfirmation().Select(static_cast<ESolidConfirmationButton>(Index));
				ConfirmExitSelection();
				return;
			}
		}
	}
	if (UWorld* SiteWorld = GetWorld())
	{
		if (ASolidGameMode* SiteMode = SiteWorld->GetAuthGameMode<ASolidGameMode>())
		{
			FSolidStrongholdSite& SitePage = SiteMode->GetUiManager().GetStrongholdSite();
			if (SitePage.IsOpen())
			{
				SitePage.SelectNumber(Index);
				SiteMode->GetUiManager().RefreshShownWidget(SiteWorld);
				if (SitePage.IsCancel())
				{
					SiteMode->GetUiManager().Hide();
				}
				else if (SitePage.IsConfirm())
				{
					ConfirmStrongholdChoice();
				}
				return;
			}
		}
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetPortal().IsOpen())
			{
				SolidPortal::FChoice Choice;
				if (!SolidPortal::FindChoice(Index, Choice))
				{
					return;
				}
				GameMode->GetUiManager().GetPortal().SetIndex(Index);
				ConfirmPortalSelection();
				return;
			}
		}
	}
	if (UWorld* SquadWorld = GetWorld())
	{
		if (const ASolidGameMode* SquadMode = SquadWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (SquadMode->GetUiManager().GetSquadBuilder().IsOpen())
			{
				return;
			}
		}
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (!GameMode->GetUiManager().GetMainMenu().IsOpen() || Index < 0 || Index >= SolidMainMenu::EntryCount())
			{
				return;
			}
			GameMode->GetUiManager().GetMainMenu().SetIndex(Index);
			MainMenuConfirm();
		}
	}
}

void ASolidCharacter::ConfirmPortalSelection()
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->GetUiManager().GetPortal().IsOpen())
	{
		return;
	}

	SolidPortal::FChoice Choice;
	if (!SolidPortal::FindChoice(GameMode->GetUiManager().GetPortal().GetIndex(), Choice))
	{
		return;
	}

	const bool bTown = Choice.Place == SolidPortal::EPlace::Town;
	const bool bArrived = bTown
		? GameMode->TeleportSquadToTown(Choice.TownId)
		: GameMode->TeleportSquadToTunnelMouth(Choice.TunnelEnd);
	if (!bArrived)
	{
		return;
	}
	GameMode->GetUiManager().Hide();
}

void ASolidCharacter::ArriveByPortal(const FVector& NewLocation, const float YawDegrees, const float PitchDegrees)
{
	if (IsSquadFormationDrillActive())
	{
		StopSquadFormationDrill();
	}
	SetActorLocation(NewLocation);
	SetActorRotation(FRotator(0.f, YawDegrees, 0.f));
	if (Controller)
	{
		const FRotator View(PitchDegrees, YawDegrees, 0.f);
		Controller->SetControlRotation(View);
		if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
		{
			if (APlayerCameraManager* CameraManager = PlayerController->PlayerCameraManager)
			{
				CameraManager->SetGameCameraCutThisFrame();
			}
		}
	}
	ClearClickMove();
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Walking);
	}
}

void ASolidCharacter::NameSignKey(FKey Key)
{
	UWorld* NameWorld = GetWorld();
	ASolidGameMode* NameMode = NameWorld ? NameWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!NameMode || !NameMode->GetUiManager().GetStrongholdName().IsOpen())
	{
		return;
	}
	if (Key == NameSignKeySeen && GFrameCounter == NameSignKeyFrame)
	{
		return;
	}
	NameSignKeySeen = Key;
	NameSignKeyFrame = GFrameCounter;

	bool bShift = false;
	bool bCaps = false;
	bool bAlt = false;
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
		bAlt = PC->IsInputKeyDown(EKeys::LeftAlt) || PC->IsInputKeyDown(EKeys::RightAlt);
	}
	if (FSlateApplication::IsInitialized())
	{
		const FModifierKeysState Mods = FSlateApplication::Get().GetModifierKeys();
		bShift = bShift || Mods.IsShiftDown();
		bAlt = bAlt || Mods.IsAltDown();
		bCaps = Mods.AreCapsLocked();
	}
	if (bAlt)
	{
		return;
	}
	NameMode->GetUiManager().GetStrongholdName().Type(Key, bShift != bCaps);
	NameMode->GetUiManager().RefreshShownWidget(NameWorld);
}

void ASolidCharacter::OpenStrongholdName()
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	const USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	if (!GameMode || !Stronghold)
	{
		return;
	}
	GameMode->GetUiManager().GetStrongholdName().Open(Stronghold->Name);
	GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetStrongholdName());
}

void ASolidCharacter::RefreshStrongholdNameSign()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>();
	const USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	if (!Stronghold)
	{
		return;
	}

	ASolidTerrainStreamer* Streamer = nullptr;
	for (TActorIterator<ASolidTerrainStreamer> It(World); It; ++It)
	{
		Streamer = *It;
		break;
	}
	const USolidTerrainMap* Terrain = (Streamer && Streamer->GetTerrainMap()) ? Streamer->GetTerrainMap() : nullptr;
	const USolidWorldChart* Map = Terrain ? Terrain->GetWorldMap() : nullptr;
	const SolidNameSigns::FWorldPlace Place = Terrain
		? SolidNameSigns::WorldPlace(*Stronghold, Map, Terrain->GetWorldMinXY(), Terrain->GetWorldMaxXY())
		: SolidNameSigns::WorldPlace(*Stronghold, Map);
	for (TActorIterator<ASolidNameSign> Sign(World); Sign; ++Sign)
	{
		FVector Location(Place.XY.X, Place.XY.Y, Sign->GetActorLocation().Z);
		if (Streamer)
		{
			const float LandZ = Streamer->GetHeightAt(Location) + Streamer->CollisionHeightBias;
			Location.Z = LandZ + Streamer->SnapHeightPadding;
		}
		Sign->SetActorLocation(Location);
		Sign->SetActorRotation(FRotator(0.f, Place.YawDeg, 0.f));
		Sign->SetStrongholdName(Stronghold->Name);
		Sign->BuildVisuals();
	}
}

void ASolidCharacter::MainMenuConfirm()
{
	const bool bFromScript = bScriptInput || bScriptKey;
	bScriptKey = false;
	if (IsAutoPlayRunning() && !bFromScript)
	{
		return;
	}
	if (IsArrangingFurniture() && !IsMenuOverlayOpen() && IsPointerShown())
	{
		UpdateCavePassageHover();
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->ConfirmArrangeBrowser();
			}
		}
		return;
	}
	if (UWorld* CompanyWorld = GetWorld())
	{
		if (ASolidGameMode* GameMode = CompanyWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetCompanySelect().IsOpen())
			{
				FSolidCompanySelect& Choice = GameMode->GetUiManager().GetCompanySelect();
				if (Choice.Confirm(CompanyWorld)
					&& Choice.GetButton() != ESolidCompanySelectButton::Quit)
				{
					GameMode->GetUiManager().Hide();
				}
				return;
			}
		}
	}
	if (UWorld* NameWorld = GetWorld())
	{
		if (ASolidGameMode* NameMode = NameWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (NameMode->GetUiManager().GetStrongholdName().IsOpen())
			{
				FString Kept;
				if (NameMode->GetUiManager().GetStrongholdName().Accept(Kept))
				{
					if (USolidCompany* Company = NameMode->GetCompany())
					{
						if (FSolidStronghold* Stronghold = Company->GetStronghold())
						{
							Stronghold->Name = Kept;
						}
					}
					RefreshStrongholdNameSign();
				}
				NameMode->GetUiManager().Hide();
				return;
			}
		}
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetMessagePopup().IsOpen())
			{
				GameMode->GetUiManager().Hide();
				return;
			}
			if (GameMode->GetUiManager().GetConfirmation().IsOpen())
			{
				ConfirmExitSelection();
				return;
			}
			if (GameMode->GetUiManager().GetPortal().IsOpen())
			{
				ConfirmPortalSelection();
				return;
			}
			if (GameMode->GetUiManager().GetStrongholdSite().IsOpen())
			{
				FSolidStrongholdSite& SitePage = GameMode->GetUiManager().GetStrongholdSite();
				if (SitePage.IsCancel())
				{
					GameMode->GetUiManager().Hide();
				}
				else if (SitePage.IsConfirm())
				{
					ConfirmStrongholdChoice();
				}
				return;
			}
		}
	}
	ASolidHUD* HUD = GetSolidHUD();
	if (!HUD)
	{
		return;
	}
	if (UWorld* SquadWorld = GetWorld())
	{
		if (const ASolidGameMode* SquadMode = SquadWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (SquadMode->GetUiManager().GetSquadBuilder().IsOpen())
			{
				return;
			}
		}
	}
	ASolidGameMode* MenuMode = nullptr;
	if (UWorld* World = GetWorld())
	{
		MenuMode = World->GetAuthGameMode<ASolidGameMode>();
	}
	if (!MenuMode || !MenuMode->GetUiManager().GetMainMenu().IsOpen())
	{
		return;
	}

	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(MenuMode->GetUiManager().GetMainMenu().GetIndex(), Entry))
	{
		return;
	}

	if (SolidMainMenu::ActionForItem(Entry.Item) == ESolidMainMenuAction::OpenSquad
		&& !SolidSquadBuilder::CanOpen(CurrentMaxSquadSize()))
	{
		return;
	}
	if (Entry.Item == ESolidMainMenuItem::AutoPlay)
	{
		const USolidGameState* State = nullptr;
		if (UWorld* World = GetWorld())
		{
			if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				State = GameMode->GetConfiguration();
			}
		}
		if (State && !FSolidAutoPlay::CanStart(*State))
		{
			return;
		}
	}

	MenuMode->GetUiManager().Hide();
	const ESolidMainMenuAction Action = SolidMainMenu::ActionForItem(Entry.Item);
	switch (Action)
	{
	case ESolidMainMenuAction::ShowCredits:
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetCredits());
			}
		}
		break;
	case ESolidMainMenuAction::Quit:
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().GetConfirmation().Open(SolidExit::Prompt());
				GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetConfirmation());
			}
		}
		break;
	case ESolidMainMenuAction::OpenPortal:
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().GetPortal().SetIndex(0);
				GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetPortal());
			}
		}
		break;
	case ESolidMainMenuAction::ShowJournal:
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().GetJournal().LoadRows(World);
				GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetJournal());
			}
		}
		break;
	case ESolidMainMenuAction::OpenSquad:
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->EnsureCompanyAndSquad();
				GameMode->GetUiManager().GetSquadBuilder().Refresh(World);
				GameMode->GetUiManager().Show(World, GameMode->GetUiManager().GetSquadBuilder());
				if (USolidGameInstance* Game = World->GetGameInstance<USolidGameInstance>())
				{
					Game->RequestCompanyCompanions();
				}
			}
		}
		break;
	case ESolidMainMenuAction::TakeDebugShot:
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->RunDebugShot();
			}
		}
		break;
	case ESolidMainMenuAction::StartAutoPlay:
		if (UWorld* World = GetWorld())
		{
			if (USolidGameInstance* Instance = World->GetGameInstance<USolidGameInstance>())
			{
				if (USolidGameState* State = Instance->GetConfiguration())
				{
					bIsSprinting = false;
					ApplyWalkSpeed();
					Instance->GetAutoPlay().Start(*State);
				}
			}
		}
		break;
	case ESolidMainMenuAction::OpenCharacterEditor:
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->EnsureCompanyAndSquad();
			}
		}
		if (UWorld* EditorWorld = GetWorld())
		{
			if (ASolidGameMode* EditorMode = EditorWorld->GetAuthGameMode<ASolidGameMode>())
			{
				if (EditorMode->GetUiManager().GetInventory().IsOpen())
				{
					EditorMode->GetUiManager().Hide();
				}
				FSolidCharacterEditor& Page = EditorMode->GetUiManager().GetCharacterEditor();
				EditorMode->GetUiManager().Show(EditorWorld, Page);
				Page.Refresh(EditorWorld);
				EditorMode->GetUiManager().RefreshShownWidget(EditorWorld);
			}
		}
		SyncCharacterStage();
		break;
	default:
		break;
	}
}

void ASolidCharacter::ConfirmExitSelection()
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->GetUiManager().GetConfirmation().IsOpen())
	{
		return;
	}
	const bool bOk = GameMode->GetUiManager().GetConfirmation().GetButton() == ESolidConfirmationButton::Ok;
	GameMode->GetUiManager().Hide();
	if (!bOk)
	{
		return;
	}
	SolidExit::Perform(this, Cast<APlayerController>(GetController()));
}

int32 ASolidCharacter::CurrentMaxSquadSize() const
{
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			return GameMode->GetMaxSquadSize();
		}
	}
	return 0;
}

void ASolidCharacter::SelectBattlePlanSlot(const int32 SlotIndex)
{
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->SelectBattlePlanSlot(SlotIndex);
		}
	}
}

void ASolidCharacter::SelectBattlePlanSlotFromInput(const int32 SlotIndex)
{
	if (!IsMenuOverlayOpen())
	{
		SelectBattlePlanSlot(SlotIndex);
	}
}

void ASolidCharacter::SelectBattlePlanSlot1() { SelectBattlePlanSlotFromInput(0); }
void ASolidCharacter::SelectBattlePlanSlot2() { SelectBattlePlanSlotFromInput(1); }
void ASolidCharacter::SelectBattlePlanSlot3() { SelectBattlePlanSlotFromInput(2); }
void ASolidCharacter::SelectBattlePlanSlot4() { SelectBattlePlanSlotFromInput(3); }
void ASolidCharacter::SelectBattlePlanSlot5() { SelectBattlePlanSlotFromInput(4); }
void ASolidCharacter::SelectBattlePlanSlot6() { SelectBattlePlanSlotFromInput(5); }
void ASolidCharacter::SelectBattlePlanSlot7() { SelectBattlePlanSlotFromInput(6); }
void ASolidCharacter::SelectBattlePlanSlot8() { SelectBattlePlanSlotFromInput(7); }

void ASolidCharacter::SelectBattlePlanFromFace(const uint8 FaceIndex)
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController || FaceIndex >= SolidBattlePlanInput::FaceCount)
	{
		return;
	}
	const int32 Slot = SolidBattlePlanInput::SlotForShoulderAndFace(
		PlayerController->IsInputKeyDown(EKeys::Gamepad_LeftShoulder),
		PlayerController->IsInputKeyDown(EKeys::Gamepad_RightShoulder),
		static_cast<SolidBattlePlanInput::EFace>(FaceIndex));
	if (Slot == INDEX_NONE)
	{
		return;
	}
	SelectBattlePlanSlotFromInput(Slot);
}

void ASolidCharacter::SelectBattlePlanFaceBottom()
{
	SelectBattlePlanFromFace(static_cast<uint8>(SolidBattlePlanInput::EFace::Bottom));
}

void ASolidCharacter::SelectBattlePlanFaceRight()
{
	SelectBattlePlanFromFace(static_cast<uint8>(SolidBattlePlanInput::EFace::Right));
}

void ASolidCharacter::SelectBattlePlanFaceLeft()
{
	SelectBattlePlanFromFace(static_cast<uint8>(SolidBattlePlanInput::EFace::Left));
}

void ASolidCharacter::SelectBattlePlanFaceTop()
{
	SelectBattlePlanFromFace(static_cast<uint8>(SolidBattlePlanInput::EFace::Top));
}

void ASolidCharacter::Move(const FInputActionValue& Value)
{
	if (IsArrangingFurniture())
	{
		return;
	}
	if (!bScriptInput && (IsSquadFormationDrillActive() || IsMenuOverlayOpen() || IsAutoPlayRunning()))
	{
		return;
	}

	if (!SolidClickMove::AllowsDirectMove(IsTrueSight()))
	{
		return;
	}

	const FVector2D MovementVector = Value.Get<FVector2D>();
	if (!MovementVector.IsNearlyZero())
	{
		ClearClickMove();
	}

	AddTrueSightMove(MovementVector);
}

void ASolidCharacter::AddTrueSightMove(const FVector2D& Stick)
{
	if (!Controller || Stick.IsNearlyZero())
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	AddMovementInput(ForwardDirection, Stick.Y);
	AddMovementInput(RightDirection, Stick.X);
}

void ASolidCharacter::Look(const FInputActionValue& Value)
{
	if (!bScriptInput && (IsSquadFormationDrillActive() || IsMenuOverlayOpen() || IsAutoPlayRunning()))
	{
		return;
	}

	const FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

void ASolidCharacter::ClearClickMove()
{
	bHasClickMoveDestination = false;
}

void ASolidCharacter::SetClickMoveDestination(const FVector& Destination)
{
	ClickMoveDestination = Destination;
	bHasClickMoveDestination = true;
}

bool ASolidCharacter::SampleGroundZ(const float X, const float Y, float& OutZ) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	if (const ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World))
	{
		OutZ = Streamer->GetHeightAt(FVector(X, Y, 0.f)) + Streamer->CollisionHeightBias;
		return true;
	}
	return false;
}

bool ASolidCharacter::ResolveClickMoveDestination(
	const FVector& RayOrigin,
	const FVector& RayDirection,
	FVector& OutDestination) const
{
	const FVector Direction = RayDirection.GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		return false;
	}

	UWorld* World = GetWorld();
	if (World)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SolidClickMove), /*bTraceComplex=*/true, this);
		Params.AddIgnoredActor(this);
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			for (const TObjectPtr<ASolidCompanionCharacter>& Companion : GameMode->GetCompanions())
			{
				ASolidCompanionCharacter* Actor = Companion.Get();
				if (Actor)
				{
					Params.AddIgnoredActor(Actor);
				}
			}
		}

		const FVector End = RayOrigin + Direction * SolidClickMove::MaxRayCm;
		if (World->LineTraceSingleByChannel(Hit, RayOrigin, End, ECC_Visibility, Params))
		{
			float GroundZ = Hit.ImpactPoint.Z;
			SampleGroundZ(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, GroundZ);
			OutDestination = FVector(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, GroundZ);
			return true;
		}
	}

	float ProbeZ = 0.f;
	if (!SampleGroundZ(RayOrigin.X, RayOrigin.Y, ProbeZ))
	{
		return false;
	}

	return SolidClickMove::IntersectHeight(
		RayOrigin,
		Direction,
		[this](const float X, const float Y)
		{
			float GroundZ = 0.f;
			SampleGroundZ(X, Y, GroundZ);
			return GroundZ;
		},
		OutDestination);
}

void ASolidCharacter::ClickMoveFromInput()
{
	if (IsArrangingFurniture())
	{
		return;
	}
	if (!SolidClickMove::AllowsClick(!IsTrueSight(), IsMenuOverlayOpen() || IsSquadFormationDrillActive()))
	{
		return;
	}

	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	if (!ReadPointerRay(Origin, Direction))
	{
		return;
	}

	FVector Destination = FVector::ZeroVector;
	if (!ResolveClickMoveDestination(Origin, Direction, Destination))
	{
		return;
	}

	const SolidLair::FPassageHit Blocking = PassageOverlapping(Destination);
	if (Blocking.Action != SolidLair::EHit::None)
	{
		ActivatePassage(Blocking);
		return;
	}

	bHasClickMoveDestination = true;
	ClickMoveDestination = Destination;
	UE_LOG(LogSolid, Warning, TEXT("Click move to %s"), *Destination.ToCompactString());
}

bool ASolidCharacter::ReadPointerRay(FVector& OutOrigin, FVector& OutDirection) const
{
	APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if (!PlayerController)
	{
		return false;
	}
	if (PlayerController->DeprojectMousePositionToWorld(OutOrigin, OutDirection) && !OutDirection.IsNearlyZero())
	{
		return true;
	}

	float MouseX = 0.f;
	float MouseY = 0.f;
	return ReadPointerPosition(MouseX, MouseY)
		&& PlayerController->DeprojectScreenPositionToWorld(MouseX, MouseY, OutOrigin, OutDirection)
		&& !OutDirection.IsNearlyZero();
}

bool ASolidCharacter::IsPointerShown() const
{
	float X = 0.f;
	float Y = 0.f;
	if (!ReadPointerPosition(X, Y))
	{
		return false;
	}
	bool bRightDown = false;
	if (const ASolidPlayerController* SolidPC = Cast<ASolidPlayerController>(Controller))
	{
		bRightDown = SolidPC->IsRightMouseHeld();
	}
	else if (const APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		bRightDown = PlayerController->IsInputKeyDown(EKeys::RightMouseButton);
	}
	return SolidPointer::ShouldDraw(true, bRightDown);
}

namespace
{
	template<typename HitsFn>
	SolidLair::FPassageHit SolidClosedMouthBox(UWorld* World, HitsFn Hits)
	{
		if (!World)
		{
			return SolidLair::FPassageHit();
		}

		for (TActorIterator<ASolidLairEntrance> Entrance(World); Entrance; ++Entrance)
		{
			const UStaticMeshComponent* Mouth = Entrance->GetMouthMesh();
			if (Mouth && Hits(Mouth->CalcBounds(Mouth->GetComponentTransform()).GetBox()))
			{
				return SolidLair::HitOnMouth(Entrance->IsLairMouth(), Entrance->GetEndMarker(), false);
			}
		}
		for (TActorIterator<ASolidStrongholdExterior> Exterior(World); Exterior; ++Exterior)
		{
			const UStaticMeshComponent* Passage = Exterior->GetPassageMesh();
			if (Passage && Hits(Passage->CalcBounds(Passage->GetComponentTransform()).GetBox()))
			{
				return SolidLair::HitOnStronghold(Exterior->GetStrongholdCell(), false);
			}
		}
		for (TActorIterator<ASolidStrongholdInterior> Interior(World); Interior; ++Interior)
		{
			const UStaticMeshComponent* Passage = Interior->GetPassageMesh();
			if (Passage && Hits(Passage->CalcBounds(Passage->GetComponentTransform()).GetBox()))
			{
				return SolidLair::HitOnStronghold(Interior->GetStrongholdCell(), true);
			}
		}
		for (TActorIterator<ASolidLairInterior> Interior(World); Interior; ++Interior)
		{
			const TCHAR Ends[] = { SolidLair::Entrance, SolidLair::Exit };
			for (const TCHAR End : Ends)
			{
				const UStaticMeshComponent* Mouth = Interior->GetEndMouth(End);
				if (Mouth && Hits(Mouth->CalcBounds(Mouth->GetComponentTransform()).GetBox()))
				{
					return SolidLair::HitOnMouth(true, End, true);
				}
			}
		}
		return SolidLair::FPassageHit();
	}
}

SolidLair::FPassageHit ASolidCharacter::AllowPassage(const SolidLair::FPassageHit& Hit) const
{
	const UWorld* World = GetWorld();
	const ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	const SolidLair::FPassageHit Allowed = SolidLair::AllowPassage(
		Hit,
		GameMode && GameMode->AreTunnelsOpen());
	if (!GameMode || Allowed.Action != SolidLair::EHit::Enter)
	{
		return Allowed;
	}

	if (!Allowed.bStronghold)
	{
		return Allowed;
	}
	const USolidGameState* State = GameMode->GetConfiguration();
	const USolidCompany* Company = GameMode->GetCompany();
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	return State && Stronghold && Stronghold->AcceptsEnter(*State, Stronghold, Allowed.StrongholdCell)
		? Allowed
		: SolidLair::FPassageHit();
}

ASolidStrongholdSite* ASolidCharacter::SiteUnderPointer() const
{
	if (!SolidPointer::AcceptsPointer(IsPointerShown(), IsMenuOverlayOpen() || IsSquadFormationDrillActive()))
	{
		return nullptr;
	}

	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	if (!ReadPointerRay(Origin, Direction))
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ASolidStrongholdSite> Site(World); Site; ++Site)
	{
		const UStaticMeshComponent* Block = Site->GetBlockMesh();
		if (!Block)
		{
			continue;
		}
		const FBox Box = Block->CalcBounds(Block->GetComponentTransform()).GetBox();
		if (SolidPointer::RayHitsBox(Origin, Direction, Box, SolidClickMove::MaxRayCm))
		{
			return *Site;
		}
	}
	return nullptr;
}

int32 ASolidCharacter::StorageContainerUnderPointer() const
{
	if (!SolidPointer::AcceptsPointer(IsPointerShown(), IsMenuOverlayOpen() || IsSquadFormationDrillActive()))
	{
		return INDEX_NONE;
	}
	if (IsArrangingFurniture())
	{
		return INDEX_NONE;
	}

	UWorld* World = GetWorld();
	const ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	const USolidGameState* State = GameMode ? GameMode->GetConfiguration() : nullptr;
	const USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	if (!GameMode || !State || !Stronghold
		|| !SolidStrongholdTransition::CompanyChestOpen(*State, Stronghold, GameMode->IsInStronghold()))
	{
		return INDEX_NONE;
	}

	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	if (!ReadPointerRay(Origin, Direction))
	{
		return INDEX_NONE;
	}

	float BestCm = TNumericLimits<float>::Max();
	int32 BestIndex = INDEX_NONE;
	for (TActorIterator<ASolidFurnishing> Piece(World); Piece; ++Piece)
	{
		if (!Piece->HasPlacement() || Piece->IsGhost())
		{
			continue;
		}
		const int32 Index = Stronghold->StorageIndex(Piece->GetPlacement());
		if (Index == INDEX_NONE)
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Parts;
		Piece->GetComponents(Parts);
		for (const UStaticMeshComponent* Part : Parts)
		{
			if (!Part)
			{
				continue;
			}
			const FBox Box = Part->CalcBounds(Part->GetComponentTransform()).GetBox();
			float DistanceCm = 0.f;
			if (!SolidForage::RayBoxDistance(Origin, Direction, Box, SolidClickMove::MaxRayCm, DistanceCm))
			{
				continue;
			}
			if (DistanceCm < BestCm)
			{
				BestCm = DistanceCm;
				BestIndex = Index;
			}
		}
	}
	return BestIndex;
}

ASolidNameSign* ASolidCharacter::NameSignUnderPointer() const
{
	if (!SolidPointer::AcceptsPointer(IsPointerShown(), IsMenuOverlayOpen() || IsSquadFormationDrillActive()))
	{
		return nullptr;
	}

	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	if (!ReadPointerRay(Origin, Direction))
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<ASolidNameSign> Sign(World); Sign; ++Sign)
	{
		const UStaticMeshComponent* Parts[] = { Sign->GetPoleMesh(), Sign->GetBoardMesh() };
		for (const UStaticMeshComponent* Part : Parts)
		{
			if (!Part)
			{
				continue;
			}
			const FBox Box = Part->CalcBounds(Part->GetComponentTransform()).GetBox();
			if (SolidPointer::RayHitsBox(Origin, Direction, Box, SolidClickMove::MaxRayCm))
			{
				return *Sign;
			}
		}
	}
	return nullptr;
}

ASolidForagePile* ASolidCharacter::NearestForagePile(float& OutGroundDistanceCm) const
{
	OutGroundDistanceCm = 0.f;
	if (!SolidPointer::AcceptsPointer(IsPointerShown(), IsMenuOverlayOpen() || IsSquadFormationDrillActive()))
	{
		return nullptr;
	}

	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	if (!ReadPointerRay(Origin, Direction))
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	ASolidForagePile* Best = nullptr;
	float BestRay = 0.f;
	for (TActorIterator<ASolidForagePile> Pile(World); Pile; ++Pile)
	{
		const UStaticMeshComponent* PileMesh = Pile->GetPileMesh();
		if (!PileMesh)
		{
			continue;
		}
		const FBox Box = PileMesh->CalcBounds(PileMesh->GetComponentTransform()).GetBox();
		float RayCm = 0.f;
		if (!SolidForage::RayBoxDistance(Origin, Direction, Box, SolidClickMove::MaxRayCm, RayCm))
		{
			continue;
		}
		if (Best && RayCm >= BestRay)
		{
			continue;
		}
		Best = *Pile;
		BestRay = RayCm;
		OutGroundDistanceCm = FVector::Dist2D(GetActorLocation(), Best->GetActorLocation());
	}
	return Best;
}

void ASolidCharacter::OfferStrongholdSite(const ASolidStrongholdSite* Site)
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!Site || !GameMode)
	{
		return;
	}

	const USolidCompany* Company = GameMode->GetCompany();
	USolidGameState* State = GameMode->GetConfiguration();
	TArray<FSolidStrongholdChoice> Choices;
	if (!Company
		|| !State
		|| SolidStrongholdTransition::Consider(
			*State,
			Company->GetStronghold(),
			Choices)
			!= SolidStrongholdTransition::EOffer::Choose)
	{
		return;
	}
	if (GameMode->GetUiManager().GetCharacterEditor().IsOpen())
	{
		GameMode->GetUiManager().Hide();
	}
	FSolidStrongholdSite& Page = GameMode->GetUiManager().GetStrongholdSite();
	Page.Open(Site->GetTerrainPoint(), Choices);
	if (Page.IsOpen())
	{
		GameMode->GetUiManager().Show(World, Page);
	}
}

void ASolidCharacter::ConfirmStrongholdChoice()
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}

	FSolidStrongholdSite& Page = GameMode->GetUiManager().GetStrongholdSite();
	if (!Page.IsOpen())
	{
		return;
	}

	const FIntPoint Cell = Page.GetCell();
	const ESolidStrongholdSize Size = Page.GetSize();
	const ESolidStrongholdType Type = Page.GetType();
	GameMode->GetUiManager().Hide();
	GameMode->EnterChosenStronghold(Cell, Size, Type);
}

SolidLair::FPassageHit ASolidCharacter::PassageOverlapping(const FVector& Location) const
{
	return AllowPassage(SolidClosedMouthBox(GetWorld(), [&Location](const FBox& Box)
	{
		return Box.IsInsideOrOn(Location);
	}));
}

SolidLair::FPassageHit ASolidCharacter::PassageUnderPointer() const
{
	if (!SolidPointer::AcceptsPointer(IsPointerShown(), IsMenuOverlayOpen() || IsSquadFormationDrillActive()))
	{
		return SolidLair::FPassageHit();
	}

	const SolidLair::FPassageHit Inside = PassageOverlapping(GetActorLocation());
	if (Inside.Action != SolidLair::EHit::None)
	{
		return Inside;
	}

	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	if (!ReadPointerRay(Origin, Direction))
	{
		return SolidLair::FPassageHit();
	}

	return AllowPassage(SolidClosedMouthBox(GetWorld(), [&Origin, &Direction](const FBox& Box)
	{
		return SolidPointer::RayHitsBox(Origin, Direction, Box, SolidClickMove::MaxRayCm);
	}));
}

void ASolidCharacter::ActivatePassage(const SolidLair::FPassageHit& Hit)
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || Hit.Action == SolidLair::EHit::None)
	{
		return;
	}

	ClearClickMove();
	UE_LOG(LogSolid, Warning, TEXT("Closed passage: %s"), SolidLair::PassageTip(Hit));
	if (Hit.Action == SolidLair::EHit::Enter)
	{
		if (Hit.bLair)
		{
			GameMode->TravelToLair(Hit.EndMarker);
		}
		else
		{
			GameMode->EnterStronghold();
		}
		return;
	}
	if (Hit.bLair)
	{
		GameMode->TravelFromLair(Hit.EndMarker);
		return;
	}
	GameMode->ExitStronghold();
}

void ASolidCharacter::UpdateCavePassageHover()
{
	ASolidHUD* HUD = GetSolidHUD();
	if (!HUD)
	{
		return;
	}
	if (IsArrangingFurniture())
	{
		HUD->SetCavePassageTip(FString());
		ASolidGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ASolidGameMode>() : nullptr;
		const bool bPointer = SolidPointer::AcceptsPointer(
			IsPointerShown(), IsMenuOverlayOpen() || IsSquadFormationDrillActive());
		if (GameMode)
		{
			FVector Origin = FVector::ZeroVector;
			FVector Direction = FVector::ZeroVector;
			if (bPointer && ReadPointerRay(Origin, Direction))
			{
				GameMode->UpdateArrangePointer(Origin, Direction, true);
			}
			else
			{
				GameMode->UpdateArrangePointer(Origin, Direction, false);
			}
			HUD->SetForageTip(bPointer ? FString(GameMode->ArrangeHoverName()) : FString());
		}
		else
		{
			HUD->SetForageTip(FString());
		}
		return;
	}
	const SolidLair::FPassageHit Hit = PassageUnderPointer();
	const UWorld* World = GetWorld();
	const ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	const USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	FString Tip;
	if (Hit.bStronghold && Hit.Action == SolidLair::EHit::Enter && Stronghold)
	{
		const FString Name = Stronghold->Name.IsEmpty() ? SolidStronghold::Label(*Stronghold) : Stronghold->Name;
		Tip = SolidStronghold::EnterHover(Name);
	}
	else if (Hit.bStronghold && Hit.Action == SolidLair::EHit::Leave)
	{
		Tip = SolidStronghold::LeaveHover;
	}
	else
	{
		Tip = SolidLair::PassageTip(Hit);
	}
	HUD->SetCavePassageTip(Tip);
	float GroundCm = 0.f;
	const ASolidForagePile* Pile = NearestForagePile(GroundCm);
	const bool bNamed = Pile && SolidForage::IsWithinReach(GroundCm);
	if (bNamed)
	{
		HUD->SetForageTip(FString(SolidItemType::NameFor(Pile->GetItemId())));
	}
	else if (const ASolidStrongholdSite* Site = SiteUnderPointer())
	{
		HUD->SetForageTip(Site->Hover());
	}
	else
	{
		HUD->SetForageTip(FString());
	}
}

bool ASolidCharacter::ReadPointerPosition(float& OutX, float& OutY) const
{
	const APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if (!PlayerController)
	{
		return false;
	}
	if (PlayerController->GetMousePosition(OutX, OutY))
	{
		return true;
	}
	if (UWorld* World = GetWorld())
	{
		if (UGameViewportClient* Viewport = World->GetGameViewport())
		{
			FVector2D Position = FVector2D::ZeroVector;
			if (Viewport->GetMousePosition(Position))
			{
				OutX = Position.X;
				OutY = Position.Y;
				return true;
			}
		}
	}
	return false;
}

bool ASolidCharacter::MenuSelectsOnHover(
	const bool bMainMenu,
	const bool bExitConfirm,
	const bool bPortal,
	const bool bStrongholdChoice)
{
	return !bStrongholdChoice && (bMainMenu || bExitConfirm || bPortal);
}

void ASolidCharacter::UpdateMenuPointerHover()
{
	ASolidHUD* HUD = GetSolidHUD();
	bool bMainMenuOpen = false;
	bool bConfirmationOpen = false;
	bool bPortalOpen = false;
	bool bStrongholdSiteOpen = false;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			bMainMenuOpen = GameMode->GetUiManager().GetMainMenu().IsOpen();
			bConfirmationOpen = GameMode->GetUiManager().GetConfirmation().IsOpen();
			bPortalOpen = GameMode->GetUiManager().GetPortal().IsOpen();
			bStrongholdSiteOpen = GameMode->GetUiManager().GetStrongholdSite().IsOpen();
		}
	}
	const bool bChoiceList = HUD && MenuSelectsOnHover(
		bMainMenuOpen,
		bConfirmationOpen,
		bPortalOpen,
		bStrongholdSiteOpen);
	if (!bChoiceList)
	{
		bMenuPointerSampled = false;
		MenuPointerPage = 0;
		return;
	}

	const int32 Page = bConfirmationOpen ? 5 : (bPortalOpen ? 2 : 1);
	if (Page != MenuPointerPage)
	{
		MenuPointerPage = Page;
		bMenuPointerSampled = false;
	}

	float X = 0.f;
	float Y = 0.f;
	if (!ReadPointerPosition(X, Y))
	{
		return;
	}

	const FVector2D Position(X, Y);
	if (bMenuPointerSampled && Position.Equals(MenuPointerSample, 0.5f))
	{
		return;
	}
	bMenuPointerSampled = true;
	MenuPointerSample = Position;
	if (bMainMenuOpen)
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().SelectAt(X, Y);
			}
		}
		return;
	}
	if (bConfirmationOpen)
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().SelectAt(X, Y);
			}
		}
		return;
	}
	if (bPortalOpen)
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().SelectAt(X, Y);
			}
		}
		return;
	}
	HUD->SelectChoiceAt(X, Y);
}

void ASolidCharacter::PollClickMovePress()
{
	bool bDown = false;
	if (bScriptInput)
	{
		bDown = bScriptClickDown;
	}
	else if (const ASolidPlayerController* PlayerController = Cast<ASolidPlayerController>(Controller))
	{
		bDown = PlayerController->IsLeftMouseHeld();
	}
	if (IsAutoPlayRunning() && !bScriptInput)
	{
		SolidClickMove::ConsumePress(bClickSawRelease, bLeftMouseWasDown, bDown);
		return;
	}
	// Travel to the cave loads a new pawn while this button is still down, and the
	// captain arrives facing the other opening. That held press must not travel back.
	if (!SolidClickMove::ConsumePress(bClickSawRelease, bLeftMouseWasDown, bDown))
	{
		return;
	}

	if (UWorld* MessageWorld = GetWorld())
	{
		if (ASolidGameMode* MessageMode = MessageWorld->GetAuthGameMode<ASolidGameMode>())
		{
			if (MessageMode->GetUiManager().GetMessagePopup().IsOpen())
			{
				MessageMode->GetUiManager().Hide();
				return;
			}
		}
	}

	float X = 0.f;
	float Y = 0.f;
	if (UWorld* EditorWorld = GetWorld())
	{
		if (ASolidGameMode* EditorMode = EditorWorld->GetAuthGameMode<ASolidGameMode>())
		{
			FSolidCharacterEditor& Editor = EditorMode->GetUiManager().GetCharacterEditor();
			if (Editor.IsOpen())
			{
				int32 Slider = 0;
				bool bBar = false;
				float Fraction = 0.f;
				if (ReadPointerPosition(X, Y)
					&& Editor.Press(X, Y, Slider, bBar, Fraction))
				{
					if (bBar)
					{
						ApplyEditorSliderFraction(Slider, Fraction);
					}
					Editor.Refresh(EditorWorld);
					EditorMode->GetUiManager().RefreshShownWidget(EditorWorld);
				}
				return;
			}
		}
	}
	if (ASolidHUD* HUD = GetSolidHUD())
	{
		if (UWorld* SquadWorld = GetWorld())
		{
			if (const ASolidGameMode* SquadMode = SquadWorld->GetAuthGameMode<ASolidGameMode>())
			{
				if (SquadMode->GetUiManager().GetSquadBuilder().IsOpen())
				{
					return;
				}
			}
		}
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				if (GameMode->GetUiManager().IsOverlaid())
				{
					if (GameMode->GetUiManager().GetMainMenu().IsOpen())
					{
						if (ReadPointerPosition(X, Y)
							&& GameMode->GetUiManager().SelectAt(X, Y)
							&& GameMode->GetUiManager().GetMainMenu().ChooseCurrent()
							&& GameMode->GetUiManager().GetMainMenu().TakeChosenRow())
						{
							MainMenuConfirm();
						}
					}
					else if (GameMode->GetUiManager().GetConfirmation().IsOpen())
					{
						const bool bChosen = GameMode->GetUiManager().GetConfirmation().TakeChosen();
						const bool bSelected = ReadPointerPosition(X, Y)
							&& GameMode->GetUiManager().SelectAt(X, Y);
						if (bChosen || bSelected)
						{
							MainMenuConfirm();
						}
					}
					else if (GameMode->GetUiManager().GetPortal().IsOpen())
					{
						if (ReadPointerPosition(X, Y)
							&& GameMode->GetUiManager().SelectAt(X, Y)
							&& GameMode->GetUiManager().GetPortal().ChooseCurrent()
							&& GameMode->GetUiManager().GetPortal().TakeChosenRow())
						{
							ConfirmPortalSelection();
						}
					}
					else if (GameMode->GetUiManager().GetCompanySelect().IsOpen())
					{
						ReadPointerPosition(X, Y);
						FSolidCompanySelect& Choice = GameMode->GetUiManager().GetCompanySelect();
						const bool bChosen = Choice.TakeChosen();
						const bool bButton = GameMode->GetUiManager().SelectAt(X, Y);
						if ((bChosen || bButton)
							&& Choice.Confirm(World)
							&& Choice.GetButton() != ESolidCompanySelectButton::Quit)
						{
							GameMode->GetUiManager().Hide();
						}
					}
					else if (GameMode->GetUiManager().GetStrongholdName().IsOpen())
					{
						FSolidStrongholdName& NamePage = GameMode->GetUiManager().GetStrongholdName();
						const bool bChosen = NamePage.TakeConfirm();
						const bool bSelected = ReadPointerPosition(X, Y)
							&& GameMode->GetUiManager().SelectAt(X, Y);
						if (bChosen || (bSelected && NamePage.TakeConfirm()))
						{
							MainMenuConfirm();
						}
					}
					else if (GameMode->GetUiManager().GetStrongholdSite().IsOpen())
					{
						FSolidStrongholdSite& SitePage = GameMode->GetUiManager().GetStrongholdSite();
						const bool bChosen = SitePage.TakeConfirm();
						const bool bSelected = ReadPointerPosition(X, Y)
							&& GameMode->GetUiManager().SelectAt(X, Y);
						if (bChosen || (bSelected && SitePage.TakeConfirm()))
						{
							ConfirmStrongholdChoice();
						}
					}
					else if (ReadPointerPosition(X, Y))
					{
						GameMode->GetUiManager().CloseAt(X, Y);
					}
					return;
				}
			}
		}
	}

	if (NameSignUnderPointer())
	{
		OpenStrongholdName();
		return;
	}

	if (ArrangeSignUnderPointer())
	{
		if (SolidPointer::AcceptsPointer(IsPointerShown(), IsMenuOverlayOpen() || IsSquadFormationDrillActive()))
		{
			if (UWorld* World = GetWorld())
			{
				if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
				{
					GameMode->ToggleArrangeFurniture(IsMenuOverlayOpen());
				}
			}
		}
		return;
	}
	if (IsArrangingFurniture())
	{
		if (SolidPointer::AcceptsPointer(IsPointerShown(), IsMenuOverlayOpen() || IsSquadFormationDrillActive()))
		{
			UpdateCavePassageHover();
			if (UWorld* World = GetWorld())
			{
				if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
				{
					float RowX = 0.f;
					float RowY = 0.f;
					int32 Row = INDEX_NONE;
					if (ReadPointerPosition(RowX, RowY)
						&& GameMode->GetUiManager().SelectAt(RowX, RowY))
					{
						Row = GameMode->GetUiManager().GetFurnishingColumn().GetIndex();
					}
					if (Row != INDEX_NONE)
					{
						GameMode->LiftFurnishingCatalog(Row);
					}
					else
					{
						GameMode->ConfirmArrangeFurniture();
					}
				}
			}
		}
		return;
	}

	const SolidLair::FPassageHit Passage = PassageUnderPointer();
	if (Passage.Action != SolidLair::EHit::None)
	{
		ActivatePassage(Passage);
		return;
	}
	float ForageGroundCm = 0.f;
	if (ASolidForagePile* Pile = NearestForagePile(ForageGroundCm))
	{
		if (SolidForage::IsWithinReach(ForageGroundCm))
		{
			UWorld* World = GetWorld();
			ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
			if (GameMode && GameMode->TakeForagePile(Pile))
			{
				ClearClickMove();
			}
			return;
		}
	}
	if (const ASolidStrongholdSite* Site = SiteUnderPointer())
	{
		OfferStrongholdSite(Site);
		return;
	}
	const int32 StorageIndex = StorageContainerUnderPointer();
	if (StorageIndex != INDEX_NONE)
	{
		if (UWorld* StorageWorld = GetWorld())
		{
			if (const ASolidGameMode* StorageMode = StorageWorld->GetAuthGameMode<ASolidGameMode>())
			{
				if (StorageMode->GetUiManager().GetMessagePopup().IsOpen())
				{
					return;
				}
			}
		}
		if (UWorld* StorageWorld = GetWorld())
		{
			if (ASolidGameMode* StorageMode = StorageWorld->GetAuthGameMode<ASolidGameMode>())
			{
				FSolidInventory& Page = StorageMode->GetUiManager().GetInventory();
				if (!Page.IsOpen())
				{
					StorageMode->GetUiManager().Show(StorageWorld, Page);
				}
				if (Page.IsOpen())
				{
					Page.SetContainer(StorageIndex);
					Page.Refresh(StorageWorld);
					StorageMode->GetUiManager().RefreshShownWidget(StorageWorld);
				}
				ClearClickMove();
				return;
			}
		}
	}
	ClickMoveFromInput();
}

void ASolidCharacter::UpdateInventoryPointer()
{
	bool bDown = false;
	if (const ASolidPlayerController* SolidController = Cast<ASolidPlayerController>(Controller))
	{
		bDown = SolidController->IsLeftMouseHeld();
	}
	else if (const APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		bDown = PlayerController->IsInputKeyDown(EKeys::LeftMouseButton);
	}

	FSolidInventory* Page = nullptr;
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			Page = &GameMode->GetUiManager().GetInventory();
		}
	}
	if (!Page || !Page->IsOpen())
	{
		if (Page)
		{
			Page->CancelDrag();
		}
		bInventoryPointerWasDown = bDown;
		return;
	}

	float X = 0.f;
	float Y = 0.f;
	const bool bHasPoint = ReadPointerPosition(X, Y);
	if (bDown && !bInventoryPointerWasDown && bHasPoint)
	{
		Page->Press(X, Y, GetWorld());
	}
	else if (!bDown && bInventoryPointerWasDown)
	{
		if (bHasPoint)
		{
			Page->Release(X, Y, GetWorld());
		}
		else
		{
			Page->CancelDrag();
		}
	}
	if (Page->IsOpen())
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().RefreshShownWidget(World);
			}
		}
	}
	bInventoryPointerWasDown = bDown;
}

void ASolidCharacter::UpdateSquadBuilderPointer()
{
	ASolidHUD* HUD = GetSolidHUD();
	bool bDown = false;
	if (const ASolidPlayerController* SolidController = Cast<ASolidPlayerController>(Controller))
	{
		bDown = SolidController->IsLeftMouseHeld();
	}
	else if (const APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		bDown = PlayerController->IsInputKeyDown(EKeys::LeftMouseButton);
	}

	FSolidSquadBuilder* Page = nullptr;
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			Page = &GameMode->GetUiManager().GetSquadBuilder();
		}
	}
	if (!Page || !Page->IsOpen())
	{
		if (Page)
		{
			Page->CancelDrag();
		}
		bSquadPointerWasDown = bDown;
		return;
	}

	float X = 0.f;
	float Y = 0.f;
	const bool bHasPoint = ReadPointerPosition(X, Y);
	if (bDown && !bSquadPointerWasDown && bHasPoint)
	{
		Page->Press(X, Y, GetWorld());
	}
	else if (!bDown && bSquadPointerWasDown)
	{
		if (bHasPoint)
		{
			Page->Release(X, Y, GetWorld());
		}
		else
		{
			Page->CancelDrag();
		}
	}
	if (Page->IsOpen())
	{
		if (UWorld* World = GetWorld())
		{
			if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				GameMode->GetUiManager().RefreshShownWidget(World);
			}
		}
	}
	bSquadPointerWasDown = bDown;
}

void ASolidCharacter::UpdateCharacterEditorPointer()
{
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	FSolidCharacterEditor* Editor = GameMode ? &GameMode->GetUiManager().GetCharacterEditor() : nullptr;
	if (!Editor || !Editor->IsOpen())
	{
		if (Editor)
		{
			Editor->EndDrag();
			Editor->SetSkeletonBoneTip(FString());
		}
		return;
	}

	if (!CharacterStage)
	{
		Editor->SetSkeletonBoneTip(FString());
	}
	else
	{
		float HoverX = 0.f;
		float HoverY = 0.f;
		Editor->SetSkeletonBoneTip(
			ReadPointerPosition(HoverX, HoverY)
				? CharacterStage->BoneUnderPointer(HoverX, HoverY)
				: FString());
	}

	bool bDown = false;
	if (const ASolidPlayerController* SolidController = Cast<ASolidPlayerController>(Controller))
	{
		bDown = SolidController->IsLeftMouseHeld();
	}
	else if (const APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		bDown = PlayerController->IsInputKeyDown(EKeys::LeftMouseButton);
	}
	if (!bDown)
	{
		Editor->EndDrag();
		return;
	}
	if (!Editor->IsDragging())
	{
		return;
	}

	float X = 0.f;
	float Y = 0.f;
	if (!ReadPointerPosition(X, Y))
	{
		return;
	}
	int32 Slider = 0;
	float Fraction = 0.f;
	if (Editor->Drag(X, Slider, Fraction))
	{
		ApplyEditorSliderFraction(Slider, Fraction);
	}
}

void ASolidCharacter::TickClickMove()
{
	// The pawn key bind misses a plain click while the cursor is up; Slate still
	// sees that press. A second click is what used to get through as a double-click.
	PollClickMovePress();

	if (IsArrangingFurniture())
	{
		ClearClickMove();
		return;
	}

	if (!bHasClickMoveDestination)
	{
		return;
	}
	if (IsTrueSight())
	{
		ClearClickMove();
		return;
	}
	if (IsMenuOverlayOpen() || IsSquadFormationDrillActive())
	{
		return;
	}

	const FVector Location = GetActorLocation();
	const FVector2D Direction = SolidClickMove::PlanarDirection(
		FVector2D(Location.X, Location.Y),
		FVector2D(ClickMoveDestination.X, ClickMoveDestination.Y));
	if (Direction.IsNearlyZero())
	{
		ClearClickMove();
		return;
	}
	if (!SolidGroundMove::AllowsStep(this, Direction))
	{
		ClearClickMove();
		return;
	}

	AddMovementInput(FVector(Direction.X, Direction.Y, 0.f), 1.f);
}

void ASolidCharacter::UpdatePointerMouseLook()
{
	if (IsSquadFormationDrillActive() || IsMenuOverlayOpen() || IsAutoPlayRunning())
	{
		return;
	}

	ASolidPlayerController* PlayerController = Cast<ASolidPlayerController>(Controller);
	if (!PlayerController || !SolidPointer::AllowsMouseLook(PlayerController->IsRightMouseHeld()))
	{
		return;
	}

	// Same value the old mouse Look mapping produced (Y already negated).
	// If that action is quiet, use the raw axes with the same sign.
	FVector2D LookAxis = PlayerController->GetMappedAxis2D(MouseLookAction);
	if (LookAxis.IsNearlyZero())
	{
		float DeltaX = 0.f;
		float DeltaY = 0.f;
		PlayerController->GetInputMouseDelta(DeltaX, DeltaY);
		LookAxis = SolidPointer::MouseLookDelta(DeltaX, DeltaY);
	}

	if (!LookAxis.IsNearlyZero())
	{
		AddControllerYawInput(LookAxis.X);
		AddControllerPitchInput(LookAxis.Y);
	}
}

void ASolidCharacter::StartJump()
{
	if (IsArrangingFurniture() || IsMenuOverlayOpen() || IsAutoPlayRunning())
	{
		return;
	}
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (PlayerController
		&& PlayerController->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom)
		&& (PlayerController->IsInputKeyDown(EKeys::Gamepad_LeftShoulder)
			|| PlayerController->IsInputKeyDown(EKeys::Gamepad_RightShoulder)))
	{
		SelectBattlePlanFaceBottom();
		return;
	}
	Jump();
}

void ASolidCharacter::StopJumpFromInput()
{
	StopJumping();
}

void ASolidCharacter::Zoom(const FInputActionValue& Value)
{
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (GameMode->GetUiManager().GetSquadBuilder().IsOpen())
			{
				float X = 0.f;
				float Y = 0.f;
				if (ReadPointerPosition(X, Y))
				{
					FSolidSquadBuilder& Page = GameMode->GetUiManager().GetSquadBuilder();
					Page.Scroll(X, Y, Value.Get<float>());
					Page.Refresh(World);
					GameMode->GetUiManager().RefreshShownWidget(World);
				}
				return;
			}
		}
	}
	if (IsArrangingFurniture())
	{
		if (!IsMenuOverlayOpen())
		{
			const int32 Steps = FSolidArrange::WheelSteps(Value.Get<float>());
			if (Steps != 0)
			{
				if (UWorld* World = GetWorld())
				{
					if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
					{
						GameMode->TurnArrangeFurniture(Steps);
					}
				}
			}
		}
		return;
	}
	if (IsMenuOverlayOpen() || IsTrueSight())
	{
		return;
	}

	// Clamp axis — some platforms deliver large wheel spikes in one tick.
	const float Axis = FMath::Clamp(Value.Get<float>(), -3.f, 3.f);
	if (FMath::IsNearlyZero(Axis))
	{
		return;
	}

	// Scroll up (positive) zooms out → longer arm.
	UserZoomArmLength = FMath::Clamp(
		UserZoomArmLength + Axis * CameraZoomStep,
		CameraZoomMin,
		CameraZoomMax);
}

void ASolidCharacter::StartSprint()
{
	if (IsArrangingFurniture() || IsSquadFormationDrillActive() || IsMenuOverlayOpen() || IsAutoPlayRunning())
	{
		return;
	}
	bIsSprinting = true;
	ApplyWalkSpeed();
}

void ASolidCharacter::StopSprint()
{
	bIsSprinting = false;
	ApplyWalkSpeed();
}

void ASolidCharacter::ApplyWalkSpeed() const
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = bIsSprinting ? SprintSpeed : WalkSpeed;
	}
}
