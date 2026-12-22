#include "SolidNameSigns.h"
#include "Company/SolidCompany.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "HUD/SolidPointer.h"
#include "Player/SolidClickMove.h"
#include "SolidCharacter.h"
#include "SolidGameMode.h"
#include "Strongholds/SolidNameSign.h"
#include "Strongholds/SolidStronghold.h"
#include "Towns/SolidTownSigns.h"
#include "UI/SolidUiTheme.h"
#include "UI/SolidUiLook.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

namespace
{
	struct FLetter
	{
		FKey Key;
		TCHAR Lower = 0;
		TCHAR Upper = 0;
	};

	struct FDigit
	{
		FKey Key;
		TCHAR Char = 0;
	};

	const FLetter Letters[] = {
		{ EKeys::A, TEXT('a'), TEXT('A') },
		{ EKeys::B, TEXT('b'), TEXT('B') },
		{ EKeys::C, TEXT('c'), TEXT('C') },
		{ EKeys::D, TEXT('d'), TEXT('D') },
		{ EKeys::E, TEXT('e'), TEXT('E') },
		{ EKeys::F, TEXT('f'), TEXT('F') },
		{ EKeys::G, TEXT('g'), TEXT('G') },
		{ EKeys::H, TEXT('h'), TEXT('H') },
		{ EKeys::I, TEXT('i'), TEXT('I') },
		{ EKeys::J, TEXT('j'), TEXT('J') },
		{ EKeys::K, TEXT('k'), TEXT('K') },
		{ EKeys::L, TEXT('l'), TEXT('L') },
		{ EKeys::M, TEXT('m'), TEXT('M') },
		{ EKeys::N, TEXT('n'), TEXT('N') },
		{ EKeys::O, TEXT('o'), TEXT('O') },
		{ EKeys::P, TEXT('p'), TEXT('P') },
		{ EKeys::Q, TEXT('q'), TEXT('Q') },
		{ EKeys::R, TEXT('r'), TEXT('R') },
		{ EKeys::S, TEXT('s'), TEXT('S') },
		{ EKeys::T, TEXT('t'), TEXT('T') },
		{ EKeys::U, TEXT('u'), TEXT('U') },
		{ EKeys::V, TEXT('v'), TEXT('V') },
		{ EKeys::W, TEXT('w'), TEXT('W') },
		{ EKeys::X, TEXT('x'), TEXT('X') },
		{ EKeys::Y, TEXT('y'), TEXT('Y') },
		{ EKeys::Z, TEXT('z'), TEXT('Z') },
	};

	const FDigit Digits[] = {
		{ EKeys::Zero, TEXT('0') },
		{ EKeys::One, TEXT('1') },
		{ EKeys::Two, TEXT('2') },
		{ EKeys::Three, TEXT('3') },
		{ EKeys::Four, TEXT('4') },
		{ EKeys::Five, TEXT('5') },
		{ EKeys::Six, TEXT('6') },
		{ EKeys::Seven, TEXT('7') },
		{ EKeys::Eight, TEXT('8') },
		{ EKeys::Nine, TEXT('9') },
		{ EKeys::NumPadZero, TEXT('0') },
		{ EKeys::NumPadOne, TEXT('1') },
		{ EKeys::NumPadTwo, TEXT('2') },
		{ EKeys::NumPadThree, TEXT('3') },
		{ EKeys::NumPadFour, TEXT('4') },
		{ EKeys::NumPadFive, TEXT('5') },
		{ EKeys::NumPadSix, TEXT('6') },
		{ EKeys::NumPadSeven, TEXT('7') },
		{ EKeys::NumPadEight, TEXT('8') },
		{ EKeys::NumPadNine, TEXT('9') },
	};

	TCHAR CharacterFor(const FKey& Key, const bool bUpper)
	{
		if (Key == EKeys::SpaceBar)
		{
			return TEXT(' ');
		}
		for (const FLetter& Letter : Letters)
		{
			if (Letter.Key == Key)
			{
				return bUpper ? Letter.Upper : Letter.Lower;
			}
		}
		for (const FDigit& Digit : Digits)
		{
			if (Digit.Key == Key)
			{
				return Digit.Char;
			}
		}
		return 0;
	}
}

