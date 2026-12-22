#include "SolidHUD.h"
#include "HUD/SolidHudHost.h"
#include "HUD/SolidHudTheme.h"
#include "UI/SolidUiTheme.h"
#include "HUD/SolidPointer.h"
#include "Blueprint/UserWidget.h"
#include "SolidBuildId.h"
#include "SolidBodyParams.h"
#include "Journal/SolidJournal.h"
#include "Combat/SolidBattlePanel.h"
#include "Combat/SolidBattle.h"
#include "SolidCharacter.h"
#include "SolidSight.h"
#include "SolidGameMode.h"
#include "SolidGameInstance.h"
#include "Autoplay/SolidAutoPlay.h"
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

	static void FillTranslucentRect(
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
		Tile.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tile);
	}

	/** Translucent rounded chip. Each row is one span, so the fill does not double-blend. */
	static void FillRoundedRect(
		UCanvas* Canvas,
		const float X,
		const float Y,
		const float W,
		const float H,
		const float Radius,
		const FLinearColor& Color)
	{
		if (!Canvas || W <= 0.f || H <= 0.f)
		{
			return;
		}

		const float R = FMath::Clamp(Radius, 0.f, FMath::Min(W, H) * 0.5f);
		if (R <= 0.5f)
		{
			FillTranslucentRect(Canvas, X, Y, W, H, Color);
			return;
		}

		const int32 FirstRow = FMath::FloorToInt(Y);
		const int32 LastRow = FMath::CeilToInt(Y + H) - 1;
		for (int32 Row = FirstRow; Row <= LastRow; ++Row)
		{
			const float SampleY = static_cast<float>(Row) + 0.5f;
			if (SampleY < Y || SampleY > Y + H)
			{
				continue;
			}

			float Inset = 0.f;
			if (SampleY < Y + R)
			{
				const float Dy = (Y + R) - SampleY;
				Inset = R - FMath::Sqrt(FMath::Max(0.f, R * R - Dy * Dy));
			}
			else if (SampleY > Y + H - R)
			{
				const float Dy = SampleY - (Y + H - R);
				Inset = R - FMath::Sqrt(FMath::Max(0.f, R * R - Dy * Dy));
			}

			const float SpanW = W - Inset * 2.f;
			if (SpanW > 0.f)
			{
				FillTranslucentRect(Canvas, X + Inset, static_cast<float>(Row), SpanW, 1.f, Color);
			}
		}
	}

	/** Dark oak board, bronze binding, brighter bosses on the corners. */
	static void DrawOakFrame(
		UCanvas* Canvas,
		const float X,
		const float Y,
		const float W,
		const float H,
		const SolidUiTheme::FFrame& Frame)
	{
		const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
		float InnerW = 0.f;
		float InnerH = 0.f;
		if (!SolidUiTheme::InnerSize(W, H, Frame, InnerW, InnerH))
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
		const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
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

			const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			// Viewport mouse is already in the window. Slate paint is in local units.
			const float Scale = AllottedGeometry.Scale > 0.f ? AllottedGeometry.Scale : 1.f;
			const FVector2D LocalHotspot(Hotspot.X / Scale, Hotspot.Y / Scale);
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
				PaintLayer(LocalHotspot + Offset, Palette.Recess);
			}
			FVector2D Edge[SolidPointer::OutlineOffsetCount];
			SolidPointer::OutlineOffsets(SolidPointer::EdgePad, Edge);
			for (const FVector2D& Offset : Edge)
			{
				PaintLayer(LocalHotspot + Offset, Palette.Bronze);
			}
			PaintLayer(LocalHotspot, Palette.BronzeBright);
			return LayerId;
		}

	private:
		FVector2D Hotspot = FVector2D::ZeroVector;
		bool bShown = false;
	};

	static TMap<ASolidHUD*, TSharedPtr<SHudPointer>> PointerMarks;
	static bool ShownPanelHidesHud(const ASolidHUD* HUD)
	{
		if (!HUD)
		{
			return false;
		}
		UWorld* World = HUD->GetWorld();
		const ASolidGameMode* GameMode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
		return GameMode && GameMode->GetUiManager().HidesHud();
	}

	/** HUD chip on the right. The world stays visible around it. */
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

		const SolidHudTheme::FBattleBoard Chip = SolidHudTheme::BattleBoard();
		const float ViewW = static_cast<float>(Canvas->SizeX);
		const float ViewH = static_cast<float>(Canvas->SizeY);
		const float Margin = 24.f;
		const float Pad = Chip.CornerRadius;
		const float ColumnSpan = StampWidth > 0.f ? StampWidth + USolidJournal::ColumnGap : 0.f;
		const float ContentW = FMath::Max(ColumnSpan + TextWidth, TitleW);
		const float LineStep = LineHeight + USolidJournal::LineGap;
		const float MaxBoardW = FMath::Max(0.f, FMath::Min(ViewW * 0.42f, ViewW - Margin * 2.f));
		const float MaxBoardH = FMath::Max(0.f, ViewH - Margin * 2.f);
		const float BoardW = FMath::Min(MaxBoardW, ContentW + Pad * 2.f);
		int32 FlowRows = 0;
		for (const FSolidBattlePanel::FRow& Row : Rows)
		{
			if (Row.Kind != FSolidBattlePanel::EKind::Title)
			{
				++FlowRows;
			}
		}
		const float WantH = TitleH + USolidJournal::LineGap + static_cast<float>(FlowRows) * LineStep + Pad * 2.f;
		const float BoardH = FMath::Min(MaxBoardH, FMath::Max(WantH, TitleH + LineStep + Pad * 2.f));
		const float BoxX = ViewW - Margin - BoardW;
		const float BoxY = Margin;

		FillRoundedRect(Canvas, BoxX, BoxY, BoardW, BoardH, Chip.CornerRadius, Chip.Fill);
		if (!TitleText.IsEmpty() && Font)
		{
			const float NameX = BoxX + (BoardW - TitleW) * 0.5f;
			const float NameY = BoxY + Pad;
			FCanvasTextItem NameItem(FVector2D(NameX, NameY), FText::FromString(TitleText), Font, Chip.Ink);
			Canvas->DrawItem(NameItem);
		}

		const float OriginX = BoxX + Pad;
		const USolidJournal::FColumns Columns = USolidJournal::Columns(OriginX, StampWidth);
		const float Bottom = BoxY + BoardH - Pad;
		float Y = BoxY + Pad + TitleH + USolidJournal::LineGap;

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
			const bool bEmpty = Row.Kind == FSolidBattlePanel::EKind::Empty;
			const FLinearColor Color = bEmpty
				? FLinearColor(Chip.Ink.R, Chip.Ink.G, Chip.Ink.B, 0.45f)
				: Chip.Ink;
			if (Font && !Row.Stamp.IsEmpty())
			{
				FCanvasTextItem StampItem(FVector2D(Columns.StampX, Y), FText::FromString(Row.Stamp), Font, Color);
				Canvas->DrawItem(StampItem);
			}
			if (Font && !Row.Text.IsEmpty())
			{
				FCanvasTextItem TextItem(FVector2D(Columns.TextX, Y), FText::FromString(Row.Text), Font, Color);
				Canvas->DrawItem(TextItem);
			}
			if (bHeading)
			{
				FillTranslucentRect(
					Canvas,
					BoxX + Pad,
					Y + LineHeight + USolidJournal::LineGap * 0.35f,
					FMath::Max(0.f, BoardW - Pad * 2.f),
					1.f,
					FLinearColor(Chip.Ink.R, Chip.Ink.G, Chip.Ink.B, 0.35f));
			}
			Y += LineStep;
		}
	}

}

