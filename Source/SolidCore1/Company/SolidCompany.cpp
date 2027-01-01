#include "Company/SolidCompany.h"
#include "Company/SolidSquad.h"
#include "Inventory/SolidItemType.h"
#include "SolidBodyMesh.h"
#include "SolidClipLocomotion.h"
#include "SolidCore1.h"
#include "Terrain/SolidWorldChart.h"
#include "UObject/SoftObjectPath.h"

namespace
{
	const FSolidBattlePlan* FindStandardPlan(const FString& Name)
	{
		for (const FSolidBattlePlan& Plan : SolidBattlePlans::Standard())
		{
			if (Plan.Is(Name))
			{
				return &Plan;
			}
		}
		return nullptr;
	}

	void AddDefaultBattlePlans(TArray<FSolidBattlePlan>& Plans)
	{
		if (const FSolidBattlePlan* Starter = FindStandardPlan(TEXT("Starter")))
		{
			Plans.Add(*Starter);
		}
	}
}

USolidCaptain* USolidCompany::GetCaptain()
{
	if (!Captain)
	{
		Captain = NewObject<USolidCaptain>(this, TEXT("Captain"));
	}
	return Captain;
}

USolidSquad* USolidCompany::EnsureSquad()
{
	if (!Squad)
	{
		Squad = NewObject<USolidSquad>(this, TEXT("Squad"));
	}
	return Squad;
}

USolidSquad* USolidCompany::BeginLeaveDraft()
{
	if (Squad)
	{
		return Squad;
	}
	EnsureSquad();
	Squad->InitializeFromCompany(this);
	if (bHasKeptSquadDetails)
	{
		Squad->SetAssignedBattlePlans(KeptAssignedBattlePlanIds);
		Squad->SetSelectedCompanions(KeptSelectedCompanions);
		if (Squad->GetAssignedBattlePlan(KeptActiveAssignedSlot))
		{
			Squad->SelectAssignedSlot(KeptActiveAssignedSlot);
		}
	}
	return Squad;
}

void USolidCompany::CancelLeaveDraft()
{
	Squad = nullptr;
}

void USolidCompany::EndLiveSquad()
{
	if (Squad)
	{
		KeptAssignedBattlePlanIds = Squad->GetAssignedBattlePlanIds();
		KeptActiveAssignedSlot = Squad->GetActiveAssignedSlot();
		KeptSelectedCompanions = Squad->GetSelectedCompanionIndices();
		bHasKeptSquadDetails = true;
		Squad = nullptr;
	}
}

void USolidCompany::InitializeDefaultBattlePlans()
{
	if (AvailableBattlePlans.Num() > 0)
	{
		return;
	}

	AddDefaultBattlePlans(AvailableBattlePlans);
}

bool USolidCompany::HasOnlyDefaultBattlePlans() const
{
	if (AvailableBattlePlans.Num() == 0)
	{
		return false;
	}
	for (const FSolidBattlePlan& Available : AvailableBattlePlans)
	{
		bool bStandard = false;
		for (const FSolidBattlePlan& Standard : SolidBattlePlans::Standard())
		{
			if (Available.SameAs(Standard))
			{
				bStandard = true;
				break;
			}
		}
		if (!bStandard)
		{
			return false;
		}
	}
	return true;
}

const FSolidBattlePlan* USolidCompany::GetBattlePlan(const int32 Index) const
{
	return AvailableBattlePlans.IsValidIndex(Index) ? &AvailableBattlePlans[Index] : nullptr;
}

const FSolidBattlePlan* USolidCompany::GetBattlePlanById(const int32 Id) const
{
	const int32 Index = FindBattlePlanIndexById(Id);
	return Index == INDEX_NONE ? nullptr : &AvailableBattlePlans[Index];
}

