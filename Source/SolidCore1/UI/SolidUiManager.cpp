#include "SolidUiManager.h"

#include "SolidGameMode.h"
#include "SolidGameInstance.h"
#include "SolidCharacter.h"
#include "SolidPlayerController.h"
#include "SolidBodyParams.h"
#include "Company/SolidCompany.h"
#include "Company/SolidCompanionCharacter.h"
#include "SolidUiPanel.h"
#include "Components/InputComponent.h"
#include "Menus/SolidMainMenu.h"
#include "Menus/SolidExit.h"
#include "Menus/SolidPortal.h"
#include "Menus/SolidConfirmation.h"
#include "Company/SolidSquadBuilder.h"
#include "Autoplay/SolidAutoPlay.h"
#include "SolidGameState.h"
#include "TimerManager.h"
#include "UI/SolidUiTheme.h"
#include "HUD/SolidPointer.h"
#include "HUD/SolidHUD.h"
#include "SolidBuildId.h"
#include "SolidPlayshot.h"
#include "Terrain/SolidQuadSplit.h"
#include "Terrain/SolidTerrainStreamer.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Widgets/SViewport.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Player/SolidClickMove.h"
#include "Strongholds/SolidNameSign.h"
#include "Strongholds/Actors/SolidStrongholdInterior.h"
#include "Strongholds/Furnishings/Actors/SolidFurnishing.h"
#include "Vegetation/SolidForage.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
	/** Viewport mouse pixels in the same absolute space as the open panel widgets. */
	FVector2D ViewportAbsoluteFromMouse(UWorld* LiveWorld, const float X, const float Y)
	{
		FVector2D Absolute(X, Y);
		UGameViewportClient* Viewport = LiveWorld ? LiveWorld->GetGameViewport() : nullptr;
		TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
		if (!ViewportWidget.IsValid())
		{
			return Absolute;
		}
		const FGeometry& Geometry = ViewportWidget->GetCachedGeometry();
		const float Scale = Geometry.Scale > 0.f ? Geometry.Scale : 1.f;
		return Geometry.LocalToAbsolute(FVector2D(X / Scale, Y / Scale));
	}

	/** Bronze arrow above the open panel. The manager paints it from the mouse each frame. */
	class SUiPointer : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SUiPointer)
		{
		}
		SLATE_END_ARGS()

		void Construct(const FArguments&, UWorld* LiveWorld)
		{
			World = LiveWorld;
			SetVisibility(EVisibility::HitTestInvisible);
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D::ZeroVector;
		}

		virtual int32 OnPaint(
			const FPaintArgs& Args,
			const FGeometry& AllottedGeometry,
			const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements,
			int32 LayerId,
			const FWidgetStyle& InWidgetStyle,
			bool bParentEnabled) const override
		{
			UWorld* LiveWorld = World.Get();
			APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
			if (!PC)
			{
				return LayerId;
			}
			if (const ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
			{
				const FSolidUiPanel* Shown = GameMode->GetUiManager().GetPanel();
				if (Shown && Shown->HidesPointer())
				{
					return LayerId;
				}
			}

			float MouseX = 0.f;
			float MouseY = 0.f;
			bool bHasMouse = PC->GetMousePosition(MouseX, MouseY);
			if (!bHasMouse)
			{
				if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
				{
					FVector2D Position = FVector2D::ZeroVector;
					bHasMouse = Viewport->GetMousePosition(Position);
					MouseX = Position.X;
					MouseY = Position.Y;
				}
			}
			const bool bRightDown = PC->IsInputKeyDown(EKeys::RightMouseButton);
			if (!SolidPointer::ShouldDraw(bHasMouse, bRightDown))
			{
				return LayerId;
			}

			// Viewport mouse is already in the window. Desktop cursor pixels sit
			// off by the window position, so a windowed menu misses the rows.
			const float Scale = AllottedGeometry.Scale > 0.f ? AllottedGeometry.Scale : 1.f;
			const FVector2D Hotspot(MouseX / Scale, MouseY / Scale);
			const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			auto PaintLayer = [&](const FVector2D& At, const FLinearColor& Color)
			{
				for (int32 Index = 0; Index < SolidPointer::TriangleCount; ++Index)
				{
					const SolidPointer::FTriangle Screen = SolidPointer::Place(SolidPointer::Triangle(Index), At);
					const float MinY = FMath::Min3(Screen.A.Y, Screen.B.Y, Screen.C.Y);
					const float MaxY = FMath::Max3(Screen.A.Y, Screen.B.Y, Screen.C.Y);
					const int32 FirstRow = FMath::FloorToInt(MinY);
					const int32 LastRow = FMath::FloorToInt(MaxY);
					for (int32 Row = FirstRow; Row <= LastRow; ++Row)
					{
						float Left = 0.f;
						float Right = 0.f;
						if (!SolidPointer::SpanAtY(Screen, static_cast<float>(Row) + 0.5f, Left, Right))
						{
							continue;
						}
						const float Width = FMath::Max(1.f, Right - Left);
						FSlateDrawElement::MakeBox(
							OutDrawElements,
							LayerId,
							AllottedGeometry.ToPaintGeometry(
								FVector2D(Width, 1.f),
								FSlateLayoutTransform(FVector2D(Left, static_cast<float>(Row)))),
							White,
							ESlateDrawEffect::None,
							Color);
					}
				}
			};

			FVector2D Rim[SolidPointer::OutlineOffsetCount];
			SolidPointer::OutlineOffsets(SolidPointer::OutlinePad, Rim);
			for (const FVector2D& Offset : Rim)
			{
				PaintLayer(Hotspot + Offset, Palette.Recess);
			}
			FVector2D Edge[SolidPointer::OutlineOffsetCount];
			SolidPointer::OutlineOffsets(SolidPointer::EdgePad, Edge);
			for (const FVector2D& Offset : Edge)
			{
				PaintLayer(Hotspot + Offset, Palette.Bronze);
			}
			PaintLayer(Hotspot, Palette.BronzeBright);
			return LayerId;
		}

	private:
		TWeakObjectPtr<UWorld> World;
	};
}

USolidUiManager::USolidUiManager()
	: Credits(MakeUnique<FSolidCredits>())
	, MainMenu(MakeUnique<FSolidMainMenu>())
	, Confirmation(MakeUnique<FSolidConfirmation>())
	, Portal(MakeUnique<FSolidPortal>())
	, FurnishingColumn(MakeUnique<FSolidFurnishingColumn>())
	, MessagePopup(MakeUnique<FSolidMessagePopup>())
	, Journal(MakeUnique<FSolidJournal>())
	, CompanySelect(MakeUnique<FSolidCompanySelect>())
	, Inventory(MakeUnique<FSolidInventory>())
	, SquadBuilder(MakeUnique<FSolidSquadBuilder>())
	, StrongholdName(MakeUnique<FSolidStrongholdName>())
	, StrongholdSite(MakeUnique<FSolidStrongholdSite>())
	, CharacterEditor(MakeUnique<FSolidCharacterEditor>())
{
	Credits->SetCloseHandler([this]()
	{
		Hide();
	});
	Confirmation->SetCloseHandler([this]()
	{
		Hide();
	});
	MessagePopup->SetCloseHandler([this]()
	{
		Hide();
	});
	Journal->SetCloseHandler([this]()
	{
		Hide();
	});
	StrongholdName->SetCloseHandler([this]()
	{
		Hide();
	});
	StrongholdSite->SetCloseHandler([this]()
	{
		Hide();
	});
	CharacterEditor->SetCloseHandler([this]()
	{
		Hide();
	});
	MainMenu->SetNumberHandler([this]()
	{
		Confirm(World.Get());
	});
	Confirmation->SetNumberHandler([this]()
	{
		Confirm(World.Get());
	});
	Portal->SetNumberHandler([this]()
	{
		Confirm(World.Get());
	});
	StrongholdSite->SetNumberHandler([this]()
	{
		Confirm(World.Get());
	});
}