void ASolidHUD::EnsureHudHost()
{
	if (HudHost)
	{
		return;
	}

	APlayerController* Controller = GetOwningPlayerController();
	if (!Controller)
	{
		return;
	}

	HudHost = CreateWidget<USolidHudHost>(Controller, USolidHudHost::StaticClass());
	if (!HudHost)
	{
		return;
	}

	HudHost->AddToViewport(0);
	HudHost->SetVisibility(USolidHudHost::HudVisibility());
}

void ASolidHUD::RemoveHudHost()
{
	if (!HudHost)
	{
		return;
	}

	HudHost->RemoveFromParent();
	HudHost = nullptr;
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
	RemoveHudHost();
	Super::EndPlay(EndPlayReason);
}

void ASolidHUD::DrawHUD()
{
	Super::DrawHUD();
	EnsureHudHost();
	bool bRavenSightEnabled = false;
	if (const UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			bRavenSightEnabled = GameMode->IsSightEnabled(ESolidSight::Raven);
		}
	}
	if (HudHost)
	{
		HudHost->SetSightChipVisible(SolidSight::ShowsIndicator(bRavenSightEnabled, SolidHUDPrivate::ShownPanelHidesHud(this)));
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
	if (bShowDebugPanel && !SolidHUDPrivate::ShownPanelHidesHud(this))
	{
		if (const ASolidCharacter* Captain = Cast<ASolidCharacter>(Pawn))
		{
			Lines.Add(FString::Printf(TEXT("F9  %s"), SolidSight::Label(Captain->GetSight())));
			Lines.Add(Captain->IsTrueSight() ? TEXT("WASD  Move") : TEXT("LMB  Move"));
		}
		Lines.Add(TEXT("F10  Menu"));
		Lines.Add(TEXT("F12  Debug"));
		Lines.Add(TEXT("RMB  Look"));
	}
	if (HudHost)
	{
		BelowTech = HudHost->SetDebugChip(Lines, bShowDebugPanel && !SolidHUDPrivate::ShownPanelHidesHud(this));
	}
	}

	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (Font)
	{
		if (const UWorld* LineWorld = GetWorld())
		{
			if (const USolidGameInstance* Instance = LineWorld->GetGameInstance<USolidGameInstance>())
			{
				if (Instance->IsAutoPlayRunning())
				{
					const FString Line(FSolidAutoPlay::Label());
					float TextW = 0.f;
					float TextH = 14.f;
					Canvas->StrLen(Font, Line, TextW, TextH);
					const float X = (static_cast<float>(Canvas->SizeX) - TextW) * 0.5f;
					const float Y = static_cast<float>(Canvas->SizeY) - TextH - 28.f;
					FCanvasTextItem TextItem(
						FVector2D(X, Y),
						FText::FromString(Line),
						Font,
						SolidUiTheme::OakAndBronze().Title);
					TextItem.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
					Canvas->DrawItem(TextItem);
				}
			}
		}
	}
	const USolidSquad* Squad = nullptr;
	bool bInStronghold = false;
	if (UWorld* World = GetWorld())
	{
		if (const ASolidGameMode* GameMode = World->GetAuthGameMode<ASolidGameMode>())
		{
			Squad = GameMode->GetSquad();
			bInStronghold = GameMode->IsInStronghold();
		}
	}
	if (HudHost)
	{
		HudHost->SetBattlePlanChip(
			Squad,
			BelowTech,
			SolidHUDPrivate::ShownPanelHidesHud(this),
			bInStronghold);
	}

	if (!SolidHUDPrivate::ShownPanelHidesHud(this))
	{
		if (UWorld* BattleWorld = GetWorld())
		{
			if (const ASolidGameMode* GameMode = BattleWorld->GetAuthGameMode<ASolidGameMode>())
			{
				if (const FSolidBattle* Battle = GameMode->GetBattle())
				{
					SolidHUDPrivate::DrawBattleBoard(Canvas, *Battle);
				}
			}
		}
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
		bool bUiOverlaid = false;
		bool bPanelShown = false;
		if (UWorld* UiWorld = GetWorld())
		{
			if (const ASolidGameMode* GameMode = UiWorld->GetAuthGameMode<ASolidGameMode>())
			{
				bUiOverlaid = GameMode->GetUiManager().IsOverlaid();
				bPanelShown = GameMode->GetUiManager().GetPanel() != nullptr;
			}
		}
		const bool bDrawPointer = !bUiOverlaid && SolidPointer::ShouldDraw(bHasMouse, bRightDown);
		const FVector2D Hotspot(MouseX, MouseY);
		if (bPanelShown && !bUiOverlaid)
		{
			EnsurePointerMark();
			if (const TSharedPtr<SolidHUDPrivate::SHudPointer> Mark = SolidHUDPrivate::PointerMarks.FindRef(this))
			{
				Mark->SetPointer(Hotspot, bDrawPointer);
			}
		}
		else if (bPointerMarkAdded)
		{
			RemovePointerMark();
		}
		if (!bPanelShown && bDrawPointer)
		{
			SolidHUDPrivate::DrawPointer(Canvas, Hotspot);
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
				const float Band = SolidUiTheme::BandThickness(SolidUiTheme::HudFrame());
				const float Pad = 6.f;
				const SolidPointer::FTipBox Box = SolidPointer::PlaceTip(
					Hotspot,
					TextW + (Band + Pad) * 2.f,
					TextH + (Band + Pad) * 2.f,
					Canvas->SizeX,
					Canvas->SizeY);
				SolidHUDPrivate::DrawOakFrame(Canvas, Box.X, Box.Y, Box.W, Box.H, SolidUiTheme::HudFrame());
				if (TipFont)
				{
					for (int32 LineIndex = 0; LineIndex < Lines.Num(); ++LineIndex)
					{
						const float LineY = Box.Y + Band + Pad + static_cast<float>(LineIndex) * (LineH + LineGap);
						FCanvasTextItem TextItem(
							FVector2D(Box.X + Band + Pad, LineY),
							FText::FromString(Lines[LineIndex]),
							TipFont,
							SolidUiTheme::OakAndBronze().Ink);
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

void ASolidHUD::ToggleDebugPanel()
{
	bShowDebugPanel = !bShowDebugPanel;
}
