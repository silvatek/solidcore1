#include "SolidHUD.h"
#include "Strongholds/SolidNameSigns.h"
#include "HUD/SolidHudTheme.h"
#include "HUD/SolidPointer.h"
#include "SolidBuildId.h"
#include "Menus/SolidCharacterEditor.h"
#include "SolidBodyParams.h"
#include "Menus/SolidMessagePopup.h"
#include "Menus/SolidCompanySelect.h"
#include "Inventory/SolidInventory.h"
#include "Inventory/SolidStorage.h"
#include "Strongholds/Furnishings/SolidStrongholdFurniture.h"
#include "Journal/SolidJournal.h"
#include "Combat/SolidBattlePanel.h"
#include "Combat/SolidBattle.h"
#include "Menus/SolidMainMenu.h"
#include "Menus/SolidMenuPointer.h"
#include "Company/SolidSquadBuilder.h"
#include "Menus/SolidExit.h"
#include "Menus/SolidPortal.h"
#include "SolidCharacter.h"
#include "SolidSight.h"
#include "SolidGameMode.h"
#include "SolidGameInstance.h"
#include "Playthrough/SolidAutoPlaythrough.h"
#include "SolidGameState.h"
#include "SolidPlayerController.h"
#include "Company/SolidCompanionCharacter.h"
#include "BattlePlans/SolidBattlePlan.h"
#include "Company/SolidSquad.h"
#include "Company/SolidSquadDrill.h"
#include "Terrain/SolidTerrainMap.h"
#include "Terrain/SolidTerrainStreamer.h"
#include "Terrain/SolidBiome.h"
#include "Terrain/SolidQuadSplit.h"
#include "GameFramework/GameModeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInterface.h"
#include "Fonts/CompositeFont.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/StyleDefaults.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Misc/Paths.h"