USolidUiManager::~USolidUiManager()
{
	UnbindInput();
	Hide();
}

void USolidUiManager::UnbindInput()
{
	if (APlayerController* PC = InputOwner.Get())
	{
		if (UInputComponent* Bound = Input.Get())
		{
			PC->PopInputComponent(Bound);
		}
	}
	if (UWorld* LiveWorld = World.Get())
	{
		LiveWorld->GetTimerManager().ClearTimer(CharacterEditorPointerTimer);
		bMainMenuPointerWasDown = false;
	}
	Input.Reset();
	InputOwner.Reset();
}

void USolidUiManager::CycleQuadSplit()
{
	FSolidQuadSplit::Cycle();
	if (ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(World.Get()))
	{
		Streamer->RebuildLoadedChunks();
	}
}

void USolidUiManager::TakePlayshot()
{
	const FString Directory = FPaths::ProjectSavedDir() / TEXT("Playshots");
	IFileManager::Get().MakeDirectory(*Directory, true);

	TArray<FString> Existing;
	IFileManager::Get().FindFiles(Existing, *(Directory / TEXT("*.png")), true, false);

	TArray<FString> ForBuild;
	const FString FileName = SolidPlayshot::FileName(FString(SOLID_BUILD_ID), FDateTime::Now(), Existing, ForBuild);
	const FString Path = FPaths::ConvertRelativePathToFull(Directory / FileName);
	UWorld* LiveWorld = World.Get();
	TWeakObjectPtr<USolidUiManager> Self(this);
	TWeakObjectPtr<USolidGameInstance> Instance(LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr);
	TWeakObjectPtr<ASolidGameMode> Mode(LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr);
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
		if (USolidUiManager* Manager = Self.Get())
		{
			if (UWorld* ShotWorld = Manager->World.Get())
			{
				if (APlayerController* PC = ShotWorld->GetFirstPlayerController())
				{
					if (ASolidHUD* HUD = Cast<ASolidHUD>(PC->GetHUD()))
					{
						Text = FString::Join(HUD->GetDebugPanelLines(), TEXT("\n"));
						PlayshotHUD = HUD;
					}
				}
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

void USolidUiManager::ToggleArrangeFromInput()
{
	ToggleArrange(World.Get());
}

void USolidUiManager::TurnArrangeClockwiseFromInput()
{
	TurnArrange(World.Get(), 1);
}

void USolidUiManager::TurnArrangeAnticlockwiseFromInput()
{
	TurnArrange(World.Get(), -1);
}

void USolidUiManager::ToggleArrange(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (GameMode)
	{
		GameMode->ToggleArrangeFurniture(IsOverlaid());
	}
}

void USolidUiManager::TurnArrange(UWorld* LiveWorld, const int32 Steps)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GameMode->IsArrangingFurniture() || IsOverlaid())
	{
		return;
	}
	GameMode->TurnArrangeFurniture(Steps);
}

void USolidUiManager::ToggleMainMenuFromInput()
{
	ToggleMainMenu(World.Get());
}

void USolidUiManager::CloseFromKey()
{
	CloseFromInput(World.Get());
}

void USolidUiManager::ToggleInventoryFromInput()
{
	APlayerController* PC = World.IsValid() ? World->GetFirstPlayerController() : nullptr;
	const bool bShift = PC
		&& (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
	if (!SolidInventory::IsToggleKey(EKeys::Slash, bShift))
	{
		return;
	}
	ToggleInventory(World.Get());
}

void USolidUiManager::ToggleInventoryFromController()
{
	ToggleInventory(World.Get());
}

void USolidUiManager::MoveUpFromInput()
{
	MoveFromInput(-1);
}

void USolidUiManager::MoveDownFromInput()
{
	MoveFromInput(1);
}

void USolidUiManager::MoveFromInput(const int32 Delta)
{
	UWorld* LiveWorld = World.Get();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (GameMode && GameMode->IsArrangingFurniture() && !IsOverlaid())
	{
		if (GameMode->MoveFurnishingBrowser(Delta))
		{
			return;
		}
	}
	Move(Delta);
}

void USolidUiManager::MoveLeftFromInput()
{
	MoveGroupFromInput(-1);
}

void USolidUiManager::MoveRightFromInput()
{
	MoveGroupFromInput(1);
}

void USolidUiManager::MoveGroupFromInput(const int32 Delta)
{
	if (MoveGroup(Delta))
	{
		return;
	}
	NudgeCharacterEditorSlider(Delta);
}

void USolidUiManager::PreviousFromInput()
{
	StepFromInput(-1);
}

void USolidUiManager::NextFromInput()
{
	StepFromInput(1);
}

void USolidUiManager::StepFromInput(const int32 Delta)
{
	if (GetInventory().IsOpen())
	{
		CycleInventoryContainer(Delta);
		return;
	}
	MoveCharacterEditor(Delta);
}

void USolidUiManager::PreviousContainerFromInput()
{
	CycleContainerFromInput(-1);
}

void USolidUiManager::NextContainerFromInput()
{
	CycleContainerFromInput(1);
}

void USolidUiManager::CycleContainerFromInput(const int32 Delta)
{
	CycleInventoryContainer(Delta);
}

void USolidUiManager::CycleInventoryContainer(const int32 Delta)
{
	UWorld* LiveWorld = World.Get();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	FSolidInventory& Page = GetInventory();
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
	Page.Refresh(LiveWorld);
	RefreshShownWidget(LiveWorld);
}

void USolidUiManager::MoveCharacterEditor(const int32 Delta)
{
	UWorld* LiveWorld = World.Get();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GetCharacterEditor().IsOpen())
	{
		return;
	}
	const USolidCompany* Company = GameMode->GetCompany();
	const int32 Count = Company ? Company->GetCompanionCount() : 0;
	GetCharacterEditor().MoveCompanion(Delta, Count);
	GetCharacterEditor().Refresh(LiveWorld);
	RefreshShownWidget(LiveWorld);
	GetCharacterEditor().SyncStage(LiveWorld);
}

void USolidUiManager::NudgeCharacterEditorSlider(const int32 Direction)
{
	UWorld* LiveWorld = World.Get();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GetCharacterEditor().IsOpen())
	{
		return;
	}
	USolidCompany* Company = GameMode->GetCompany();
	const int32 Index = GetCharacterEditor().GetCompanionIndex();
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
	SolidBodyControls::Nudge(Controls, GetCharacterEditor().GetSlider(), Direction);
	if (!Company->SetCompanionBodyControls(Index, Controls.Height, Controls.Build, Controls.Gender))
	{
		return;
	}
	PushEditorBodyToSquad(Name, Controls.Height, Controls.Build, Controls.Gender);
	GetCharacterEditor().SyncStage(LiveWorld);
}