FString SolidNameSigns::Keep(const FString& Typed)
{
	FString Trimmed = Typed.TrimStartAndEnd();
	if (Trimmed.Len() > MaxCharacters)
	{
		Trimmed = Trimmed.Left(MaxCharacters).TrimEnd();
	}
	return Trimmed;
}

bool SolidNameSigns::ApplyKey(FString& Line, const FKey& Key, const bool bUpper)
{
	if (Key == EKeys::BackSpace)
	{
		if (Line.IsEmpty())
		{
			return false;
		}
		Line.LeftChopInline(1);
		return true;
	}

	const TCHAR Char = CharacterFor(Key, bUpper);
	if (Char == 0 || Line.Len() >= MaxCharacters)
	{
		return false;
	}
	Line.AppendChar(Char);
	return true;
}

float SolidNameSigns::BoardWidthCm(const FString& Name)
{
	return SolidTownSigns::BoardWidthCm(Name);
}

float SolidNameSigns::BoardHeightCm()
{
	return SolidTownSigns::TextWorldSize * 1.6f;
}

FVector SolidNameSigns::PoleLocalCm(const FSolidNameSignPlace& Place, const FString& Name)
{
	const FVector2D Out = Place.Outward.GetSafeNormal();
	const FVector2D Side = Out.IsNearlyZero() ? FVector2D(0.f, 1.f) : Out;
	const float Reach = StepCm + BoardWidthCm(Name) * 0.5f;
	return Place.FrameEdgeCm + FVector(Side.X, Side.Y, 0.f) * Reach;
}

SolidNameSigns::FWorldPlace SolidNameSigns::WorldPlace(
	const FSolidStronghold& Stronghold,
	const USolidWorldChart* Map,
	const FVector2D WorldMinXY,
	const FVector2D WorldMaxXY)
{
	const float Yaw = Stronghold.ExteriorYawDeg(Map, WorldMinXY, WorldMaxXY);
	const FSolidNameSignPlace Place = Stronghold.NameSign();
	const FVector Local = PoleLocalCm(Place, Stronghold.Name);
	const FVector WorldPoint = FTransform(
		FRotator(0.f, Yaw, 0.f),
		FVector(Stronghold.Location.X, Stronghold.Location.Y, 0.f)).TransformPosition(Local);
	FWorldPlace Out;
	Out.XY = FVector2D(WorldPoint.X, WorldPoint.Y);
	Out.YawDeg = Yaw + Place.YawDeg;
	return Out;
}

const FString& FSolidStrongholdName::GetTitle() const
{
	return Title;
}

const FString& FSolidStrongholdName::GetDraft() const
{
	return Draft;
}

FString& FSolidStrongholdName::GetDraft()
{
	return Draft;
}

void FSolidStrongholdName::Open(const FString& Current)
{
	Title = Current;
	Draft = Current;
	bConfirmChosen = false;
	FSolidUiPanel::Open();
	Widget.Reset();
	BuildWidget();
}

void FSolidStrongholdName::Close()
{
	Draft.Reset();
	bConfirmChosen = false;
	ConfirmButton.Reset();
	CancelButton.Reset();
	Widget.Reset();
	FSolidUiPanel::Close();
}

bool FSolidStrongholdName::HandleKey(const FKey Key, UWorld* LiveWorld)
{
	if (!IsOpen())
	{
		return false;
	}
	if (Key == KeySeen && GFrameCounter == KeyFrame)
	{
		return true;
	}
	KeySeen = Key;
	KeyFrame = GFrameCounter;

	bool bShift = false;
	bool bCaps = false;
	bool bAlt = false;
	if (const APlayerController* PC = LiveWorld ? LiveWorld->GetFirstPlayerController() : nullptr)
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
		return false;
	}
	Type(Key, bShift != bCaps);
	return true;
}