namespace SolidHUDPrivate
{
	static void FillRect(
		UCanvas* Canvas,
		const float X,
		const float Y,
		const float W,
		const float H,
		const FLinearColor& Color)
	{
		if (!Canvas || W <= 0.f || H <= 0.f)
		{
			return;
		}
		FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Color);
		Tile.BlendMode = SE_BLEND_Opaque;
		Canvas->DrawItem(Tile);
	}

	/** Dark oak board, bronze binding, brighter bosses on the corners. */
	static void DrawOakFrame(
		UCanvas* Canvas,
		const float X,
		const float Y,
		const float W,
		const float H,
		const SolidHudTheme::FFrame& Frame)
	{
		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		float InnerW = 0.f;
		float InnerH = 0.f;
		if (!SolidHudTheme::InnerSize(W, H, Frame, InnerW, InnerH))
		{
			FillRect(Canvas, X, Y, W, H, Palette.Fill);
			return;
		}

		FillRect(Canvas, X, Y, W, H, Palette.Bronze);
		const float Inset1 = Frame.Outer;
		FillRect(Canvas, X + Inset1, Y + Inset1, W - Inset1 * 2.f, H - Inset1 * 2.f, Palette.Recess);
		const float Inset2 = Inset1 + Frame.Gap;
		FillRect(Canvas, X + Inset2, Y + Inset2, W - Inset2 * 2.f, H - Inset2 * 2.f, Palette.Bronze);
		FillRect(Canvas, X + Inset2 + Frame.Inner, Y + Inset2 + Frame.Inner, InnerW, InnerH, Palette.Fill);

		const float Corner = FMath::Min(Frame.Corner, FMath::Min(W, H) * 0.5f);
		FillRect(Canvas, X, Y, Corner, Corner, Palette.BronzeBright);
		FillRect(Canvas, X + W - Corner, Y, Corner, Corner, Palette.BronzeBright);
		FillRect(Canvas, X, Y + H - Corner, Corner, Corner, Palette.BronzeBright);
		FillRect(Canvas, X + W - Corner, Y + H - Corner, Corner, Corner, Palette.BronzeBright);
	}

	static void DrawPointerTriangle(
		UCanvas* Canvas,
		const SolidPointer::FTriangle& Screen,
		const FLinearColor& Color)
	{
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
			FillRect(Canvas, Left, static_cast<float>(Row), FMath::Max(1.f, Right - Left), 1.f, Color);
		}
	}

	static void DrawPointerLayer(
		UCanvas* Canvas,
		const FVector2D& Hotspot,
		const FLinearColor& Color)
	{
		for (int32 Index = 0; Index < SolidPointer::TriangleCount; ++Index)
		{
			DrawPointerTriangle(
				Canvas,
				SolidPointer::Place(SolidPointer::Triangle(Index), Hotspot),
				Color);
		}
	}

	/** Bronze arrow. The tip is the hotspot. Drawn last so it sits on the panels. */
	static void DrawPointer(UCanvas* Canvas, const FVector2D& Hotspot)
	{
		if (!Canvas)
		{
			return;
		}
		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		FVector2D Rim[SolidPointer::OutlineOffsetCount];
		SolidPointer::OutlineOffsets(SolidPointer::OutlinePad, Rim);
		for (const FVector2D& Offset : Rim)
		{
			DrawPointerLayer(Canvas, Hotspot + Offset, Palette.Recess);
		}
		FVector2D Edge[SolidPointer::OutlineOffsetCount];
		SolidPointer::OutlineOffsets(SolidPointer::EdgePad, Edge);
		for (const FVector2D& Offset : Edge)
		{
			DrawPointerLayer(Canvas, Hotspot + Offset, Palette.Bronze);
		}
		DrawPointerLayer(Canvas, Hotspot, Palette.BronzeBright);
	}

	static SolidMenuPointer::FRow DrawButton(
		UCanvas* Canvas,
		UFont* Font,
		const FString& Label,
		const float X,
		const float Y,
		const float W,
		const float H,
		const bool bSelected,
		const bool bGrow);

	static void DrawCenteredPopup(
		UCanvas* Canvas,
		const TArray<FString>& Lines,
		const float LineGap,
		const FString& ButtonLabel = FString(),
		SolidMenuPointer::FRow* OutButton = nullptr,
		const FString& SecondButtonLabel = FString(),
		SolidMenuPointer::FRow* OutSecondButton = nullptr,
		const float TextScale = 1.f)
	{
		if (!Canvas || Lines.Num() == 0)
		{
			return;
		}

		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		if (!Font && GEngine)
		{
			Font = GEngine->GetSmallFont();
		}

		const float Scale = TextScale > 0.f ? TextScale : 1.f;
		float MaxWidth = 0.f;
		float LineHeight = 18.f * Scale;
		for (const FString& Line : Lines)
		{
			float W = 0.f;
			float H = 0.f;
			if (Font)
			{
				Canvas->StrLen(Font, Line.IsEmpty() ? TEXT(" ") : Line, W, H);
			}
			else
			{
				W = static_cast<float>(FMath::Max(Line.Len(), 1) * 8);
				H = 18.f;
			}
			MaxWidth = FMath::Max(MaxWidth, W * Scale);
			LineHeight = FMath::Max(LineHeight, H * Scale);
		}

		const float BoxPad = 22.f;
		const bool bButton = !ButtonLabel.IsEmpty();
		const bool bSecondButton = bButton && !SecondButtonLabel.IsEmpty();
		const float ButtonH = 36.f;
		const float ButtonGap = 16.f;
		float ButtonW = 96.f;
		float SecondButtonW = 96.f;
		if (bButton && Font)
		{
			float TextW = 0.f;
			float TextH = 0.f;
			Canvas->StrLen(Font, ButtonLabel, TextW, TextH);
			ButtonW = FMath::Max(96.f, TextW + 48.f);
			if (bSecondButton)
			{
				Canvas->StrLen(Font, SecondButtonLabel, TextW, TextH);
				SecondButtonW = FMath::Max(96.f, TextW + 48.f);
			}
		}
		const float ButtonsW = bSecondButton ? (ButtonW + ButtonGap + SecondButtonW) : ButtonW;
		const float BlockHeight = Lines.Num() * LineHeight + (Lines.Num() - 1) * LineGap;
		const float Footer = bButton ? (ButtonGap + ButtonH) : 0.f;
		const float BoxW = FMath::Max(MaxWidth, bButton ? ButtonsW : 0.f) + BoxPad * 2.f;
		const float BoxH = BlockHeight + BoxPad * 2.f + Footer;
		const float BoxX = (Canvas->SizeX - BoxW) * 0.5f;
		const float BoxY = (Canvas->SizeY - BoxH) * 0.5f;

		FCanvasTileItem Dim(
			FVector2D(0.f, 0.f),
			FVector2D(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY)),
			FLinearColor(0.f, 0.f, 0.f, 0.72f));
		Dim.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Dim);

		DrawOakFrame(Canvas, BoxX, BoxY, BoxW, BoxH, SolidHudTheme::MenuFrame());

		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		float Y = BoxY + BoxPad;
		for (int32 Index = 0; Index < Lines.Num(); ++Index)
		{
			const FString& Line = Lines[Index];
			FLinearColor Color = Palette.Ink;
			if (Index == 0)
			{
				Color = Palette.Title;
			}
			else if (Line.StartsWith(TEXT("Fab assets")) || Line.StartsWith(TEXT("SolidCore1"))
				|| Line.StartsWith(TEXT("F10")))
			{
				Color = Palette.Hint;
			}

			if (Index == 0 && !Line.IsEmpty())
			{
				const float RuleInset = SolidHudTheme::BandThickness(SolidHudTheme::MenuFrame()) + 18.f;
				FillRect(
					Canvas,
					BoxX + RuleInset,
					Y + LineHeight + LineGap * 0.35f,
					FMath::Max(0.f, BoxW - RuleInset * 2.f),
					2.f,
					Palette.Bronze);
			}

			if (!Line.IsEmpty())
			{
				FCanvasTextItem TextItem(FVector2D(BoxX + BoxPad, Y), FText::FromString(Line), Font, Color);
				TextItem.Scale = FVector2D(Scale, Scale);
				TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
				Canvas->DrawItem(TextItem);
			}
			Y += LineHeight + LineGap;
		}

		if (bButton)
		{
			const float ButtonY = BoxY + BoxH - BoxPad - ButtonH;
			float ButtonX = BoxX + (BoxW - ButtonsW) * 0.5f;
			const SolidMenuPointer::FRow Row = DrawButton(
				Canvas, Font, ButtonLabel, ButtonX, ButtonY, ButtonW, ButtonH, true, bSecondButton);
			if (OutButton)
			{
				*OutButton = Row;
			}
			if (bSecondButton)
			{
				ButtonX += ButtonW + ButtonGap;
				const SolidMenuPointer::FRow Second = DrawButton(
					Canvas, Font, SecondButtonLabel, ButtonX, ButtonY, SecondButtonW, ButtonH, false, true);
				if (OutSecondButton)
				{
					*OutSecondButton = Second;
				}
			}
		}
	}

	/** Draw a top-left text block. Returns Y just below the block (including padding). */
	static float DrawLines(
		UCanvas* Canvas,
		UFont* Font,
		const TArray<FString>& Lines,
		const FLinearColor& TextColor,
		float StartY = 12.f)
	{
		if (!Canvas || Lines.Num() == 0)
		{
			return StartY;
		}

		const float PadX = 16.f;
		const float LineGap = 2.f;
		const float BoxPad = 6.f;

		float MaxWidth = 0.f;
		float LineHeight = 14.f;
		for (const FString& Line : Lines)
		{
			float W = 0.f;
			float H = 0.f;
			if (Font)
			{
				Canvas->StrLen(Font, Line, W, H);
			}
			else
			{
				W = static_cast<float>(Line.Len() * 8);
				H = 14.f;
			}
			MaxWidth = FMath::Max(MaxWidth, W);
			LineHeight = FMath::Max(LineHeight, H);
		}

		const float BlockHeight = Lines.Num() * LineHeight + (Lines.Num() - 1) * LineGap;
		FCanvasTileItem Background(
			FVector2D(PadX - BoxPad, StartY - BoxPad * 0.5f),
			FVector2D(MaxWidth + BoxPad * 2.f, BlockHeight + BoxPad),
			FLinearColor(0.f, 0.f, 0.f, 0.55f));
		Background.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Background);

		float Y = StartY;
		for (const FString& Line : Lines)
		{
			FCanvasTextItem TextItem(FVector2D(PadX, Y), FText::FromString(Line), Font, TextColor);
			TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f));
			Canvas->DrawItem(TextItem);
			Y += LineHeight + LineGap;
		}

		return Y + BoxPad;
	}

	static FString FormatBattlePlanSlotLine(const int32 SlotIndex, const FSolidBattlePlan* Plan)
	{
		const int32 KeyNumber = SlotIndex + 1;
		if (Plan)
		{
			return FString::Printf(TEXT("F%d  %s"), KeyNumber, *Plan->Name);
		}
		return FString::Printf(TEXT("F%d  —"), KeyNumber);
	}

	/** Battle-plan slot list under the tech HUD. Returns Y below the panel. */
	static float DrawBattlePlansPanel(
		UCanvas* Canvas,
		UFont* Font,
		const USolidSquad* Squad,
		const float StartY)
	{
		if (!Canvas || !SolidBattlePlanList::IsShown(Squad ? Squad->GetAssignedCount() : 0))
		{
			return StartY;
		}

		const float PadX = 16.f;
		const float LineGap = 2.f;
		const SolidHudTheme::FFrame Frame = SolidHudTheme::HudFrame();
		const float BoxPad = FMath::Max(14.f, SolidHudTheme::BandThickness(Frame) + 8.f);
		const float GapAbove = 10.f;
		const float PanelTop = StartY + GapAbove;

		const int32 ActiveSlot = Squad ? Squad->GetActiveAssignedSlot() : INDEX_NONE;
		const int32 SlotCount = SolidBattleFormationSlots::MaxAssignedBattlePlans;

		TArray<FString> SlotLines;
		SlotLines.Reserve(SlotCount + 1);
		SlotLines.Add(TEXT("Battle Plans"));
		for (int32 Slot = 0; Slot < SlotCount; ++Slot)
		{
			const FSolidBattlePlan* Plan = Squad ? Squad->GetAssignedBattlePlan(Slot) : nullptr;
			SlotLines.Add(FormatBattlePlanSlotLine(Slot, Plan));
		}

		// Proportional fonts: don't prefix strings. Draw marker and body at fixed X.
		float MarkerWidth = 10.f;
		float LineHeight = 14.f;
		float BodyMaxWidth = 0.f;
		if (Font)
		{
			float MarkerH = 0.f;
			Canvas->StrLen(Font, TEXT(">"), MarkerWidth, MarkerH);
			LineHeight = FMath::Max(LineHeight, MarkerH);
		}
		const float MarkerGap = 6.f;
		const float BodyX = PadX + MarkerWidth + MarkerGap;

		for (const FString& Line : SlotLines)
		{
			float W = 0.f;
			float H = 0.f;
			if (Font)
			{
				Canvas->StrLen(Font, Line, W, H);
			}
			else
			{
				W = static_cast<float>(Line.Len() * 8);
				H = 14.f;
			}
			BodyMaxWidth = FMath::Max(BodyMaxWidth, W);
			LineHeight = FMath::Max(LineHeight, H);
		}

		const float ContentWidth = (BodyX - PadX) + BodyMaxWidth;
		const float BlockHeight = SlotLines.Num() * LineHeight + (SlotLines.Num() - 1) * LineGap;
		const float BoxX = PadX - BoxPad;
		const float BoxY = PanelTop - BoxPad * 0.5f;
		const float BoxW = ContentWidth + BoxPad * 2.f;
		const float BoxH = BlockHeight + BoxPad;
		DrawOakFrame(Canvas, BoxX, BoxY, BoxW, BoxH, Frame);

		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		const FLinearColor TitleColor = Palette.Title;
		const FLinearColor ActiveColor = Palette.Title;
		const FLinearColor FilledColor = Palette.Ink;
		const FLinearColor EmptyColor = Palette.Hint;

		float Y = PanelTop;
		for (int32 LineIndex = 0; LineIndex < SlotLines.Num(); ++LineIndex)
		{
			const bool bTitle = (LineIndex == 0);
			const int32 Slot = LineIndex - 1;
			const bool bActive = !bTitle && Squad && Slot == ActiveSlot
				&& Squad->GetAssignedBattlePlan(Slot) != nullptr;
			const bool bFilled = !bTitle && Squad && Squad->GetAssignedBattlePlan(Slot) != nullptr;

			FLinearColor Color = TitleColor;
			if (!bTitle)
			{
				Color = bActive ? ActiveColor : (bFilled ? FilledColor : EmptyColor);
			}

			if (bActive)
			{
				const float Band = SolidHudTheme::BandThickness(Frame);
				FCanvasTileItem Highlight(
					FVector2D(BoxX + Band + 3.f, Y - 1.f),
					FVector2D(FMath::Max(0.f, BoxW - (Band + 3.f) * 2.f), LineHeight + 2.f),
					FLinearColor(Palette.Bronze.R, Palette.Bronze.G, Palette.Bronze.B, 0.35f));
				Highlight.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Highlight);

				FCanvasTextItem MarkerItem(
					FVector2D(PadX, Y), FText::FromString(TEXT(">")), Font, ActiveColor);
				MarkerItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f));
				Canvas->DrawItem(MarkerItem);
			}

			FCanvasTextItem TextItem(
				FVector2D(BodyX, Y), FText::FromString(SlotLines[LineIndex]), Font, Color);
			TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f));
			Canvas->DrawItem(TextItem);
			Y += LineHeight + LineGap;
		}

		return Y + BoxPad;
	}

	/** Roboto has no emoji, so the marker uses Segoe UI Emoji when that file is present. */
	static FSlateFontInfo SightMarkerFont()
	{
		static TSharedPtr<const FCompositeFont> EmojiFont;
		if (!EmojiFont.IsValid())
		{
			const FString SystemRoot = FPlatformMisc::GetEnvironmentVariable(TEXT("SystemRoot"));
			const FString FontPath = FPaths::Combine(SystemRoot, TEXT("Fonts"), TEXT("seguiemj.ttf"));
			if (!SystemRoot.IsEmpty() && FPaths::FileExists(FontPath))
			{
				const TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
				FTypefaceEntry& Entry = Composite->DefaultTypeface.Fonts.AddDefaulted_GetRef();
				Entry.Name = FName(TEXT("Regular"));
				Entry.Font = FFontData(FontPath, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
				EmojiFont = Composite;
			}
		}

		FSlateFontInfo Font = EmojiFont.IsValid()
			? FSlateFontInfo(EmojiFont.ToSharedRef(), 28.f, FName(TEXT("Regular")))
			: FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 28);
		return Font;
	}

	static const FSlateBrush* SightMarkerBrush()
	{
		const SolidHudTheme::FSightMarkerChip Chip = SolidHudTheme::SightMarkerChip();
		static const FSlateRoundedBoxBrush Brush(Chip.Fill, Chip.CornerRadius);
		return &Brush;
	}

	static const FSlateBrush* FalconPlusBrush()
	{
		const SolidHudTheme::FFalconPlus Plus = SolidHudTheme::FalconPlus();
		static const FSlateRoundedBoxBrush Brush(Plus.Fill, Plus.CornerRadius);
		return &Brush;
	}

	static TSharedRef<SWidget> FalconPlusMark()
	{
		const SolidHudTheme::FFalconPlus Plus = SolidHudTheme::FalconPlus();
		const FSlateBrush* Bar = FalconPlusBrush();
		return SNew(SBox)
			.WidthOverride(Plus.Span)
			.HeightOverride(Plus.Span)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					SNew(SBox)
					.WidthOverride(Plus.Span)
					.HeightOverride(Plus.Thickness)
					[
						SNew(SImage)
						.Image(Bar)
						.ColorAndOpacity(Plus.Fill)
					]
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					SNew(SBox)
					.WidthOverride(Plus.Thickness)
					.HeightOverride(Plus.Span)
					[
						SNew(SImage)
						.Image(Bar)
						.ColorAndOpacity(Plus.Fill)
					]
				]
			];
	}

	class SEagleGlobeMark : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SEagleGlobeMark)
		{
		}
		SLATE_END_ARGS()

		void Construct(const FArguments&)
		{
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			const float Size = SolidHudTheme::EagleGlobe().Size;
			return FVector2D(Size, Size);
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
			const SolidHudTheme::FEagleGlobe Globe = SolidHudTheme::EagleGlobe();
			const FVector2D Local = AllottedGeometry.GetLocalSize();
			const float Side = FMath::Min(Local.X, Local.Y);
			const FVector2D Center(Local.X * 0.5f, Local.Y * 0.5f);
			const float Radius = Side * 0.5f;
			const FPaintGeometry Paint = AllottedGeometry.ToPaintGeometry();
			auto DrawRing = [&](const float Rx, const float Ry)
			{
				TArray<FVector2D> Points;
				const int32 Segs = 32;
				Points.Reserve(Segs + 1);
				for (int32 Index = 0; Index <= Segs; ++Index)
				{
					const float Angle = (2.f * PI * static_cast<float>(Index)) / static_cast<float>(Segs);
					Points.Add(FVector2D(
						Center.X + Rx * FMath::Cos(Angle),
						Center.Y + Ry * FMath::Sin(Angle)));
				}
				FSlateDrawElement::MakeLines(
					OutDrawElements,
					LayerId,
					Paint,
					Points,
					ESlateDrawEffect::None,
					Globe.Meridian,
					true,
					Globe.Line);
			};
			const float Rim = FMath::Max(Radius - Globe.Line * 0.5f, 1.f);
			DrawRing(Rim, Rim);
			DrawRing(Rim * 0.42f, Rim);
			DrawRing(Rim, Rim * 0.42f);
			TArray<FVector2D> Equator;
			Equator.Add(FVector2D(Center.X - Rim, Center.Y));
			Equator.Add(FVector2D(Center.X + Rim, Center.Y));
			FSlateDrawElement::MakeLines(
				OutDrawElements,
				LayerId,
				Paint,
				Equator,
				ESlateDrawEffect::None,
				Globe.Meridian,
				true,
				Globe.Line);
			return LayerId;
		}
	};

	/** Bronze arrow above a viewport panel. The HUD canvas sits under that panel. */
	class SHudPointer : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SHudPointer)
		{
		}
		SLATE_END_ARGS()

		void Construct(const FArguments&)
		{
			SetVisibility(EVisibility::HitTestInvisible);
		}

		void SetPointer(const FVector2D& InHotspot, const bool bInShown)
		{
			Hotspot = InHotspot;
			bShown = bInShown;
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
			if (!bShown)
			{
				return LayerId;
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
		FVector2D Hotspot = FVector2D::ZeroVector;
		bool bShown = false;
	};

	static TMap<ASolidHUD*, TSharedPtr<SWidget>> SightIndicators;
	static TMap<ASolidHUD*, TSharedPtr<SHudPointer>> PointerMarks;
	static TMap<ASolidHUD*, TArray<SolidMenuPointer::FRow>> ChoicePointerRows;

	static void ForgetChoicePointerRows(ASolidHUD* HUD)
	{
		ChoicePointerRows.Remove(HUD);
	}

	static void DrawChoicePopup(
		UCanvas* Canvas,
		const FString& Title,
		const TArray<FString>& ChoiceLabels,
		const int32 SelectedIndex,
		TArray<SolidMenuPointer::FRow>& OutRows,
		const TArray<bool>* ChoiceEnabled = nullptr)
	{
		OutRows.Reset();
		if (!Canvas)
		{
			return;
		}

		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		if (!Font && GEngine)
		{
			Font = GEngine->GetSmallFont();
		}

		TArray<FString> Lines;
		Lines.Add(Title);
		Lines.Add(TEXT(""));
		for (int32 Index = 0; Index < ChoiceLabels.Num(); ++Index)
		{
			const TCHAR* Marker = (Index == SelectedIndex) ? TEXT(">") : TEXT(" ");
			Lines.Add(FString::Printf(TEXT("%s  %d  %s"), Marker, Index + 1, *ChoiceLabels[Index]));
		}
		Lines.Add(TEXT(""));
		Lines.Add(FString::Printf(
			TEXT("1-%d, click, Up/Down, Enter, Esc / F10"),
			FMath::Max(ChoiceLabels.Num(), 1)));

		float MaxWidth = 0.f;
		float LineHeight = SolidMenuPointer::FallbackLineHeight;
		for (const FString& Line : Lines)
		{
			float W = 0.f;
			float H = 0.f;
			if (Font)
			{
				Canvas->StrLen(Font, Line.IsEmpty() ? TEXT(" ") : Line, W, H);
			}
			else
			{
				W = static_cast<float>(FMath::Max(Line.Len(), 1) * 8);
				H = SolidMenuPointer::FallbackLineHeight;
			}
			MaxWidth = FMath::Max(MaxWidth, W);
			LineHeight = FMath::Max(LineHeight, H);
		}

		SolidMenuPointer::FMetrics Metrics;
		Metrics.CanvasW = static_cast<float>(Canvas->SizeX);
		Metrics.CanvasH = static_cast<float>(Canvas->SizeY);
		Metrics.ContentW = MaxWidth;
		Metrics.LineHeight = LineHeight;
		Metrics.ChoiceCount = ChoiceLabels.Num();
		float BoxX = 0.f;
		float BoxY = 0.f;
		float BoxW = 0.f;
		float BoxH = 0.f;
		SolidMenuPointer::PanelBox(Metrics, BoxX, BoxY, BoxW, BoxH);
		SolidMenuPointer::ChoiceRows(Metrics, OutRows);
		(void)BoxH;

		FCanvasTileItem Dim(
			FVector2D(0.f, 0.f),
			FVector2D(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY)),
			FLinearColor(0.f, 0.f, 0.f, 0.72f));
		Dim.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Dim);

		DrawOakFrame(Canvas, BoxX, BoxY, BoxW, BoxH, SolidHudTheme::MenuFrame());

		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		for (int32 Index = 0; Index < Lines.Num(); ++Index)
		{
			const FString& Line = Lines[Index];
			const float Y = SolidMenuPointer::LineY(BoxY, Metrics, Index);
			const int32 ChoiceIndex = Index - SolidMenuPointer::LeadingLines;
			const bool bChoiceLine = ChoiceIndex >= 0 && ChoiceIndex < ChoiceLabels.Num();
			const bool bChoiceEnabled = !bChoiceLine
				|| !ChoiceEnabled
				|| !ChoiceEnabled->IsValidIndex(ChoiceIndex)
				|| (*ChoiceEnabled)[ChoiceIndex];
			FLinearColor Color = Palette.Ink;
			if (!bChoiceEnabled)
			{
				Color = FLinearColor(Palette.Ink.R, Palette.Ink.G, Palette.Ink.B, 0.4f);
			}
			else if (Index == 0 || Line.StartsWith(TEXT(">")))
			{
				Color = Palette.Title;
			}
			else if (Line.StartsWith(TEXT("1")))
			{
				Color = Palette.Hint;
			}

			if (Index == 0 && !Line.IsEmpty())
			{
				const float RuleInset = SolidHudTheme::BandThickness(SolidHudTheme::MenuFrame()) + 18.f;
				FillRect(
					Canvas,
					BoxX + RuleInset,
					Y + LineHeight + Metrics.LineGap * 0.35f,
					FMath::Max(0.f, BoxW - RuleInset * 2.f),
					2.f,
					Palette.Bronze);
			}

			if (!Line.IsEmpty())
			{
				FCanvasTextItem TextItem(FVector2D(BoxX + Metrics.BoxPad, Y), FText::FromString(Line), Font, Color);
				TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
				Canvas->DrawItem(TextItem);
			}
		}
	}

	/** The confirmation button. A highlighted one is bronze and can grow. The other is the dark face. */
	static SolidMenuPointer::FRow DrawButton(
		UCanvas* Canvas,
		UFont* Font,
		const FString& Label,
		const float X,
		const float Y,
		const float W,
		const float H,
		const bool bSelected,
		const bool bGrow)
	{
		const float Outset = (bSelected && bGrow) ? 6.f : 0.f;
		const float DrawX = X - Outset;
		const float DrawY = Y - Outset;
		const float DrawW = W + Outset * 2.f;
		const float DrawH = H + Outset * 2.f;
		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		FillRect(
			Canvas,
			DrawX,
			DrawY,
			DrawW,
			DrawH,
			bSelected ? Palette.Bronze : Palette.Recess);

		float TextW = 0.f;
		float TextH = SolidMenuPointer::FallbackLineHeight;
		if (Font && Canvas)
		{
			Canvas->StrLen(Font, Label.IsEmpty() ? TEXT(" ") : Label, TextW, TextH);
		}
		else
		{
			TextW = static_cast<float>(FMath::Max(Label.Len(), 1) * 8);
		}
		if (Font)
		{
			FCanvasTextItem LabelItem(
				FVector2D(DrawX + (DrawW - TextW) * 0.5f, DrawY + (DrawH - TextH) * 0.5f),
				FText::FromString(Label),
				Font,
				bSelected ? Palette.Fill : Palette.Ink);
			LabelItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(LabelItem);
		}

		SolidMenuPointer::FRow Row;
		Row.X = DrawX;
		Row.Y = DrawY;
		Row.W = DrawW;
		Row.H = DrawH;
		return Row;
	}

	/** Message, then OK and Cancel. The highlighted button is the bronze one. */
	static void DrawConfirmation(
		UCanvas* Canvas,
		const FString& Message,
		const ESolidConfirmationButton Selected,
		TArray<SolidMenuPointer::FRow>& OutRows)
	{
		OutRows.Reset();
		if (!Canvas)
		{
			return;
		}

		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		if (!Font && GEngine)
		{
			Font = GEngine->GetSmallFont();
		}

		auto Measure = [&](const FString& Text, float& OutW, float& OutH)
		{
			OutW = 0.f;
			OutH = SolidMenuPointer::FallbackLineHeight;
			if (Font)
			{
				Canvas->StrLen(Font, Text.IsEmpty() ? TEXT(" ") : Text, OutW, OutH);
			}
			else
			{
				OutW = static_cast<float>(FMath::Max(Text.Len(), 1) * 8);
			}
		};

		const FString OkLabel(FSolidConfirmation::Label(ESolidConfirmationButton::Ok));
		const FString CancelLabel(FSolidConfirmation::Label(ESolidConfirmationButton::Cancel));
		float MessageW = 0.f;
		float MessageH = 0.f;
		float OkW = 0.f;
		float OkH = 0.f;
		float CancelW = 0.f;
		float CancelH = 0.f;
		Measure(Message, MessageW, MessageH);
		Measure(OkLabel, OkW, OkH);
		Measure(CancelLabel, CancelW, CancelH);

		const float LineH = FMath::Max3(MessageH, OkH, CancelH);
		const float ButtonPadX = 28.f;
		const float ButtonPadY = 10.f;
		const float ButtonGap = 18.f;
		const float ButtonH = LineH + ButtonPadY * 2.f;
		const float OkButtonW = FMath::Max(OkW + ButtonPadX * 2.f, 96.f);
		const float CancelButtonW = FMath::Max(CancelW + ButtonPadX * 2.f, 96.f);
		const float ButtonsW = OkButtonW + ButtonGap + CancelButtonW;
		const float ContentW = FMath::Max(MessageW, ButtonsW);
		const float Pad = 28.f;
		const float SectionGap = 22.f;
		const float BoxW = ContentW + Pad * 2.f;
		const float BoxH = Pad + LineH + SectionGap + ButtonH + Pad;
		const float BoxX = (static_cast<float>(Canvas->SizeX) - BoxW) * 0.5f;
		const float BoxY = (static_cast<float>(Canvas->SizeY) - BoxH) * 0.5f;

		FCanvasTileItem Dim(
			FVector2D(0.f, 0.f),
			FVector2D(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY)),
			FLinearColor(0.f, 0.f, 0.f, 0.72f));
		Dim.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Dim);

		DrawOakFrame(Canvas, BoxX, BoxY, BoxW, BoxH, SolidHudTheme::MenuFrame());
		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();

		if (!Message.IsEmpty())
		{
			FCanvasTextItem MessageItem(
				FVector2D(BoxX + (BoxW - MessageW) * 0.5f, BoxY + Pad),
				FText::FromString(Message),
				Font,
				Palette.Title);
			MessageItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(MessageItem);
		}

		const float ButtonY = BoxY + Pad + LineH + SectionGap;
		const FString* Labels[] = { &OkLabel, &CancelLabel };
		const float Widths[] = { OkButtonW, CancelButtonW };
		float X = BoxX + (BoxW - ButtonsW) * 0.5f;
		for (int32 Index = 0; Index < FSolidConfirmation::ButtonCount; ++Index)
		{
			const bool bSelected = static_cast<int32>(Selected) == Index;
			const SolidMenuPointer::FRow Row = DrawButton(
				Canvas,
				Font,
				*Labels[Index],
				X,
				ButtonY,
				Widths[Index],
				ButtonH,
				bSelected,
				true);
			OutRows.Add(Row);
			X += Widths[Index] + ButtonGap;
		}
	}

	/** Select company. Column titles sit over the company fields. The option numbers have none. */
	static void DrawCompanyTable(
		UCanvas* Canvas,
		const int32 SelectedIndex,
		const bool bOkLit,
		const bool bNewLit,
		const bool bQuitLit,
		const TArray<FSolidCompanyListRow>& Rows,
		TArray<SolidMenuPointer::FRow>& OutRows)
	{
		OutRows.Reset();
		if (!Canvas)
		{
			return;
		}

		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		if (!Font && GEngine)
		{
			Font = GEngine->GetSmallFont();
		}

		auto Measure = [Canvas, Font](const FString& Sample) -> float
		{
			if (Sample.IsEmpty())
			{
				return 0.f;
			}
			if (!Font)
			{
				return static_cast<float>(Sample.Len() * 8);
			}
			float W = 0.f;
			float H = 0.f;
			Canvas->StrLen(Font, Sample, W, H);
			return W;
		};

		constexpr float ColumnGap = 28.f;
		const float NumberW = Measure(TEXT(">  8")) + ColumnGap;
		float ColumnW[USolidGameInstance::CompanyColumnCount] = {};
		float LineHeight = SolidMenuPointer::FallbackLineHeight;
		if (Font)
		{
			float W = 0.f;
			Canvas->StrLen(Font, TEXT(" "), W, LineHeight);
		}
		for (int32 Column = 0; Column < USolidGameInstance::CompanyColumnCount; ++Column)
		{
			ColumnW[Column] = Measure(USolidGameInstance::CompanyColumnTitle(Column));
		}
		for (const FSolidCompanyListRow& Row : Rows)
		{
			const FString* Cells[] = {
				&Row.CompanyName, &Row.PlayerTitle, &Row.CaptainLocation, &Row.Modified };
			for (int32 Column = 0; Column < USolidGameInstance::CompanyColumnCount; ++Column)
			{
				ColumnW[Column] = FMath::Max(ColumnW[Column], Measure(*Cells[Column]));
			}
		}
		const float ButtonH = 36.f;
		const float ButtonGap = 16.f;
		float OkW = 96.f;
		float NewW = 96.f;
		float QuitW = 96.f;
		if (Font)
		{
			float TextW = 0.f;
			float TextH = 0.f;
			Canvas->StrLen(Font, FSolidCompanySelect::OkLabel, TextW, TextH);
			OkW = FMath::Max(96.f, TextW + 48.f);
			Canvas->StrLen(Font, FSolidCompanySelect::NewLabel, TextW, TextH);
			NewW = FMath::Max(96.f, TextW + 48.f);
			Canvas->StrLen(Font, FSolidCompanySelect::QuitLabel, TextW, TextH);
			QuitW = FMath::Max(96.f, TextW + 48.f);
		}
		const float ButtonsW = OkW + NewW + QuitW + ButtonGap * 2.f;
		float ColumnsW = 0.f;
		for (int32 Column = 0; Column < USolidGameInstance::CompanyColumnCount; ++Column)
		{
			ColumnsW += ColumnW[Column];
			if (Column + 1 < USolidGameInstance::CompanyColumnCount)
			{
				ColumnsW += ColumnGap;
			}
		}

		const FString Hint = FString::Printf(
			TEXT("1-%d, click, Up/Down, Left/Right, Enter"),
			FMath::Max(Rows.Num(), 1));
		const float ContentW = FMath::Max(
			FMath::Max(NumberW + ColumnsW, ButtonsW),
			FMath::Max(Measure(TEXT("Select company")), Measure(Hint)));

		SolidMenuPointer::FMetrics Metrics;
		Metrics.CanvasW = static_cast<float>(Canvas->SizeX);
		Metrics.CanvasH = static_cast<float>(Canvas->SizeY);
		Metrics.ContentW = ContentW;
		Metrics.LineHeight = LineHeight;
		Metrics.ChoiceCount = Rows.Num();
		float BoxX = 0.f;
		float BoxY = 0.f;
		float BoxW = 0.f;
		float BoxH = 0.f;
		SolidMenuPointer::PanelBox(Metrics, BoxX, BoxY, BoxW, BoxH);
		SolidMenuPointer::ChoiceRows(Metrics, OutRows);
		const float BoxShift = (ButtonGap + ButtonH) * 0.5f;
		BoxH += ButtonGap + ButtonH;
		BoxY = (Metrics.CanvasH - BoxH) * 0.5f;
		for (SolidMenuPointer::FRow& Row : OutRows)
		{
			Row.Y -= BoxShift;
		}
		OutRows.SetNum(Rows.Num() + FSolidCompanySelect::ButtonCount);

		FCanvasTileItem Dim(
			FVector2D(0.f, 0.f),
			FVector2D(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY)),
			FLinearColor(0.f, 0.f, 0.f, 0.72f));
		Dim.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Dim);
		DrawOakFrame(Canvas, BoxX, BoxY, BoxW, BoxH, SolidHudTheme::MenuFrame());

		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		const float TextX = BoxX + Metrics.BoxPad;
		auto DrawAt = [&](const float X, const float Y, const FString& Text, const FLinearColor& Color)
		{
			if (Text.IsEmpty() || !Font)
			{
				return;
			}
			FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), Font, Color);
			Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(Item);
		};

		const float TitleY = SolidMenuPointer::LineY(BoxY, Metrics, 0);
		DrawAt(TextX, TitleY, TEXT("Select company"), Palette.Title);
		const float RuleInset = SolidHudTheme::BandThickness(SolidHudTheme::MenuFrame()) + 18.f;
		FillRect(
			Canvas,
			BoxX + RuleInset,
			TitleY + LineHeight + Metrics.LineGap * 0.35f,
			FMath::Max(0.f, BoxW - RuleInset * 2.f),
			2.f,
			Palette.Bronze);

		const float HeaderY = SolidMenuPointer::LineY(BoxY, Metrics, 1);
		float ColumnX = TextX + NumberW;
		for (int32 Column = 0; Column < USolidGameInstance::CompanyColumnCount; ++Column)
		{
			DrawAt(ColumnX, HeaderY, USolidGameInstance::CompanyColumnTitle(Column), Palette.Title);
			ColumnX += ColumnW[Column] + ColumnGap;
		}

		for (int32 Index = 0; Index < Rows.Num(); ++Index)
		{
			const float Y = SolidMenuPointer::LineY(BoxY, Metrics, SolidMenuPointer::LeadingLines + Index);
			const bool bSelected = Index == SelectedIndex;
			const FLinearColor Color = bSelected ? Palette.Title : Palette.Ink;
			const TCHAR* Marker = bSelected ? TEXT(">") : TEXT(" ");
			DrawAt(TextX, Y, FString::Printf(TEXT("%s  %d"), Marker, Index + 1), Color);
			const FSolidCompanyListRow& Row = Rows[Index];
			const FString* Cells[] = {
				&Row.CompanyName, &Row.PlayerTitle, &Row.CaptainLocation, &Row.Modified };
			ColumnX = TextX + NumberW;
			for (int32 Column = 0; Column < USolidGameInstance::CompanyColumnCount; ++Column)
			{
				DrawAt(ColumnX, Y, *Cells[Column], Color);
				ColumnX += ColumnW[Column] + ColumnGap;
			}
		}

		const float HintY = SolidMenuPointer::LineY(
			BoxY, Metrics, SolidMenuPointer::LeadingLines + Rows.Num() + 1);
		DrawAt(TextX, HintY, Hint, Palette.Hint);

		const float ButtonY = BoxY + BoxH - Metrics.BoxPad - ButtonH;
		float ButtonX = BoxX + (BoxW - ButtonsW) * 0.5f;
		auto PaintCompanyButton = [&](const int32 HitIndex, const float W, const TCHAR* Label, const bool bLit)
		{
			const SolidMenuPointer::FRow Drawn = DrawButton(Canvas, Font, Label, ButtonX, ButtonY, W, ButtonH, bLit, true);
			OutRows[HitIndex] = Drawn;
			ButtonX += W + ButtonGap;
		};
		PaintCompanyButton(Rows.Num(), OkW, FSolidCompanySelect::OkLabel, bOkLit);
		PaintCompanyButton(Rows.Num() + 1, NewW, FSolidCompanySelect::NewLabel, bNewLit);
		PaintCompanyButton(Rows.Num() + 2, QuitW, FSolidCompanySelect::QuitLabel, bQuitLit);
	}

	/** Large journal board. Time and the entry are separate columns. The close hint stays at the bottom. */
	static void DrawJournalBoard(UCanvas* Canvas, const TArray<USolidJournal::FRow>& Rows)
	{
		if (!Canvas || Rows.Num() == 0)
		{
			return;
		}

		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		if (!Font && GEngine)
		{
			Font = GEngine->GetSmallFont();
		}

		float StampWidth = 0.f;
		float LineHeight = 18.f;
		float TitleW = 0.f;
		float TitleH = 18.f;
		FString TitleText(USolidJournal::Title);
		auto Measure = [Canvas, Font](const FString& Sample) -> float
		{
			if (Sample.IsEmpty())
			{
				return 0.f;
			}
			if (!Font)
			{
				return static_cast<float>(Sample.Len() * 8);
			}
			float W = 0.f;
			float H = 0.f;
			Canvas->StrLen(Font, Sample, W, H);
			return W;
		};
		for (const USolidJournal::FRow& Row : Rows)
		{
			if (Row.Kind == USolidJournal::ERowKind::Title)
			{
				if (!Row.Text.IsEmpty())
				{
					TitleText = Row.Text;
				}
				continue;
			}

			float StampW = 0.f;
			float StampH = 0.f;
			if (Font)
			{
				if (!Row.Stamp.IsEmpty())
				{
					Canvas->StrLen(Font, Row.Stamp, StampW, StampH);
				}
				float TextW = 0.f;
				float TextH = 0.f;
				Canvas->StrLen(Font, TEXT(" "), TextW, TextH);
				LineHeight = FMath::Max(LineHeight, TextH);
			}
			else
			{
				StampW = static_cast<float>(Row.Stamp.Len() * 8);
				StampH = 18.f;
			}
			StampWidth = FMath::Max(StampWidth, StampW);
			LineHeight = FMath::Max(LineHeight, StampH);
		}
		if (Font)
		{
			Canvas->StrLen(Font, TitleText, TitleW, TitleH);
		}
		else
		{
			TitleW = static_cast<float>(TitleText.Len() * 8);
			TitleH = 18.f;
		}

		const float ViewW = static_cast<float>(Canvas->SizeX);
		const float ViewH = static_cast<float>(Canvas->SizeY);
		const float ColumnSpan = StampWidth > 0.f ? StampWidth + USolidJournal::ColumnGap : 0.f;
		float BoardW = 0.f;
		float BoardH = 0.f;
		USolidJournal::BoardSize(ViewW, ViewH, 0.f, 0.f, BoardW, BoardH);
		const float TextMax = FMath::Max(1.f, BoardW - USolidJournal::BoardPad * 2.f - ColumnSpan);

		struct FPaintRow
		{
			const USolidJournal::FRow* Source = nullptr;
			TArray<FString> Lines;
		};
		TArray<FPaintRow> Painted;
		int32 FlowLines = 0;
		for (const USolidJournal::FRow& Row : Rows)
		{
			if (Row.Kind == USolidJournal::ERowKind::Title || Row.Kind == USolidJournal::ERowKind::Hint)
			{
				continue;
			}
			FPaintRow Paint;
			Paint.Source = &Row;
			USolidJournal::WrapText(Row.Text, TextMax, Measure, Paint.Lines);
			FlowLines += FMath::Max(Paint.Lines.Num(), 1);
			Painted.Add(MoveTemp(Paint));
		}
		const float ContentH = static_cast<float>(FlowLines) * (LineHeight + USolidJournal::LineGap) + LineHeight;
		USolidJournal::BoardSize(ViewW, ViewH, 0.f, ContentH, BoardW, BoardH);

		const float BoxX = (static_cast<float>(Canvas->SizeX) - BoardW) * 0.5f;
		const float BoxY = (static_cast<float>(Canvas->SizeY) - BoardH) * 0.5f;

		FCanvasTileItem Dim(
			FVector2D(0.f, 0.f),
			FVector2D(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY)),
			FLinearColor(0.f, 0.f, 0.f, 0.72f));
		Dim.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Dim);

		const SolidHudTheme::FFrame Frame = SolidHudTheme::MenuFrame();
		DrawOakFrame(Canvas, BoxX, BoxY, BoardW, BoardH, Frame);

		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		const float Band = SolidHudTheme::BandThickness(Frame);
		const USolidJournal::FTitlePlate Plate = USolidJournal::TitlePlate(BoxX, BoxY, BoardW, TitleW, TitleH, Band);
		FillRect(Canvas, Plate.X, Plate.Y, Plate.W, Plate.H, Palette.Bronze);
		if (!TitleText.IsEmpty())
		{
			const float NameX = Plate.X + (Plate.W - TitleW) * 0.5f;
			const float NameY = Plate.Y + (Plate.H - TitleH) * 0.5f;
			FCanvasTextItem NameItem(FVector2D(NameX, NameY), FText::FromString(TitleText), Font, Palette.Title);
			NameItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(NameItem);
		}

		const float OriginX = BoxX + USolidJournal::BoardPad;
		const USolidJournal::FColumns Columns = USolidJournal::Columns(OriginX, StampWidth);
		const float HintY = BoxY + BoardH - USolidJournal::BoardPad - LineHeight;
		float Y = BoxY + USolidJournal::BoardPad;

		for (const FPaintRow& Paint : Painted)
		{
			const USolidJournal::FRow& Row = *Paint.Source;
			const bool bHeading = Row.Kind == USolidJournal::ERowKind::Heading;
			const FLinearColor Color = bHeading ? Palette.Title : Palette.Ink;
			const int32 LineCount = FMath::Max(Paint.Lines.Num(), 1);
			for (int32 LineIndex = 0; LineIndex < LineCount; ++LineIndex)
			{
				// Leave the close hint. A scrollbar will cover lines that do not fit.
				if (Y + LineHeight > HintY)
				{
					break;
				}

				if (LineIndex == 0 && !Row.Stamp.IsEmpty())
				{
					FCanvasTextItem StampItem(
						FVector2D(Columns.StampX, Y), FText::FromString(Row.Stamp), Font, Color);
					StampItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
					Canvas->DrawItem(StampItem);
				}
				if (Paint.Lines.IsValidIndex(LineIndex) && !Paint.Lines[LineIndex].IsEmpty())
				{
					FCanvasTextItem TextItem(
						FVector2D(Columns.TextX, Y),
						FText::FromString(Paint.Lines[LineIndex]),
						Font,
						Color);
					TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
					Canvas->DrawItem(TextItem);
				}

				if (bHeading && LineIndex + 1 == LineCount)
				{
					const float RuleInset = Band + 18.f;
					FillRect(
						Canvas,
						BoxX + RuleInset,
						Y + LineHeight + USolidJournal::LineGap * 0.35f,
						FMath::Max(0.f, BoardW - RuleInset * 2.f),
						2.f,
						Palette.Bronze);
				}

				Y += LineHeight + USolidJournal::LineGap;
			}
		}

		for (const USolidJournal::FRow& Row : Rows)
		{
			if (Row.Kind != USolidJournal::ERowKind::Hint || Row.Text.IsEmpty())
			{
				continue;
			}
			FCanvasTextItem HintItem(
				FVector2D(OriginX, HintY), FText::FromString(Row.Text), Font, Palette.Hint);
			HintItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(HintItem);
			break;
		}
	}

	/** Oak board on the right. The same frame as the journal. The world stays visible around it. */
	static void DrawBattleBoard(UCanvas* Canvas, const FSolidBattle& Battle)
	{
		if (!Canvas)
		{
			return;
		}

		TArray<FSolidBattlePanel::FRow> Rows;
		FSolidBattlePanel::CollectRows(Battle, Rows);
		if (Rows.Num() == 0)
		{
			return;
		}

		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		if (!Font && GEngine)
		{
			Font = GEngine->GetSmallFont();
		}

		float StampWidth = 0.f;
		float TextWidth = 0.f;
		float LineHeight = 18.f;
		float TitleW = 0.f;
		float TitleH = 18.f;
		FString TitleText(FSolidBattlePanel::Title);
		for (const FSolidBattlePanel::FRow& Row : Rows)
		{
			if (Row.Kind == FSolidBattlePanel::EKind::Title)
			{
				if (!Row.Text.IsEmpty())
				{
					TitleText = Row.Text;
				}
				continue;
			}

			float StampW = 0.f;
			float StampH = 0.f;
			float TextW = 0.f;
			float TextH = 0.f;
			if (Font)
			{
				if (!Row.Stamp.IsEmpty())
				{
					Canvas->StrLen(Font, Row.Stamp, StampW, StampH);
				}
				Canvas->StrLen(Font, Row.Text.IsEmpty() ? TEXT(" ") : Row.Text, TextW, TextH);
			}
			else
			{
				StampW = static_cast<float>(Row.Stamp.Len() * 8);
				TextW = static_cast<float>(FMath::Max(Row.Text.Len(), 1) * 8);
				StampH = 18.f;
				TextH = 18.f;
			}
			StampWidth = FMath::Max(StampWidth, StampW);
			TextWidth = FMath::Max(TextWidth, TextW);
			LineHeight = FMath::Max(LineHeight, FMath::Max(StampH, TextH));
		}
		if (Font)
		{
			Canvas->StrLen(Font, TitleText, TitleW, TitleH);
		}
		else
		{
			TitleW = static_cast<float>(TitleText.Len() * 8);
			TitleH = 18.f;
		}

		const float ViewW = static_cast<float>(Canvas->SizeX);
		const float ViewH = static_cast<float>(Canvas->SizeY);
		const float Margin = 24.f;
		const float ColumnSpan = StampWidth > 0.f ? StampWidth + USolidJournal::ColumnGap : 0.f;
		const float ContentW = ColumnSpan + TextWidth;
		const float LineStep = LineHeight + USolidJournal::LineGap;
		const float MaxBoardW = FMath::Max(0.f, FMath::Min(ViewW * 0.42f, ViewW - Margin * 2.f));
		const float MaxBoardH = FMath::Max(0.f, ViewH - Margin * 2.f);
		const float BoardW = FMath::Min(MaxBoardW, ContentW + USolidJournal::BoardPad * 2.f);
		int32 FlowRows = 0;
		for (const FSolidBattlePanel::FRow& Row : Rows)
		{
			if (Row.Kind != FSolidBattlePanel::EKind::Title)
			{
				++FlowRows;
			}
		}
		const float WantH = static_cast<float>(FlowRows) * LineStep + USolidJournal::BoardPad * 2.f;
		const float BoardH = FMath::Min(MaxBoardH, FMath::Max(WantH, LineStep + USolidJournal::BoardPad * 2.f));
		const float BoxX = ViewW - Margin - BoardW;
		const float BoxY = Margin;

		const SolidHudTheme::FFrame Frame = SolidHudTheme::MenuFrame();
		DrawOakFrame(Canvas, BoxX, BoxY, BoardW, BoardH, Frame);

		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		const float Band = SolidHudTheme::BandThickness(Frame);
		const USolidJournal::FTitlePlate Plate = USolidJournal::TitlePlate(BoxX, BoxY, BoardW, TitleW, TitleH, Band);
		FillRect(Canvas, Plate.X, Plate.Y, Plate.W, Plate.H, Palette.Bronze);
		if (!TitleText.IsEmpty() && Font)
		{
			const float NameX = Plate.X + (Plate.W - TitleW) * 0.5f;
			const float NameY = Plate.Y + (Plate.H - TitleH) * 0.5f;
			FCanvasTextItem NameItem(FVector2D(NameX, NameY), FText::FromString(TitleText), Font, Palette.Title);
			NameItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(NameItem);
		}

		const float OriginX = BoxX + USolidJournal::BoardPad;
		const USolidJournal::FColumns Columns = USolidJournal::Columns(OriginX, StampWidth);
		const float Bottom = BoxY + BoardH - USolidJournal::BoardPad;
		float Y = BoxY + USolidJournal::BoardPad;

		int32 FirstEntry = INDEX_NONE;
		int32 EntryCount = 0;
		for (int32 Index = 0; Index < Rows.Num(); ++Index)
		{
			if (Rows[Index].Kind == FSolidBattlePanel::EKind::Entry || Rows[Index].Kind == FSolidBattlePanel::EKind::Empty)
			{
				if (FirstEntry == INDEX_NONE)
				{
					FirstEntry = Index;
				}
				++EntryCount;
			}
		}
		const float HeadingRoom = LineStep;
		const int32 Fit = FMath::Max(0, FMath::FloorToInt((Bottom - (Y + HeadingRoom)) / LineStep));
		const int32 Skip = FMath::Max(0, EntryCount - Fit);

		for (int32 Index = 0; Index < Rows.Num(); ++Index)
		{
			const FSolidBattlePanel::FRow& Row = Rows[Index];
			if (Row.Kind == FSolidBattlePanel::EKind::Title)
			{
				continue;
			}
			if (Row.Kind == FSolidBattlePanel::EKind::Entry && FirstEntry != INDEX_NONE && Index < FirstEntry + Skip)
			{
				continue;
			}
			if (Y + LineHeight > Bottom)
			{
				break;
			}

			const bool bHeading = Row.Kind == FSolidBattlePanel::EKind::Heading;
			const FLinearColor Color = bHeading ? Palette.Title : Palette.Ink;
			if (Font && !Row.Stamp.IsEmpty())
			{
				FCanvasTextItem StampItem(FVector2D(Columns.StampX, Y), FText::FromString(Row.Stamp), Font, Color);
				StampItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
				Canvas->DrawItem(StampItem);
			}
			if (Font && !Row.Text.IsEmpty())
			{
				FCanvasTextItem TextItem(FVector2D(Columns.TextX, Y), FText::FromString(Row.Text), Font, Color);
				TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
				Canvas->DrawItem(TextItem);
			}
			if (bHeading)
			{
				const float RuleInset = Band + 18.f;
				FillRect(
					Canvas,
					BoxX + RuleInset,
					Y + LineHeight + USolidJournal::LineGap * 0.35f,
					FMath::Max(0.f, BoardW - RuleInset * 2.f),
					2.f,
					Palette.Bronze);
			}
			Y += LineStep;
		}
	}

	static void DrawSlotBox(
		UCanvas* Canvas,
		const float X,
		const float Y,
		const float W,
		const float H)
	{
		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		const float Rim = 2.f;
		FillRect(Canvas, X, Y, W, H, Palette.Bronze);
		FillRect(Canvas, X + Rim, Y + Rim, FMath::Max(0.f, W - Rim * 2.f), FMath::Max(0.f, H - Rim * 2.f), Palette.Recess);
	}

	static void DrawCenteredLine(
		UCanvas* Canvas,
		UFont* Font,
		const FString& Text,
		const float BoxX,
		const float BoxY,
		const float BoxW,
		const float BoxH,
		const FLinearColor& Color)
	{
		if (!Canvas || !Font || Text.IsEmpty() || BoxW <= 0.f || BoxH <= 0.f)
		{
			return;
		}
		float TextW = 0.f;
		float TextH = 0.f;
		Canvas->StrLen(Font, Text, TextW, TextH);
		FCanvasTextItem Item(
			FVector2D(BoxX + (BoxW - TextW) * 0.5f, BoxY + (BoxH - TextH) * 0.5f),
			FText::FromString(Text),
			Font,
			Color);
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Canvas->DrawItem(Item);
	}

	/**
	 * Size on the left, type on the right, Confirm and Cancel as buttons underneath.
	 * OutRows matches Choices, so a click lands on that choice.
	 */
	static void DrawStrongholdBoard(
		UCanvas* Canvas,
		const TArray<FSolidStrongholdChoice>& Choices,
		const int32 SelectedIndex,
		const ESolidStrongholdSize PickedSize,
		const ESolidStrongholdType PickedType,
		const TArray<bool>& Enabled,
		TArray<SolidMenuPointer::FRow>& OutRows,
		const bool bConfirmFocused,
		const bool bCancelFocused,
		const bool bConfirmEnabled)
	{
		OutRows.Reset();
		OutRows.SetNum(Choices.Num() + 2);
		if (!Canvas)
		{
			return;
		}

		UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
		if (!Font && GEngine)
		{
			Font = GEngine->GetSmallFont();
		}

		auto Measure = [Canvas, Font](const FString& Sample, float& OutW, float& OutH)
		{
			OutW = 0.f;
			OutH = SolidMenuPointer::FallbackLineHeight;
			if (Sample.IsEmpty())
			{
				return;
			}
			if (!Font)
			{
				OutW = static_cast<float>(Sample.Len() * 8);
				return;
			}
			Canvas->StrLen(Font, Sample, OutW, OutH);
		};

		TArray<int32> SizeRows;
		TArray<int32> TypeRows;
		for (int32 Index = 0; Index < Choices.Num(); ++Index)
		{
			const ESolidStrongholdChoiceKind Kind = Choices[Index].Kind;
			if (Kind == ESolidStrongholdChoiceKind::Size)
			{
				SizeRows.Add(Index);
			}
			else if (Kind == ESolidStrongholdChoiceKind::Type)
			{
				TypeRows.Add(Index);
			}
		}

		auto RowLabel = [&Choices, PickedSize, PickedType](const int32 Index) -> FString
		{
			const FSolidStrongholdChoice& Choice = Choices[Index];
			if (Choice.Kind == ESolidStrongholdChoiceKind::Size)
			{
				const FString Name = SolidStronghold::SizeName(Choice.Size);
				return Choice.Size == PickedSize ? FString(TEXT("* ")) + Name : Name;
			}
			if (Choice.Kind == ESolidStrongholdChoiceKind::Type)
			{
				const FString Name = SolidStronghold::TypeName(Choice.Type);
				return Choice.Type == PickedType ? FString(TEXT("* ")) + Name : Name;
			}
			return FString();
		};

		const FString Title(TEXT("Choose a stronghold"));
		const FString SizeHeading(TEXT("Size"));
		const FString TypeHeading(TEXT("Type"));
		float TitleW = 0.f;
		float TitleH = 0.f;
		Measure(Title, TitleW, TitleH);
		float LineH = TitleH;
		float SizeCol = 0.f;
		float TypeCol = 0.f;
		float TextW = 0.f;
		float TextH = 0.f;
		Measure(SizeHeading, TextW, TextH);
		SizeCol = TextW;
		LineH = FMath::Max(LineH, TextH);
		Measure(TypeHeading, TextW, TextH);
		TypeCol = TextW;
		LineH = FMath::Max(LineH, TextH);
		for (const int32 Index : SizeRows)
		{
			Measure(RowLabel(Index), TextW, TextH);
			SizeCol = FMath::Max(SizeCol, TextW);
			LineH = FMath::Max(LineH, TextH);
		}
		for (const int32 Index : TypeRows)
		{
			Measure(RowLabel(Index), TextW, TextH);
			TypeCol = FMath::Max(TypeCol, TextW);
			LineH = FMath::Max(LineH, TextH);
		}

		const float ColGap = 48.f;
		const float RowGap = SolidMenuPointer::LineGap;
		const float Pad = SolidMenuPointer::BoxPad;
		const float ButtonGap = 20.f;
		const float ButtonPadX = 28.f;
		const float ButtonPadY = 10.f;
		const float SectionGap = 18.f;
		const float MinButtonW = 148.f;

		Measure(TEXT("Confirm"), TextW, TextH);
		const float ConfirmW = FMath::Max(MinButtonW, TextW + ButtonPadX * 2.f);
		const float ButtonH = TextH + ButtonPadY * 2.f;
		Measure(TEXT("Cancel"), TextW, TextH);
		const float CancelW = FMath::Max(MinButtonW, TextW + ButtonPadX * 2.f);

		const float ColW = FMath::Max(SizeCol, TypeCol);
		const float ListsW = ColW * 2.f + ColGap;
		const float ButtonsW = ConfirmW + ButtonGap + CancelW;
		const float ContentW = FMath::Max3(TitleW, ListsW, ButtonsW);
		const int32 ListCount = FMath::Max(SizeRows.Num(), TypeRows.Num());
		const float ListH = ListCount > 0
			? static_cast<float>(ListCount) * LineH + static_cast<float>(ListCount - 1) * RowGap
			: 0.f;
		const float ContentH = TitleH + SectionGap + LineH + SectionGap * 0.5f + ListH + SectionGap + ButtonH;
		const float BoxW = ContentW + Pad * 2.f;
		const float BoxH = ContentH + Pad * 2.f;
		const float BoxX = (static_cast<float>(Canvas->SizeX) - BoxW) * 0.5f;
		const float BoxY = (static_cast<float>(Canvas->SizeY) - BoxH) * 0.5f;

		FCanvasTileItem Dim(
			FVector2D(0.f, 0.f),
			FVector2D(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY)),
			FLinearColor(0.f, 0.f, 0.f, 0.72f));
		Dim.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Dim);
		DrawOakFrame(Canvas, BoxX, BoxY, BoxW, BoxH, SolidHudTheme::MenuFrame());

		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		const float Left = BoxX + Pad;
		const float ListsLeft = Left + (ContentW - ListsW) * 0.5f;
		const float SizeX = ListsLeft;
		const float TypeX = ListsLeft + ColW + ColGap;
		float Y = BoxY + Pad;

		auto DrawLine = [&](const FString& Text, const float X, const float TextY, const FLinearColor& Color)
		{
			if (!Font || Text.IsEmpty())
			{
				return;
			}
			FCanvasTextItem Item(FVector2D(X, TextY), FText::FromString(Text), Font, Color);
			Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(Item);
		};

		DrawLine(Title, Left, Y, Palette.Title);
		const float RuleInset = SolidHudTheme::BandThickness(SolidHudTheme::MenuFrame()) + 18.f;
		FillRect(
			Canvas,
			BoxX + RuleInset,
			Y + TitleH + 6.f,
			FMath::Max(0.f, BoxW - RuleInset * 2.f),
			2.f,
			Palette.Bronze);
		Y += TitleH + SectionGap;
		DrawLine(SizeHeading, SizeX, Y, Palette.Title);
		DrawLine(TypeHeading, TypeX, Y, Palette.Title);
		Y += LineH + SectionGap * 0.5f;

		const float Pitch = LineH + RowGap;
		auto PaintList = [&](const TArray<int32>& Rows, const float X)
		{
			for (int32 Ordinal = 0; Ordinal < Rows.Num(); ++Ordinal)
			{
				const int32 Index = Rows[Ordinal];
				const float RowY = Y + static_cast<float>(Ordinal) * Pitch;
				SolidMenuPointer::FRow& Hit = OutRows[Index];
				Hit.X = X;
				Hit.Y = RowY;
				Hit.W = ColW;
				Hit.H = Pitch;
				const bool bEnabled = !Enabled.IsValidIndex(Index) || Enabled[Index];
				const bool bPicked = Choices[Index].Kind == ESolidStrongholdChoiceKind::Size
					? Choices[Index].Size == PickedSize
					: Choices[Index].Type == PickedType;
				const bool bMarked = bEnabled && (bPicked || Index == SelectedIndex);
				if (bMarked)
				{
					FillRect(Canvas, X - 12.f, RowY, 4.f, LineH, Palette.BronzeBright);
				}
				FLinearColor Color = Palette.Ink;
				if (!bEnabled)
				{
					Color = FLinearColor(Palette.Ink.R, Palette.Ink.G, Palette.Ink.B, 0.4f);
				}
				else if (bMarked)
				{
					Color = Palette.Title;
				}
				DrawLine(RowLabel(Index), X, RowY, Color);
			}
		};
		PaintList(SizeRows, SizeX);
		PaintList(TypeRows, TypeX);

		Y += ListH + SectionGap;
		const float ButtonsLeft = Left + (ContentW - ButtonsW) * 0.5f;
		auto PaintButton = [&](const int32 HitIndex, const float X, const float W, const FString& Label, const bool bFocused, const bool bEnabled)
		{
			SolidMenuPointer::FRow& Hit = OutRows[HitIndex];
			Hit.X = X;
			Hit.Y = Y;
			Hit.W = W;
			Hit.H = ButtonH;
			const SolidMenuPointer::FRow Drawn = DrawButton(
				Canvas,
				Font,
				Label,
				X,
				Y,
				W,
				ButtonH,
				bFocused && bEnabled,
				true);
			Hit.X = Drawn.X;
			Hit.Y = Drawn.Y;
			Hit.W = Drawn.W;
			Hit.H = Drawn.H;
		};
		PaintButton(Choices.Num(), ButtonsLeft, ConfirmW, TEXT("Confirm"), bConfirmFocused, bConfirmEnabled);
		PaintButton(Choices.Num() + 1, ButtonsLeft + ConfirmW + ButtonGap, CancelW, TEXT("Cancel"), bCancelFocused, true);
	}

	/** Pack, Chest, and a worn-slot name. Centered on the width, sitting on LabelY. */
	static void DrawInventoryHeading(
		UCanvas* Canvas,
		UFont* Font,
		const FString& Text,
		const float Left,
		const float Width,
		const float LabelY,
		const FLinearColor& Color)
	{
		if (!Canvas || !Font || Text.IsEmpty() || Width <= 0.f)
		{
			return;
		}
		float TextW = 0.f;
		float TextH = 0.f;
		Canvas->StrLen(Font, Text, TextW, TextH);
		FCanvasTextItem Item(
			FVector2D(Left + (Width - TextW) * 0.5f, LabelY),
			FText::FromString(Text),
			Font,
			Color);
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Canvas->DrawItem(Item);
	}

	/** A previous or next mark, centered in its heading-row box. */
	static void DrawInventoryMark(
		UCanvas* Canvas,
		UFont* Font,
		const FString& Text,
		const float OriginX,
		const float OriginY,
		const SolidInventory::FHeadingMark& Mark,
		const FLinearColor& Color)
	{
		if (!Canvas || !Font || !Mark.bShow || Text.IsEmpty())
		{
			return;
		}
		float TextW = 0.f;
		float TextH = 0.f;
		Canvas->StrLen(Font, Text, TextW, TextH);
		FCanvasTextItem Item(
			FVector2D(
				OriginX + Mark.X + (Mark.W - TextW) * 0.5f,
				OriginY + Mark.Y + (Mark.H - TextH) * 0.5f),
			FText::FromString(Text),
			Font,
			Color);
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Canvas->DrawItem(Item);
	}

	/** Same oak board as the journal. Worn boxes follow a person. The pack is a grid on the right. */
	static void DrawInventoryBoard(
		UCanvas* Canvas,
		const SolidInventory::FPage& Page,
		const FString& ChestHeading,
		const int32 StorageCount,
		SolidInventory::FHeadingMarks& OutMarks)
	{
		OutMarks = SolidInventory::FHeadingMarks();
		if (!Canvas)
		{
			return;
		}

		UFont* TitleFont = GEngine ? GEngine->GetMediumFont() : nullptr;
		UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
		if (!TitleFont)
		{
			TitleFont = Font;
		}
		if (!Font)
		{
			Font = TitleFont;
		}

		const FString TitleText(SolidInventory::Title);
		float TitleW = static_cast<float>(TitleText.Len() * 8);
		float TitleH = 18.f;
		float LineHeight = 16.f;
		if (TitleFont)
		{
			Canvas->StrLen(TitleFont, TitleText, TitleW, TitleH);
		}
		if (Font)
		{
			float HintW = 0.f;
			Canvas->StrLen(Font, SolidInventory::CloseHint, HintW, LineHeight);
		}

		float BoardW = 0.f;
		float BoardH = 0.f;
		USolidJournal::BoardSize(
			static_cast<float>(Canvas->SizeX),
			static_cast<float>(Canvas->SizeY),
			Page.ContentW,
			Page.ContentH + LineHeight + USolidJournal::LineGap,
			BoardW,
			BoardH);

		const float BoxX = (static_cast<float>(Canvas->SizeX) - BoardW) * 0.5f;
		const float BoxY = (static_cast<float>(Canvas->SizeY) - BoardH) * 0.5f;
		const SolidInventory::FView View = SolidInventory::ContentOrigin(
			static_cast<float>(Canvas->SizeX),
			static_cast<float>(Canvas->SizeY),
			Page,
			LineHeight);

		FCanvasTileItem Dim(
			FVector2D(0.f, 0.f),
			FVector2D(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY)),
			FLinearColor(0.f, 0.f, 0.f, 0.72f));
		Dim.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Dim);

		const SolidHudTheme::FFrame Frame = SolidHudTheme::MenuFrame();
		DrawOakFrame(Canvas, BoxX, BoxY, BoardW, BoardH, Frame);

		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		const float Band = SolidHudTheme::BandThickness(Frame);
		const USolidJournal::FTitlePlate Plate = USolidJournal::TitlePlate(BoxX, BoxY, BoardW, TitleW, TitleH, Band);
		FillRect(Canvas, Plate.X, Plate.Y, Plate.W, Plate.H, Palette.Bronze);
		if (TitleFont)
		{
			const float NameX = Plate.X + (Plate.W - TitleW) * 0.5f;
			const float NameY = Plate.Y + (Plate.H - TitleH) * 0.5f;
			FCanvasTextItem NameItem(FVector2D(NameX, NameY), FText::FromString(TitleText), TitleFont, Palette.Title);
			NameItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(NameItem);
		}

		const float OriginX = View.OriginX;
		const float OriginY = View.OriginY;
		DrawInventoryHeading(
			Canvas,
			Font,
			SolidInventory::PackTitle,
			OriginX + Page.PackX,
			Page.PackGridW,
			OriginY + Page.PackLabelY,
			Palette.Title);
		if (Page.bShowChest)
		{
			DrawInventoryHeading(
				Canvas,
				Font,
				ChestHeading,
				OriginX + Page.ChestX,
				Page.ChestGridW,
				OriginY + Page.ChestLabelY,
				Palette.Title);
			/** The heading row is 22px. The slots start a gap below it, so the marks stay off the cells. */
			OutMarks = SolidInventory::HeadingMarks(
				Page.ChestX,
				Page.ChestLabelY,
				Page.ChestGridW,
				22.f,
				22.f,
				StorageCount);
			DrawInventoryMark(Canvas, Font, TEXT("<"), OriginX, OriginY, OutMarks.Previous, Palette.Title);
			DrawInventoryMark(Canvas, Font, TEXT(">"), OriginX, OriginY, OutMarks.Next, Palette.Title);
		}

		for (const SolidInventory::FBox& Slot : Page.Boxes)
		{
			const float X = OriginX + Slot.X;
			const float Y = OriginY + Slot.Y;
			DrawSlotBox(Canvas, X, Y, Slot.W, Slot.H);
			if (!Font)
			{
				continue;
			}
			if (!Slot.bPack && !Slot.bChest && !Slot.bCraft)
			{
				DrawInventoryHeading(
					Canvas,
					Font,
					Slot.Label,
					X,
					Slot.W,
					OriginY + Slot.LabelY,
					Palette.Title);
			}
			if (!Slot.Item.IsEmpty())
			{
				DrawCenteredLine(Canvas, Font, Slot.Item, X, Y, Slot.W, Slot.H, Palette.Ink);
			}
		}

		if (Page.CraftButtonW > 0.f && Page.CraftButtonH > 0.f)
		{
			DrawButton(
				Canvas,
				Font,
				SolidInventory::CraftButtonLabel,
				OriginX + Page.CraftButtonX,
				OriginY + Page.CraftButtonY,
				Page.CraftButtonW,
				Page.CraftButtonH,
				Page.bCraftEnabled,
				false);
		}

		if (Font)
		{
			const float HintY = BoxY + BoardH - USolidJournal::BoardPad - LineHeight;
			FCanvasTextItem HintItem(
				FVector2D(BoxX + USolidJournal::BoardPad, HintY),
				FText::FromString(SolidInventory::CloseHint),
				Font,
				Palette.Hint);
			HintItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Canvas->DrawItem(HintItem);
		}
	}

	static void DrawPageHeading(
		UCanvas* Canvas,
		UFont* Font,
		const FString& Text,
		const SolidSquadBuilder::FRect& Rect,
		const float OriginX,
		const float OriginY,
		const FLinearColor& Color)
	{
		if (!Canvas || !Font || Text.IsEmpty())
		{
			return;
		}
		FCanvasTextItem Item(
			FVector2D(OriginX + Rect.X, OriginY + Rect.Y),
			FText::FromString(Text),
			Font,
			Color);
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Canvas->DrawItem(Item);
	}

	static void DrawSquadThumb(
		UCanvas* Canvas,
		const bool bShow,
		const SolidSquadBuilder::FRect& Thumb,
		const float OriginX,
		const float OriginY,
		const FLinearColor& Color)
	{
		if (!Canvas || !bShow)
		{
			return;
		}
		FillRect(Canvas, OriginX + Thumb.X, OriginY + Thumb.Y, Thumb.W, Thumb.H, Color);
	}

	static void DrawSquadPage(UCanvas* Canvas, const SolidSquadBuilder::FPage& Page, const float OriginX, const float OriginY)
	{
		if (!Canvas)
		{
			return;
		}
		UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();

		DrawPageHeading(Canvas, Font, TEXT("Company"), Page.CompanyHeading, OriginX, OriginY, Palette.Title);
		DrawPageHeading(Canvas, Font, TEXT("Squad"), Page.SquadHeading, OriginX, OriginY, Palette.Title);
		DrawPageHeading(Canvas, Font, TEXT("Plans"), Page.PlansHeading, OriginX, OriginY, Palette.Title);

		for (int32 Index = 0; Index < Page.VocationChips.Num(); ++Index)
		{
			const SolidSquadBuilder::FRect& Chip = Page.VocationChips[Index];
			const float X = OriginX + Chip.X;
			const float Y = OriginY + Chip.Y;
			const bool bSelected = static_cast<int32>(Page.Vocation) == Index;
			if (bSelected)
			{
				FillRect(Canvas, X, Y, Chip.W, Chip.H, Palette.Bronze);
			}
			else
			{
				DrawSlotBox(Canvas, X, Y, Chip.W, Chip.H);
			}
			DrawCenteredLine(
				Canvas,
				Font,
				SolidSquadBuilder::VocationFilterName(static_cast<SolidSquadBuilder::EVocationFilter>(Index)),
				X,
				Y,
				Chip.W,
				Chip.H,
				bSelected ? Palette.Fill : Palette.Ink);
		}
		for (int32 Index = 0; Index < Page.FormationChips.Num(); ++Index)
		{
			const SolidSquadBuilder::FRect& Chip = Page.FormationChips[Index];
			const float X = OriginX + Chip.X;
			const float Y = OriginY + Chip.Y;
			const bool bSelected = static_cast<int32>(Page.Formation) == Index;
			if (bSelected)
			{
				FillRect(Canvas, X, Y, Chip.W, Chip.H, Palette.Bronze);
			}
			else
			{
				DrawSlotBox(Canvas, X, Y, Chip.W, Chip.H);
			}
			DrawCenteredLine(
				Canvas,
				Font,
				SolidSquadBuilder::FormationFilterName(static_cast<SolidSquadBuilder::EFormationFilter>(Index)),
				X,
				Y,
				Chip.W,
				Chip.H,
				bSelected ? Palette.Fill : Palette.Ink);
		}

		DrawSlotBox(
			Canvas,
			OriginX + Page.CompanyBox.X,
			OriginY + Page.CompanyBox.Y,
			Page.CompanyBox.W,
			Page.CompanyBox.H);
		DrawSlotBox(
			Canvas,
			OriginX + Page.SquadFrame.X,
			OriginY + Page.SquadFrame.Y,
			Page.SquadFrame.W,
			Page.SquadFrame.H);
		DrawSlotBox(
			Canvas,
			OriginX + Page.PlansBox.X,
			OriginY + Page.PlansBox.Y,
			Page.PlansBox.W,
			Page.PlansBox.H);

		for (const SolidSquadBuilder::FEntry& Row : Page.CompanyRows)
		{
			if (!Row.bVisible)
			{
				continue;
			}
			DrawCenteredLine(
				Canvas,
				Font,
				Row.Label,
				OriginX + Row.Rect.X,
				OriginY + Row.Rect.Y,
				Row.Rect.W,
				Row.Rect.H,
				Palette.Ink);
		}
		for (const SolidSquadBuilder::FEntry& Box : Page.SquadSlots)
		{
			if (!Box.bVisible)
			{
				continue;
			}
			DrawSlotBox(Canvas, OriginX + Box.Rect.X, OriginY + Box.Rect.Y, Box.Rect.W, Box.Rect.H);
			DrawCenteredLine(
				Canvas,
				Font,
				Box.Label,
				OriginX + Box.Rect.X,
				OriginY + Box.Rect.Y,
				Box.Rect.W,
				Box.Rect.H,
				Palette.Ink);
		}
		for (const SolidSquadBuilder::FEntry& Row : Page.PlanRows)
		{
			if (!Row.bVisible)
			{
				continue;
			}
			DrawCenteredLine(
				Canvas,
				Font,
				Row.Label,
				OriginX + Row.Rect.X,
				OriginY + Row.Rect.Y,
				Row.Rect.W,
				Row.Rect.H,
				Palette.Ink);
		}
		for (int32 Slot = 0; Slot < Page.Keys.Num(); ++Slot)
		{
			const SolidSquadBuilder::FEntry& Key = Page.Keys[Slot];
			const float X = OriginX + Key.Rect.X;
			const float Y = OriginY + Key.Rect.Y;
			DrawSlotBox(Canvas, X, Y, Key.Rect.W, Key.Rect.H);
			const FString Text = Key.Label.IsEmpty()
				? FString::Printf(TEXT("F%d"), Slot + 1)
				: FString::Printf(TEXT("F%d  %s"), Slot + 1, *Key.Label);
			DrawCenteredLine(Canvas, Font, Text, X, Y, Key.Rect.W, Key.Rect.H, Palette.Ink);
		}

		DrawSquadThumb(Canvas, Page.bCompanyThumb, Page.CompanyThumb, OriginX, OriginY, Palette.BronzeBright);
		DrawSquadThumb(Canvas, Page.bSquadThumb, Page.SquadThumb, OriginX, OriginY, Palette.BronzeBright);
		DrawSquadThumb(Canvas, Page.bPlansThumb, Page.PlansThumb, OriginX, OriginY, Palette.BronzeBright);

		DrawButton(
			Canvas,
			Font,
			SolidSquadBuilder::ConfirmLabel,
			OriginX + Page.Confirm.X,
			OriginY + Page.Confirm.Y,
			Page.Confirm.W,
			Page.Confirm.H,
			true,
			false);
	}

	/** Catalogue names beside the floor. Highlight is the lit row. OutRows receives each row rectangle. */
	static void DrawFurnishingBrowser(
		UCanvas* Canvas,
		UFont* Font,
		const TArray<SolidStrongholdFurniture::FItem>& Catalog,
		const int32 Highlight,
		TArray<FVector4>& OutRows)
	{
		OutRows.Reset();
		if (!Canvas || Catalog.Num() == 0)
		{
			return;
		}

		const SolidHudTheme::FFrame Frame = SolidHudTheme::HudFrame();
		const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
		const float Margin = 28.f;
		const float RowPadX = 16.f;
		const float RowPadY = 8.f;
		const float RowGap = 4.f;
		float LineH = 16.f;
		float MaxTextW = 0.f;
		for (const SolidStrongholdFurniture::FItem& Item : Catalog)
		{
			float TextW = static_cast<float>(FCString::Strlen(Item.Name) * 8);
			float TextH = 16.f;
			if (Font)
			{
				Canvas->StrLen(Font, Item.Name, TextW, TextH);
			}
			MaxTextW = FMath::Max(MaxTextW, TextW);
			LineH = FMath::Max(LineH, TextH);
		}

		const float RowH = LineH + RowPadY * 2.f;
		const float InnerW = MaxTextW + RowPadX * 2.f;
		const float InnerH = static_cast<float>(Catalog.Num()) * RowH
			+ static_cast<float>(Catalog.Num() - 1) * RowGap;
		const float Band = SolidHudTheme::BandThickness(Frame);
		const float BoxW = InnerW + Band * 2.f;
		const float BoxH = InnerH + Band * 2.f;
		const float BoxX = static_cast<float>(Canvas->SizeX) - BoxW - Margin;
		const float BoxY = (static_cast<float>(Canvas->SizeY) - BoxH) * 0.5f;
		DrawOakFrame(Canvas, BoxX, BoxY, BoxW, BoxH, Frame);

		float RowY = BoxY + Band;
		const float RowX = BoxX + Band;
		for (int32 Index = 0; Index < Catalog.Num(); ++Index)
		{
			const bool bHighlight = Index == Highlight;
			OutRows.Add(FVector4(RowX, RowY, InnerW, RowH));
			if (bHighlight)
			{
				FillRect(Canvas, RowX, RowY, InnerW, RowH, Palette.Bronze);
			}
			if (Font)
			{
				FCanvasTextItem Text(
					FVector2D(RowX + RowPadX, RowY + RowPadY),
					FText::FromString(Catalog[Index].Name),
					Font,
					bHighlight ? Palette.Title : Palette.Ink);
				Canvas->DrawItem(Text);
			}
			RowY += RowH + RowGap;
		}
	}
}

