#include "SolidCharacterEditor.h"
#include "SolidCharacterStage.h"
#include "SolidBodyMesh.h"
#include "SolidBodyParams.h"
#include "SolidCharacter.h"
#include "SolidGameMode.h"
#include "Company/SolidCompany.h"
#include "Company/SolidCompanionCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameViewportClient.h"
#include "InputCoreTypes.h"
#include "UI/SolidUiTheme.h"
#include "UI/SolidUiLook.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"

namespace
{
	const TCHAR* VocationName(const ESolidVocation Vocation)
	{
		switch (Vocation)
		{
		case ESolidVocation::Warrior: return TEXT("Warrior");
		case ESolidVocation::Rogue: return TEXT("Rogue");
		case ESolidVocation::Mage: return TEXT("Mage");
		case ESolidVocation::Cleric: return TEXT("Cleric");
		default: return TEXT("Companion");
		}
	}

	void AddChannel(TArray<FString>& Lines, const TCHAR* Label, const float Value)
	{
		Lines.Add(FString::Printf(TEXT("%s %.2f"), Label, Value));
	}

	void AddColor(TArray<FString>& Lines, const TCHAR* Label, const FLinearColor& Color)
	{
		Lines.Add(FString::Printf(TEXT("%s %.2f %.2f %.2f"), Label, Color.R, Color.G, Color.B));
	}

	/** Bone name beside the pointer while the skeleton is showing. */
	class SCharacterEditorBoneTip : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCharacterEditorBoneTip)
		{
		}
		SLATE_END_ARGS()

		void Construct(const FArguments&, FSolidCharacterEditor* InEditor)
		{
			Editor = InEditor;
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
			if (!Editor)
			{
				return LayerId;
			}
			const FString& Tip = Editor->GetSkeletonBoneTip();
			if (Tip.IsEmpty() || !FSlateApplication::IsInitialized())
			{
				return LayerId;
			}

			const FVector2D Local = AllottedGeometry.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
			const FSlateFontInfo Font = SolidUiLook::Font();
			const FVector2D Size = AllottedGeometry.GetLocalSize();
			FVector2D At(Local.X + 28.f, Local.Y + 22.f);
			const FVector2D TextSize(static_cast<float>(Tip.Len()) * 8.f, 16.f);
			if (At.X + TextSize.X > Size.X - 8.f)
			{
				At.X = Local.X - TextSize.X - 12.f;
			}
			if (At.Y + TextSize.Y > Size.Y - 8.f)
			{
				At.Y = Local.Y - TextSize.Y - 12.f;
			}
			FSlateDrawElement::MakeText(
				OutDrawElements,
				LayerId,
				AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(At)),
				Tip,
				Font,
				ESlateDrawEffect::None,
				FLinearColor::Black);
			return LayerId;
		}

	private:
		FSolidCharacterEditor* Editor = nullptr;
	};
}

int32 SolidCharacterEditor::WrapIndex(const int32 Index, const int32 Delta, const int32 Count)
{
	if (Count <= 0)
	{
		return 0;
	}

	int32 Wrapped = (Index + Delta) % Count;
	if (Wrapped < 0)
	{
		Wrapped += Count;
	}
	return Wrapped;
}