void USolidUiManager::PushEditorBodyToSquad(
	const FString& Name,
	const float Height,
	const float Build,
	const float Gender)
{
	UWorld* LiveWorld = World.Get();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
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

bool USolidUiManager::IsOverlaid() const
{
	return Panel != nullptr && Panel->IsOverlay();
}

bool USolidUiManager::HidesHud() const
{
	return Panel != nullptr && Panel->HidesHud();
}

bool USolidUiManager::FreezesCamera() const
{
	return Panel != nullptr && Panel->FreezesCamera();
}

FSolidUiPanel* USolidUiManager::GetPanel() const
{
	return Panel;
}

FSolidCredits& USolidUiManager::GetCredits()
{
	return *Credits;
}

const FSolidCredits& USolidUiManager::GetCredits() const
{
	return *Credits;
}

FSolidMainMenu& USolidUiManager::GetMainMenu()
{
	return *MainMenu;
}

const FSolidMainMenu& USolidUiManager::GetMainMenu() const
{
	return *MainMenu;
}

FSolidConfirmation& USolidUiManager::GetConfirmation()
{
	return *Confirmation;
}

const FSolidConfirmation& USolidUiManager::GetConfirmation() const
{
	return *Confirmation;
}

FSolidPortal& USolidUiManager::GetPortal()
{
	return *Portal;
}

const FSolidPortal& USolidUiManager::GetPortal() const
{
	return *Portal;
}

FSolidFurnishingColumn& USolidUiManager::GetFurnishingColumn()
{
	return *FurnishingColumn;
}

const FSolidFurnishingColumn& USolidUiManager::GetFurnishingColumn() const
{
	return *FurnishingColumn;
}

FSolidMessagePopup& USolidUiManager::GetMessagePopup()
{
	return *MessagePopup;
}

const FSolidMessagePopup& USolidUiManager::GetMessagePopup() const
{
	return *MessagePopup;
}

FSolidJournal& USolidUiManager::GetJournal()
{
	return *Journal;
}

const FSolidJournal& USolidUiManager::GetJournal() const
{
	return *Journal;
}

FSolidCompanySelect& USolidUiManager::GetCompanySelect()
{
	return *CompanySelect;
}

const FSolidCompanySelect& USolidUiManager::GetCompanySelect() const
{
	return *CompanySelect;
}

FSolidInventory& USolidUiManager::GetInventory()
{
	return *Inventory;
}

const FSolidInventory& USolidUiManager::GetInventory() const
{
	return *Inventory;
}

FSolidSquadBuilder& USolidUiManager::GetSquadBuilder()
{
	return *SquadBuilder;
}

const FSolidSquadBuilder& USolidUiManager::GetSquadBuilder() const
{
	return *SquadBuilder;
}

FSolidStrongholdName& USolidUiManager::GetStrongholdName()
{
	return *StrongholdName;
}

const FSolidStrongholdName& USolidUiManager::GetStrongholdName() const
{
	return *StrongholdName;
}

FSolidStrongholdSite& USolidUiManager::GetStrongholdSite()
{
	return *StrongholdSite;
}

const FSolidStrongholdSite& USolidUiManager::GetStrongholdSite() const
{
	return *StrongholdSite;
}

FSolidCharacterEditor& USolidUiManager::GetCharacterEditor()
{
	return *CharacterEditor;
}

const FSolidCharacterEditor& USolidUiManager::GetCharacterEditor() const
{
	return *CharacterEditor;
}

void USolidUiManager::RefreshShownWidget(UWorld* LiveWorld)
{
	if (!Panel || !Panel->IsOpen())
	{
		return;
	}

	TSharedPtr<SWidget> OldWidget = Widget;
	Widget = Panel->GetWidget();
	ReplaceShownWidget(LiveWorld, OldWidget);
}

void USolidUiManager::BindInput(UWorld* LiveWorld)
{
	if (!LiveWorld || Input.IsValid())
	{
		return;
	}
	World = LiveWorld;
	APlayerController* PC = LiveWorld->GetFirstPlayerController();
	if (!PC)
	{
		TWeakObjectPtr<USolidUiManager> Self(this);
		TWeakObjectPtr<UWorld> WeakWorld = LiveWorld;
		LiveWorld->GetTimerManager().SetTimerForNextTick([Self, WeakWorld]()
		{
			if (USolidUiManager* Manager = Self.Get())
			{
				Manager->BindInput(WeakWorld.Get());
			}
		});
		return;
	}

	UInputComponent* Bound = NewObject<UInputComponent>(this);
	Bound->RegisterComponent();
	Bound->bBlockInput = false;
	Bound->BindKey(EKeys::Enter, IE_Pressed, this, &USolidUiManager::ConfirmMainMenuCharacterEditorFromInput);
	Bound->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &USolidUiManager::HandleMainMenuCharacterEditorClickFromInput);
	const FKey NumberKeys[] = {
		EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
		EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight
	};
	const FKey PadKeys[] = {
		EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
		EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight
	};
	for (int32 Index = 0; Index < 8; ++Index)
	{
		Bound->BindKey(NumberKeys[Index], IE_Pressed, this, &USolidUiManager::ChooseMainMenuCharacterEditorNumberFromKey);
		Bound->BindKey(PadKeys[Index], IE_Pressed, this, &USolidUiManager::ChooseMainMenuCharacterEditorNumberFromKey);
	}
	Bound->BindKey(EKeys::Backslash, IE_Pressed, this, &USolidUiManager::ToggleArrangeFromInput);
	{
		// Q and E also type on the name page. The name-page binding still hears those keys.
		FInputKeyBinding Clockwise(FInputChord(EKeys::Q), IE_Pressed);
		Clockwise.bConsumeInput = false;
		Clockwise.KeyDelegate.BindDelegate(this, &USolidUiManager::TurnArrangeClockwiseFromInput);
		Bound->KeyBindings.Add(MoveTemp(Clockwise));
		FInputKeyBinding Anticlockwise(FInputChord(EKeys::E), IE_Pressed);
		Anticlockwise.bConsumeInput = false;
		Anticlockwise.KeyDelegate.BindDelegate(this, &USolidUiManager::TurnArrangeAnticlockwiseFromInput);
		Bound->KeyBindings.Add(MoveTemp(Anticlockwise));
	}
	// The name page. Shift is its own chord, so a capital still arrives as the letter.
	// Alt stays up. Alt-P is the playshot chord beside F12, and NameSignKey drops it.
	// The binding does not consume the key. Enter, Esc, and F10 keep their own handlers.
	{
		const EInputEvent Events[] = { IE_Pressed, IE_Repeat };
		const bool Shifts[] = { false, true };
		for (const EInputEvent Event : Events)
		{
			for (const bool bShift : Shifts)
			{
				FInputKeyBinding Binding(FInputChord(EKeys::AnyKey, bShift, false, false, false), Event);
				Binding.bConsumeInput = false;
				Binding.KeyDelegate.BindDelegate(this, &USolidUiManager::NameSignKey);
				Bound->KeyBindings.Add(MoveTemp(Binding));
			}
		}
	}
	Bound->BindKey(EKeys::F10, IE_Pressed, this, &USolidUiManager::ToggleMainMenuFromInput);
	Bound->BindKey(SolidMainMenu::ControllerKey(), IE_Pressed, this, &USolidUiManager::ToggleMainMenuFromInput);
	Bound->BindKey(EKeys::Escape, IE_Pressed, this, &USolidUiManager::CloseFromKey);
	Bound->BindKey(EKeys::Slash, IE_Pressed, this, &USolidUiManager::ToggleInventoryFromInput);
	Bound->BindKey(SolidInventory::ControllerToggleKey(), IE_Pressed, this, &USolidUiManager::ToggleInventoryFromController);
	Bound->BindKey(EKeys::Up, IE_Pressed, this, &USolidUiManager::MoveUpFromInput);
	Bound->BindKey(EKeys::Up, IE_Repeat, this, &USolidUiManager::MoveUpFromInput);
	Bound->BindKey(EKeys::Down, IE_Pressed, this, &USolidUiManager::MoveDownFromInput);
	Bound->BindKey(EKeys::Down, IE_Repeat, this, &USolidUiManager::MoveDownFromInput);
	Bound->BindKey(EKeys::Left, IE_Pressed, this, &USolidUiManager::MoveLeftFromInput);
	Bound->BindKey(EKeys::Left, IE_Repeat, this, &USolidUiManager::MoveLeftFromInput);
	Bound->BindKey(EKeys::Right, IE_Pressed, this, &USolidUiManager::MoveRightFromInput);
	Bound->BindKey(EKeys::Right, IE_Repeat, this, &USolidUiManager::MoveRightFromInput);
	Bound->BindKey(EKeys::PageUp, IE_Pressed, this, &USolidUiManager::PreviousFromInput);
	Bound->BindKey(EKeys::PageUp, IE_Repeat, this, &USolidUiManager::PreviousFromInput);
	Bound->BindKey(EKeys::PageDown, IE_Pressed, this, &USolidUiManager::NextFromInput);
	Bound->BindKey(EKeys::PageDown, IE_Repeat, this, &USolidUiManager::NextFromInput);
	Bound->BindKey(EKeys::Gamepad_LeftShoulder, IE_Pressed, this, &USolidUiManager::PreviousContainerFromInput);
	Bound->BindKey(EKeys::Gamepad_LeftShoulder, IE_Repeat, this, &USolidUiManager::PreviousContainerFromInput);
	Bound->BindKey(EKeys::Gamepad_RightShoulder, IE_Pressed, this, &USolidUiManager::NextContainerFromInput);
	Bound->BindKey(EKeys::Gamepad_RightShoulder, IE_Repeat, this, &USolidUiManager::NextContainerFromInput);
	Bound->BindKey(EKeys::SpaceBar, IE_Pressed, this, &USolidUiManager::ToggleCharacterEditorSkeletonFromInput);
	Bound->BindKey(EKeys::Home, IE_Pressed, this, &USolidUiManager::TurnCharacterEditorClockwiseFromInput);
	Bound->BindKey(EKeys::Home, IE_Repeat, this, &USolidUiManager::TurnCharacterEditorClockwiseFromInput);
	Bound->BindKey(EKeys::End, IE_Pressed, this, &USolidUiManager::TurnCharacterEditorAnticlockwiseFromInput);
	Bound->BindKey(EKeys::End, IE_Repeat, this, &USolidUiManager::TurnCharacterEditorAnticlockwiseFromInput);
	{
		FInputKeyBinding Playshot(FInputChord(EKeys::P, false, false, true, false), IE_Pressed);
		Playshot.bConsumeInput = true;
		Playshot.KeyDelegate.BindDelegate(this, &USolidUiManager::TakePlayshot);
		Bound->KeyBindings.Add(MoveTemp(Playshot));
	}
	{
		FInputKeyBinding CycleSplit(FInputChord(EKeys::M, true, true, false, false), IE_Pressed);
		CycleSplit.bConsumeInput = true;
		CycleSplit.KeyDelegate.BindDelegate(this, &USolidUiManager::CycleQuadSplit);
		Bound->KeyBindings.Add(MoveTemp(CycleSplit));
	}
	PC->PushInputComponent(Bound);
	Input = Bound;
	InputOwner = PC;
	LiveWorld->GetTimerManager().SetTimer(
		CharacterEditorPointerTimer,
		this,
		&USolidUiManager::PollCharacterEditorPointer,
		0.f,
		true);
}