void ASolidHUD::EnsureSightIndicator()
{
	if (bSightIndicatorAdded)
	{
		return;
	}

	UWorld* World = GetWorld();
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (!Viewport)
	{
		return;
	}

	const TWeakObjectPtr<ASolidHUD> WeakHUD(this);
	const auto SightOf = [WeakHUD]()
	{
		if (ASolidHUD* HUD = WeakHUD.Get())
		{
			if (const ASolidCharacter* Captain = Cast<ASolidCharacter>(HUD->GetOwningPawn()))
			{
				return Captain->GetSight();
			}
		}
		return ESolidSight::True;
	};
	const SolidHudTheme::FSightMarkerChip Chip = SolidHudTheme::SightMarkerChip();
	const FLinearColor Ink(0.12f, 0.08f, 0.05f, 1.f);
	const TSharedRef<SWidget> Widget =
		SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 16.f, 16.f, 0.f))
		[
			SNew(SBox)
			.Visibility(EVisibility::HitTestInvisible)
			.WidthOverride(Chip.Width)
			.HeightOverride(Chip.Height)
			[
				SNew(SBorder)
				.Visibility(EVisibility::HitTestInvisible)
				.BorderImage(SolidHUDPrivate::SightMarkerBrush())
				.BorderBackgroundColor(FLinearColor::White)
				.HAlign(HAlign_Fill)
				.VAlign(VAlign_Center)
				.Padding(FMargin(6.f, 0.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(1.f)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Visibility(EVisibility::HitTestInvisible)
						.Font(SolidHUDPrivate::SightMarkerFont())
						.ColorAndOpacity(Ink)
						.Justification(ETextJustify::Center)
						.Text_Lambda([SightOf]()
						{
							return FText::FromString(SolidSight::Marker(SightOf()));
						})
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.Padding(FMargin(2.f, 0.f, 2.f, 0.f))
					[
						SNew(SOverlay)
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							SNew(SBox)
							.Visibility_Lambda([SightOf]()
							{
								return SolidSight::IsFalconSight(SightOf())
									? EVisibility::HitTestInvisible
									: EVisibility::Collapsed;
							})
							[
								SolidHUDPrivate::FalconPlusMark()
							]
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							SNew(SBox)
							.Visibility_Lambda([SightOf]()
							{
								return SolidSight::IsEagleSight(SightOf())
									? EVisibility::HitTestInvisible
									: EVisibility::Collapsed;
							})
							[
								SNew(SolidHUDPrivate::SEagleGlobeMark)
							]
						]
					]
				]
			]
		];

	Viewport->AddViewportWidgetContent(Widget, 50);
	SolidHUDPrivate::SightIndicators.Add(this, Widget);
	bSightIndicatorAdded = true;
}

