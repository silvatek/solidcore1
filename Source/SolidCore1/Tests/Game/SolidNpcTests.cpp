#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Content/SolidContentLookup.h"
#include "Engine/SkeletalMesh.h"
#include "Game/SolidNpc.h"
#if WITH_EDITOR
#include "RetargetEditor/IKRetargeterController.h"
#include "Retargeter/IKRetargeter.h"
#include "Retargeter/RetargetOps/FKChainsOp.h"
#include "Retargeter/RetargetOps/PelvisMotionOp.h"
#include "Rig/IKRigDefinition.h"
#include "RigEditor/IKRigController.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidNpcPlaceTest,
	"SolidCore1.Game.NpcPlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidNpcPlaceTest::RunTest(const FString& Parameters)
{
	const FVector2D Mark(25200.f, 28000.f);
	const FVector2D Place = ASolidNpc::Place(Mark);
	TestTrue(TEXT("the stand keeps the mark's east and west"), FMath::IsNearlyEqual(Place.X, Mark.X));
	TestTrue(
		TEXT("ten metres south"),
		FMath::IsNearlyEqual(Place.Y, Mark.Y - ASolidNpc::SouthOfDragongateCm));
	TestTrue(TEXT("south is one thousand centimetres"), FMath::IsNearlyEqual(ASolidNpc::SouthOfDragongateCm, 1000.f));
	TestTrue(
		TEXT("the face turns north"),
		FMath::IsNearlyEqual(ASolidNpc::FacesCaptainYawDeg, 0.f));
	TestTrue(
		TEXT("beside the stand is one point eight metres"),
		FMath::IsNearlyEqual(ASolidNpc::BesideTheStandCm, 180.f));
	const FVector2D Left = ASolidNpc::PlaceOnCaptainLeft(Mark);
	TestTrue(TEXT("the captain's left stands to the east"), FMath::IsNearlyEqual(Left.X, Place.X - 180.f));
	TestTrue(TEXT("the captain's left keeps the stand's north and south"), FMath::IsNearlyEqual(Left.Y, Place.Y));
	const FVector2D Right = ASolidNpc::PlaceOnCaptainRight(Mark);
	TestTrue(TEXT("the captain's right stands to the west"), FMath::IsNearlyEqual(Right.X, Place.X + 180.f));
	TestTrue(TEXT("the captain's right keeps the stand's north and south"), FMath::IsNearlyEqual(Right.Y, Place.Y));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidNpcRetargetChainsTest,
	"SolidCore1.Game.NpcRetargetChains",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidNpcRetargetChainsTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* Figure = LoadObject<USkeletalMesh>(nullptr, ASolidNpc::FigureMeshPath);
	USkeletalMesh* Viking = SolidContentLookup::FindVikingMesh();
	UTEST_NOT_NULL(TEXT("solidnpc"), Figure);
	UTEST_NOT_NULL(TEXT("the viking mesh"), Viking);

	TestEqual(TEXT("six chains"), ASolidNpc::RetargetChainCount, 6);
	TestTrue(
		TEXT("the spine starts at spine_01"),
		FCString::Strcmp(ASolidNpc::RetargetChain(0).StartBone, TEXT("spine_01")) == 0);
	TestTrue(
		TEXT("the head ends at the head"),
		FCString::Strcmp(ASolidNpc::RetargetChain(5).EndBone, TEXT("head")) == 0);

	const USkeletalMesh* Meshes[] = { Figure, Viking };
	const TCHAR* Names[] = { TEXT("figure"), TEXT("viking") };
	for (int32 MeshIndex = 0; MeshIndex < 2; ++MeshIndex)
	{
		const FReferenceSkeleton& Bones = Meshes[MeshIndex]->GetRefSkeleton();
		for (int32 Index = 0; Index < ASolidNpc::RetargetChainCount; ++Index)
		{
			const FSolidNpcRetargetChain& Chain = ASolidNpc::RetargetChain(Index);
			TestTrue(
				*FString::Printf(TEXT("%s %s starts at %s"), Names[MeshIndex], Chain.Name, Chain.StartBone),
				Bones.FindBoneIndex(Chain.StartBone) != INDEX_NONE);
			TestTrue(
				*FString::Printf(TEXT("%s %s ends at %s"), Names[MeshIndex], Chain.Name, Chain.EndBone),
				Bones.FindBoneIndex(Chain.EndBone) != INDEX_NONE);
		}
	}
	return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidNpcRetargetRigTest,
	"SolidCore1.Game.NpcRetargetRig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidNpcRetargetRigTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* Figure = LoadObject<USkeletalMesh>(nullptr, ASolidNpc::FigureMeshPath);
	USkeletalMesh* Viking = SolidContentLookup::FindVikingMesh();
	UTEST_NOT_NULL(TEXT("solidnpc"), Figure);
	UTEST_NOT_NULL(TEXT("the viking mesh"), Viking);

	const USkeletalMesh* Meshes[] = { Figure, Viking };
	const TCHAR* Names[] = { TEXT("figure"), TEXT("viking") };
	for (int32 MeshIndex = 0; MeshIndex < 2; ++MeshIndex)
	{
		UIKRigDefinition* Rig = ASolidNpc::MakeRetargetRig(const_cast<USkeletalMesh*>(Meshes[MeshIndex]));
		UTEST_NOT_NULL(*FString::Printf(TEXT("%s rig"), Names[MeshIndex]), Rig);
		UIKRigController* Controller = UIKRigController::GetController(Rig);
		UTEST_NOT_NULL(*FString::Printf(TEXT("%s controller"), Names[MeshIndex]), Controller);
		TestEqual(
			*FString::Printf(TEXT("%s pelvis"), Names[MeshIndex]),
			Controller->GetRetargetRoot(),
			FName(TEXT("pelvis")));
		TestEqual(
			*FString::Printf(TEXT("%s chain count"), Names[MeshIndex]),
			Controller->GetRetargetChains().Num(),
			ASolidNpc::RetargetChainCount);
		for (int32 Index = 0; Index < ASolidNpc::RetargetChainCount; ++Index)
		{
			const FSolidNpcRetargetChain& Chain = ASolidNpc::RetargetChain(Index);
			const FName ChainName(Chain.Name);
			TestEqual(
				*FString::Printf(TEXT("%s %s start"), Names[MeshIndex], Chain.Name),
				Controller->GetRetargetChainStartBone(ChainName),
				FName(Chain.StartBone));
			TestEqual(
				*FString::Printf(TEXT("%s %s end"), Names[MeshIndex], Chain.Name),
				Controller->GetRetargetChainEndBone(ChainName),
				FName(Chain.EndBone));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidNpcIdleRetargetTest,
	"SolidCore1.Game.NpcIdleRetarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidNpcIdleRetargetTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* Figure = LoadObject<USkeletalMesh>(nullptr, ASolidNpc::FigureMeshPath);
	USkeletalMesh* Viking = SolidContentLookup::FindVikingMesh();
	UTEST_NOT_NULL(TEXT("solidnpc"), Figure);
	UTEST_NOT_NULL(TEXT("the viking mesh"), Viking);

	UIKRetargeter* Retargeter = ASolidNpc::MakeIdleRetargeter(Viking, Figure);
	UTEST_NOT_NULL(TEXT("idle retargeter"), Retargeter);
	UIKRetargeterController* Controller = UIKRetargeterController::GetController(Retargeter);
	UTEST_NOT_NULL(TEXT("retarget controller"), Controller);

	bool bFoundPelvis = false;
	bool bFoundChains = false;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		if (Cast<UIKRetargetPelvisMotionController>(Controller->GetOpController(Index)))
		{
			FIKRetargetOpBase* Op = Controller->GetRetargetOpByIndex(Index);
			const FIKRetargetPelvisMotionOpSettings* Settings = Op
				? static_cast<const FIKRetargetPelvisMotionOpSettings*>(Op->GetSettings())
				: nullptr;
			UTEST_NOT_NULL(TEXT("pelvis settings"), Settings);
			TestTrue(
				TEXT("pelvis rotation stays at the reference pose"),
				FMath::IsNearlyZero(Settings->RotationAlpha));
			TestTrue(
				TEXT("pelvis translation stays at the standing pose"),
				FMath::IsNearlyZero(Settings->TranslationAlpha));
			TestEqual(TEXT("source pelvis"), Settings->SourcePelvisBone.BoneName, FName(TEXT("pelvis")));
			TestEqual(TEXT("target pelvis"), Settings->TargetPelvisBone.BoneName, FName(TEXT("pelvis")));
			bFoundPelvis = true;
		}
		if (UIKRetargetFKChainsController* Chains =
			Cast<UIKRetargetFKChainsController>(Controller->GetOpController(Index)))
		{
			const FIKRetargetFKChainsOpSettings Settings = Chains->GetSettings();
			TestEqual(TEXT("six chains"), Settings.ChainsToRetarget.Num(), ASolidNpc::RetargetChainCount);
			int32 Driven = 0;
			for (const FRetargetFKChainSettings& Chain : Settings.ChainsToRetarget)
			{
				TestTrue(
					*FString::Printf(TEXT("%s driven"), *Chain.TargetChainName.ToString()),
					Chain.EnableFK);
				TestEqual(
					*FString::Printf(TEXT("%s match scaled chain"), *Chain.TargetChainName.ToString()),
					static_cast<uint8>(Chain.RotationMode),
					static_cast<uint8>(EFKChainRotationMode::MatchScaledChain));
				TestEqual(
					*FString::Printf(TEXT("%s translation off"), *Chain.TargetChainName.ToString()),
					static_cast<uint8>(Chain.TranslationMode),
					static_cast<uint8>(EFKChainTranslationMode::None));
				Driven += Chain.EnableFK ? 1 : 0;
			}
			TestEqual(TEXT("six driven chains"), Driven, ASolidNpc::RetargetChainCount);
			bFoundChains = true;
		}
	}
	TestTrue(TEXT("pelvis op"), bFoundPelvis);
	TestTrue(TEXT("chain op"), bFoundChains);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSolidNpcMakeHuman2RetargetTest,
	"SolidCore1.Game.NpcMakeHuman2Retarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSolidNpcMakeHuman2RetargetTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* Figure = LoadObject<USkeletalMesh>(nullptr, ASolidNpc::RightFigureMeshPath);
	USkeletalMesh* Viking = SolidContentLookup::FindVikingMesh();
	UTEST_NOT_NULL(TEXT("the MakeHuman 2 figure"), Figure);
	UTEST_NOT_NULL(TEXT("the viking mesh"), Viking);

	UIKRigDefinition* Rig = ASolidNpc::MakeRetargetRig(Figure);
	UTEST_NOT_NULL(TEXT("MakeHuman 2 rig"), Rig);
	UIKRigController* RigController = UIKRigController::GetController(Rig);
	UTEST_NOT_NULL(TEXT("MakeHuman 2 rig controller"), RigController);
	TestEqual(TEXT("rooted at root"), RigController->GetRetargetRoot(), FName(TEXT("root")));

	const TCHAR* Starts[] = {
		TEXT("spine05"),
		TEXT("clavicle_L"),
		TEXT("clavicle_R"),
		TEXT("upperleg01_L"),
		TEXT("upperleg01_R"),
		TEXT("neck01"),
	};
	const TCHAR* Ends[] = {
		TEXT("spine01"),
		TEXT("wrist_L"),
		TEXT("wrist_R"),
		TEXT("foot_L"),
		TEXT("foot_R"),
		TEXT("head"),
	};
	for (int32 Index = 0; Index < ASolidNpc::RetargetChainCount; ++Index)
	{
		const FName ChainName(ASolidNpc::RetargetChain(Index).Name);
		TestEqual(
			*FString::Printf(TEXT("%s start"), *ChainName.ToString()),
			RigController->GetRetargetChainStartBone(ChainName),
			FName(Starts[Index]));
		TestEqual(
			*FString::Printf(TEXT("%s end"), *ChainName.ToString()),
			RigController->GetRetargetChainEndBone(ChainName),
			FName(Ends[Index]));
	}

	UIKRetargeter* Retargeter = ASolidNpc::MakeIdleRetargeter(Viking, Figure);
	UTEST_NOT_NULL(TEXT("MakeHuman 2 idle retargeter"), Retargeter);
	UIKRetargeterController* Controller = UIKRetargeterController::GetController(Retargeter);
	UTEST_NOT_NULL(TEXT("MakeHuman 2 retarget controller"), Controller);
	bool bFoundPelvis = false;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		if (Cast<UIKRetargetPelvisMotionController>(Controller->GetOpController(Index)))
		{
			FIKRetargetOpBase* Op = Controller->GetRetargetOpByIndex(Index);
			const FIKRetargetPelvisMotionOpSettings* Settings = Op
				? static_cast<const FIKRetargetPelvisMotionOpSettings*>(Op->GetSettings())
				: nullptr;
			UTEST_NOT_NULL(TEXT("pelvis settings"), Settings);
			TestEqual(TEXT("source pelvis"), Settings->SourcePelvisBone.BoneName, FName(TEXT("pelvis")));
			TestEqual(TEXT("target root"), Settings->TargetPelvisBone.BoneName, FName(TEXT("root")));
			bFoundPelvis = true;
		}
	}
	TestTrue(TEXT("pelvis op"), bFoundPelvis);
	return true;
}
#endif

#endif