void USolidUiManager::ToggleCharacterEditorSkeletonFromInput()
{
	GetCharacterEditor().ToggleSkeleton(World.Get());
}

void USolidUiManager::TurnCharacterEditorClockwiseFromInput()
{
	GetCharacterEditor().TurnClockwise();
}

void USolidUiManager::TurnCharacterEditorAnticlockwiseFromInput()
{
	GetCharacterEditor().TurnAnticlockwise();
}

void USolidUiManager::RefreshOpenPanels()
{
	UWorld* LiveWorld = World.Get();
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!LiveWorld || !GameMode)
	{
		return;
	}

	if (GetJournal().IsOpen() && GetJournal().RefreshRows(LiveWorld))
	{
		RefreshShownWidget(LiveWorld);
	}
	USolidGameInstance* ChoiceGame = LiveWorld->GetGameInstance<USolidGameInstance>();
	if (ChoiceGame && ChoiceGame->IsCompanyChoiceOpen())
	{
		if (!GetCompanySelect().IsOpen())
		{
			GetCompanySelect().LoadRows(LiveWorld);
			Show(LiveWorld, GetCompanySelect());
		}
		else if (GetCompanySelect().RefreshRows(LiveWorld))
		{
			RefreshShownWidget(LiveWorld);
		}
	}
	else if (GetCompanySelect().IsOpen())
	{
		Hide();
	}
	if (GetSquadBuilder().IsOpen() && GetSquadBuilder().Refresh(LiveWorld))
	{
		RefreshShownWidget(LiveWorld);
	}
	if (GetInventory().IsOpen() && GetInventory().Refresh(LiveWorld))
	{
		RefreshShownWidget(LiveWorld);
	}
	if (!IsOverlaid())
	{
		if (GameMode->IsFurnishingBrowserOpen())
		{
			if (GetPanel() != &GetFurnishingColumn())
			{
				Show(LiveWorld, GetFurnishingColumn());
			}
			GetFurnishingColumn().SetIndex(GameMode->FurnishingBrowserHighlight());
		}
		else if (GetFurnishingColumn().IsOpen())
		{
			Hide();
		}
	}
}

void USolidUiManager::PollCharacterEditorPointer()
{
	RefreshOpenPanels();
	PollMainMenuCharacterEditorClick();
	PollOverlayClick();
	PollInventoryPointer();
	PollSquadBuilderPointer();
	PollMenuPointerHover();
	UWorld* LiveWorld = World.Get();
	if (GetCharacterEditor().IsOpen() && GetCharacterEditor().Refresh(LiveWorld))
	{
		RefreshShownWidget(LiveWorld);
	}
	GetCharacterEditor().LevelCamera(LiveWorld);
	GetCharacterEditor().UpdatePointer(LiveWorld);
}

void USolidUiManager::PollMainMenuCharacterEditorClick()
{
	HandleMainMenuCharacterEditorClick(World.Get());
}

