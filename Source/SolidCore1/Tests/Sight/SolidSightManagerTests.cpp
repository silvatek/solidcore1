#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Sight/SolidSightManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidSightManagerToggleTest,
	"SolidCore1.Sight.ManagerToggle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidSightManagerToggleTest::RunTest(const FString& Parameters)
{
	USolidSightManager* Manager = NewObject<USolidSightManager>();
	UTEST_NOT_NULL(TEXT("sight manager"), Manager);

	Manager->BindInput(nullptr);
	Manager->ToggleSightFromInput();
	Manager->Zoom(1.f);
	Manager->LookFromStick(0.f);
	Manager->LookFromPointer();
	Manager->ApplyScriptLook(nullptr, FVector2D::ZeroVector);
	Manager->UnbindInput();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
