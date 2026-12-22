#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SolidCharacter.h"
#include "SolidContentPaths.h"
#include "SolidGameInstance.h"
#include "SolidGameMode.h"
#include "SolidGameState.h"
#include "Company/SolidCaptain.h"
#include "Company/SolidCompany.h"
#include "Events/SolidEvents.h"
#include "Towns/SolidTowns.h"
#include "GameFramework/Pawn.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidGameModeDefaultsTest,
	"SolidCore1.GameMode.Defaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidGameModeDefaultsTest::RunTest(const FString& Parameters)
{
	USolidGameInstance* Instance = NewObject<USolidGameInstance>();
	ASolidGameMode* GameMode = NewObject<ASolidGameMode>(Instance);
	TestNotNull(TEXT("gamemode"), GameMode);
	TestTrue(TEXT("auto terrain streamer"), GameMode->bAutoSpawnTerrainStreamer);
	TestTrue(TEXT("auto companion"), GameMode->bAutoSpawnCompanion);
	TestTrue(TEXT("auto vegetation"), GameMode->bAutoSpawnVegetation);
	TestTrue(TEXT("forest tree density"),
		FMath::IsNearlyEqual(GameMode->ForestTreeDensity, 0.08f));
	TestTrue(TEXT("town building density in range"),
		GameMode->TownBuildingDensity > 0.f && GameMode->TownBuildingDensity <= 1.f);
	TestEqual(TEXT("default companion count Sam+Alex"), ASolidGameMode::DefaultCompanionCount, 2);
	TestNull(TEXT("no companion until Ensure"), GameMode->GetCompanion());
	TestEqual(TEXT("companions empty until Ensure"), GameMode->GetCompanions().Num(), 0);
	TestNotNull(TEXT("company created"), GameMode->GetCompany());
	TestNotNull(TEXT("squad created"), GameMode->GetSquad());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidSquadRecordBodyTest,
	"SolidCore1.GameMode.SquadRecord",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidSquadRecordBodyTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("stronghold coordinates are not a world place"), USolidGameInstance::SquadCoordinatesApply(TEXT("Stronghold")));
	TestTrue(TEXT("world coordinates place the company"), USolidGameInstance::SquadCoordinatesApply(TEXT("World")));
	TestTrue(TEXT("lair coordinates still place the company"), USolidGameInstance::SquadCoordinatesApply(TEXT("Lair")));
	TestTrue(TEXT("a company without the field still places"), USolidGameInstance::SquadCoordinatesApply(TEXT("")));

	const FString Body = USolidGameInstance::SquadRecordBody(TEXT("company"), FVector(22000.f, 26400.f, 800.f));
	TestTrue(TEXT("a squad stores the stand"), Body.Contains(TEXT("\"x\":22000.000")));
	TestTrue(TEXT("a squad stores the northing"), Body.Contains(TEXT("\"y\":26400.000")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidCompanyChoiceLabelTest,
	"SolidCore1.GameMode.CompanyChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidCompanyChoiceLabelTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("four company columns"), USolidGameInstance::CompanyColumnCount, 4);
	TestEqual(TEXT("the name column"), FString(USolidGameInstance::CompanyColumnTitle(0)), FString(TEXT("Name")));
	TestEqual(TEXT("the title column"), FString(USolidGameInstance::CompanyColumnTitle(1)), FString(TEXT("Title")));
	TestEqual(TEXT("the location column"), FString(USolidGameInstance::CompanyColumnTitle(2)), FString(TEXT("Location")));
	TestEqual(TEXT("the modified column"), FString(USolidGameInstance::CompanyColumnTitle(3)), FString(TEXT("Modified")));

	TestEqual(TEXT("no companies"), USolidGameInstance::CompanyChoiceCountFor(0), 0);
	TestEqual(TEXT("six companies"), USolidGameInstance::CompanyChoiceCountFor(6), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidGameModePawnResolutionTest,
	"SolidCore1.GameMode.PawnResolution",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidGameModePawnResolutionTest::RunTest(const FString& Parameters)
{
	UClass* PreferredBp = SolidContentPaths::LoadFirstClass<APawn>(SolidContentPaths::PawnBlueprintClasses());
	ASolidGameMode* GameMode = NewObject<ASolidGameMode>();
	TestNotNull(TEXT("gamemode"), GameMode);
	TestNotNull(TEXT("DefaultPawnClass set"), GameMode->DefaultPawnClass.Get());

	if (PreferredBp)
	{
		TestEqual(TEXT("DefaultPawnClass is preferred BP_SolidCharacter"),
			GameMode->DefaultPawnClass.Get(), PreferredBp);
	}
	else
	{
		TestEqual(TEXT("DefaultPawnClass falls back to C++ SolidCharacter"),
			GameMode->DefaultPawnClass.Get(), ASolidCharacter::StaticClass());
	}

	TestTrue(TEXT("pawn is SolidCharacter or subclass"),
		GameMode->DefaultPawnClass->IsChildOf(ASolidCharacter::StaticClass()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidGameModePortalTownTest,
	"SolidCore1.GameMode.PortalTown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidGameModePortalTownTest::RunTest(const FString& Parameters)
{
	USolidGameInstance* Instance = NewObject<USolidGameInstance>();
	UTEST_NOT_NULL(TEXT("game instance"), Instance);
	ASolidGameMode* GameMode = NewObject<ASolidGameMode>(Instance);
	UTEST_NOT_NULL(TEXT("gamemode"), GameMode);
	USolidGameState* State = Instance->GetConfiguration();
	UTEST_NOT_NULL(TEXT("play state"), State);
	USolidCompany* Company = GameMode->GetCompany();
	UTEST_NOT_NULL(TEXT("company"), Company);
	USolidCaptain* Captain = Company->GetCaptain();
	UTEST_NOT_NULL(TEXT("captain"), Captain);

	TestEqual(
		TEXT("a new game starts at Meagre"),
		static_cast<uint8>(State->MaxStrongholdSize),
		static_cast<uint8>(ESolidStrongholdSize::Meagre));

	GameMode->NoteTownEntry(SolidTowns::Dragongate);

	const int32 DragongateIndex = SolidEvents::FindIndexById(SolidEvents::IdEnterDragongate);
	TestTrue(TEXT("Enter Dragongate has an index"), DragongateIndex != INDEX_NONE);
	if (DragongateIndex != INDEX_NONE)
	{
		TestTrue(TEXT("the destination town fires Enter Dragongate"), State->bFired[DragongateIndex]);
	}
	TestEqual(TEXT("the captain occupies Dragongate"), Captain->OccupiedTown, SolidTowns::Dragongate);
	TestEqual(
		TEXT("Enter Dragongate unlocks every stronghold size"),
		static_cast<uint8>(State->MaxStrongholdSize),
		static_cast<uint8>(ESolidStrongholdSize::Imperious));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