void USolidUiManager::PollOverlayClick()
{
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	const ASolidPlayerController* SolidPC = Cast<ASolidPlayerController>(PC);
	bool bDown = false;
	const USolidGameInstance* ClickInstance = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	const bool bClickFromScript = ClickInstance && ClickInstance->GetAutoPlay().IsScriptInput();
	if (bClickFromScript)
	{
		bDown = ClickInstance->GetAutoPlay().IsScriptClickDown();
	}
	else if (SolidPC)
	{
		bDown = SolidPC->IsLeftMouseHeld();
	}
	else if (PC)
	{
		bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	}

	const bool bPressed = bDown && !bOverlayPointerWasDown;
	bOverlayPointerWasDown = bDown;
	if (!bPressed)
	{
		return;
	}
	if (ClickInstance && ClickInstance->IsAutoPlayRunning() && !bClickFromScript)
	{
		return;
	}

	if (GetMessagePopup().IsOpen())
	{
		Hide();
		return;
	}
	if (GetCharacterEditor().IsOpen() || GetSquadBuilder().IsOpen())
	{
		return;
	}
	if (!IsOverlaid())
	{
		HandleWorldUiClick();
		return;
	}

	float X = 0.f;
	float Y = 0.f;
	bool bHasPoint = PC && PC->GetMousePosition(X, Y);
	if (!bHasPoint && LiveWorld)
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			FVector2D Position = FVector2D::ZeroVector;
			if (Viewport->GetMousePosition(Position))
			{
				X = Position.X;
				Y = Position.Y;
				bHasPoint = true;
			}
		}
	}

	if (GetMainMenu().IsOpen())
	{
		if (bHasPoint
			&& SelectAt(X, Y)
			&& GetMainMenu().ChooseCurrent()
			&& GetMainMenu().TakeChosenRow())
		{
			Confirm(LiveWorld);
		}
		return;
	}
	if (GetConfirmation().IsOpen())
	{
		const bool bChosen = GetConfirmation().TakeChosen();
		const bool bSelected = bHasPoint && SelectAt(X, Y);
		if (bChosen || bSelected)
		{
			Confirm(LiveWorld);
		}
		return;
	}
	if (GetPortal().IsOpen())
	{
		if (bHasPoint
			&& SelectAt(X, Y)
			&& GetPortal().ChooseCurrent()
			&& GetPortal().TakeChosenRow())
		{
			ConfirmPortal(LiveWorld);
		}
		return;
	}
	if (GetCompanySelect().IsOpen())
	{
		FSolidCompanySelect& Choice = GetCompanySelect();
		const bool bChosen = Choice.TakeChosen();
		const bool bButton = bHasPoint && SelectAt(X, Y);
		if ((bChosen || bButton)
			&& Choice.Confirm(LiveWorld)
			&& Choice.GetButton() != ESolidCompanySelectButton::Quit)
		{
			Hide();
		}
		return;
	}
	if (GetStrongholdName().IsOpen())
	{
		FSolidStrongholdName& NamePage = GetStrongholdName();
		const bool bChosen = NamePage.TakeConfirm();
		const bool bSelected = bHasPoint && SelectAt(X, Y);
		if (bChosen || (bSelected && NamePage.TakeConfirm()))
		{
			Confirm(LiveWorld);
		}
		return;
	}
	if (GetStrongholdSite().IsOpen())
	{
		FSolidStrongholdSite& SitePage = GetStrongholdSite();
		const bool bChosen = SitePage.TakeConfirm();
		const bool bSelected = bHasPoint && SelectAt(X, Y);
		if (bChosen || (bSelected && SitePage.TakeConfirm()))
		{
			ConfirmStrongholdChoice(LiveWorld);
		}
		return;
	}
	if (bHasPoint)
	{
		CloseAt(X, Y);
	}
}

void USolidUiManager::HandleWorldUiClick()
{
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!LiveWorld || !PC || !Captain || !GameMode)
	{
		return;
	}

	const bool bOverlay = IsOverlaid() || Captain->IsSquadFormationDrillActive();
	float MouseX = 0.f;
	float MouseY = 0.f;
	bool bHasMouse = PC->GetMousePosition(MouseX, MouseY);
	if (!bHasMouse)
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			FVector2D Position = FVector2D::ZeroVector;
			if (Viewport->GetMousePosition(Position))
			{
				MouseX = Position.X;
				MouseY = Position.Y;
				bHasMouse = true;
			}
		}
	}
	bool bRightDown = false;
	if (const ASolidPlayerController* SolidPC = Cast<ASolidPlayerController>(PC))
	{
		bRightDown = SolidPC->IsRightMouseHeld();
	}
	else
	{
		bRightDown = PC->IsInputKeyDown(EKeys::RightMouseButton);
	}
	const bool bPointer = bHasMouse && SolidPointer::ShouldDraw(true, bRightDown);
	if (!SolidPointer::AcceptsPointer(bPointer, bOverlay))
	{
		return;
	}

	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ZeroVector;
	if (!(PC->DeprojectMousePositionToWorld(Origin, Direction) && !Direction.IsNearlyZero())
		&& !(bHasMouse
			&& PC->DeprojectScreenPositionToWorld(MouseX, MouseY, Origin, Direction)
			&& !Direction.IsNearlyZero()))
	{
		return;
	}

	for (TActorIterator<ASolidNameSign> Sign(LiveWorld); Sign; ++Sign)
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
				const USolidCompany* Company = GameMode->GetCompany();
				const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
				if (Stronghold)
				{
					GetStrongholdName().Open(Stronghold->Name);
					Show(LiveWorld, GetStrongholdName());
				}
				return;
			}
		}
	}

	if (!bOverlay)
	{
		for (TActorIterator<ASolidStrongholdInterior> Interior(LiveWorld); Interior; ++Interior)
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
					GameMode->ToggleArrangeFurniture(IsOverlaid());
					return;
				}
			}
		}
	}

	if (!GameMode->IsArrangingFurniture())
	{
		if (Captain->WorldClickUnderPointer())
		{
			return;
		}

		const USolidGameState* State = GameMode->GetConfiguration();
		const USolidCompany* Company = GameMode->GetCompany();
		const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
		if (!State || !Stronghold
			|| !SolidStrongholdTransition::CompanyChestOpen(*State, Stronghold, GameMode->IsInStronghold()))
		{
			return;
		}

		float BestCm = TNumericLimits<float>::Max();
		int32 BestIndex = INDEX_NONE;
		for (TActorIterator<ASolidFurnishing> Piece(LiveWorld); Piece; ++Piece)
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
		if (BestIndex == INDEX_NONE || GetMessagePopup().IsOpen())
		{
			return;
		}
		FSolidInventory& Page = GetInventory();
		if (!Page.IsOpen())
		{
			Show(LiveWorld, Page);
		}
		if (Page.IsOpen())
		{
			Page.SetContainer(BestIndex);
			Page.Refresh(LiveWorld);
			RefreshShownWidget(LiveWorld);
		}
		return;
	}
	GameMode->UpdateArrangePointer(Origin, Direction, true);
	int32 Row = INDEX_NONE;
	if (bHasMouse && SelectAt(MouseX, MouseY))
	{
		Row = GetFurnishingColumn().GetIndex();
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

void USolidUiManager::PollInventoryPointer()
{
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	bool bDown = false;
	if (const ASolidPlayerController* SolidPC = Cast<ASolidPlayerController>(PC))
	{
		bDown = SolidPC->IsLeftMouseHeld();
	}
	else if (PC)
	{
		bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	}

	FSolidInventory& Page = GetInventory();
	if (!Page.IsOpen())
	{
		Page.CancelDrag();
		bInventoryPointerWasDown = bDown;
		return;
	}

	float X = 0.f;
	float Y = 0.f;
	bool bHasPoint = PC && PC->GetMousePosition(X, Y);
	if (!bHasPoint && LiveWorld)
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			FVector2D Position = FVector2D::ZeroVector;
			if (Viewport->GetMousePosition(Position))
			{
				X = Position.X;
				Y = Position.Y;
				bHasPoint = true;
			}
		}
	}
	if (bDown && !bInventoryPointerWasDown && bHasPoint)
	{
		Page.Press(X, Y, LiveWorld);
	}
	else if (!bDown && bInventoryPointerWasDown)
	{
		if (bHasPoint)
		{
			Page.Release(X, Y, LiveWorld);
		}
		else
		{
			Page.CancelDrag();
		}
	}
	if (Page.IsOpen())
	{
		RefreshShownWidget(LiveWorld);
	}
	bInventoryPointerWasDown = bDown;
}

