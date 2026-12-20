#include "SolidUiManager.h"

#include "SolidGameMode.h"
#include "SolidGameInstance.h"
#include "SolidGameState.h"
#include "Menus/SolidExit.h"
#include "SolidUiPanel.h"
#include "HUD/SolidHudTheme.h"
#include "HUD/SolidPointer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Widgets/SViewport.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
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
			const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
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
}

FSolidUiManager::~FSolidUiManager()
{
	Hide();
}

bool FSolidUiManager::IsOverlaid() const
{
	return Panel != nullptr && Panel->IsOverlay();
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

void FSolidUiManager::ShowCredits(UWorld* LiveWorld)
{
	Show(LiveWorld, *Credits);
}

void FSolidUiManager::ShowMainMenu(UWorld* LiveWorld)
{
	MainMenu->SetIndex(0);
	Show(LiveWorld, *MainMenu);
}

void FSolidUiManager::ShowConfirmation(UWorld* LiveWorld, const FString& Message)
{
	Confirmation->Open(Message);
	Show(LiveWorld, *Confirmation);
}

void FSolidUiManager::ShowPortal(UWorld* LiveWorld)
{
	Portal->SetIndex(0);
	Show(LiveWorld, *Portal);
}

void FSolidUiManager::ShowFurnishingColumn(UWorld* LiveWorld, const int32 Highlight)
{
	if (!FurnishingColumn.IsValid())
	{
		return;
	}
	if (Panel != FurnishingColumn.Get())
	{
		Show(LiveWorld, *FurnishingColumn);
	}
	FurnishingColumn->SetIndex(Highlight);
}

namespace
{
	void CollectJournalRows(UWorld* LiveWorld, TArray<USolidJournal::FRow>& Rows)
	{
		USolidGameState* State = nullptr;
		if (LiveWorld)
		{
			if (const ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
			{
				State = GameMode->GetConfiguration();
			}
		}
		if (!State)
		{
			State = NewObject<USolidGameState>();
		}
		if (State->bJournalFromProxy)
		{
			State->GetJournal()->CollectRows(State->JournalEntries, Rows);
		}
		else
		{
			State->GetJournal()->CollectRows(Rows);
		}
	}

	bool SameJournalRows(const TArray<USolidJournal::FRow>& Left, const TArray<USolidJournal::FRow>& Right)
	{
		if (Left.Num() != Right.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < Left.Num(); ++Index)
		{
			if (Left[Index].Kind != Right[Index].Kind
				|| Left[Index].Stamp != Right[Index].Stamp
				|| Left[Index].Text != Right[Index].Text)
			{
				return false;
			}
		}
		return true;
	}
}

void FSolidUiManager::ShowJournal(UWorld* LiveWorld)
{
	if (!Journal.IsValid())
	{
		return;
	}
	if (LiveWorld)
	{
		if (USolidGameInstance* Game = LiveWorld->GetGameInstance<USolidGameInstance>())
		{
			Game->RequestJournal();
		}
	}

	TArray<USolidJournal::FRow> Rows;
	CollectJournalRows(LiveWorld, Rows);
	Journal->SetRows(Rows);
	Show(LiveWorld, *Journal);
}

void FSolidUiManager::ShowCompanyChoice(UWorld* LiveWorld)
{
	if (!CompanySelect.IsValid())
	{
		return;
	}

	TArray<FSolidCompanyListRow> Rows;
	if (LiveWorld)
	{
		if (USolidGameInstance* Game = LiveWorld->GetGameInstance<USolidGameInstance>())
		{
			const int32 Count = Game->CompanyChoiceCount();
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Rows.Add(Game->CompanyChoiceRow(Index));
			}
		}
	}
	CompanySelect->SetRows(Rows);
	Show(LiveWorld, *CompanySelect);
}

namespace
{
	bool SameCompanyRows(const TArray<FSolidCompanyListRow>& Left, const TArray<FSolidCompanyListRow>& Right)
	{
		if (Left.Num() != Right.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < Left.Num(); ++Index)
		{
			if (Left[Index].CompanyName != Right[Index].CompanyName
				|| Left[Index].PlayerTitle != Right[Index].PlayerTitle
				|| Left[Index].CaptainLocation != Right[Index].CaptainLocation
				|| Left[Index].Modified != Right[Index].Modified)
			{
				return false;
			}
		}
		return true;
	}

	void CollectCompanyRows(UWorld* LiveWorld, TArray<FSolidCompanyListRow>& Rows)
	{
		Rows.Reset();
		if (!LiveWorld)
		{
			return;
		}
		if (USolidGameInstance* Game = LiveWorld->GetGameInstance<USolidGameInstance>())
		{
			const int32 Count = Game->CompanyChoiceCount();
			for (int32 Index = 0; Index < Count; ++Index)
			{
				Rows.Add(Game->CompanyChoiceRow(Index));
			}
		}
	}
}

void FSolidUiManager::RefreshCompanyChoice(UWorld* LiveWorld)
{
	if (!CompanySelect.IsValid() || Panel != CompanySelect.Get() || !CompanySelect->IsOpen())
	{
		return;
	}

	TArray<FSolidCompanyListRow> Rows;
	CollectCompanyRows(LiveWorld, Rows);
	if (SameCompanyRows(CompanySelect->GetRows(), Rows))
	{
		return;
	}

	TSharedPtr<SWidget> OldWidget = Widget;
	CompanySelect->SetRows(Rows);
	Widget = CompanySelect->GetWidget();
	ReplaceShownWidget(LiveWorld, OldWidget);
}

void FSolidUiManager::UpdateCompanyChoice(UWorld* LiveWorld)
{
	USolidGameInstance* Game = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	if (Game && Game->IsCompanyChoiceOpen())
	{
		if (!CompanySelect.IsValid() || !CompanySelect->IsOpen())
		{
			ShowCompanyChoice(LiveWorld);
		}
		else
		{
			RefreshCompanyChoice(LiveWorld);
		}
		return;
	}
	if (CompanySelect.IsValid() && CompanySelect->IsOpen())
	{
		Hide();
	}
}

bool FSolidUiManager::ConfirmCompanyChoice()
{
	if (!CompanySelect.IsValid() || !CompanySelect->IsOpen() || !CompanySelect->IsButtonFocused())
	{
		return false;
	}
	if (CompanySelect->GetButton() == ESolidCompanySelectButton::Quit)
	{
		UWorld* LiveWorld = World.Get();
		APlayerController* Player = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr;
		SolidExit::Perform(LiveWorld, Player);
		return true;
	}
	UWorld* LiveWorld = World.Get();
	USolidGameInstance* Game = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	if (!Game)
	{
		return false;
	}
	if (CompanySelect->GetButton() == ESolidCompanySelectButton::New)
	{
		Game->StartNewCompany();
		Hide();
		return true;
	}
	if (CompanySelect->HasCompany())
	{
		Game->ConfirmCompanyChoice(CompanySelect->GetIndex());
		Hide();
		return true;
	}
	return false;
}

bool FSolidUiManager::ClickCompanyChoice(const float X, const float Y)
{
	if (!CompanySelect.IsValid() || !CompanySelect->IsOpen())
	{
		return false;
	}
	const bool bChosen = CompanySelect->TakeChosen();
	const bool bButton = SelectCompanyAt(X, Y);
	if (bChosen || bButton)
	{
		ConfirmCompanyChoice();
	}
	return true;
}

void FSolidUiManager::RefreshJournal(UWorld* LiveWorld)
{
	if (!Journal.IsValid() || Panel != Journal.Get() || !Journal->IsOpen())
	{
		return;
	}

	TArray<USolidJournal::FRow> Rows;
	CollectJournalRows(LiveWorld, Rows);
	if (SameJournalRows(Journal->GetRows(), Rows))
	{
		return;
	}

	TSharedPtr<SWidget> OldWidget = Widget;
	Journal->SetRows(Rows);
	Widget = Journal->GetWidget();
	ReplaceShownWidget(LiveWorld, OldWidget);
}

void FSolidUiManager::ShowMessage(UWorld* LiveWorld, const TCHAR* MessageId, const TCHAR* Text)
{
	if (!MessagePopup.IsValid())
	{
		return;
	}
	Hide();
	MessagePopup->Show(MessageId, Text);
	if (!MessagePopup->IsOpen())
	{
		return;
	}
	Panel = MessagePopup.Get();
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

void FSolidUiManager::Show(UWorld* LiveWorld, FSolidUiPanel& ShownPanel)
{
	Hide();
	Panel = &ShownPanel;
	Panel->Open();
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

bool FSolidUiManager::SelectMainMenuAt(const float X, const float Y)
{
	if (!MainMenu.IsValid() || !MainMenu->IsOpen())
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
	return MainMenu->SelectAt(Absolute.X, Absolute.Y);
}

bool FSolidUiManager::SelectConfirmationAt(const float X, const float Y)
{
	if (!Confirmation.IsValid() || !Confirmation->IsOpen())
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
	return Confirmation->SelectAt(Absolute.X, Absolute.Y);
}

bool FSolidUiManager::SelectPortalAt(const float X, const float Y)
{
	if (!Portal.IsValid() || !Portal->IsOpen())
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
	return Portal->SelectAt(Absolute.X, Absolute.Y);
}

bool FSolidUiManager::SelectFurnishingAt(const float X, const float Y)
{
	if (!FurnishingColumn.IsValid() || !FurnishingColumn->IsOpen())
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
	return FurnishingColumn->SelectAt(Absolute.X, Absolute.Y);
}

bool FSolidUiManager::SelectCompanyAt(const float X, const float Y)
{
	if (!CompanySelect.IsValid() || !CompanySelect->IsOpen())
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
	return CompanySelect->SelectAt(Absolute.X, Absolute.Y);
}

bool FSolidUiManager::SelectOptionWithText(const FString& Text)
{
	if (!Panel || !Panel->IsOpen())
	{
		return false;
	}
	return Panel->SelectOptionWithText(Text);
}

bool FSolidUiManager::Move(const int32 Delta)
{
	if (!IsOverlaid())
	{
		return false;
	}
	if (CompanySelect.IsValid() && CompanySelect->IsOpen())
	{
		CompanySelect->Move(Delta);
		return true;
	}
	if (Confirmation.IsValid() && Confirmation->IsOpen())
	{
		Confirmation->Move(Delta);
		return true;
	}
	Panel->Move(Delta);
	return true;
}

bool FSolidUiManager::MoveGroup(const int32 Delta)
{
	if (!IsOverlaid())
	{
		return false;
	}
	if (CompanySelect.IsValid() && CompanySelect->IsOpen())
	{
		CompanySelect->MoveGroup(Delta);
	}
	return true;
}

bool FSolidUiManager::TakeMenuAction(UWorld* LiveWorld, const ESolidMainMenuAction Action)
{
	if (Action == ESolidMainMenuAction::ShowCredits)
	{
		ShowCredits(LiveWorld);
		return true;
	}
	if (Action == ESolidMainMenuAction::Quit)
	{
		ShowConfirmation(LiveWorld, SolidExit::Prompt());
		return true;
	}
	if (Action == ESolidMainMenuAction::OpenPortal)
	{
		ShowPortal(LiveWorld);
		return true;
	}
	if (Action == ESolidMainMenuAction::ShowJournal)
	{
		ShowJournal(LiveWorld);
		return true;
	}
	return false;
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
	FString ClosedMessageId;
	const bool bClosingMessage = MessagePopup.IsValid() && Panel == MessagePopup.Get() && MessagePopup->IsOpen();
	if (bClosingMessage)
	{
		ClosedMessageId = MessagePopup->GetId();
	}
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
	if (bClosingMessage && !ClosedMessageId.IsEmpty() && LiveWorld)
	{
		if (ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->NoteMessageClosed(*ClosedMessageId);
		}
	}
}
