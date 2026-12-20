#include "HUD/SolidHudHost.h"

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