void USolidUiManager::PollSquadBuilderPointer()
{
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	bool bDown = false;
	if (const ASolidPlayerController* SolidPC = Cast<ASolidPlayerController>(PC))
	{
		bDown = SolidPC->IsLeftMouseHeld();
	}
	else if (PC)
	{
		bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	}

	FSolidSquadBuilder& Page = GetSquadBuilder();
	if (!Page.IsOpen())
	{
		Page.CancelDrag();
		bSquadPointerWasDown = bDown;
		return;
	}

	float X = 0.f;
	float Y = 0.f;
	bool bHasPoint = PC && PC->GetMousePosition(X, Y);
	if (!bHasPoint && LiveWorld)
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			FVector2D Position = FVector2D::ZeroVector;
			if (Viewport->GetMousePosition(Position))
			{
				X = Position.X;
				Y = Position.Y;
				bHasPoint = true;
			}
		}
	}
	if (bDown && !bSquadPointerWasDown && bHasPoint)
	{
		Page.Press(X, Y, LiveWorld);
	}
	else if (!bDown && bSquadPointerWasDown)
	{
		if (bHasPoint)
		{
			Page.Release(X, Y, LiveWorld);
		}
		else
		{
			Page.CancelDrag();
		}
	}
	if (Page.IsOpen())
	{
		RefreshShownWidget(LiveWorld);
	}
	bSquadPointerWasDown = bDown;
}

bool USolidUiManager::MenuSelectsOnHover(
	const bool bMainMenu,
	const bool bExitConfirm,
	const bool bPortal,
	const bool bStrongholdChoice)
{
	return !bStrongholdChoice && (bMainMenu || bExitConfirm || bPortal);
}

void USolidUiManager::PollMenuPointerHover()
{
	UWorld* LiveWorld = World.Get();
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidHUD* HUD = PC ? Cast<ASolidHUD>(PC->GetHUD()) : nullptr;
	const bool bMainMenuOpen = GetMainMenu().IsOpen();
	const bool bConfirmationOpen = GetConfirmation().IsOpen();
	const bool bPortalOpen = GetPortal().IsOpen();
	const bool bStrongholdSiteOpen = GetStrongholdSite().IsOpen();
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
	bool bHasPoint = PC && PC->GetMousePosition(X, Y);
	if (!bHasPoint && LiveWorld)
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			FVector2D Position = FVector2D::ZeroVector;
			if (Viewport->GetMousePosition(Position))
			{
				X = Position.X;
				Y = Position.Y;
				bHasPoint = true;
			}
		}
	}
	if (!bHasPoint)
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
	if (bMainMenuOpen || bConfirmationOpen || bPortalOpen)
	{
		SelectAt(X, Y);
	}
}

void USolidUiManager::HandleMainMenuCharacterEditorClickFromInput()
{
	HandleMainMenuCharacterEditorClick(World.Get());
}

void USolidUiManager::ChooseMainMenuCharacterEditorNumberFromInput(const int32 Index)
{
	ChooseMainMenuCharacterEditorNumber(Index);
}

void USolidUiManager::ChooseMainMenuCharacterEditorNumberFromKey(const FKey Key)
{
	const FKey NumberKeys[] = {
		EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
		EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight
	};
	const FKey PadKeys[] = {
		EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
		EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight
	};
	for (int32 Index = 0; Index < 8; ++Index)
	{
		if (Key == NumberKeys[Index] || Key == PadKeys[Index])
		{
			if (GetStrongholdName().IsOpen())
			{
				GetStrongholdName().Type(Key, false);
				RefreshShownWidget(World.Get());
				return;
			}
			ChooseNumber(World.Get(), Index);
			return;
		}
	}
}

void USolidUiManager::NameSignKey(FKey Key)
{
	if (!GetStrongholdName().IsOpen())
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
	if (const APlayerController* PC = World.IsValid() ? World->GetFirstPlayerController() : nullptr)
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
	GetStrongholdName().Type(Key, bShift != bCaps);
	RefreshShownWidget(World.Get());
}

void USolidUiManager::ChooseNumber(UWorld* LiveWorld, const int32 Index)
{
	USolidGameInstance* ScriptInstance = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	const bool bFromScript = ScriptInstance && ScriptInstance->GetAutoPlay().ConsumeScriptKey();
	if (ScriptInstance && ScriptInstance->IsAutoPlayRunning() && !bFromScript)
	{
		return;
	}

	if (!Panel)
	{
		return;
	}
	Panel->SelectNumberedOption(Index);
	RefreshShownWidget(LiveWorld);
}

void USolidUiManager::ToggleMainMenu(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	USolidGameInstance* ScriptInstance = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	const bool bFromScript = ScriptInstance && ScriptInstance->GetAutoPlay().ConsumeScriptKey();
	if (Captain && !bFromScript && Captain->StopAutoPlay(TEXT("main menu key")))
	{
		return;
	}
	if (GameMode && GameMode->IsArrangingFurniture())
	{
		return;
	}
	if (IsOverlaid())
	{
		return;
	}
	if (GameMode)
	{
		GetMainMenu().SetAvailability(GameMode->GetMaxSquadSize(), GameMode->GetConfiguration());
	}
	GetMainMenu().SetIndex(0);
	Show(LiveWorld, GetMainMenu());
	GetCharacterEditor().SyncStage(LiveWorld);
}

void USolidUiManager::CloseFromInput(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	USolidGameInstance* ScriptInstance = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	const bool bFromScript = ScriptInstance && ScriptInstance->GetAutoPlay().ConsumeScriptKey();
	if (Captain && !bFromScript && Captain->StopAutoPlay(TEXT("close menu overlay")))
	{
		return;
	}
	if (GameMode && !IsOverlaid() && GameMode->IsArrangingFurniture())
	{
		if (!GameMode->PutBackArrangeFurniture())
		{
			GameMode->LeaveArrangeFurniture();
		}
		return;
	}
	if (IsOverlaid())
	{
		Hide();
	}
	GetCharacterEditor().SyncStage(LiveWorld);
}

void USolidUiManager::ToggleInventory(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	if (GameMode && GameMode->IsArrangingFurniture())
	{
		return;
	}
	if (GetMessagePopup().IsOpen())
	{
		return;
	}
	if (GetJournal().IsOpen())
	{
		Hide();
	}
	if (GetInventory().IsOpen())
	{
		Hide();
	}
	else
	{
		Show(LiveWorld, GetInventory());
		GetInventory().Refresh(LiveWorld);
		RefreshShownWidget(LiveWorld);
	}
	GetCharacterEditor().SyncStage(LiveWorld);
}