void ASolidHUD::RemoveSightIndicator()
{
	TSharedPtr<SWidget> Widget;
	SolidHUDPrivate::SightIndicators.RemoveAndCopyValue(this, Widget);
	bSightIndicatorAdded = false;
	if (!Widget.IsValid())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (UGameViewportClient* Viewport = World->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
	}
}

void ASolidHUD::RemovePointerMark()
{
	TSharedPtr<SolidHUDPrivate::SHudPointer> Widget;
	SolidHUDPrivate::PointerMarks.RemoveAndCopyValue(this, Widget);
	bPointerMarkAdded = false;
	if (!Widget.IsValid())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (UGameViewportClient* Viewport = World->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
	}
}

void ASolidHUD::EnsurePointerMark()
{
	if (bPointerMarkAdded)
	{
		return;
	}

	UWorld* World = GetWorld();
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (!Viewport)
	{
		return;
	}

	const TSharedRef<SolidHUDPrivate::SHudPointer> Widget = SNew(SolidHUDPrivate::SHudPointer);
	Viewport->AddViewportWidgetContent(Widget, 100);
	SolidHUDPrivate::PointerMarks.Add(this, Widget);
	bPointerMarkAdded = true;
}

void ASolidHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemovePointerMark();
	RemoveSightIndicator();
	SolidHUDPrivate::ForgetChoicePointerRows(this);
	Super::EndPlay(EndPlayReason);
}

