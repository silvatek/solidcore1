#include "HUD/SolidSightChip.h"

#include "HUD/SolidHudTheme.h"
#include "Sight/SolidSight.h"
#include "SolidCharacter.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace SolidSightChipPrivate
{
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

		return EmojiFont.IsValid()
			? FSlateFontInfo(EmojiFont.ToSharedRef(), 28.f, FName(TEXT("Regular")))
			: FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 28);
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
}

ESlateVisibility USolidSightChip::HudVisibility()
{
	return ESlateVisibility::HitTestInvisible;
}

TSharedRef<SWidget> USolidSightChip::RebuildWidget()
{
	const TWeakObjectPtr<USolidSightChip> WeakChip(this);
	const auto SightOf = [WeakChip]()
	{
		if (const USolidSightChip* Chip = WeakChip.Get())
		{
			if (const ASolidCharacter* Captain = Cast<ASolidCharacter>(Chip->GetOwningPlayerPawn()))
			{
				return Captain->GetSight();
			}
		}
		return ESolidSight::True;
	};

	const SolidHudTheme::FSightMarkerChip Chip = SolidHudTheme::SightMarkerChip();
	const FLinearColor Ink(0.12f, 0.08f, 0.05f, 1.f);
	return SNew(SBox)
		.Visibility(EVisibility::HitTestInvisible)
		.WidthOverride(Chip.Width)
		.HeightOverride(Chip.Height)
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(SolidSightChipPrivate::SightMarkerBrush())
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
					.Font(SolidSightChipPrivate::SightMarkerFont())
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
							SolidSightChipPrivate::FalconPlusMark()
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
							SNew(SolidSightChipPrivate::SEagleGlobeMark)
						]
					]
				]
			]
		];
}

void USolidSightChip::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(HudVisibility());
}
