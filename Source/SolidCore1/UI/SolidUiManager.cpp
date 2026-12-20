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

void FSolidUiManager::UpdateCompanyChoice(UWorld* LiveWorld)
{
	USolidGameInstance* Game = LiveWorld ? LiveWorld->GetGameInstance<USolidGameInstance>() : nullptr;
	if (Game && Game->IsCompanyChoiceOpen())
	{
		if (!CompanySelect.IsValid() || !CompanySelect->IsOpen())
		{
			CompanySelect->LoadRows(LiveWorld);
			Show(LiveWorld, *CompanySelect);
		}
		else
		{
			if (CompanySelect->RefreshRows(LiveWorld))
			{
				RefreshShownWidget(LiveWorld);
			}
		}
		return;
	}
	if (CompanySelect.IsValid() && CompanySelect->IsOpen())
	{
		Hide();
	}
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
	return Panel->SelectAt(Absolute.X, Absolute.Y);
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
	if (!IsOverlaid() || !Panel)
	{
		return false;
	}
	Panel->Move(Delta);
	return true;
}

bool FSolidUiManager::MoveGroup(const int32 Delta)
{
	if (!IsOverlaid() || !Panel)
	{
		return false;
	}
	Panel->MoveGroup(Delta);
	return true;
}

bool FSolidUiManager::TakeMenuAction(UWorld* LiveWorld, const ESolidMainMenuAction Action)
{
	if (Action == ESolidMainMenuAction::ShowCredits)
	{
		Show(LiveWorld, *Credits);
		return true;
	}
	if (Action == ESolidMainMenuAction::Quit)
	{
		Confirmation->Open(SolidExit::Prompt());
		Show(LiveWorld, *Confirmation);
		return true;
	}
	if (Action == ESolidMainMenuAction::OpenPortal)
	{
		Portal->SetIndex(0);
		Show(LiveWorld, *Portal);
		return true;
	}
	if (Action == ESolidMainMenuAction::ShowJournal)
	{
		Journal->LoadRows(LiveWorld);
		Show(LiveWorld, *Journal);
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