void ASolidHUD::SetChoicePointerRows(const TArray<SolidMenuPointer::FRow>& Rows)
{
	SolidHUDPrivate::ChoicePointerRows.Add(this, Rows);
}

bool ASolidHUD::SelectChoiceAt(const float X, const float Y)
{
	const TArray<SolidMenuPointer::FRow>* Rows = SolidHUDPrivate::ChoicePointerRows.Find(this);
	if (!Rows)
	{
		return false;
	}

	const int32 Hit = SolidMenuPointer::HitChoice(*Rows, X, Y);
	if (Hit == INDEX_NONE)
	{
		return false;
	}

	if (IsCompanyChoiceOpen())
	{
		const int32 Count = CompanySelect.GetCount();
		if (Hit >= Count && Hit < Count + FSolidCompanySelect::ButtonCount)
		{
			CompanySelect.SelectButton(static_cast<ESolidCompanySelectButton>(Hit - Count));
			return true;
		}
		SetCompanyChoiceIndex(Hit);
		return false;
	}
	if (ExitConfirm.IsOpen())
	{
		SetExitConfirmIndex(Hit);
		return true;
	}
	if (Portal.IsOpen())
	{
		SetPortalIndex(Hit);
		return true;
	}
	if (StrongholdSite.IsOpen())
	{
		const TArray<FSolidStrongholdChoice>& Choices = StrongholdSite.GetChoices();
		if (Hit == Choices.Num() || Hit == Choices.Num() + 1)
		{
			SelectStrongholdChoiceButton(Hit - Choices.Num());
			return Hit == Choices.Num() ? StrongholdSite.IsConfirm() : StrongholdSite.IsCancel();
		}
		if (!Choices.IsValidIndex(Hit) || !StrongholdSite.IsRowEnabled(Choices[Hit]))
		{
			return false;
		}
		SetStrongholdChoiceIndex(Hit);
		return true;
	}
	if (MainMenu.IsOpen())
	{
		SetMainMenuIndex(Hit);
		return true;
	}
	return false;
}

