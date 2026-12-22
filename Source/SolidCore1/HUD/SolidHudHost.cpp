#include "HUD/SolidHudHost.h"

#include "BattlePlans/SolidBattlePlan.h"
#include "Company/SolidSquad.h"
#include "HUD/SolidBattlePlanChip.h"
#include "HUD/SolidDebugChip.h"
#include "HUD/SolidSightChip.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"

ESlateVisibility USolidHudHost::HudVisibility()
{
	return ESlateVisibility::HitTestInvisible;
}

void USolidHudHost::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
	}
}

void USolidHudHost::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(HudVisibility());
}

void USolidHudHost::EnsureSightChip()
{
	if (SightChip || !WidgetTree)
	{
		return;
	}

	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Root)
	{
		return;
	}

	SightChip = CreateWidget<USolidSightChip>(this, USolidSightChip::StaticClass());
	if (!SightChip)
	{
		return;
	}

	if (UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(SightChip))
	{
		CanvasSlot->SetAnchors(FAnchors(1.f, 0.f, 1.f, 0.f));
		CanvasSlot->SetAlignment(FVector2D(1.f, 0.f));
		CanvasSlot->SetPosition(FVector2D(-16.f, 16.f));
		CanvasSlot->SetAutoSize(true);
	}
	SightChip->SetVisibility(USolidSightChip::HudVisibility());
}

void USolidHudHost::SetSightChipVisible(const bool bVisible)
{
	if (bVisible)
	{
		EnsureSightChip();
	}
	if (!SightChip)
	{
		return;
	}

	SightChip->SetVisibility(bVisible ? USolidSightChip::HudVisibility() : ESlateVisibility::Collapsed);
}

void USolidHudHost::EnsureBattlePlanChip()
{
	if (BattlePlanChip || !WidgetTree)
	{
		return;
	}

	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Root)
	{
		return;
	}

	BattlePlanChip = CreateWidget<USolidBattlePlanChip>(this, USolidBattlePlanChip::StaticClass());
	if (!BattlePlanChip)
	{
		return;
	}

	BattlePlanSlot = Root->AddChildToCanvas(BattlePlanChip);
	if (BattlePlanSlot)
	{
		BattlePlanSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		BattlePlanSlot->SetAlignment(FVector2D(0.f, 0.f));
		BattlePlanSlot->SetAutoSize(true);
	}
	BattlePlanChip->SetVisibility(USolidBattlePlanChip::HudVisibility());
}

void USolidHudHost::SetBattlePlanChip(
	const USolidSquad* Squad,
	const float BelowTech,
	const bool bHudHidden,
	const bool bInStronghold)
{
	const bool bShow = !bHudHidden
		&& SolidBattlePlanList::IsShown(Squad ? Squad->GetAssignedCount() : 0, bInStronghold);
	if (bShow)
	{
		EnsureBattlePlanChip();
	}
	if (!BattlePlanChip)
	{
		return;
	}

	if (bShow)
	{
		BattlePlanChip->Refresh(Squad);
		if (BattlePlanSlot)
		{
			BattlePlanSlot->SetPosition(FVector2D(10.f, BelowTech + 7.f));
		}
	}
	BattlePlanChip->SetVisibility(bShow ? USolidBattlePlanChip::HudVisibility() : ESlateVisibility::Collapsed);
}

void USolidHudHost::EnsureDebugChip()
{
	if (DebugChip || !WidgetTree)
	{
		return;
	}

	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Root)
	{
		return;
	}

	DebugChip = CreateWidget<USolidDebugChip>(this, USolidDebugChip::StaticClass());
	if (!DebugChip)
	{
		return;
	}

	if (UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(DebugChip))
	{
		CanvasSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
		CanvasSlot->SetAlignment(FVector2D(0.f, 0.f));
		CanvasSlot->SetPosition(FVector2D(10.f, 9.f));
		CanvasSlot->SetAutoSize(true);
	}
	DebugChip->SetVisibility(USolidDebugChip::HudVisibility());
}

float USolidHudHost::SetDebugChip(const TArray<FString>& Lines, const bool bVisible)
{
	if (bVisible)
	{
		EnsureDebugChip();
	}
	if (!DebugChip)
	{
		return 12.f;
	}

	if (bVisible)
	{
		DebugChip->Refresh(Lines);
		DebugChip->ForceLayoutPrepass();
		float Height = DebugChip->GetDesiredSize().Y;
		if (Height <= 0.f)
		{
			Height = static_cast<float>(Lines.Num()) * 16.f + 6.f;
		}
		DebugChip->SetVisibility(USolidDebugChip::HudVisibility());
		return 9.f + Height;
	}

	DebugChip->SetVisibility(ESlateVisibility::Collapsed);
	return 12.f;
}