int32 USolidCompany::FindBattlePlanIndexByName(const FString& Name) const
{
	for (int32 Index = 0; Index < AvailableBattlePlans.Num(); ++Index)
	{
		if (AvailableBattlePlans[Index].Is(Name))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 USolidCompany::FindBattlePlanIndexById(const int32 Id) const
{
	if (Id == 0 || Id == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < AvailableBattlePlans.Num(); ++Index)
	{
		if (AvailableBattlePlans[Index].Id == Id)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 USolidCompany::AddBattlePlan(const FSolidBattlePlan& Plan)
{
	FSolidBattlePlan Stored = Plan;
	if (Stored.Id == 0 || FindBattlePlanIndexById(Stored.Id) != INDEX_NONE)
	{
		do
		{
			Stored.Id = FMath::Rand();
		}
		while (Stored.Id == 0 || FindBattlePlanIndexById(Stored.Id) != INDEX_NONE);
	}
	return AvailableBattlePlans.Add(Stored);
}

bool USolidCompany::EnableBattlePlan(const FString& Name)
{
	if (FindBattlePlanIndexByName(Name) != INDEX_NONE)
	{
		return true;
	}
	const FSolidBattlePlan* Standard = nullptr;
	for (const FSolidBattlePlan& Plan : SolidBattlePlans::Standard())
	{
		if (Plan.Is(Name))
		{
			Standard = &Plan;
			break;
		}
	}
	if (!Standard)
	{
		return false;
	}
	AvailableBattlePlans.Add(*Standard);
	return true;
}

bool USolidCompany::DisableBattlePlan(const FString& Name)
{
	const int32 Index = FindBattlePlanIndexByName(Name);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	AvailableBattlePlans.RemoveAt(Index);
	return true;
}

int32 USolidCompany::AddCompanion(const FSolidCompanion& Companion)
{
	return AllCompanions.Add(Companion);
}

namespace
{
	void AddCatalogCompanion(TArray<FSolidCompanion>& Catalog, const TCHAR* Name, const ESolidVocation Vocation)
	{
		FSolidCompanion Companion;
		Companion.Name = Name;
		Companion.Vocation = Vocation;
		SolidCompanionColors::ColorsForName(
			Companion.Name, Companion.TorsoColor, Companion.LegColor, Companion.SkinColor);
		const FSolidBodyParams Seed = FSolidBodyParams::FromSeed(SolidBodyMesh::SeedForName(Companion.Name));
		const FSolidBodyControls Controls = SolidBodyControls::FromSeed(Seed);
		Companion.BodyHeight = Controls.Height;
		Companion.BodyBuild = Controls.Build;
		Companion.BodyGender = Controls.Gender;
		Companion.WeaponId = SolidItemType::IdCrudeSpear;
		Companion.ArmourId = SolidItemType::IdRags;
		Catalog.Add(Companion);
	}
}

namespace SolidCompanions
{
	/** Sam, Alex, Max, Morgan, and Quinn. Built once. Later calls return this same list. */
	const TArray<FSolidCompanion>& AllCompanions()
	{
		static const TArray<FSolidCompanion> Catalog = []
		{
			TArray<FSolidCompanion> Built;
			AddCatalogCompanion(Built, TEXT("Sam"), ESolidVocation::Rogue);
			AddCatalogCompanion(Built, TEXT("Alex"), ESolidVocation::Warrior);
			AddCatalogCompanion(Built, TEXT("Max"), ESolidVocation::Cleric);
			AddCatalogCompanion(Built, TEXT("Morgan"), ESolidVocation::Mage);
			AddCatalogCompanion(Built, TEXT("Quinn"), ESolidVocation::Warrior);
			return Built;
		}();
		return Catalog;
	}
}

void USolidCompany::InitializeDefaultCharacterMeshes()
{
	if (AllCharacterMeshes.Num() > 0)
	{
		return;
	}

	AllCharacterMeshes.Add({
		TEXT("Viking"),
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(SolidClipLocomotion::DefaultMeshPath)),
		TEXT("SK_Viking")});
}

void USolidCompany::InitializeDefaultCompanions()
{
	SolidCompanions::AllCompanions();
	InitializeDefaultCharacterMeshes();
}

void USolidCompany::InitializeStartingStronghold()
{
	if (ActiveStronghold)
	{
		return;
	}

	USolidWorldChart* Chart = NewObject<USolidWorldChart>(this);
	FSolidWorldChartMark Mark;
	if (!Chart
		|| !Chart->LoadDefault()
		|| !Chart->FindStrongholdMarker(ESolidStrongholdSize::Meagre, ESolidStrongholdType::Dungeon, Mark))
	{
		UE_LOG(LogSolid, Error, TEXT("Company: the chart has no Meagre Dungeon."));
		return;
	}

	ActiveStronghold = SolidStronghold::Make(
		Mark.StrongholdType,
		Mark.StrongholdSize,
		Mark.TerrainPoint,
		FVector2D::ZeroVector);
	if (ActiveStronghold)
	{
		ActiveStronghold->Orientation = ESolidStrongholdOrientation::NorthFace;
		ActiveStronghold->Name = SolidStronghold::StartingStrongholdName;
		ActiveStronghold->Furnishings = SolidStrongholdFurniture::StartingFurnishings();
	}
}

void USolidCompany::SetStronghold(TUniquePtr<FSolidStronghold> Stronghold)
{
	ActiveStronghold = MoveTemp(Stronghold);
}

TUniquePtr<FSolidStronghold> USolidCompany::TakeStronghold()
{
	return MoveTemp(ActiveStronghold);
}

void SolidCompanionColors::PaletteForName(
	const FString& Name,
	FLinearColor& OutTorso,
	FLinearColor& OutLegs)
{
	const FString Lower = Name.ToLower();
	FRandomStream Stream(static_cast<int32>(FCrc::StrCrc32(*Lower) ^ 0xC0107u));
	const uint8 Hue = static_cast<uint8>(Stream.GetFraction() * 255.f);
	const uint8 Sat = static_cast<uint8>(FMath::Lerp(90.f, 190.f, Stream.GetFraction()));
	const uint8 Val = static_cast<uint8>(FMath::Lerp(80.f, 180.f, Stream.GetFraction()));
	OutTorso = FLinearColor::MakeFromHSV8(Hue, Sat, Val);

	const uint8 LegHue = static_cast<uint8>(
		(static_cast<int32>(Hue) + 48 + static_cast<int32>(Stream.GetFraction() * 70.f)) & 255);
	const uint8 LegSat = static_cast<uint8>(FMath::Lerp(15.f, 70.f, Stream.GetFraction()));
	const uint8 LegVal = static_cast<uint8>(FMath::Lerp(22.f, 65.f, Stream.GetFraction()));
	OutLegs = FLinearColor::MakeFromHSV8(LegHue, LegSat, LegVal);
}

void SolidCompanionColors::ColorsForName(
	const FString& Name,
	FLinearColor& OutTorso,
	FLinearColor& OutLegs,
	FLinearColor& OutSkin)
{
	PaletteForName(Name, OutTorso, OutLegs);
	OutSkin = SkinPink();
	if (Name.Equals(TEXT("Sam"), ESearchCase::IgnoreCase))
	{
		OutTorso = ShirtRed();
		OutLegs = TrouserBlue();
	}
	else if (Name.Equals(TEXT("Alex"), ESearchCase::IgnoreCase))
	{
		OutTorso = TrouserBlue();
		OutLegs = ShirtRed();
	}
}

const FSolidCharacterMesh* USolidCompany::GetCharacterMesh(const int32 Index) const
{
	return AllCharacterMeshes.IsValidIndex(Index) ? &AllCharacterMeshes[Index] : nullptr;
}

int32 USolidCompany::FindCharacterMeshIndexByName(const FString& Name) const
{
	for (int32 Index = 0; Index < AllCharacterMeshes.Num(); ++Index)
	{
		if (AllCharacterMeshes[Index].Name.Equals(Name, ESearchCase::IgnoreCase))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

TSoftObjectPtr<USkeletalMesh> USolidCompany::GetMeshForCompanion(const FSolidCompanion& Companion) const
{
	if (const FSolidCharacterMesh* CharacterMesh = GetCharacterMesh(Companion.CharacterMeshIndex))
	{
		return CharacterMesh->Mesh;
	}
	return TSoftObjectPtr<USkeletalMesh>();
}

const FSolidCompanion* USolidCompany::GetCompanion(const int32 Index) const
{
	return AllCompanions.IsValidIndex(Index) ? &AllCompanions[Index] : nullptr;
}

bool USolidCompany::SetCompanionBodyControls(
	const int32 Index,
	const float Height,
	const float Build,
	const float Gender)
{
	if (!AllCompanions.IsValidIndex(Index))
	{
		return false;
	}
	FSolidCompanion& Companion = AllCompanions[Index];
	if (Companion.BodyHeight == Height && Companion.BodyBuild == Build && Companion.BodyGender == Gender)
	{
		return false;
	}
	Companion.BodyHeight = Height;
	Companion.BodyBuild = Build;
	Companion.BodyGender = Gender;
	return true;
}

int32 USolidCompany::FindCompanionIndexByName(const FString& Name) const
{
	for (int32 Index = 0; Index < AllCompanions.Num(); ++Index)
	{
		if (AllCompanions[Index].Name.Equals(Name, ESearchCase::IgnoreCase))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}