int32 ASolidHUD::FurnishingRowAt(const float X, const float Y) const
{
	for (int32 Index = 0; Index < FurnishingRowRects.Num(); ++Index)
	{
		const FVector4& Row = FurnishingRowRects[Index];
		if (X >= Row.X && Y >= Row.Y && X < Row.X + Row.Z && Y < Row.Y + Row.W)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void ASolidHUD::DrawHUD()
{
	Super::DrawHUD();
	FurnishingRowRects.Reset();
	bool bRavenSightEnabled = false;
	if (const UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			bRavenSightEnabled = GameMode->IsSightEnabled(ESolidSight::Raven);
		}
	}
	if (SolidSight::ShowsIndicator(bRavenSightEnabled, CharacterEditor.IsOpen()))
	{
		EnsureSightIndicator();
	}
	else if (bSightIndicatorAdded)
	{
		RemoveSightIndicator();
	}

	if (!Canvas)
	{
		return;
	}

	float BelowTech = 12.f;
	DebugPanelLines.Reset();
	{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("Build %s"), SOLID_BUILD_ID));
	Lines.Add(FString::Printf(TEXT("Change: %s"), SOLID_BUILD_NOTE));

	const float DeltaSeconds = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f;
	const double NowSeconds = FPlatformTime::Seconds();
	RecentFrameTimes.Add(NowSeconds);
	const double WindowStart = NowSeconds - static_cast<double>(FMath::Max(FpsAverageWindowSeconds, 0.1f));
	while (RecentFrameTimes.Num() > 0 && RecentFrameTimes[0] < WindowStart)
	{
		RecentFrameTimes.RemoveAt(0, 1, EAllowShrinking::No);
	}
	const double Elapsed = (RecentFrameTimes.Num() >= 2)
		? (RecentFrameTimes.Last() - RecentFrameTimes[0])
		: static_cast<double>(DeltaSeconds);
	const float AvgFps = (Elapsed > KINDA_SMALL_NUMBER)
		? static_cast<float>(FMath::Max(RecentFrameTimes.Num() - 1, 1)) / static_cast<float>(Elapsed)
		: 0.f;
	const float AvgMs = (AvgFps > KINDA_SMALL_NUMBER) ? (1000.f / AvgFps) : (DeltaSeconds * 1000.f);
	Lines.Add(FString::Printf(TEXT("FPS %.0f  (%.1f ms, %.1fs avg)"), AvgFps, AvgMs, FpsAverageWindowSeconds));

	APawn* Pawn = GetOwningPawn();
	ASolidTerrainStreamer* Streamer = ASolidTerrainStreamer::FindExisting(GetWorld());

	if (Pawn)
	{
		const FVector Loc = Pawn->GetActorLocation();
		float CapsuleHalf = 96.f;
		if (const ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			if (const UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
			{
				CapsuleHalf = Capsule->GetScaledCapsuleHalfHeight();
			}
		}
		const float FeetZ = Loc.Z - CapsuleHalf;
		Lines.Add(FString::Printf(TEXT("Pawn  %.0f, %.0f, %.0f  (feet Z=%.0f)"), Loc.X, Loc.Y, Loc.Z, FeetZ));

		if (Streamer)
		{
			const float LandZ = Streamer->GetHeightAt(Loc) + Streamer->CollisionHeightBias;
			const float Delta = FeetZ - LandZ;
			const FIntPoint Chunk = Streamer->GetChunkCoordAt(Loc);
			Lines.Add(FString::Printf(TEXT("Terrain Z=%.1f  feetΔ=%+.0f cm"), LandZ, Delta));
			Lines.Add(FString::Printf(
				TEXT("Chunk (%d,%d)  loaded=%d  radius=%d  amp=%.0f  freq=%.5f"),
				Chunk.X, Chunk.Y, Streamer->GetLoadedChunkCount(),
				Streamer->ViewRadiusChunks,
				Streamer->Amplitude, Streamer->FrequencyScale));

			const FSolidTerrainPoint Point = Streamer->GetTerrainPointAt(Loc);
			Lines.Add(FString::Printf(
				TEXT("Biome %s  threat=%.2f"),
				SolidBiome::Of(Point.Biome).Name(),
				Point.Threat));
			Lines.Add(FString::Printf(
				TEXT("Split %s"),
				FSolidQuadSplit::Of(FSolidQuadSplit::QuadSplit).Name()));
			if (const USolidTerrainMap* Map = Streamer->GetTerrainMap())
			{
				Lines.Add(FString::Printf(
					TEXT("Map %dx%d  spacing=%.0f  points=%d"),
					Map->GridWidth, Map->GridHeight, Map->PointSpacing, Map->GetPointCount()));
				if (Map->bIsBuilt && Map->PointSpacing > KINDA_SMALL_NUMBER)
				{
					const float FX = (Loc.X - Map->WorldMinCm.X) / Map->PointSpacing;
					const float FY = (Loc.Y - Map->WorldMinCm.Y) / Map->PointSpacing;
					const int32 TerrainX0 = FMath::Clamp(FMath::FloorToInt(FX), 0, Map->GridWidth - 1);
					const int32 TerrainY0 = FMath::Clamp(FMath::FloorToInt(FY), 0, Map->GridHeight - 1);
					const int32 TerrainX1 = FMath::Min(TerrainX0 + 1, Map->GridWidth - 1);
					const int32 TerrainY1 = FMath::Min(TerrainY0 + 1, Map->GridHeight - 1);
					const ESolidBiome Corners[4] = {
						Map->GetPoint(TerrainX0, TerrainY0).Biome,
						Map->GetPoint(TerrainX1, TerrainY0).Biome,
						Map->GetPoint(TerrainX0, TerrainY1).Biome,
						Map->GetPoint(TerrainX1, TerrainY1).Biome,
					};
					const float CentreX = Map->WorldMinCm.X + (static_cast<float>(TerrainX0) + 0.5f) * Map->PointSpacing;
					const float CentreY = Map->WorldMinCm.Y + (static_cast<float>(TerrainY0) + 0.5f) * Map->PointSpacing;
					const ESolidBiome Preferred = Map->SamplePoint(CentreX, CentreY).Biome;
					const ESolidBiome WestOfNorthWest = Map->GetPoint(TerrainX1 + 1, TerrainY1).Biome;
					const ESolidBiome SouthWestOfNorthWest = Map->GetPoint(TerrainX1 + 1, TerrainY0).Biome;
					const FSolidQuadSplit& Split = FSolidQuadSplit::Of(FSolidQuadSplit::QuadSplit);
					Lines.Add(FString::Printf(
						TEXT("Quad %s %s / %s %s  %s"),
						SolidBiome::Of(Corners[0]).Name(),
						SolidBiome::Of(Corners[1]).Name(),
						SolidBiome::Of(Corners[2]).Name(),
						SolidBiome::Of(Corners[3]).Name(),
						*Split.Description(
							Preferred,
							Corners[0], Corners[1], Corners[2], Corners[3],
							WestOfNorthWest, SouthWestOfNorthWest)));
				}
			}

			if (const UMaterialInterface* Mat = Streamer->GetActiveMaterial())
			{
				Lines.Add(FString::Printf(TEXT("Material %s"), *Mat->GetName()));
			}
			else
			{
				Lines.Add(TEXT("Material <null>"));
			}
		}
		else
		{
			Lines.Add(TEXT("Streamer <missing>"));
		}
	}
	else
	{
		Lines.Add(TEXT("Pawn <none>"));
	}

	if (APlayerCameraManager* CamMgr = PlayerOwner ? PlayerOwner->PlayerCameraManager : nullptr)
	{
		const FRotator CamRot = CamMgr->GetCameraRotation();
		const FVector CamLoc = CamMgr->GetCameraLocation();
		float ArmLen = -1.f;
		if (const ACharacter* Character = Cast<ACharacter>(Pawn))
		{
			if (const ASolidCharacter* SolidCharacter = Cast<ASolidCharacter>(Character))
			{
				if (const USpringArmComponent* Boom = SolidCharacter->GetCameraBoom())
				{
					ArmLen = Boom->TargetArmLength;
				}
			}
		}
		if (ArmLen >= 0.f)
		{
			float ZoomLen = ArmLen;
			if (const ASolidCharacter* SolidCharacter = Cast<ASolidCharacter>(Pawn))
			{
				ZoomLen = SolidCharacter->GetUserZoomArmLength();
			}
			Lines.Add(FString::Printf(
				TEXT("Cam pitch=%+.1f  Z=%.0f  arm=%.0f  zoom=%.0f"),
				CamRot.Pitch, CamLoc.Z, ArmLen, ZoomLen));
		}
		else
		{
			Lines.Add(FString::Printf(
				TEXT("Cam pitch=%+.1f  Z=%.0f"), CamRot.Pitch, CamLoc.Z));
		}
	}

	{
		int32 CompanionCount = 0;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ASolidCompanionCharacter> It(World); It; ++It)
			{
				ASolidCompanionCharacter* Companion = *It;
				if (!Companion || !Pawn || Companion->IsStagePreview())
				{
					continue;
				}
				++CompanionCount;
				const float Dist = FVector::Dist(Pawn->GetActorLocation(), Companion->GetActorLocation());
				Lines.Add(FString::Printf(
					TEXT("Companion %s  dist=%.0f cm  follow=%.0f"),
					*Companion->GetCharacterDisplayName(),
					Dist,
					Companion->FollowDistance));
			}
		}
		if (CompanionCount == 0)
		{
			Lines.Add(TEXT("Companion <none>"));
		}
	}

	if (const ASolidCharacter* Captain = Cast<ASolidCharacter>(Pawn))
	{
		if (Captain->HasClickMoveDestination())
		{
			Lines.Add(TEXT("Click  moving"));
		}
		if (Captain->IsSquadFormationDrillActive())
		{
			Lines.Add(FString::Printf(
				TEXT("Drill  leg %d/%d  %s %.2fs"),
				Captain->GetSquadFormationDrillLeg() + 1,
				SolidSquadDrill::NumLegs,
				Captain->IsSquadFormationDrillTurning() ? TEXT("turn") : TEXT("walk"),
				Captain->GetSquadFormationDrillPhaseRemaining()));
		}
	}

	DebugPanelLines = Lines;
	if (bShowDebugPanel && !CharacterEditor.IsOpen())
	{
		if (const ASolidCharacter* Captain = Cast<ASolidCharacter>(Pawn))
		{
			Lines.Add(FString::Printf(TEXT("F9  %s"), SolidSight::Label(Captain->GetSight())));
			Lines.Add(Captain->IsTrueSight() ? TEXT("WASD  Move") : TEXT("LMB  Move"));
		}
		Lines.Add(TEXT("F10  Menu"));
		Lines.Add(FString::Printf(TEXT("%s  Inventory"), SolidInventory::ToggleKeyLabel));
		Lines.Add(TEXT("F12  Debug"));
		Lines.Add(TEXT("RMB  Look"));
		UFont* DebugFont = GEngine ? GEngine->GetSmallFont() : nullptr;
		BelowTech = SolidHUDPrivate::DrawLines(Canvas, DebugFont, Lines, FLinearColor::White);
	}
	}

	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (Font)
	{
		if (const UWorld* LineWorld = GetWorld())
		{
			if (const USolidGameInstance* Instance = LineWorld->GetGameInstance<USolidGameInstance>())
			{
				if (Instance->IsAutoPlaythroughRunning())
				{
					const FString Line(FSolidAutoPlaythrough::Label());
					float TextW = 0.f;
					float TextH = 14.f;
					Canvas->StrLen(Font, Line, TextW, TextH);
					const float X = (static_cast<float>(Canvas->SizeX) - TextW) * 0.5f;
					const float Y = static_cast<float>(Canvas->SizeY) - TextH - 28.f;
					FCanvasTextItem TextItem(
						FVector2D(X, Y),
						FText::FromString(Line),
						Font,
						SolidHudTheme::OakAndBronze().Title);
					TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
					Canvas->DrawItem(TextItem);
				}
			}
		}
	}
	const USolidSquad* Squad = nullptr;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			Squad = GameMode->GetSquad();
		}
	}
	if (CharacterEditor.IsOpen())
	{
		DrawCharacterEditorPanel();
	}
	else
	{
		SolidHUDPrivate::DrawBattlePlansPanel(Canvas, Font, Squad, BelowTech);
	}

	SolidHUDPrivate::ForgetChoicePointerRows(this);
	if (IsCompanyChoiceOpen())
	{
		DrawCompanyChoice();
	}
	else if (ExitConfirm.IsOpen())
	{
		DrawExitConfirm();
	}
	else if (Portal.IsOpen())
	{
		DrawPortalPopup();
	}
	else if (StrongholdSite.IsOpen())
	{
		DrawStrongholdChoice();
	}
	else if (StrongholdName.IsOpen())
	{
		DrawStrongholdName();
	}
	else if (SquadBuilder.IsOpen())
	{
		DrawSquadBuilderPopup();
	}
	else if (Inventory.IsOpen())
	{
		DrawInventoryPopup();
	}
	else if (Journal.IsOpen())
	{
		DrawJournalPopup();
	}
	else if (MainMenu.IsOpen())
	{
		DrawMainMenuPopup();
	}
	else if (!CharacterEditor.IsOpen())
	{
		if (UWorld* BattleWorld = GetWorld())
		{
			if (const ASolidGameMode* GameMode = BattleWorld->GetAuthGameMode<ASolidGameMode>())
			{
				if (const FSolidBattle* Battle = GameMode->GetBattle())
				{
					SolidHUDPrivate::DrawBattleBoard(Canvas, *Battle);
				}
				if (GameMode->IsFurnishingBrowserOpen())
				{
					const USolidGameState* State = GameMode->GetConfiguration();
					const TArray<SolidStrongholdFurniture::FItem>& Rows =
						(State && State->FurnishingCatalog.Num() > 0)
						? State->FurnishingCatalog
						: SolidStrongholdFurniture::FurnitureCatalogue();
					SolidHUDPrivate::DrawFurnishingBrowser(
						Canvas,
						Font,
						Rows,
						GameMode->FurnishingBrowserHighlight(),
						FurnishingRowRects);
				}
			}
		}
	}

	if (MessagePopup.IsOpen())
	{
		DrawMessagePopup();
	}

	if (APlayerController* PC = GetOwningPlayerController())
	{
		float MouseX = 0.f;
		float MouseY = 0.f;
		bool bHasMouse = PC->GetMousePosition(MouseX, MouseY);
		if (!bHasMouse)
		{
			if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
			{
				FVector2D Position = FVector2D::ZeroVector;
				bHasMouse = Viewport->GetMousePosition(Position);
				MouseX = Position.X;
				MouseY = Position.Y;
			}
		}
		bool bRightDown = PC->IsInputKeyDown(EKeys::RightMouseButton);
		if (const ASolidPlayerController* SolidPC = Cast<ASolidPlayerController>(PC))
		{
			bRightDown = SolidPC->IsRightMouseHeld();
		}
		if (bPointerMarkAdded)
		{
			RemovePointerMark();
		}

		bool bUiShowing = false;
		if (UWorld* UiWorld = GetWorld())
		{
			if (const ASolidGameMode* GameMode = UiWorld->GetAuthGameMode<ASolidGameMode>())
			{
				bUiShowing = GameMode->IsUiShowing();
			}
		}
		if (!bUiShowing && SolidPointer::ShouldDraw(bHasMouse, bRightDown))
		{
			const FVector2D Hotspot(MouseX, MouseY);
			SolidHUDPrivate::DrawPointer(Canvas, Hotspot);
			const bool bShowDragName = (Inventory.IsDragging() && !Inventory.GetDragName().IsEmpty())
				|| (SquadBuilder.IsDragging() && !SquadBuilder.GetDrag().Label.IsEmpty());
			if (bShowDragName)
			{
				UFont* DragFont = GEngine ? GEngine->GetSmallFont() : nullptr;
				if (DragFont)
				{
					FCanvasTextItem DragItem(
						FVector2D(MouseX + 28.f, MouseY + 18.f),
						FText::FromString(Inventory.IsDragging() ? Inventory.GetDragName() : SquadBuilder.GetDrag().Label),
						DragFont,
						FLinearColor::White);
					DragItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
					Canvas->DrawItem(DragItem);
				}
			}
			if (CharacterEditor.IsOpen() && !SkeletonBoneTip.IsEmpty())
			{
				UFont* BoneFont = GEngine ? GEngine->GetMediumFont() : nullptr;
				if (BoneFont)
				{
					float TextW = 0.f;
					float TextH = 0.f;
					Canvas->StrLen(BoneFont, SkeletonBoneTip, TextW, TextH);
					float TipX = MouseX + 28.f;
					float TipY = MouseY + 22.f;
					if (TipX + TextW > static_cast<float>(Canvas->SizeX) - 8.f)
					{
						TipX = MouseX - TextW - 12.f;
					}
					if (TipY + TextH > static_cast<float>(Canvas->SizeY) - 8.f)
					{
						TipY = MouseY - TextH - 12.f;
					}
					FCanvasTextItem BoneItem(
						FVector2D(TipX, TipY),
						FText::FromString(SkeletonBoneTip),
						BoneFont,
						FLinearColor::Black);
					Canvas->DrawItem(BoneItem);
				}
			}
			const FString& PointerTip = CavePassageTip.IsEmpty() ? ForageTip : CavePassageTip;
			if (!PointerTip.IsEmpty())
			{
				TArray<FString> Lines;
				PointerTip.ParseIntoArrayLines(Lines);
				if (Lines.Num() == 0)
				{
					Lines.Add(PointerTip);
				}
				UFont* TipFont = GEngine ? GEngine->GetSmallFont() : nullptr;
				float TextW = 0.f;
				float LineH = 14.f;
				for (const FString& Line : Lines)
				{
					float LineW = static_cast<float>(Line.Len() * 8);
					float MeasuredH = 14.f;
					if (TipFont)
					{
						Canvas->StrLen(TipFont, Line, LineW, MeasuredH);
					}
					TextW = FMath::Max(TextW, LineW);
					LineH = FMath::Max(LineH, MeasuredH);
				}
				const float LineGap = Lines.Num() > 1 ? 2.f : 0.f;
				const float TextH = LineH * static_cast<float>(Lines.Num()) + LineGap * static_cast<float>(Lines.Num() - 1);
				const float Band = SolidHudTheme::BandThickness(SolidHudTheme::HudFrame());
				const float Pad = 6.f;
				const SolidPointer::FTipBox Box = SolidPointer::PlaceTip(
					Hotspot,
					TextW + (Band + Pad) * 2.f,
					TextH + (Band + Pad) * 2.f,
					Canvas->SizeX,
					Canvas->SizeY);
				SolidHUDPrivate::DrawOakFrame(Canvas, Box.X, Box.Y, Box.W, Box.H, SolidHudTheme::HudFrame());
				if (TipFont)
				{
					for (int32 LineIndex = 0; LineIndex < Lines.Num(); ++LineIndex)
					{
						const float LineY = Box.Y + Band + Pad + static_cast<float>(LineIndex) * (LineH + LineGap);
						FCanvasTextItem TextItem(
							FVector2D(Box.X + Band + Pad, LineY),
							FText::FromString(Lines[LineIndex]),
							TipFont,
							SolidHudTheme::OakAndBronze().Ink);
						TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
						Canvas->DrawItem(TextItem);
					}
				}
			}
		}
	}
	DrawPlayshotNote();
}

void ASolidHUD::NotePlayshotCaptured()
{
	PlayshotNoteUntilSeconds = FPlatformTime::Seconds() + 1.5;
}

void ASolidHUD::DrawPlayshotNote() const
{
	if (!Canvas || FPlatformTime::Seconds() >= PlayshotNoteUntilSeconds)
	{
		return;
	}
	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;
	if (!Font)
	{
		return;
	}
	const FString Line(TEXT("Playshot captured"));
	float TextW = 0.f;
	float TextH = 0.f;
	Canvas->StrLen(Font, Line, TextW, TextH);
	const FVector2D At((static_cast<float>(Canvas->SizeX) - TextW) * 0.5f, 16.f);
	FVector2D Rim[SolidPointer::OutlineOffsetCount];
	SolidPointer::OutlineOffsets(1.f, Rim);
	for (const FVector2D& Offset : Rim)
	{
		FCanvasTextItem Outline(At + Offset, FText::FromString(Line), Font, FLinearColor::Black);
		Canvas->DrawItem(Outline);
	}
	FCanvasTextItem Text(At, FText::FromString(Line), Font, FLinearColor::White);
	Canvas->DrawItem(Text);
}

void ASolidHUD::SetCavePassageTip(const FString& Tip)
{
	CavePassageTip = Tip;
}

void ASolidHUD::SetForageTip(const FString& Tip)
{
	ForageTip = Tip;
}

void ASolidHUD::ShowMessage(const TCHAR* InMessageId, const TCHAR* Text)
{
	MessagePopup.Show(InMessageId, Text);
}

void ASolidHUD::CloseMessage()
{
	if (!MessagePopup.IsOpen())
	{
		return;
	}
	const FString ClosedId = MessagePopup.GetId();
	MessagePopup.Close();
	if (ClosedId.IsEmpty())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->NoteMessageClosed(*ClosedId);
		}
	}
}

void ASolidHUD::DrawMessagePopup() const
{
	TArray<FString> Lines;
	Lines.Add(MessagePopup.GetText());
	SolidHUDPrivate::DrawCenteredPopup(
		Canvas,
		Lines,
		8.f,
		FSolidMessagePopup::CloseLabel,
		nullptr,
		FString(),
		nullptr,
		FSolidMessagePopup::TextScale);
}

bool ASolidHUD::IsCompanyChoiceOpen() const
{
	if (const UWorld* World = GetWorld())
	{
		if (const USolidGameInstance* Game = World->GetGameInstance<USolidGameInstance>())
		{
			return Game->IsCompanyChoiceOpen();
		}
	}
	return false;
}

int32 ASolidHUD::CompanyChoiceCount() const
{
	if (const UWorld* World = GetWorld())
	{
		if (const USolidGameInstance* Game = World->GetGameInstance<USolidGameInstance>())
		{
			return Game->CompanyChoiceCount();
		}
	}
	return 0;
}

void ASolidHUD::MoveCompanyChoice(const int32 Delta)
{
	CompanySelect.SetCount(CompanyChoiceCount());
	CompanySelect.Move(Delta);
}

void ASolidHUD::MoveCompanyChoiceGroup(const int32 Delta)
{
	CompanySelect.SetCount(CompanyChoiceCount());
	CompanySelect.MoveGroup(Delta);
}

void ASolidHUD::SetCompanyChoiceIndex(const int32 Index)
{
	CompanySelect.SetCount(CompanyChoiceCount());
	CompanySelect.SelectCompany(Index);
}