void SolidCharacterEditor::Describe(const FSolidCompanion& Companion, TArray<FString>& OutLines)
{
	OutLines.Reset();
	OutLines.Add(Companion.Name);
	OutLines.Add(VocationName(Companion.Vocation));

	const FSolidBodyParams Seed = FSolidBodyParams::FromSeed(SolidBodyMesh::SeedForName(Companion.Name));
	FSolidBodyControls Controls;
	Controls.Height = Companion.BodyHeight;
	Controls.Build = Companion.BodyBuild;
	Controls.Gender = Companion.BodyGender;
	const FSolidBodyParams Params = SolidBodyControls::Resolve(Seed, Controls);

	AddChannel(OutLines, TEXT("Height"), Controls.Height);
	AddChannel(OutLines, TEXT("Build"), Controls.Build);
	AddChannel(OutLines, TEXT("Gender"), Controls.Gender);
	AddChannel(OutLines, TEXT("Shoulder width"), Params.ShoulderWidth);
	AddChannel(OutLines, TEXT("Hip width"), Params.HipWidth);
	AddChannel(OutLines, TEXT("Torso girth"), Params.TorsoGirth);
	AddChannel(OutLines, TEXT("Arm length"), Params.ArmLength);
	AddChannel(OutLines, TEXT("Leg length"), Params.LegLength);
	AddChannel(OutLines, TEXT("Head size"), Params.HeadSize);
	AddChannel(OutLines, TEXT("Neck length"), Params.NeckLength);
	AddChannel(OutLines, TEXT("Bulk"), Params.Bulk);
	AddColor(OutLines, TEXT("Shirt"), Companion.TorsoColor);
	AddColor(OutLines, TEXT("Trousers"), Companion.LegColor);
	AddColor(OutLines, TEXT("Skin"), Companion.SkinColor);
	OutLines.Add(TEXT("Left / Right"));
	OutLines.Add(TEXT("Up / Down"));
	OutLines.Add(TEXT("Page Up / Page Down"));
	OutLines.Add(TEXT("Esc  open world"));
}

FString SolidCharacterEditor::SkeletonHint(const bool bSkeleton)
{
	return bSkeleton ? TEXT("Space  body") : TEXT("Space  skeleton");
}

FString SolidCharacterEditor::TurnClockwiseHint()
{
	return TEXT("Home  clockwise");
}

FString SolidCharacterEditor::TurnAnticlockwiseHint()
{
	return TEXT("End  anticlockwise");
}

int32 SolidCharacterEditor::SliderForLine(const FString& Line)
{
	if (Line.StartsWith(TEXT("Height ")))
	{
		return SolidBodyControls::Height;
	}
	if (Line.StartsWith(TEXT("Build ")))
	{
		return SolidBodyControls::Build;
	}
	if (Line.StartsWith(TEXT("Gender ")))
	{
		return SolidBodyControls::Gender;
	}
	return INDEX_NONE;
}

FSolidSliderRow SolidCharacterEditor::MakeSliderRow(
	const int32 Slider,
	const float LabelX,
	const float LineY,
	const float LineH,
	const float TextRight)
{
	FSolidSliderRow Row;
	Row.Slider = Slider;
	Row.X = LabelX;
	Row.Y = LineY;
	Row.H = LineH;
	Row.Bar.X = TextRight + SliderBarGap;
	Row.Bar.Y = LineY;
	Row.Bar.W = SliderBarWidth;
	Row.Bar.H = LineH;
	return Row;
}

FSolidSliderHit SolidCharacterEditor::HitSliders(
	const FSolidSliderRow* Rows,
	const int32 Count,
	const float X,
	const float Y)
{
	FSolidSliderHit Hit;
	if (!Rows || Count <= 0)
	{
		return Hit;
	}

	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (Rows[Index].Bar.Contains(X, Y))
		{
			Hit.Slider = Rows[Index].Slider;
			Hit.Kind = ESolidSliderHit::Bar;
			return Hit;
		}
	}

	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FSolidSliderRow& Row = Rows[Index];
		if (Y >= Row.Y && Y <= Row.Y + Row.H && X >= Row.X && X < Row.Bar.X)
		{
			Hit.Slider = Row.Slider;
			Hit.Kind = ESolidSliderHit::Label;
			return Hit;
		}
	}
	return Hit;
}