void USolidUiManager::ConfirmMainMenuCharacterEditorFromInput()
{
	const bool bOverlayOpen = GetCompanySelect().IsOpen()
		|| GetStrongholdName().IsOpen()
		|| GetMessagePopup().IsOpen()
		|| GetConfirmation().IsOpen()
		|| GetPortal().IsOpen()
		|| GetStrongholdSite().IsOpen();
	if (bOverlayOpen)
	{
		USolidGameInstance* ScriptInstance = World.IsValid() ? World->GetGameInstance<USolidGameInstance>() : nullptr;
		const bool bFromScript = ScriptInstance && ScriptInstance->GetAutoPlay().ConsumeScriptKey();
		if (ScriptInstance && ScriptInstance->IsAutoPlayRunning() && !bFromScript)
		{
			return;
		}
		ConfirmOverlay(World.Get());
		return;
	}
	if (ConfirmMainMenuCharacterEditor(World.Get()))
	{
		return;
	}
	USolidGameInstance* ScriptInstance = World.IsValid() ? World->GetGameInstance<USolidGameInstance>() : nullptr;
	const bool bFromScript = ScriptInstance && ScriptInstance->GetAutoPlay().ConsumeScriptKey();
	if (ScriptInstance && ScriptInstance->IsAutoPlayRunning() && !bFromScript)
	{
		return;
	}
	Confirm(World.Get());
}

void USolidUiManager::Confirm(UWorld* LiveWorld)
{
	if (ConfirmOverlay(LiveWorld))
	{
		return;
	}
	if (GetSquadBuilder().IsOpen())
	{
		return;
	}
	ConfirmMainMenu(LiveWorld);
}

bool USolidUiManager::ConfirmOverlay(UWorld* LiveWorld)
{
	if (GetCompanySelect().IsOpen())
	{
		FSolidCompanySelect& Choice = GetCompanySelect();
		if (Choice.Confirm(LiveWorld)
			&& Choice.GetButton() != ESolidCompanySelectButton::Quit)
		{
			Hide();
		}
		return true;
	}
	if (GetStrongholdName().IsOpen())
	{
		FString Kept;
		if (GetStrongholdName().Accept(Kept))
		{
			ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
			if (USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr)
			{
				if (FSolidStronghold* Stronghold = Company->GetStronghold())
				{
					Stronghold->Name = Kept;
				}
			}
			APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
			if (ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr)
			{
				Captain->RefreshStrongholdNameSign();
			}
		}
		Hide();
		return true;
	}
	if (GetMessagePopup().IsOpen())
	{
		Hide();
		return true;
	}
	if (GetConfirmation().IsOpen())
	{
		ConfirmExit(LiveWorld);
		return true;
	}
	if (GetPortal().IsOpen())
	{
		ConfirmPortal(LiveWorld);
		return true;
	}
	if (GetStrongholdSite().IsOpen())
	{
		FSolidStrongholdSite& SitePage = GetStrongholdSite();
		if (SitePage.IsCancel())
		{
			Hide();
		}
		else if (SitePage.IsConfirm())
		{
			ConfirmStrongholdChoice(LiveWorld);
		}
		return true;
	}
	return false;
}

void USolidUiManager::ConfirmPortal(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GetPortal().IsOpen())
	{
		return;
	}

	SolidPortal::FChoice Choice;
	if (!SolidPortal::FindChoice(GetPortal().GetIndex(), Choice))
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
	Hide();
}

void USolidUiManager::ConfirmExit(UWorld* LiveWorld)
{
	if (!GetConfirmation().IsOpen())
	{
		return;
	}
	const bool bOk = GetConfirmation().GetButton() == ESolidConfirmationButton::Ok;
	Hide();
	if (!bOk)
	{
		return;
	}
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	SolidExit::Perform(PC ? PC->GetPawn() : nullptr, PC);
}

void USolidUiManager::ConfirmStrongholdChoice(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !GetStrongholdSite().IsOpen())
	{
		return;
	}

	FSolidStrongholdSite& Page = GetStrongholdSite();
	const FIntPoint Cell = Page.GetCell();
	const ESolidStrongholdSize Size = Page.GetSize();
	const ESolidStrongholdType Type = Page.GetType();
	Hide();
	GameMode->EnterChosenStronghold(Cell, Size, Type);
}

void USolidUiManager::ConfirmMainMenu(UWorld* LiveWorld)
{
	if (!GetMainMenu().IsOpen())
	{
		return;
	}

	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}

	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(GetMainMenu().GetIndex(), Entry))
	{
		return;
	}

	if (SolidMainMenu::ActionForItem(Entry.Item) == ESolidMainMenuAction::OpenCharacterEditor)
	{
		ConfirmMainMenuCharacterEditor(LiveWorld);
		return;
	}

	APlayerController* PC = LiveWorld->GetFirstPlayerController();
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;

	if (SolidMainMenu::ActionForItem(Entry.Item) == ESolidMainMenuAction::OpenSquad
		&& !SolidSquadBuilder::CanOpen(GameMode->GetMaxSquadSize()))
	{
		return;
	}
	if (Entry.Item == ESolidMainMenuItem::AutoPlay)
	{
		const USolidGameState* State = GameMode->GetConfiguration();
		if (State && !FSolidAutoPlay::CanStart(*State))
		{
			return;
		}
	}

	Hide();
	const ESolidMainMenuAction Action = SolidMainMenu::ActionForItem(Entry.Item);
	switch (Action)
	{
	case ESolidMainMenuAction::ShowCredits:
		Show(LiveWorld, GetCredits());
		break;
	case ESolidMainMenuAction::Quit:
		GetConfirmation().Open(SolidExit::Prompt());
		Show(LiveWorld, GetConfirmation());
		break;
	case ESolidMainMenuAction::OpenPortal:
		GetPortal().SetIndex(0);
		Show(LiveWorld, GetPortal());
		break;
	case ESolidMainMenuAction::ShowJournal:
		GetJournal().LoadRows(LiveWorld);
		Show(LiveWorld, GetJournal());
		break;
	case ESolidMainMenuAction::OpenSquad:
		GameMode->EnsureCompanyAndSquad();
		GetSquadBuilder().Refresh(LiveWorld);
		Show(LiveWorld, GetSquadBuilder());
		if (USolidGameInstance* Game = LiveWorld->GetGameInstance<USolidGameInstance>())
		{
			Game->RequestCompanyCompanions();
		}
		break;
	case ESolidMainMenuAction::TakeDebugShot:
		GameMode->RunDebugShot();
		break;
	case ESolidMainMenuAction::StartAutoPlay:
		if (USolidGameInstance* Instance = LiveWorld->GetGameInstance<USolidGameInstance>())
		{
			if (USolidGameState* State = Instance->GetConfiguration())
			{
				if (Captain)
				{
					Captain->StopSprint();
				}
				Instance->GetAutoPlay().Start(*State);
			}
		}
		break;
	default:
		break;
	}
}

