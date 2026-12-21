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

	TestEqual(
		TEXT("the manager starts in true sight"),
		static_cast<uint8>(Manager->GetSight()),
		static_cast<uint8>(ESolidSight::True));
	TestTrue(TEXT("the manager starts in true sight"), Manager->IsTrueSight());
	Manager->SetSight(ESolidSight::Raven);
	TestFalse(TEXT("raven sight is not true sight"), Manager->IsTrueSight());
	Manager->SetSight(ESolidSight::Falcon);
	TestTrue(TEXT("the manager holds falcon sight"), Manager->IsFalconSight());
	Manager->SetSight(ESolidSight::Eagle);
	TestTrue(TEXT("the manager holds eagle sight"), Manager->IsEagleSight());
	Manager->SetSight(ESolidSight::True);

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