float SolidCharacterEditor::BarFraction(const FSolidSliderBar& Bar, const float X)
{
	if (Bar.W <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	return FMath::Clamp((X - Bar.X) / Bar.W, 0.f, 1.f);
}

int32 FSolidCharacterEditor::GetCompanionIndex() const
{
	return CompanionIndex;
}

void FSolidCharacterEditor::MoveCompanion(const int32 Delta, const int32 Count)
{
	CompanionIndex = SolidCharacterEditor::WrapIndex(CompanionIndex, Delta, Count);
}

int32 FSolidCharacterEditor::GetSlider() const
{
	return Slider;
}

void FSolidCharacterEditor::MoveSlider(const int32 Delta)
{
	Slider = SolidBodyControls::WrapSlider(Slider, Delta);
}

void FSolidCharacterEditor::SetSlider(const int32 Value)
{
	if (Value < 0 || Value >= SolidBodyControls::Count)
	{
		return;
	}
	Slider = Value;
}

bool FSolidCharacterEditor::IsSkeleton() const
{
	return bSkeleton;
}

void FSolidCharacterEditor::SetSkeleton(const bool bShow)
{
	bSkeleton = bShow;
	if (!bSkeleton)
	{
		SkeletonBoneTip.Reset();
	}
}

void FSolidCharacterEditor::SetSkeletonBoneTip(const FString& Tip)
{
	SkeletonBoneTip = Tip;
}

bool FSolidCharacterEditor::HidesHud() const
{
	return true;
}

bool FSolidCharacterEditor::FreezesCamera() const
{
	return true;
}

void FSolidCharacterEditor::Open()
{
	CompanionIndex = 0;
	Slider = 0;
	bSkeleton = false;
	SkeletonBoneTip.Reset();
	EndDrag();
	Lines.Reset();
	LabelWidgets.Reset();
	BarWidgets.Reset();
	Widget.Reset();
	FSolidUiPanel::Open();
}

void FSolidCharacterEditor::Close()
{
	bSkeleton = false;
	SkeletonBoneTip.Reset();
	EndDrag();
	Lines.Reset();
	LabelWidgets.Reset();
	BarWidgets.Reset();
	Widget.Reset();
	if (ASolidCharacterStage* LiveStage = Stage.Get())
	{
		LiveStage->Destroy();
	}
	Stage.Reset();
	bPointerWasDown = false;
	FSolidUiPanel::Close();
	SyncStage(HostWorld.Get());
}

void FSolidCharacterEditor::AfterShow(UWorld* LiveWorld)
{
	if (LiveWorld)
	{
		HostWorld = LiveWorld;
	}
	if (ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr)
	{
		GameMode->EnsureCompanyAndSquad();
	}
	Refresh(LiveWorld);
	SyncStage(LiveWorld);
}

ASolidCharacterStage* FSolidCharacterEditor::GetStage() const
{
	return Stage.Get();
}

void FSolidCharacterEditor::SyncStage(UWorld* LiveWorld)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!IsOpen())
	{
		if (GameMode)
		{
			GameMode->ShowWorld();
		}
		if (ASolidCharacterStage* LiveStage = Stage.Get())
		{
			LiveStage->Destroy();
		}
		Stage.Reset();
		return;
	}

	if (GameMode)
	{
		GameMode->HideWorld();
	}
	if (!LiveWorld)
	{
		return;
	}
	if (!Stage.IsValid())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Stage = LiveWorld->SpawnActor<ASolidCharacterStage>(
			ASolidCharacterStage::StaticClass(),
			FTransform::Identity,
			Params);
	}
	ASolidCharacterStage* LiveStage = Stage.Get();
	if (!LiveStage || !GameMode)
	{
		return;
	}

	const USolidCompany* Company = GameMode->GetCompany();
	const FSolidCompanion* Companion = Company ? Company->GetCompanion(CompanionIndex) : nullptr;
	if (Companion)
	{
		LiveStage->ShowCompanion(*Companion);
	}
	LiveStage->SetSkeletonLines(bSkeleton);
}

void FSolidCharacterEditor::ToggleSkeleton(UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return;
	}
	SetSkeleton(!IsSkeleton());
	Refresh(LiveWorld);
	if (ASolidCharacterStage* LiveStage = Stage.Get())
	{
		LiveStage->SetSkeletonLines(bSkeleton);
	}
	if (LiveWorld)
	{
		if (ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			GameMode->GetUiManager().RefreshShownWidget();
		}
	}
}

void FSolidCharacterEditor::TurnClockwise()
{
	if (!IsOpen())
	{
		return;
	}
	if (ASolidCharacterStage* LiveStage = Stage.Get())
	{
		LiveStage->AddPreviewYaw(SolidCharacterEditor::TurnYawDelta(true));
	}
}