void FSolidStrongholdName::Type(const FKey& Key, const bool bUpper)
{
	if (!IsOpen())
	{
		return;
	}
	SolidNameSigns::ApplyKey(Draft, Key, bUpper);
	Widget.Reset();
	BuildWidget();
}

bool FSolidStrongholdName::Accept(FString& OutKept)
{
	if (!IsOpen())
	{
		return false;
	}
	const FString Kept = SolidNameSigns::Keep(Draft);
	Close();
	if (Kept.IsEmpty())
	{
		return false;
	}
	OutKept = Kept;
	return true;
}

bool FSolidStrongholdName::IsLaunchClick(const FSolidMouseInfo& Mouse, UWorld* LiveWorld)
{
	if (!LiveWorld)
	{
		return false;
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
			if (!SolidPointer::RayHitsBox(Mouse.Origin, Mouse.Direction, Box, SolidClickMove::MaxRayCm))
			{
				continue;
			}
			ASolidGameMode* GameMode = LiveWorld->GetAuthGameMode<ASolidGameMode>();
			const USolidCompany* Company = GameMode ? GameMode->GetCompany() : nullptr;
			const FSolidStronghold* Stronghold = Company ? Company->GetStronghold() : nullptr;
			if (!Stronghold)
			{
				return false;
			}
			Open(Stronghold->Name);
			return true;
		}
	}
	return false;
}

bool FSolidStrongholdName::HandlesOverlayClick() const
{
	return true;
}

bool FSolidStrongholdName::TakePendingConfirmClick()
{
	return TakeConfirm();
}

bool FSolidStrongholdName::ConfirmAfterSelect()
{
	return TakeConfirm();
}

FSolidPanelResult FSolidStrongholdName::Confirm(UWorld* LiveWorld)
{
	FSolidPanelResult Result;
	if (!IsOpen())
	{
		return Result;
	}

	FString Kept;
	if (Accept(Kept))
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
	Result.bHideSelf = true;
	return Result;
}

bool FSolidStrongholdName::TakeConfirm()
{
	const bool bChosen = bConfirmChosen;
	bConfirmChosen = false;
	return bChosen;
}

bool FSolidStrongholdName::SelectAt(const float X, const float Y)
{
	if (SolidUiLook::Contains(ConfirmButton, X, Y))
	{
		bConfirmChosen = true;
		return true;
	}
	if (SolidUiLook::Contains(CancelButton, X, Y))
	{
		RequestClose();
		return true;
	}
	return false;
}

void FSolidStrongholdName::BuildWidget()
{
	const SolidUiTheme::FPalette Palette = SolidUiTheme::OakAndBronze();
	const FSlateFontInfo Font = SolidUiLook::Font();

	ConfirmButton = SolidUiLook::UnselectedButton(
		SolidNameSigns::ConfirmLabel,
		FOnClicked::CreateLambda([this]()
		{
			bConfirmChosen = true;
			return FReply::Handled();
		}));
	CancelButton = SolidUiLook::UnselectedButton(
		SolidNameSigns::CancelLabel,
		FOnClicked::CreateLambda([this]()
		{
			RequestClose();
			return FReply::Handled();
		}));

	TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	Body->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 8.f))
		[SolidUiLook::Line(Title, Palette.Title, Font)];
	Body->AddSlot()
		.AutoHeight()
		.Padding(FMargin(0.f, 0.f, 0.f, 12.f))
		[SolidUiLook::Line(Draft.IsEmpty() ? FString(TEXT(" ")) : Draft, Palette.Ink, Font)];

	TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
	Buttons->AddSlot().AutoWidth().Padding(FMargin(0.f, 0.f, 8.f, 0.f))[ConfirmButton.ToSharedRef()];
	Buttons->AddSlot().AutoWidth()[CancelButton.ToSharedRef()];
	Body->AddSlot().AutoHeight().HAlign(HAlign_Center)[Buttons];

	Widget = SolidUiLook::MenuPanel(Body);
}