void ASolidHUD::SelectCompanyChoiceNumber(const int32 Ordinal)
{
	CompanySelect.SetCount(CompanyChoiceCount());
	CompanySelect.SelectNumber(Ordinal);
}

void ASolidHUD::ConfirmCompanyChoice()
{
	if (!CompanySelect.IsButtonFocused())
	{
		return;
	}
	if (CompanySelect.GetButton() == ESolidCompanySelectButton::Quit)
	{
		SolidExit::Perform(this, GetOwningPlayerController());
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (USolidGameInstance* Game = World->GetGameInstance<USolidGameInstance>())
		{
			if (CompanySelect.GetButton() == ESolidCompanySelectButton::New)
			{
				Game->StartNewCompany();
				return;
			}
			if (CompanySelect.HasCompany())
			{
				Game->ConfirmCompanyChoice(CompanySelect.GetIndex());
			}
		}
	}
}

void ASolidHUD::DrawCompanyChoice()
{
	USolidGameInstance* Game = nullptr;
	if (UWorld* World = GetWorld())
	{
		Game = World->GetGameInstance<USolidGameInstance>();
	}
	const int32 Count = Game ? Game->CompanyChoiceCount() : 0;
	CompanySelect.SetCount(Count);
	TArray<FSolidCompanyListRow> Rows;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Game)
		{
			Rows.Add(Game->CompanyChoiceRow(Index));
		}
	}
	TArray<SolidMenuPointer::FRow> HitRows;
	SolidHUDPrivate::DrawCompanyTable(
		Canvas,
		CompanySelect.GetIndex(),
		CompanySelect.IsOkLit(),
		CompanySelect.IsNewLit(),
		CompanySelect.IsQuitLit(),
		Rows,
		HitRows);
	SetChoicePointerRows(HitRows);
}

void ASolidHUD::HandleMenuKey()
{
	if (IsCompanyChoiceOpen())
	{
		return;
	}

	if (StrongholdName.IsOpen())
	{
		DismissStrongholdName();
		return;
	}

	if (MessagePopup.IsOpen())
	{
		CloseMessage();
		return;
	}

	if (ExitConfirm.IsOpen())
	{
		ExitConfirm.Close();
		return;
	}

	if (CharacterEditor.IsOpen())
	{
		CharacterEditor.Close();
		bCharacterEditorSkeleton = false;
		SkeletonBoneTip.Reset();
		EndCharacterEditorSliderDrag();
		return;
	}

	if (Portal.IsOpen())
	{
		Portal.Close();
		return;
	}

	if (StrongholdSite.IsOpen())
	{
		StrongholdSite.Close();
		return;
	}

	if (SquadBuilder.IsOpen())
	{
		ForgetSquadBuilderPage();
		return;
	}

	if (Journal.IsOpen())
	{
		Journal.Close();
		return;
	}

	if (Inventory.IsOpen())
	{
		Inventory.Close();
		return;
	}

	MainMenu.Toggle();
}

void ASolidHUD::CloseMenuOverlay()
{
	DismissStrongholdName();

	if (MessagePopup.IsOpen())
	{
		CloseMessage();
		return;
	}

	MainMenu.Close();
	ExitConfirm.Close();
	Portal.Close();
	StrongholdSite.Close();
	ForgetSquadBuilderPage();
	Journal.Close();
	Inventory.Close();
	CharacterEditor.Close();
	bCharacterEditorSkeleton = false;
	SkeletonBoneTip.Reset();
	EndCharacterEditorSliderDrag();
}

namespace
{
	int32 EditorRosterCount(const ASolidHUD* HUD)
	{
		if (!HUD)
		{
			return 0;
		}
		if (UWorld* World = HUD->GetWorld())
		{
			if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
			{
				if (const USolidCompany* Company = GameMode->GetCompany())
				{
					return Company->GetCompanionCount();
				}
			}
		}
		return 0;
	}
}

void ASolidHUD::OpenCharacterEditor()
{
	MainMenu.Close();
	ExitConfirm.Close();
	Portal.Close();
	ForgetSquadBuilderPage();
	Journal.Close();
	Inventory.Close();
	CharacterEditor.Open();
	CharacterEditorIndex = 0;
	CharacterEditorSlider = 0;
	bCharacterEditorSkeleton = false;
	SkeletonBoneTip.Reset();
	EndCharacterEditorSliderDrag();
	SolidHUDPrivate::ForgetChoicePointerRows(this);
}

void ASolidHUD::CloseCharacterEditor()
{
	CharacterEditor.Close();
	bCharacterEditorSkeleton = false;
	SkeletonBoneTip.Reset();
	EndCharacterEditorSliderDrag();
}

void ASolidHUD::SetCharacterEditorSkeleton(const bool bShow)
{
	bCharacterEditorSkeleton = bShow;
	if (!bShow)
	{
		SkeletonBoneTip.Reset();
	}
}

void ASolidHUD::SetSkeletonBoneTip(const FString& Tip)
{
	SkeletonBoneTip = Tip;
}

void ASolidHUD::MoveCharacterEditor(const int32 Delta)
{
	CharacterEditorIndex = SolidCharacterEditor::WrapIndex(
		CharacterEditorIndex,
		Delta,
		EditorRosterCount(this));
}

void ASolidHUD::MoveCharacterEditorSlider(const int32 Delta)
{
	CharacterEditorSlider = SolidBodyControls::WrapSlider(CharacterEditorSlider, Delta);
}

bool ASolidHUD::PressCharacterEditorSlider(
	const float X,
	const float Y,
	int32& OutSlider,
	bool& bBar,
	float& OutFraction)
{
	bBar = false;
	OutFraction = 0.f;
	const FSolidSliderHit Hit = SolidCharacterEditor::HitSliders(
		CharacterEditorSliderRows.GetData(),
		CharacterEditorSliderRows.Num(),
		X,
		Y);
	if (Hit.Kind == ESolidSliderHit::None)
	{
		return false;
	}

	CharacterEditorSlider = Hit.Slider;
	OutSlider = Hit.Slider;
	bCharacterEditorSliderDrag = Hit.Kind == ESolidSliderHit::Bar;
	CharacterEditorSliderDragIndex = bCharacterEditorSliderDrag ? Hit.Slider : INDEX_NONE;
	bBar = bCharacterEditorSliderDrag;
	if (bBar)
	{
		for (const FSolidSliderRow& Row : CharacterEditorSliderRows)
		{
			if (Row.Slider == Hit.Slider)
			{
				OutFraction = SolidCharacterEditor::BarFraction(Row.Bar, X);
				break;
			}
		}
	}
	return true;
}

bool ASolidHUD::DragCharacterEditorSlider(const float X, int32& OutSlider, float& OutFraction)
{
	if (!bCharacterEditorSliderDrag)
	{
		return false;
	}
	for (const FSolidSliderRow& Row : CharacterEditorSliderRows)
	{
		if (Row.Slider != CharacterEditorSliderDragIndex)
		{
			continue;
		}
		CharacterEditorSlider = Row.Slider;
		OutSlider = Row.Slider;
		OutFraction = SolidCharacterEditor::BarFraction(Row.Bar, X);
		return true;
	}
	return false;
}

void ASolidHUD::EndCharacterEditorSliderDrag()
{
	bCharacterEditorSliderDrag = false;
	CharacterEditorSliderDragIndex = INDEX_NONE;
}

void ASolidHUD::DrawCharacterEditorPanel()
{
	CharacterEditorSliderRows.Reset();

	TArray<FString> Lines;
	const USolidCompany* Company = nullptr;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			Company = GameMode->GetCompany();
		}
	}

	const FSolidCompanion* Companion = Company
		? Company->GetCompanion(CharacterEditorIndex)
		: nullptr;
	if (Companion)
	{
		SolidCharacterEditor::Describe(*Companion, Lines);
	}
	else
	{
		Lines.Add(TEXT("Character editor"));
		Lines.Add(TEXT("No companions"));
		Lines.Add(TEXT("F10  open world"));
	}
	Lines.Add(SolidCharacterEditor::SkeletonHint(bCharacterEditorSkeleton));
	Lines.Add(SolidCharacterEditor::TurnClockwiseHint());
	Lines.Add(SolidCharacterEditor::TurnAnticlockwiseHint());

	if (!Canvas || Lines.Num() == 0)
	{
		return;
	}

	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	const float PadX = 16.f;
	const float StartY = 12.f;
	const float LineGap = 2.f;
	const float BoxPad = 6.f;

	float MaxWidth = 0.f;
	float LineHeight = 14.f;
	bool bHasSlider = false;
	for (const FString& Line : Lines)
	{
		float W = 0.f;
		float H = 0.f;
		if (Font)
		{
			Canvas->StrLen(Font, Line, W, H);
		}
		else
		{
			W = static_cast<float>(Line.Len() * 8);
			H = 14.f;
		}
		MaxWidth = FMath::Max(MaxWidth, W);
		LineHeight = FMath::Max(LineHeight, H);
		if (SolidCharacterEditor::SliderForLine(Line) != INDEX_NONE)
		{
			bHasSlider = true;
		}
	}

	const float SliderExtra = bHasSlider
		? SolidCharacterEditor::SliderBarGap + SolidCharacterEditor::SliderBarWidth
		: 0.f;
	const float BlockHeight = Lines.Num() * LineHeight + (Lines.Num() - 1) * LineGap;
	FCanvasTileItem Background(
		FVector2D(PadX - BoxPad, StartY - BoxPad * 0.5f),
		FVector2D(MaxWidth + SliderExtra + BoxPad * 2.f, BlockHeight + BoxPad),
		FLinearColor(0.f, 0.f, 0.f, 0.55f));
	Background.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Background);

	const FLinearColor Amber(1.f, 0.78f, 0.28f);
	const float TextRight = PadX + MaxWidth;
	float Y = StartY;
	for (const FString& Line : Lines)
	{
		const int32 Slider = SolidCharacterEditor::SliderForLine(Line);
		const bool bSelected = Slider != INDEX_NONE && Slider == CharacterEditorSlider;
		if (Slider != INDEX_NONE)
		{
			const FSolidSliderRow Row = SolidCharacterEditor::MakeSliderRow(
				Slider, PadX, Y, LineHeight, TextRight);
			CharacterEditorSliderRows.Add(Row);

			float Value = 0.f;
			if (Companion)
			{
				if (Slider == SolidBodyControls::Build)
				{
					Value = Companion->BodyBuild;
				}
				else if (Slider == SolidBodyControls::Gender)
				{
					Value = Companion->BodyGender;
				}
				else
				{
					Value = Companion->BodyHeight;
				}
			}
			const float Fraction = SolidBodyControls::Fraction(Slider, Value);
			const float Inset = 2.f;
			const float TrackY = Row.Bar.Y + Inset;
			const float TrackH = FMath::Max(4.f, Row.Bar.H - Inset * 2.f);
			SolidHUDPrivate::FillRect(
				Canvas,
				Row.Bar.X - 1.f,
				TrackY - 1.f,
				Row.Bar.W + 2.f,
				TrackH + 2.f,
				FLinearColor(0.85f, 0.85f, 0.85f));
			SolidHUDPrivate::FillRect(
				Canvas,
				Row.Bar.X,
				TrackY,
				Row.Bar.W,
				TrackH,
				FLinearColor(0.16f, 0.16f, 0.16f));
			SolidHUDPrivate::FillRect(
				Canvas,
				Row.Bar.X,
				TrackY,
				FMath::Max(0.f, Row.Bar.W * Fraction),
				TrackH,
				bSelected ? Amber : FLinearColor(0.72f, 0.72f, 0.74f));
		}

		FCanvasTextItem TextItem(
			FVector2D(PadX, Y),
			FText::FromString(Line),
			Font,
			bSelected ? Amber : FLinearColor::White);
		TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.9f));
		Canvas->DrawItem(TextItem);
		Y += LineHeight + LineGap;
	}
}

void ASolidHUD::CancelSquadDrag()
{
	SquadBuilder.CancelDrag();
}

void ASolidHUD::ForgetSquadBuilderPage()
{
	SquadBuilder.Close();
	bSquadPageReady = false;
	SquadPage = SolidSquadBuilder::FPage();
}

void ASolidHUD::ConfirmSquadBuilder()
{
	if (!SquadBuilder.IsOpen())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->RefreshFieldedSquad();
		}
	}
	ForgetSquadBuilderPage();
}

void ASolidHUD::OpenSquadBuilder()
{
	MainMenu.Close();
	ExitConfirm.Close();
	Portal.Close();
	Journal.Close();
	Inventory.Close();
	CharacterEditor.Close();
	bCharacterEditorSkeleton = false;
	SkeletonBoneTip.Reset();
	ForgetSquadBuilderPage();
	SquadBuilder.Open();
	SolidHUDPrivate::ForgetChoicePointerRows(this);
	if (UWorld* World = GetWorld())
	{
		if (USolidGameInstance* Game = World->GetGameInstance<USolidGameInstance>())
		{
			Game->RequestCompanyCompanions();
		}
	}
}

void ASolidHUD::PressSquadBuilder(const float X, const float Y)
{
	if (!bSquadPageReady)
	{
		return;
	}
	const SolidSquadBuilder::FHit Hit = SolidSquadBuilder::HitTest(
		SquadPage,
		X - SquadOriginX,
		Y - SquadOriginY);
	if (Hit.Kind == SolidSquadBuilder::EHit::VocationFilter
		&& Hit.Index >= 0
		&& Hit.Index < SolidSquadBuilder::VocationFilterCount)
	{
		SolidSquadBuilder::ChooseVocation(
			SquadBuilder.View,
			static_cast<SolidSquadBuilder::EVocationFilter>(Hit.Index));
		return;
	}
	if (Hit.Kind == SolidSquadBuilder::EHit::FormationFilter
		&& Hit.Index >= 0
		&& Hit.Index < SolidSquadBuilder::FormationFilterCount)
	{
		SolidSquadBuilder::ChooseFormation(
			SquadBuilder.View,
			static_cast<SolidSquadBuilder::EFormationFilter>(Hit.Index));
		return;
	}
	if (Hit.Kind == SolidSquadBuilder::EHit::Confirm)
	{
		ConfirmSquadBuilder();
		return;
	}
	SolidSquadBuilder::FDrag Drag;
	if (!SolidSquadBuilder::BeginDrag(SquadPage, Hit, Drag))
	{
		return;
	}
	SquadBuilder.BeginDrag(Drag);
}

void ASolidHUD::ReleaseSquadBuilder(const float X, const float Y)
{
	if (!SquadBuilder.IsDragging())
	{
		return;
	}
	const SolidSquadBuilder::FDrag Drag = SquadBuilder.GetDrag();
	CancelSquadDrag();
	if (!bSquadPageReady)
	{
		return;
	}
	const SolidSquadBuilder::FHit Hit = SolidSquadBuilder::HitTest(
		SquadPage,
		X - SquadOriginX,
		Y - SquadOriginY);
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	if (SolidSquadBuilder::Drop(GameMode->GetSquad(), GameMode->GetMaxSquadSize(), Drag, Hit)
		&& Drag.Kind == SolidSquadBuilder::EDrag::Companion)
	{
		GameMode->RefreshFieldedSquad();
	}
}

void ASolidHUD::ScrollSquadBuilder(const float X, const float Y, const float Wheel)
{
	if (!bSquadPageReady)
	{
		return;
	}
	SolidSquadBuilder::Scroll(SquadPage, X - SquadOriginX, Y - SquadOriginY, Wheel, SquadBuilder.View);
}

void ASolidHUD::OpenPortal()
{
	MainMenu.Close();
	ExitConfirm.Close();
	Journal.Close();
	Inventory.Close();
	ForgetSquadBuilderPage();
	CharacterEditor.Close();
	bCharacterEditorSkeleton = false;
	SkeletonBoneTip.Reset();
	Portal.Open();
	SolidHUDPrivate::ForgetChoicePointerRows(this);
}

void ASolidHUD::ClosePortal()
{
	Portal.Close();
}

void ASolidHUD::MovePortalSelection(const int32 Delta)
{
	Portal.Move(Delta);
}

void ASolidHUD::SetPortalIndex(const int32 Index)
{
	Portal.SetIndex(Index);
}

void ASolidHUD::CloseMainMenu()
{
	MainMenu.Close();
}

void ASolidHUD::MoveMainMenuSelection(const int32 Delta)
{
	MainMenu.Move(Delta);
}

void ASolidHUD::SetMainMenuIndex(const int32 Index)
{
	MainMenu.SetIndex(Index);
}

void ASolidHUD::ToggleDebugPanel()
{
	bShowDebugPanel = !bShowDebugPanel;
}

void ASolidHUD::ToggleInventory()
{
	if (MessagePopup.IsOpen())
	{
		return;
	}
	if (Inventory.IsOpen())
	{
		Inventory.Close();
		return;
	}

	MainMenu.Close();
	ExitConfirm.Close();
	Portal.Close();
	ForgetSquadBuilderPage();
	Journal.Close();
	CharacterEditor.Close();
	bCharacterEditorSkeleton = false;
	SkeletonBoneTip.Reset();
	EndCharacterEditorSliderDrag();
	SolidHUDPrivate::ForgetChoicePointerRows(this);
	Inventory.Open();
}

void ASolidHUD::OpenInventoryOn(const int32 Index)
{
	if (MessagePopup.IsOpen() || Index < 0)
	{
		return;
	}
	if (!Inventory.IsOpen())
	{
		ToggleInventory();
	}
	if (Inventory.IsOpen())
	{
		Inventory.SetContainer(Index);
	}
}

void ASolidHUD::CycleInventoryContainer(const int32 Delta)
{
	if (!Inventory.IsOpen() || Delta == 0)
	{
		return;
	}
	UWorld* World = GetWorld();
	const ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	const USolidGameState* State = GameMode ? GameMode->GetConfiguration() : nullptr;
	const USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	const bool bShowChest = GameMode && State
		&& SolidStrongholdTransition::CompanyChestOpen(
			*State,
			Stronghold,
			GameMode->IsInStronghold());
	const int32 Count = bShowChest && Stronghold ? Stronghold->StorageCount() : 0;
	if (Count <= 1)
	{
		return;
	}
	const int32 Next = SolidStorage::StepContainer(Inventory.GetContainer(), Delta, Count);
	if (Next == Inventory.GetContainer())
	{
		return;
	}
	CancelInventoryDrag();
	Inventory.SetContainer(Next);
}

void ASolidHUD::CancelInventoryDrag()
{
	Inventory.CancelDrag();
}