void FSolidCharacterEditor::TurnAnticlockwise()
{
	if (!IsOpen())
	{
		return;
	}
	if (ASolidCharacterStage* LiveStage = Stage.Get())
	{
		LiveStage->AddPreviewYaw(SolidCharacterEditor::TurnYawDelta(false));
	}
}

void FSolidCharacterEditor::ApplySliderFraction(UWorld* LiveWorld, const int32 SliderIndex, const float Fraction)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !IsOpen())
	{
		return;
	}
	USolidCompany* Company = GameMode->GetCompany();
	const FSolidCompanion* Record = Company ? Company->GetCompanion(CompanionIndex) : nullptr;
	if (!Record)
	{
		return;
	}

	const FString Name = Record->Name;
	FSolidBodyControls Controls;
	Controls.Height = Record->BodyHeight;
	Controls.Build = Record->BodyBuild;
	Controls.Gender = Record->BodyGender;
	SolidBodyControls::SetFraction(Controls, SliderIndex, Fraction);
	if (!Company->SetCompanionBodyControls(CompanionIndex, Controls.Height, Controls.Build, Controls.Gender))
	{
		return;
	}
	PushBodyToSquad(LiveWorld, Name, Controls.Height, Controls.Build, Controls.Gender);
	SyncStage(LiveWorld);
}

void FSolidCharacterEditor::UpdatePointer(UWorld* LiveWorld, const bool bDown)
{
	if (!IsOpen())
	{
		EndDrag();
		SetSkeletonBoneTip(FString());
		bPointerWasDown = false;
		return;
	}

	ASolidCharacterStage* LiveStage = Stage.Get();
	float HoverX = 0.f;
	float HoverY = 0.f;
	PointerAbsolute(HoverX, HoverY);
	SetSkeletonBoneTip(LiveStage ? LiveStage->BoneUnderPointer(HoverX, HoverY) : FString());

	if (bDown && !bPointerWasDown)
	{
		int32 HitSlider = 0;
		bool bBar = false;
		float Fraction = 0.f;
		if (Press(HoverX, HoverY, HitSlider, bBar, Fraction))
		{
			if (bBar)
			{
				ApplySliderFraction(LiveWorld, HitSlider, Fraction);
			}
			Refresh(LiveWorld);
			if (LiveWorld)
			{
				if (ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
				{
					GameMode->GetUiManager().RefreshShownWidget();
				}
			}
		}
	}
	else if (bDown && IsDragging())
	{
		int32 HitSlider = 0;
		float Fraction = 0.f;
		if (Drag(HoverX, HitSlider, Fraction))
		{
			ApplySliderFraction(LiveWorld, HitSlider, Fraction);
		}
	}
	else if (!bDown)
	{
		EndDrag();
	}
	bPointerWasDown = bDown;
}

void FSolidCharacterEditor::Move(const int32 Delta)
{
	MoveSlider(Delta);
}

void FSolidCharacterEditor::NudgeSlider(UWorld* LiveWorld, const int32 Direction)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !IsOpen())
	{
		return;
	}
	USolidCompany* Company = GameMode->GetCompany();
	const FSolidCompanion* Record = Company ? Company->GetCompanion(CompanionIndex) : nullptr;
	if (!Record)
	{
		return;
	}

	const FString Name = Record->Name;
	FSolidBodyControls Controls;
	Controls.Height = Record->BodyHeight;
	Controls.Build = Record->BodyBuild;
	Controls.Gender = Record->BodyGender;
	SolidBodyControls::Nudge(Controls, Slider, Direction);
	if (!Company->SetCompanionBodyControls(CompanionIndex, Controls.Height, Controls.Build, Controls.Gender))
	{
		return;
	}
	PushBodyToSquad(LiveWorld, Name, Controls.Height, Controls.Build, Controls.Gender);
	SyncStage(LiveWorld);
}

