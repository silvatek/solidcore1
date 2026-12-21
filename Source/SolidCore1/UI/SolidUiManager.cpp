#include "SolidUiManager.h"

#include "SolidGameMode.h"
#include "SolidCharacter.h"
#include "SolidUiPanel.h"
#include "UI/SolidUiTheme.h"
#include "HUD/SolidPointer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Widgets/SViewport.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Components/InputComponent.h"
#include "Menus/SolidMainMenu.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

namespace
{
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

			FVector2D Hotspot(MouseX, MouseY);
			if (FSlateApplication::IsInitialized())
			{
				Hotspot = AllottedGeometry.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
			}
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

FSolidUiManager::FSolidUiManager()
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
}

FSolidUiManager::~FSolidUiManager()
{
	if (APlayerController* PC = InputOwner.Get())
	{
		if (UInputComponent* Bound = Input.Get())
		{
			PC->PopInputComponent(Bound);
		}
	}
	Hide();
}

bool FSolidUiManager::IsOverlaid() const
{
	return Panel != nullptr && Panel->IsOverlay();
}

bool FSolidUiManager::HidesHud() const
{
	return Panel != nullptr && Panel->HidesHud();
}

FSolidUiPanel* FSolidUiManager::GetPanel() const
{
	return Panel;
}

FSolidCredits& FSolidUiManager::GetCredits()
{
	return *Credits;
}

const FSolidCredits& FSolidUiManager::GetCredits() const
{
	return *Credits;
}

FSolidMainMenu& FSolidUiManager::GetMainMenu()
{
	return *MainMenu;
}

const FSolidMainMenu& FSolidUiManager::GetMainMenu() const
{
	return *MainMenu;
}

FSolidConfirmation& FSolidUiManager::GetConfirmation()
{
	return *Confirmation;
}

const FSolidConfirmation& FSolidUiManager::GetConfirmation() const
{
	return *Confirmation;
}

FSolidPortal& FSolidUiManager::GetPortal()
{
	return *Portal;
}

const FSolidPortal& FSolidUiManager::GetPortal() const
{
	return *Portal;
}

FSolidFurnishingColumn& FSolidUiManager::GetFurnishingColumn()
{
	return *FurnishingColumn;
}

const FSolidFurnishingColumn& FSolidUiManager::GetFurnishingColumn() const
{
	return *FurnishingColumn;
}

FSolidMessagePopup& FSolidUiManager::GetMessagePopup()
{
	return *MessagePopup;
}

const FSolidMessagePopup& FSolidUiManager::GetMessagePopup() const
{
	return *MessagePopup;
}

FSolidJournal& FSolidUiManager::GetJournal()
{
	return *Journal;
}

const FSolidJournal& FSolidUiManager::GetJournal() const
{
	return *Journal;
}

FSolidCompanySelect& FSolidUiManager::GetCompanySelect()
{
	return *CompanySelect;
}

const FSolidCompanySelect& FSolidUiManager::GetCompanySelect() const
{
	return *CompanySelect;
}

FSolidInventory& FSolidUiManager::GetInventory()
{
	return *Inventory;
}

const FSolidInventory& FSolidUiManager::GetInventory() const
{
	return *Inventory;
}

FSolidSquadBuilder& FSolidUiManager::GetSquadBuilder()
{
	return *SquadBuilder;
}

const FSolidSquadBuilder& FSolidUiManager::GetSquadBuilder() const
{
	return *SquadBuilder;
}

FSolidStrongholdName& FSolidUiManager::GetStrongholdName()
{
	return *StrongholdName;
}

const FSolidStrongholdName& FSolidUiManager::GetStrongholdName() const
{
	return *StrongholdName;
}

FSolidStrongholdSite& FSolidUiManager::GetStrongholdSite()
{
	return *StrongholdSite;
}

const FSolidStrongholdSite& FSolidUiManager::GetStrongholdSite() const
{
	return *StrongholdSite;
}

FSolidCharacterEditor& FSolidUiManager::GetCharacterEditor()
{
	return *CharacterEditor;
}

const FSolidCharacterEditor& FSolidUiManager::GetCharacterEditor() const
{
	return *CharacterEditor;
}

void FSolidUiManager::RefreshShownWidget(UWorld* LiveWorld)
{
	if (!Panel || !Panel->IsOpen())
	{
		return;
	}

	TSharedPtr<SWidget> OldWidget = Widget;
	Widget = Panel->GetWidget();
	ReplaceShownWidget(LiveWorld, OldWidget);
}