bool USolidUiManager::ConfirmMainMenuCharacterEditor(UWorld* LiveWorld)
{
	if (!GetMainMenu().IsOpen())
	{
		return false;
	}

	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(GetMainMenu().GetIndex(), Entry)
		|| SolidMainMenu::ActionForItem(Entry.Item) != ESolidMainMenuAction::OpenCharacterEditor)
	{
		return false;
	}

	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return false;
	}

	APlayerController* PC = LiveWorld->GetFirstPlayerController();
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	USolidGameInstance* ScriptInstance = LiveWorld->GetGameInstance<USolidGameInstance>();
	const bool bFromScript = ScriptInstance && ScriptInstance->GetAutoPlay().ConsumeScriptKey();
	const USolidGameInstance* Instance = ScriptInstance;
	if (Instance && Instance->IsAutoPlayRunning() && !bFromScript)
	{
		return true;
	}

	Hide();
	OpenCharacterEditor(LiveWorld);
	return true;
}

bool USolidUiManager::ChooseMainMenuCharacterEditorNumber(const int32 Index)
{
	if (!GetMainMenu().IsOpen())
	{
		return false;
	}

	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(Index, Entry)
		|| SolidMainMenu::ActionForItem(Entry.Item) != ESolidMainMenuAction::OpenCharacterEditor)
	{
		return false;
	}

	GetMainMenu().SetIndex(Index);
	return ConfirmMainMenuCharacterEditor(World.Get());
}

bool USolidUiManager::HandleMainMenuCharacterEditorClick(UWorld* LiveWorld)
{
	if (!GetMainMenu().IsOpen())
	{
		bMainMenuPointerWasDown = false;
		return false;
	}

	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	const ASolidPlayerController* SolidPC = Cast<ASolidPlayerController>(PC);
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	bool bDown = false;
	if (SolidPC)
	{
		bDown = SolidPC->IsLeftMouseHeld();
	}
	else if (PC)
	{
		bDown = PC->IsInputKeyDown(EKeys::LeftMouseButton);
	}
	if (const USolidGameInstance* ClickInstance = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr)
	{
		if (ClickInstance->GetAutoPlay().IsScriptClickDown())
		{
			bDown = true;
		}
	}

	const bool bPressed = bDown && !bMainMenuPointerWasDown;
	bMainMenuPointerWasDown = bDown;
	if (!bPressed)
	{
		return false;
	}

	const USolidGameInstance* Instance = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	const bool bFromScript = Instance && Instance->GetAutoPlay().IsScriptInput();
	if (Instance && Instance->IsAutoPlayRunning() && !bFromScript)
	{
		return false;
	}

	float X = 0.f;
	float Y = 0.f;
	if (!PC || !PC->GetMousePosition(X, Y) || !SelectAt(X, Y))
	{
		return false;
	}

	FSolidMainMenuEntry Entry;
	if (!SolidMainMenu::FindEntry(GetMainMenu().GetIndex(), Entry)
		|| SolidMainMenu::ActionForItem(Entry.Item) != ESolidMainMenuAction::OpenCharacterEditor)
	{
		return false;
	}
	if (!GetMainMenu().ChooseCurrent() || !GetMainMenu().TakeChosenRow())
	{
		return false;
	}

	return ConfirmMainMenuCharacterEditor(LiveWorld);
}

void USolidUiManager::CloseCharacterEditor()
{
	GetCharacterEditor().Close();
	GetCharacterEditor().SyncStage(World.Get());
}

void USolidUiManager::HideCharacterEditorIfOpen()
{
	if (GetCharacterEditor().IsOpen())
	{
		Hide();
	}
}

void USolidUiManager::OpenCharacterEditor(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	GameMode->EnsureCompanyAndSquad();
	if (GetInventory().IsOpen())
	{
		Hide();
	}
	FSolidCharacterEditor& Page = GetCharacterEditor();
	Show(LiveWorld, Page);
	Page.Refresh(LiveWorld);
	RefreshShownWidget(LiveWorld);
	Page.SyncStage(LiveWorld);
}

void USolidUiManager::Show(UWorld* LiveWorld, FSolidUiPanel& ShownPanel)
{
	if (Panel == &ShownPanel)
	{
		if (UWorld* PreviousWorld = World.Get())
		{
			if (UGameViewportClient* Viewport = PreviousWorld->GetGameViewport())
			{
				if (Pointer.IsValid())
				{
					Viewport->RemoveViewportWidgetContent(Pointer.ToSharedRef());
				}
				if (Widget.IsValid())
				{
					Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
				}
			}
		}
		Pointer.Reset();
		Widget.Reset();
	}
	else
	{
		Hide();
	}
	Panel = &ShownPanel;
	if (!Panel->IsOpen())
	{
		Panel->Open();
	}
	Widget = Panel->GetWidget();
	World = LiveWorld;
	if (!LiveWorld || !Widget.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
	{
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 40);
		if (Panel->IsOverlay())
		{
			Pointer = SNew(SUiPointer, LiveWorld);
			Viewport->AddViewportWidgetContent(Pointer.ToSharedRef(), 100);
		}
	}
	GetCharacterEditor().SyncStage(LiveWorld);
}

bool USolidUiManager::CloseAt(const float X, const float Y)
{
	if (!Panel)
	{
		return false;
	}
	const FVector2D Absolute = ViewportAbsoluteFromMouse(World.Get(), X, Y);
	if (Panel->CloseContains(Absolute.X, Absolute.Y))
	{
		Hide();
		return true;
	}
	return false;
}

bool USolidUiManager::SelectAt(const float X, const float Y)
{
	if (!Panel || !Panel->IsOpen())
	{
		return false;
	}
	const FVector2D Absolute = ViewportAbsoluteFromMouse(World.Get(), X, Y);
	const bool bSelected = Panel->SelectAt(Absolute.X, Absolute.Y);
	RefreshShownWidget(World.Get());
	return bSelected;
}

bool USolidUiManager::SelectOptionWithText(const FString& Text)
{
	if (!Panel || !Panel->IsOpen())
	{
		return false;
	}
	const bool bSelected = Panel->SelectOptionWithText(Text);
	RefreshShownWidget(World.Get());
	return bSelected;
}

bool USolidUiManager::Move(const int32 Delta)
{
	if (!IsOverlaid() || !Panel)
	{
		return false;
	}
	Panel->Move(Delta);
	RefreshShownWidget(World.Get());
	return true;
}

bool USolidUiManager::MoveGroup(const int32 Delta)
{
	if (!IsOverlaid() || !Panel)
	{
		return false;
	}
	Panel->MoveGroup(Delta);
	RefreshShownWidget(World.Get());
	return true;
}

void USolidUiManager::ReplaceShownWidget(UWorld* LiveWorld, const TSharedPtr<SWidget>& OldWidget)
{
	if (!LiveWorld || OldWidget == Widget)
	{
		return;
	}
	if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
	{
		if (OldWidget.IsValid())
		{
			Viewport->RemoveViewportWidgetContent(OldWidget.ToSharedRef());
		}
		if (Widget.IsValid())
		{
			Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 40);
		}
	}
}

void USolidUiManager::Hide()
{
	UWorld* LiveWorld = World.Get();
	if (LiveWorld)
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			if (Pointer.IsValid())
			{
				Viewport->RemoveViewportWidgetContent(Pointer.ToSharedRef());
			}
			if (Widget.IsValid())
			{
				Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
			}
		}
	}
	if (Panel)
	{
		Panel->Close();
	}
	if (CharacterEditor)
	{
		CharacterEditor->SyncStage(LiveWorld);
	}
	Pointer.Reset();
	Widget.Reset();
	Panel = nullptr;
}