void FSolidCharacterEditor::PushBodyToSquad(
	UWorld* LiveWorld,
	const FString& Name,
	const float Height,
	const float Build,
	const float Gender)
{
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

bool FSolidCharacterEditor::HandleKey(const FKey Key, UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return false;
	}
	if (Key == EKeys::Up)
	{
		MoveSlider(-1);
		return true;
	}
	if (Key == EKeys::Down)
	{
		MoveSlider(1);
		return true;
	}
	if (Key == EKeys::Left)
	{
		NudgeSlider(LiveWorld, -1);
		return true;
	}
	if (Key == EKeys::Right)
	{
		NudgeSlider(LiveWorld, 1);
		return true;
	}
	if (Key == EKeys::PageUp)
	{
		StepCompanion(LiveWorld, -1);
		return true;
	}
	if (Key == EKeys::PageDown)
	{
		StepCompanion(LiveWorld, 1);
		return true;
	}
	if (Key == EKeys::SpaceBar)
	{
		ToggleSkeleton(LiveWorld);
		return true;
	}
	if (Key == EKeys::Home)
	{
		TurnClockwise();
		return true;
	}
	if (Key == EKeys::End)
	{
		TurnAnticlockwise();
		return true;
	}
	return false;
}

void FSolidCharacterEditor::StepCompanion(UWorld* LiveWorld, const int32 Delta)
{
	ASolidGameMode* GameMode = LiveWorld ? LiveWorld->GetAuthGameMode<ASolidGameMode>() : nullptr;
	if (!GameMode || !IsOpen())
	{
		return;
	}
	const USolidCompany* Company = GameMode->GetCompany();
	const int32 Count = Company ? Company->GetCompanionCount() : 0;
	MoveCompanion(Delta, Count);
	Refresh(LiveWorld);
	SyncStage(LiveWorld);
}

void FSolidCharacterEditor::PointerAbsolute(float& X, float& Y) const
{
	if (FSlateApplication::IsInitialized())
	{
		const FVector2D Cursor = FSlateApplication::Get().GetCursorPos();
		X = Cursor.X;
		Y = Cursor.Y;
	}
}

float FSolidCharacterEditor::BarFractionAt(const int32 SliderIndex, const float X) const
{
	if (SliderIndex < 0 || SliderIndex >= BarWidgets.Num() || !BarWidgets[SliderIndex].IsValid())
	{
		return 0.f;
	}
	const FGeometry& Geometry = BarWidgets[SliderIndex]->GetCachedGeometry();
	const FVector2D Local = Geometry.AbsoluteToLocal(FVector2D(X, 0.f));
	const float Width = Geometry.GetLocalSize().X;
	if (Width <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}
	return FMath::Clamp(Local.X / Width, 0.f, 1.f);
}

bool FSolidCharacterEditor::Poll(UWorld* LiveWorld, const bool bDown)
{
	const bool bRefreshed = IsOpen() && Refresh(LiveWorld);
	LevelCamera(LiveWorld);
	UpdatePointer(LiveWorld, bDown);
	return bRefreshed;
}

void FSolidCharacterEditor::LevelCamera(UWorld* LiveWorld)
{
	if (!IsOpen() || !LiveWorld)
	{
		return;
	}

	APlayerController* Player = LiveWorld->GetFirstPlayerController();
	if (!Player)
	{
		return;
	}

	FRotator Level = Player->GetControlRotation();
	Level.Pitch = 0.f;
	Level.Roll = 0.f;
	Player->SetControlRotation(Level);
}

bool FSolidCharacterEditor::Refresh(UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return false;
	}

	const USolidCompany* Company = nullptr;
	if (LiveWorld)
	{
		if (const ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>())
		{
			Company = GameMode->GetCompany();
		}
	}
	const FSolidCompanion* Companion = Company ? Company->GetCompanion(CompanionIndex) : nullptr;
	Lines.Reset();
	if (Companion)
	{
		SolidCharacterEditor::Describe(*Companion, Lines);
		SliderFraction[SolidBodyControls::Height] = SolidBodyControls::Fraction(
			SolidBodyControls::Height, Companion->BodyHeight);
		SliderFraction[SolidBodyControls::Build] = SolidBodyControls::Fraction(
			SolidBodyControls::Build, Companion->BodyBuild);
		SliderFraction[SolidBodyControls::Gender] = SolidBodyControls::Fraction(
			SolidBodyControls::Gender, Companion->BodyGender);
	}
	else
	{
		Lines.Add(TEXT("Character editor"));
		Lines.Add(TEXT("No companions"));
		Lines.Add(TEXT("Esc  open world"));
		SliderFraction[0] = 0.f;
		SliderFraction[1] = 0.f;
		SliderFraction[2] = 0.f;
	}
	Lines.Add(SolidCharacterEditor::SkeletonHint(bSkeleton));
	Lines.Add(SolidCharacterEditor::TurnClockwiseHint());
	Lines.Add(SolidCharacterEditor::TurnAnticlockwiseHint());
	Widget.Reset();
	BuildWidget();
	return true;
}