void FSolidUiManager::BindInput(UWorld* LiveWorld)
{
	if (!LiveWorld || Input.IsValid())
	{
		return;
	}
	World = LiveWorld;
	APlayerController* PC = LiveWorld->GetFirstPlayerController();
	ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>();
	if (!PC || !GameMode)
	{
		TWeakObjectPtr<UWorld> WeakWorld = LiveWorld;
		LiveWorld->GetTimerManager().SetTimerForNextTick([this, WeakWorld]()
		{
			BindInput(WeakWorld.Get());
		});
		return;
	}

	UInputComponent* Bound = NewObject<UInputComponent>(GameMode);
	Bound->RegisterComponent();
	Bound->bBlockInput = false;

	FInputKeyBinding MenuKey(FInputChord(EKeys::F10), IE_Pressed);
	MenuKey.bConsumeInput = true;
	MenuKey.KeyDelegate.BindLambda([this]()
	{
		ToggleMainMenu(World.Get());
	});
	Bound->KeyBindings.Add(MoveTemp(MenuKey));

	FInputKeyBinding MenuPad(FInputChord(SolidMainMenu::ControllerKey()), IE_Pressed);
	MenuPad.bConsumeInput = true;
	MenuPad.KeyDelegate.BindLambda([this]()
	{
		ToggleMainMenu(World.Get());
	});
	Bound->KeyBindings.Add(MoveTemp(MenuPad));

	PC->PushInputComponent(Bound);
	Input = Bound;
	InputOwner = PC;
}

void FSolidUiManager::ToggleMainMenu(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
	ASolidCharacter* Captain = PC ? Cast<ASolidCharacter>(PC->GetPawn()) : nullptr;
	const bool bFromScript = Captain && Captain->ConsumeScriptKey();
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
	if (Captain)
	{
		Captain->SyncCharacterStage();
	}
}

void FSolidUiManager::Show(UWorld* LiveWorld, FSolidUiPanel& ShownPanel)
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
}

bool FSolidUiManager::CloseAt(const float X, const float Y)
{
	if (!Panel)
	{
		return false;
	}
	FVector2D Absolute(X, Y);
	if (FSlateApplication::IsInitialized())
	{
		Absolute = FSlateApplication::Get().GetCursorPos();
	}
	else if (UWorld* LiveWorld = World.Get())
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			if (TSharedPtr<SViewport> ViewportWidget = Viewport->GetGameViewportWidget())
			{
				const FGeometry& Geometry = ViewportWidget->GetCachedGeometry();
				const float Scale = Geometry.Scale > 0.f ? Geometry.Scale : 1.f;
				Absolute = Geometry.LocalToAbsolute(FVector2D(X / Scale, Y / Scale));
			}
		}
	}
	if (Panel->CloseContains(Absolute.X, Absolute.Y))
	{
		Hide();
		return true;
	}
	return false;
}

bool FSolidUiManager::SelectAt(const float X, const float Y)
{
	if (!Panel || !Panel->IsOpen())
	{
		return false;
	}
	FVector2D Absolute(X, Y);
	if (FSlateApplication::IsInitialized())
	{
		Absolute = FSlateApplication::Get().GetCursorPos();
	}
	else if (UWorld* LiveWorld = World.Get())
	{
		if (UGameViewportClient* Viewport = LiveWorld->GetGameViewport())
		{
			if (TSharedPtr<SViewport> ViewportWidget = Viewport->GetGameViewportWidget())
			{
				const FGeometry& Geometry = ViewportWidget->GetCachedGeometry();
				const float Scale = Geometry.Scale > 0.f ? Geometry.Scale : 1.f;
				Absolute = Geometry.LocalToAbsolute(FVector2D(X / Scale, Y / Scale));
			}
		}
	}
	const bool bSelected = Panel->SelectAt(Absolute.X, Absolute.Y);
	RefreshShownWidget(World.Get());
	return bSelected;
}

bool FSolidUiManager::SelectOptionWithText(const FString& Text)
{
	if (!Panel || !Panel->IsOpen())
	{
		return false;
	}
	const bool bSelected = Panel->SelectOptionWithText(Text);
	RefreshShownWidget(World.Get());
	return bSelected;
}

bool FSolidUiManager::Move(const int32 Delta)
{
	if (!IsOverlaid() || !Panel)
	{
		return false;
	}
	Panel->Move(Delta);
	RefreshShownWidget(World.Get());
	return true;
}

bool FSolidUiManager::MoveGroup(const int32 Delta)
{
	if (!IsOverlaid() || !Panel)
	{
		return false;
	}
	Panel->MoveGroup(Delta);
	RefreshShownWidget(World.Get());
	return true;
}

void FSolidUiManager::ReplaceShownWidget(UWorld* LiveWorld, const TSharedPtr<SWidget>& OldWidget)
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

void FSolidUiManager::Hide()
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
	Pointer.Reset();
	Widget.Reset();
	Panel = nullptr;
	World.Reset();
}