void ASolidHUD::PressInventory(const float X, const float Y)
{
	Inventory.SetCraftPressed(false);
	if (!bInventoryHitReady)
	{
		return;
	}
	const float LocalX = X - InventoryOriginX;
	const float LocalY = Y - InventoryOriginY;
	if (SolidInventory::HitHeadingMark(InventoryMarks.Previous, LocalX, LocalY))
	{
		CycleInventoryContainer(-1);
		return;
	}
	if (SolidInventory::HitHeadingMark(InventoryMarks.Next, LocalX, LocalY))
	{
		CycleInventoryContainer(1);
		return;
	}
	if (SolidInventory::HitCraftButton(InventoryPage, LocalX, LocalY))
	{
		Inventory.SetCraftPressed(InventoryPage.bCraftEnabled);
		return;
	}
	SolidInventory::FSlotHit Hit;
	if (!SolidInventory::HitSlot(InventoryPage, LocalX, LocalY, Hit) || !Hit.bHit)
	{
		return;
	}
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	const USolidGameState* StatePtr = GameMode->GetConfiguration();
	if (!StatePtr)
	{
		return;
	}
	const USolidGameState& State = *StatePtr;
	SolidStorage::FContainer Chest;
	const SolidStorage::FContainer* ChestPtr = nullptr;
	if (bInventoryChestOpen)
	{
		if (const USolidCompany* Company = GameMode->GetCompany())
		{
			if (const FSolidStronghold* Stronghold = Company->GetStronghold())
			{
				if (const SolidStrongholdFurniture::FPlacedFurnishing* Piece = Stronghold->StorageAt(Inventory.GetContainer()))
				{
					Chest = Piece->Container();
					ChestPtr = &Chest;
				}
			}
		}
	}
	const FSolidItem* Item = SolidInventory::ItemAt(State.Inventory, ChestPtr, Hit);
	if (!Item)
	{
		return;
	}
	Inventory.BeginDrag(Hit, SolidItemType::PageLabel(Item->Id(), Item->Count));
}

void ASolidHUD::ReleaseInventory(const float X, const float Y)
{
	if (Inventory.IsCraftPressed())
	{
		Inventory.SetCraftPressed(false);
		if (!bInventoryHitReady || !InventoryPage.bCraftEnabled)
		{
			return;
		}
		if (!SolidInventory::HitCraftButton(InventoryPage, X - InventoryOriginX, Y - InventoryOriginY))
		{
			return;
		}
		UWorld* World = GetWorld();
		ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
		if (GameMode)
		{
			GameMode->CraftFromInventory();
		}
		return;
	}
	if (!Inventory.IsDragging())
	{
		return;
	}
	const SolidInventory::FSlotHit From = Inventory.GetDragFrom();
	const bool bChestOpen = bInventoryChestOpen;
	CancelInventoryDrag();
	if (!bInventoryHitReady)
	{
		return;
	}
	SolidInventory::FSlotHit Hit;
	if (!SolidInventory::HitSlot(InventoryPage, X - InventoryOriginX, Y - InventoryOriginY, Hit) || !Hit.bHit)
	{
		return;
	}
	UWorld* World = GetWorld();
	ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	GameMode->MoveCarriedItem(From, Hit, bChestOpen, Inventory.GetContainer());
}

void ASolidHUD::DrawInventoryPopup()
{
	bInventoryHitReady = false;
	bInventoryChestOpen = false;
	const ASolidGameMode* GameMode = nullptr;
	USolidGameState* State = NewObject<USolidGameState>();
	if (UWorld* World = GetWorld())
	{
		GameMode = World->GetAuthGameMode<ASolidGameMode>();
		if (GameMode && GameMode->GetConfiguration())
		{
			State = GameMode->GetConfiguration();
		}
	}

	const USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
	const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
	const bool bShowChest = GameMode
		&& SolidStrongholdTransition::CompanyChestOpen(
			*State,
			Stronghold,
			GameMode->IsInStronghold());
	const int32 StorageCount = bShowChest && Stronghold ? Stronghold->StorageCount() : 0;
	if (!bShowChest || StorageCount <= 0)
	{
		Inventory.SetContainer(0);
	}
	else if (Inventory.GetContainer() < 0 || Inventory.GetContainer() >= StorageCount)
	{
		Inventory.SetContainer(0);
	}
	const SolidStrongholdFurniture::FPlacedFurnishing* Piece = StorageCount > 0 && Stronghold
		? Stronghold->StorageAt(Inventory.GetContainer())
		: nullptr;
	const SolidStorage::FContainer Chest = Piece ? Piece->Container() : SolidStorage::FContainer();
	SolidInventory::FPage Page;
	SolidInventory::Layout(State->Inventory, Page, Piece ? &Chest : nullptr);
	const FString ChestHeading = SolidStorage::ContainerHeading(Inventory.GetContainer() + 1, StorageCount);

	float LineHeight = 16.f;
	if (Canvas)
	{
		if (UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr)
		{
			float HintW = 0.f;
			Canvas->StrLen(Font, SolidInventory::CloseHint, HintW, LineHeight);
		}
		const SolidInventory::FView View = SolidInventory::ContentOrigin(
			static_cast<float>(Canvas->SizeX),
			static_cast<float>(Canvas->SizeY),
			Page,
			LineHeight);
		InventoryPage = Page;
		InventoryOriginX = View.OriginX;
		InventoryOriginY = View.OriginY;
		bInventoryChestOpen = bShowChest;
		bInventoryHitReady = true;
	}

	SolidHUDPrivate::DrawInventoryBoard(Canvas, Page, ChestHeading, StorageCount, InventoryMarks);
}

void ASolidHUD::SetJournalVisible(const bool bVisible)
{
	if (bVisible)
	{
		Journal.Open();
	}
	else
	{
		Journal.Close();
	}
	if (!bVisible)
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (USolidGameInstance* Game = World->GetGameInstance<USolidGameInstance>())
		{
			Game->RequestJournal();
		}
	}
}

void ASolidHUD::DrawJournalPopup() const
{
	USolidGameState* State = NewObject<USolidGameState>();
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (USolidGameState* Live = GameMode->GetConfiguration())
			{
				State = Live;
			}
		}
	}

	TArray<USolidJournal::FRow> Rows;
	if (State->bJournalFromProxy)
	{
		State->GetJournal()->CollectRows(State->JournalEntries, Rows);
	}
	else
	{
		State->GetJournal()->CollectRows(Rows);
	}
	SolidHUDPrivate::DrawJournalBoard(Canvas, Rows);
}

void ASolidHUD::DrawMainMenuPopup()
{
	int32 MaxSquadSize = 0;
	const USolidGameState* State = nullptr;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			MaxSquadSize = GameMode->GetMaxSquadSize();
			State = GameMode->GetConfiguration();
		}
	}

	TArray<FSolidMainMenuEntry> Entries;
	SolidMainMenu::CollectEntries(Entries);
	TArray<FString> Labels;
	TArray<bool> Enabled;
	for (const FSolidMainMenuEntry& Entry : Entries)
	{
		Labels.Add(Entry.Label);
		bool bEnabled = true;
		if (Entry.Item == ESolidMainMenuItem::BuildSquad)
		{
			bEnabled = SolidSquadBuilder::CanOpen(MaxSquadSize);
		}
		else if (Entry.Item == ESolidMainMenuItem::AutoPlaythrough)
		{
			bEnabled = !State || FSolidAutoPlaythrough::CanStart(*State);
		}
		Enabled.Add(bEnabled);
	}
	TArray<SolidMenuPointer::FRow> Rows;
	SolidHUDPrivate::DrawChoicePopup(Canvas, TEXT("Main Menu"), Labels, MainMenu.GetIndex(), Rows, &Enabled);
	SetChoicePointerRows(Rows);
}

void ASolidHUD::OpenExitConfirm()
{
	MainMenu.Close();
	Journal.Close();
	Inventory.Close();
	ForgetSquadBuilderPage();
	CharacterEditor.Close();
	bCharacterEditorSkeleton = false;
	SkeletonBoneTip.Reset();
	Portal.Close();
	StrongholdSite.Close();
	ExitConfirm.Open(SolidExit::Prompt());
	SolidHUDPrivate::ForgetChoicePointerRows(this);
}

void ASolidHUD::MoveExitConfirm(const int32 Delta)
{
	ExitConfirm.Move(Delta);
}

void ASolidHUD::SetExitConfirmIndex(const int32 Index)
{
	const int32 Clamped = FMath::Clamp(Index, 0, FSolidConfirmation::ButtonCount - 1);
	ExitConfirm.Select(static_cast<ESolidConfirmationButton>(Clamped));
}

bool ASolidHUD::AcceptExitConfirm()
{
	if (!ExitConfirm.IsOpen())
	{
		return false;
	}
	const bool bOk = ExitConfirm.GetButton() == ESolidConfirmationButton::Ok;
	ExitConfirm.Close();
	return bOk;
}

void ASolidHUD::DrawExitConfirm()
{
	TArray<SolidMenuPointer::FRow> Rows;
	SolidHUDPrivate::DrawConfirmation(Canvas, ExitConfirm.GetMessage(), ExitConfirm.GetButton(), Rows);
	SetChoicePointerRows(Rows);
}

void ASolidHUD::DrawSquadBuilderPopup()
{
	bSquadPageReady = false;
	const USolidSquad* Squad = nullptr;
	int32 MaxSquadSize = 0;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			Squad = GameMode->GetSquad();
			MaxSquadSize = GameMode->GetMaxSquadSize();
		}
	}

	const TArray<FString>* AvailableNames = nullptr;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			if (const USolidGameState* State = GameMode->GetConfiguration())
			{
				if (State->bAvailableCompanionsFromProxy)
				{
					AvailableNames = &State->AvailableCompanions;
				}
			}
		}
	}

	SolidSquadBuilder::FPage Page;
	SolidSquadBuilder::Layout(Squad, MaxSquadSize, SquadBuilder.View, Page, AvailableNames);
	SquadBuilder.View.CompanyScroll = Page.CompanyScroll;
	SquadBuilder.View.PlansScroll = Page.PlansScroll;
	SquadBuilder.View.SquadScroll = Page.SquadScroll;

	if (!Canvas)
	{
		return;
	}

	UFont* TitleFont = GEngine ? GEngine->GetMediumFont() : nullptr;
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (!TitleFont)
	{
		TitleFont = Font;
	}
	float TitleW = static_cast<float>(Page.Title.Len() * 8);
	float TitleH = 18.f;
	if (TitleFont)
	{
		Canvas->StrLen(TitleFont, Page.Title, TitleW, TitleH);
	}

	float ContentW = 0.f;
	float ContentH = 0.f;
	SolidSquadBuilder::ContentSize(ContentW, ContentH);
	float BoardW = 0.f;
	float BoardH = 0.f;
	USolidJournal::BoardSize(
		static_cast<float>(Canvas->SizeX),
		static_cast<float>(Canvas->SizeY),
		ContentW,
		ContentH,
		BoardW,
		BoardH);
	const float BoxX = (static_cast<float>(Canvas->SizeX) - BoardW) * 0.5f;
	const float BoxY = (static_cast<float>(Canvas->SizeY) - BoardH) * 0.5f;
	const float OriginX = BoxX + USolidJournal::BoardPad;
	const float OriginY = BoxY + USolidJournal::BoardPad;

	FCanvasTileItem Dim(
		FVector2D(0.f, 0.f),
		FVector2D(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY)),
		FLinearColor(0.f, 0.f, 0.f, 0.72f));
	Dim.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Dim);

	const SolidHudTheme::FFrame Frame = SolidHudTheme::MenuFrame();
	SolidHUDPrivate::DrawOakFrame(Canvas, BoxX, BoxY, BoardW, BoardH, Frame);
	const SolidHudTheme::FPalette Palette = SolidHudTheme::OakAndBronze();
	const float Band = SolidHudTheme::BandThickness(Frame);
	const USolidJournal::FTitlePlate Plate = USolidJournal::TitlePlate(BoxX, BoxY, BoardW, TitleW, TitleH, Band);
	SolidHUDPrivate::FillRect(Canvas, Plate.X, Plate.Y, Plate.W, Plate.H, Palette.Bronze);
	if (TitleFont)
	{
		const float NameX = Plate.X + (Plate.W - TitleW) * 0.5f;
		const float NameY = Plate.Y + (Plate.H - TitleH) * 0.5f;
		FCanvasTextItem NameItem(FVector2D(NameX, NameY), FText::FromString(Page.Title), TitleFont, Palette.Title);
		NameItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Canvas->DrawItem(NameItem);
	}

	SolidHUDPrivate::DrawSquadPage(Canvas, Page, OriginX, OriginY);
	SquadPage = Page;
	SquadOriginX = OriginX;
	SquadOriginY = OriginY;
	bSquadPageReady = true;
}

void ASolidHUD::OpenStrongholdChoice(
	const FIntPoint Cell,
	const TArray<FSolidStrongholdChoice>& Choices)
{
	if (Choices.Num() == 0)
	{
		return;
	}

	MainMenu.Close();
	ExitConfirm.Close();
	Journal.Close();
	Inventory.Close();
	ForgetSquadBuilderPage();
	CharacterEditor.Close();
	bCharacterEditorSkeleton = false;
	SkeletonBoneTip.Reset();
	Portal.Close();
	StrongholdSite.Open(Cell, Choices);
	SolidHUDPrivate::ForgetChoicePointerRows(this);
}

void ASolidHUD::CloseStrongholdChoice()
{
	StrongholdSite.Close();
}

void ASolidHUD::SetStrongholdChoiceIndex(const int32 Index)
{
	StrongholdSite.SetIndex(Index);
}

void ASolidHUD::SelectStrongholdChoiceButton(const int32 Button)
{
	StrongholdSite.SelectButton(Button);
}

void ASolidHUD::MoveStrongholdChoice(const int32 Delta)
{
	StrongholdSite.Move(Delta);
}

void ASolidHUD::MoveStrongholdChoiceGroup(const int32 Delta)
{
	StrongholdSite.MoveGroup(Delta);
}

void ASolidHUD::SelectStrongholdChoiceNumber(const int32 Ordinal)
{
	StrongholdSite.SelectNumber(Ordinal);
}

ESolidStrongholdSize ASolidHUD::GetStrongholdChoiceSize() const
{
	return StrongholdSite.GetSize();
}

ESolidStrongholdType ASolidHUD::GetStrongholdChoiceType() const
{
	return StrongholdSite.GetType();
}

ESolidStrongholdChoiceKind ASolidHUD::GetStrongholdChoiceKind() const
{
	return StrongholdSite.GetKind();
}

bool ASolidHUD::IsStrongholdConfirmRow() const
{
	return StrongholdSite.IsConfirm();
}

bool ASolidHUD::IsStrongholdCancelRow() const
{
	return StrongholdSite.IsCancel();
}

bool ASolidHUD::IsStrongholdRowEnabled(const FSolidStrongholdChoice& Choice) const
{
	return StrongholdSite.IsRowEnabled(Choice);
}

void ASolidHUD::OpenStrongholdName(const FString& Current)
{
	StrongholdName.Open(Current);
}

void ASolidHUD::DismissStrongholdName()
{
	StrongholdName.Close();
}

bool ASolidHUD::AcceptStrongholdName(FString& OutKept)
{
	if (!StrongholdName.IsOpen())
	{
		return false;
	}
	const FString Kept = SolidNameSigns::Keep(StrongholdName.GetDraft());
	DismissStrongholdName();
	if (Kept.IsEmpty())
	{
		return false;
	}
	OutKept = Kept;
	return true;
}

void ASolidHUD::TypeStrongholdName(const FKey& Key, const bool bUpper)
{
	if (!StrongholdName.IsOpen())
	{
		return;
	}
	SolidNameSigns::ApplyKey(StrongholdName.GetDraft(), Key, bUpper);
}

int32 ASolidHUD::StrongholdNameButtonAt(const float X, const float Y) const
{
	const TArray<SolidMenuPointer::FRow>* Rows = SolidHUDPrivate::ChoicePointerRows.Find(this);
	if (!Rows)
	{
		return INDEX_NONE;
	}
	return SolidMenuPointer::HitChoice(*Rows, X, Y);
}

void ASolidHUD::DrawStrongholdName()
{
	TArray<FString> Lines;
	Lines.Add(StrongholdName.GetTitle());
	Lines.Add(StrongholdName.GetDraft().IsEmpty() ? FString(TEXT(" ")) : StrongholdName.GetDraft());
	SolidMenuPointer::FRow Confirm;
	SolidMenuPointer::FRow Cancel;
	SolidHUDPrivate::DrawCenteredPopup(
		Canvas,
		Lines,
		8.f,
		SolidNameSigns::ConfirmLabel,
		&Confirm,
		SolidNameSigns::CancelLabel,
		&Cancel);
	TArray<SolidMenuPointer::FRow> Rows;
	Rows.Add(Confirm);
	Rows.Add(Cancel);
	SetChoicePointerRows(Rows);
}

void ASolidHUD::DrawStrongholdChoice()
{
	TArray<bool> Enabled;
	const TArray<FSolidStrongholdChoice>& Choices = StrongholdSite.GetChoices();
	Enabled.Reserve(Choices.Num());
	for (const FSolidStrongholdChoice& Choice : Choices)
	{
		Enabled.Add(StrongholdSite.IsRowEnabled(Choice));
	}
	FSolidStrongholdChoice Confirm;
	Confirm.Kind = ESolidStrongholdChoiceKind::Confirm;
	const bool bListFocused = StrongholdSite.GetKind() == ESolidStrongholdChoiceKind::Size
		|| StrongholdSite.GetKind() == ESolidStrongholdChoiceKind::Type;
	TArray<SolidMenuPointer::FRow> Rows;
	SolidHUDPrivate::DrawStrongholdBoard(
		Canvas,
		Choices,
		bListFocused ? StrongholdSite.GetIndex() : INDEX_NONE,
		StrongholdSite.GetSize(),
		StrongholdSite.GetType(),
		Enabled,
		Rows,
		StrongholdSite.IsConfirm(),
		StrongholdSite.IsCancel(),
		StrongholdSite.IsRowEnabled(Confirm));
	SetChoicePointerRows(Rows);
}

void ASolidHUD::DrawPortalPopup()
{
	TArray<SolidPortal::FChoice> Choices;
	SolidPortal::CollectChoices(Choices);
	TArray<FString> Labels;
	for (const SolidPortal::FChoice& Choice : Choices)
	{
		Labels.Add(Choice.Name);
	}
	TArray<SolidMenuPointer::FRow> Rows;
	SolidHUDPrivate::DrawChoicePopup(Canvas, TEXT("Portal"), Labels, Portal.GetIndex(), Rows);
	SetChoicePointerRows(Rows);
}