bool FSolidCharacterEditor::Press(float X, float Y, int32& OutSlider, bool& bBar, float& OutFraction)
{
	PointerAbsolute(X, Y);
	bBar = false;
	OutFraction = 0.f;
	for (int32 Index = 0; Index < BarWidgets.Num(); ++Index)
	{
		if (SolidUiLook::Contains(BarWidgets[Index], X, Y))
		{
			SetSlider(Index);
			OutSlider = Index;
			bDragging = true;
			DragSlider = Index;
			bBar = true;
			OutFraction = BarFractionAt(Index, X);
			return true;
		}
	}
	for (int32 Index = 0; Index < LabelWidgets.Num(); ++Index)
	{
		if (SolidUiLook::Contains(LabelWidgets[Index], X, Y))
		{
			SetSlider(Index);
			OutSlider = Index;
			EndDrag();
			return true;
		}
	}
	return false;
}

bool FSolidCharacterEditor::Drag(float X, int32& OutSlider, float& OutFraction)
{
	if (!bDragging)
	{
		return false;
	}
	float Y = 0.f;
	PointerAbsolute(X, Y);
	SetSlider(DragSlider);
	OutSlider = DragSlider;
	OutFraction = BarFractionAt(DragSlider, X);
	return true;
}

void FSolidCharacterEditor::EndDrag()
{
	bDragging = false;
	DragSlider = INDEX_NONE;
}

bool FSolidCharacterEditor::IsDragging() const
{
	return bDragging;
}

void FSolidCharacterEditor::BuildWidget()
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const FSlateFontInfo Font = SolidUiLook::Font();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	LabelWidgets.Reset();
	BarWidgets.Reset();
	LabelWidgets.SetNum(SolidBodyControls::Count);
	BarWidgets.SetNum(SolidBodyControls::Count);

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	for (const FString& Line : Lines)
	{
		const int32 LineSlider = SolidCharacterEditor::SliderForLine(Line);
		const bool bSelected = LineSlider != INDEX_NONE && LineSlider == Slider;
		TSharedRef<SWidget> Label = bSelected
			? SolidUiLook::SelectedLine(Line)
			: SolidUiLook::UnselectedLine(Line, Palette.Ink);
		if (LineSlider == INDEX_NONE)
		{
			Body->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))[Label];
			continue;
		}

		LabelWidgets[LineSlider] = Label;
		const float Fraction = SliderFraction[LineSlider];
		TSharedRef<SWidget> Bar = SNew(SBox)
			.MinDesiredWidth(SolidCharacterEditor::SliderBarWidth)
			.MinDesiredHeight(16.f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBorder)
					.BorderImage(White)
					.BorderBackgroundColor(Palette.Recess)
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				[
					SNew(SBox)
					.MinDesiredWidth(SolidCharacterEditor::SliderBarWidth * Fraction)
					.MinDesiredHeight(16.f)
					[
						SNew(SBorder)
						.BorderImage(White)
						.BorderBackgroundColor(bSelected ? Palette.Title : Palette.Bronze)
					]
				]
			];
		BarWidgets[LineSlider] = Bar;
		Body->AddSlot().AutoHeight().Padding(FMargin(0.f, 1.f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Label]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(SolidCharacterEditor::SliderBarGap, 0.f, 0.f, 0.f))[Bar]
		];
	}

	Widget = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SolidUiLook::MenuPanel(Body)
		]
		+ SOverlay::Slot()
		[
			SNew(SCharacterEditorBoneTip, this)
		];
}
