#include "SolidNpc.h"

#if WITH_EDITOR
#include "AnimPose.h"
#include "Animation/AnimSequence.h"
#include "Retargeter/IKRetargeter.h"
#include "Retargeter/IKRetargetProcessor.h"
#endif

#include "SolidCore1.h"
#include "Components/PoseableMeshComponent.h"
#include "Content/SolidContentLookup.h"
#include "Engine/SkeletalMesh.h"

const TCHAR* ASolidNpc::FigureMeshPath = TEXT("/Game/Characters/MH3/solidnpc.solidnpc");
const TCHAR* ASolidNpc::LeftFigureMeshPath = TEXT("/Game/Characters/MH3/solidnpc_left.solidnpc_left");
const TCHAR* ASolidNpc::RightFigureMeshPath =
	TEXT("/Game/Characters/MH4/solidnpc_mh2/SkeletalMeshes/base.base");

const TCHAR* MakeHuman2WornMeshes[] = {
	TEXT("/Game/Characters/MH4/solidnpc_mh2/SkeletalMeshes/high-poly.high-poly"),
	TEXT("/Game/Characters/MH4/solidnpc_mh2/SkeletalMeshes/rehmanpolanski_viking_tunic.rehmanpolanski_viking_tunic"),
	TEXT("/Game/Characters/MH4/solidnpc_mh2/SkeletalMeshes/rehmanpolanski_viking_pants.rehmanpolanski_viking_pants"),
	TEXT("/Game/Characters/MH4/solidnpc_mh2/SkeletalMeshes/rehmanpolanski_viking_boots.rehmanpolanski_viking_boots"),
};

static bool UsesMakeHuman2Skeleton(const USkeletalMesh* Mesh)
{
	if (!Mesh)
	{
		return false;
	}
	const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
	return Bones.FindBoneIndex(TEXT("spine01")) != INDEX_NONE
		&& Bones.FindBoneIndex(TEXT("pelvis")) == INDEX_NONE;
}

#if WITH_EDITOR
struct FSolidNpcIdleDrive
{
	FIKRetargetProcessor Processor;
	TStrongObjectPtr<UIKRetargeter> Retargeter;
	TStrongObjectPtr<UAnimSequence> Idle;
	bool bReady = false;
};
#endif

namespace
{
#if WITH_EDITOR
	TMap<ASolidNpc*, FSolidNpcIdleDrive> IdleDrives;

	void LogBindPose(USkinnedMeshComponent* BodyMesh, const USkeletalMesh* Figure, const TCHAR* Label);
#endif
}

ASolidNpc::ASolidNpc()
	: FigureMesh(FigureMeshPath)
{
#if WITH_EDITOR
	PrimaryActorTick.bCanEverTick = true;
#else
	PrimaryActorTick.bCanEverTick = false;
#endif

	Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(true);
}

void ASolidNpc::BeginPlay()
{
	Super::BeginPlay();
	BuildVisuals();
}

void ASolidNpc::UseFigure(const TCHAR* MeshPath)
{
	FigureMesh = MeshPath && MeshPath[0] ? MeshPath : FigureMeshPath;
}

void ASolidNpc::BuildVisuals()
{
	if (!Body)
	{
		return;
	}

	const TCHAR* MeshPath = FigureMesh ? FigureMesh : FigureMeshPath;
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, MeshPath);
	if (!Mesh)
	{
		UE_LOG(LogSolid, Warning, TEXT("Npc mesh missing: %s"), MeshPath);
		return;
	}

	Body->SetSkinnedAssetAndUpdate(Mesh);
	if (UsesMakeHuman2Skeleton(Mesh))
	{
		WearMakeHuman2Clothes();
	}
#if WITH_EDITOR
	LogBindPose(Body, Mesh, TEXT("Npc bind"));
	UAnimSequence* Idle = SolidContentLookup::FindVikingIdle();
	if (!ApplyRetargetedIdle(Body, Mesh, Idle, 0.f))
	{
		UE_LOG(LogSolid, Warning, TEXT("Npc idle retarget failed"));
	}
#endif
}

void ASolidNpc::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if WITH_EDITOR
	FSolidNpcIdleDrive* Drive = IdleDrives.Find(this);
	if (!Drive || !Drive->bReady || !Drive->Idle.IsValid() || !Body)
	{
		return;
	}

	const float Length = Drive->Idle->GetPlayLength();
	const float Time = Length > 0.f ? FMath::Fmod(GetGameTimeSinceCreation(), Length) : 0.f;
	ApplyRetargetedIdle(Body, Cast<USkeletalMesh>(Body->GetSkinnedAsset()), Drive->Idle.Get(), Time);
#endif
}

void ASolidNpc::WearMakeHuman2Clothes()
{
	if (WornMeshes.Num() > 0 || !Body)
	{
		return;
	}

	for (const TCHAR* Path : MakeHuman2WornMeshes)
	{
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, Path);
		if (!Mesh)
		{
			UE_LOG(LogSolid, Warning, TEXT("Npc worn mesh missing: %s"), Path);
			continue;
		}

		UPoseableMeshComponent* Worn = NewObject<UPoseableMeshComponent>(this);
		Worn->SetupAttachment(Body);
		Worn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Worn->SetCastShadow(true);
		Worn->RegisterComponent();
		Worn->SetSkinnedAssetAndUpdate(Mesh);
		WornMeshes.Add(Worn);
	}
	StandMakeHuman2OnTheGround();
}

void ASolidNpc::StandMakeHuman2OnTheGround()
{
	if (!Body)
	{
		return;
	}

	float LowestCm = 0.f;
	auto Consider = [&LowestCm](const USkeletalMesh* WornMesh)
	{
		if (!WornMesh)
		{
			return;
		}
		const FBoxSphereBounds Bounds = WornMesh->GetBounds();
		LowestCm = FMath::Min(LowestCm, Bounds.Origin.Z - Bounds.BoxExtent.Z);
	};

	Consider(Cast<USkeletalMesh>(Body->GetSkinnedAsset()));
	for (const UPoseableMeshComponent* Worn : WornMeshes)
	{
		Consider(Worn ? Cast<USkeletalMesh>(Worn->GetSkinnedAsset()) : nullptr);
	}
	if (LowestCm < 0.f)
	{
		Body->SetRelativeLocation(FVector(0.f, 0.f, -LowestCm));
		UE_LOG(LogSolid, Warning, TEXT("Npc ground lift cm: %.1f"), -LowestCm);
	}
}

#if WITH_EDITOR
void ASolidNpc::CopyPoseToWornMeshes()
{
	if (!Body)
	{
		return;
	}

	for (UPoseableMeshComponent* Worn : WornMeshes)
	{
		if (!Worn)
		{
			continue;
		}
		const int32 BoneCount = Worn->GetNumBones();
		for (int32 BoneIndex = 0; BoneIndex < BoneCount; ++BoneIndex)
		{
			const FName Bone = Worn->GetBoneName(BoneIndex);
			Worn->SetBoneTransformByName(
				Bone,
				Body->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace),
				EBoneSpaces::ComponentSpace);
		}
		Worn->RefreshBoneTransforms();
	}
}
#endif

void ASolidNpc::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if WITH_EDITOR
	IdleDrives.Remove(this);
#endif
	Super::EndPlay(EndPlayReason);
}

const FSolidNpcRetargetChain ASolidNpcChains[] = {
	{ TEXT("Spine"), TEXT("spine_01"), TEXT("spine_03") },
	{ TEXT("LeftArm"), TEXT("clavicle_l"), TEXT("hand_l") },
	{ TEXT("RightArm"), TEXT("clavicle_r"), TEXT("hand_r") },
	{ TEXT("LeftLeg"), TEXT("thigh_l"), TEXT("foot_l") },
	{ TEXT("RightLeg"), TEXT("thigh_r"), TEXT("foot_r") },
	{ TEXT("Head"), TEXT("neck_01"), TEXT("head") },
};

static_assert(UE_ARRAY_COUNT(ASolidNpcChains) == ASolidNpc::RetargetChainCount, "Retarget chain count");

const FSolidNpcRetargetChain& ASolidNpc::RetargetChain(const int32 Index)
{
	static const FSolidNpcRetargetChain Empty = { TEXT(""), TEXT(""), TEXT("") };
	if (Index < 0 || Index >= RetargetChainCount)
	{
		return Empty;
	}
	return ASolidNpcChains[Index];
}

#if WITH_EDITOR
#include "AnimPose.h"
#include "Retargeter/IKRetargeter.h"
#include "RetargetEditor/IKRetargeterController.h"
#include "Retargeter/IKRetargetProcessor.h"
#include "Retargeter/IKRetargetProfile.h"
#include "Retargeter/RetargetOps/FKChainsOp.h"
#include "Retargeter/RetargetOps/PelvisMotionOp.h"
#include "Rig/IKRigDefinition.h"
#include "RigEditor/IKRigController.h"

namespace
{
	void DriveEveryChain(UIKRetargeterController& Controller, const int32 ChainOp)
	{
		UIKRetargetFKChainsController* Chains =
			Cast<UIKRetargetFKChainsController>(Controller.GetOpController(ChainOp));
		if (!Chains)
		{
			return;
		}

		FIKRetargetFKChainsOpSettings Settings = Chains->GetSettings();
		for (FRetargetFKChainSettings& Chain : Settings.ChainsToRetarget)
		{
			Chain.EnableFK = true;
			Chain.RotationMode = EFKChainRotationMode::MatchScaledChain;
			Chain.TranslationMode = EFKChainTranslationMode::None;
		}
		Chains->SetSettings(Settings);
	}

	void HoldPelvisTranslation(
		UIKRetargeterController& Controller,
		const int32 PelvisOp,
		const TCHAR* TargetBone)
	{
		UIKRetargetPelvisMotionController* Pelvis =
			Cast<UIKRetargetPelvisMotionController>(Controller.GetOpController(PelvisOp));
		if (!Pelvis)
		{
			return;
		}

		Pelvis->SetSourcePelvisBone(TEXT("pelvis"));
		Pelvis->SetTargetPelvisBone(TargetBone);
		FIKRetargetOpBase* Op = Controller.GetRetargetOpByIndex(PelvisOp);
		FIKRetargetPelvisMotionOpSettings* Settings = Op
			? static_cast<FIKRetargetPelvisMotionOpSettings*>(Op->GetSettings())
			: nullptr;
		if (Settings)
		{
			Settings->RotationAlpha = 0.0;
			Settings->TranslationAlpha = 0.0;
		}
	}

	int32 NamedBone(const TArray<FName>& Names, const TCHAR* Bone)
	{
		return Names.IndexOfByKey(FName(Bone));
	}

	void ComponentReferencePose(const FReferenceSkeleton& Skeleton, TArray<FTransform>& OutPose)
	{
		const TArray<FTransform>& Local = Skeleton.GetRefBonePose();
		OutPose.SetNum(Local.Num());
		for (int32 BoneIndex = 0; BoneIndex < Local.Num(); ++BoneIndex)
		{
			const int32 Parent = Skeleton.GetParentIndex(BoneIndex);
			OutPose[BoneIndex] = Parent == INDEX_NONE ? Local[BoneIndex] : Local[BoneIndex] * OutPose[Parent];
		}
	}

	FVector PoseTranslation(const TArray<FTransform>& Pose, const int32 BoneIndex)
	{
		return Pose.IsValidIndex(BoneIndex) ? Pose[BoneIndex].GetTranslation() : FVector::ZeroVector;
	}

	float RotationDegrees(const FTransform& From, const FTransform& To)
	{
		return FMath::RadiansToDegrees(From.GetRotation().AngularDistance(To.GetRotation()));
	}

	void LogIdlePose(
		UPoseableMeshComponent* BodyMesh,
		const USkeletalMesh* Figure,
		const FRetargetSkeleton& SourceSkeleton,
		const TArray<FTransform>& SourceComponentPose,
		const FRetargetSkeleton& TargetSkeleton,
		const TArray<FTransform>& TargetPose)
	{
		const int32 SourcePelvis = NamedBone(SourceSkeleton.BoneNames, TEXT("pelvis"));
		const int32 OutputPelvis = NamedBone(TargetSkeleton.BoneNames, TEXT("pelvis"));
		TArray<FTransform> ReferencePose;
		int32 ReferencePelvis = INDEX_NONE;
		if (!Figure)
		{
			return;
		}
		ComponentReferencePose(Figure->GetRefSkeleton(), ReferencePose);
		ReferencePelvis = Figure->GetRefSkeleton().FindBoneIndex(TEXT("pelvis"));
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("Npc idle pelvis cm: source %s, reference %s, output %s"),
			*PoseTranslation(SourceComponentPose, SourcePelvis).ToString(),
			*PoseTranslation(ReferencePose, ReferencePelvis).ToString(),
			*PoseTranslation(TargetPose, OutputPelvis).ToString());

		float FarthestCm = 0.f;
		FName FarthestBone = NAME_None;
		const FReferenceSkeleton& ReferenceSkeleton = Figure->GetRefSkeleton();
		for (int32 BoneIndex = 0; BoneIndex < TargetSkeleton.BoneNames.Num() && BoneIndex < TargetPose.Num(); ++BoneIndex)
		{
			const FName BoneName = TargetSkeleton.BoneNames[BoneIndex];
			const int32 ReferenceIndex = ReferenceSkeleton.FindBoneIndex(BoneName);
			if (ReferenceIndex == INDEX_NONE || !ReferencePose.IsValidIndex(ReferenceIndex))
			{
				continue;
			}
			const float MovedCm = FVector::Distance(
				TargetPose[BoneIndex].GetTranslation(),
				ReferencePose[ReferenceIndex].GetTranslation());
			if (MovedCm >= FarthestCm)
			{
				FarthestCm = MovedCm;
				FarthestBone = BoneName;
			}
		}
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("Npc idle farthest bone: %s moved %.1f cm from its reference pose"),
			*FarthestBone.ToString(),
			FarthestCm);

		auto LogLegRotation = [&TargetSkeleton, &TargetPose, &ReferenceSkeleton, &ReferencePose](const TCHAR* Bone)
		{
			const int32 OutputIndex = NamedBone(TargetSkeleton.BoneNames, Bone);
			const int32 ReferenceIndex = ReferenceSkeleton.FindBoneIndex(Bone);
			if (!TargetPose.IsValidIndex(OutputIndex) || !ReferencePose.IsValidIndex(ReferenceIndex))
			{
				return -1.f;
			}
			return RotationDegrees(ReferencePose[ReferenceIndex], TargetPose[OutputIndex]);
		};
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("Npc idle left leg rotation deg: thigh %.1f, foot %.1f"),
			LogLegRotation(TEXT("thigh_l")),
			LogLegRotation(TEXT("foot_l")));

		if (BodyMesh)
		{
			BodyMesh->UpdateBounds();
			UE_LOG(
				LogSolid,
				Warning,
				TEXT("Npc idle bounds extent cm: %s"),
				*BodyMesh->Bounds.GetBox().GetExtent().ToString());
		}
	}

	FTransform PosedBone(const USkinnedMeshComponent& BodyMesh, const FName Bone)
	{
		return BodyMesh.GetBoneTransform(Bone, RTS_Component);
	}

	void LogBindPose(USkinnedMeshComponent* BodyMesh, const USkeletalMesh* Figure, const TCHAR* Label)
	{
		if (!BodyMesh || !Figure || !Label)
		{
			return;
		}

		const FReferenceSkeleton& ReferenceSkeleton = Figure->GetRefSkeleton();
		TArray<FTransform> ReferencePose;
		ComponentReferencePose(ReferenceSkeleton, ReferencePose);
		const int32 Pelvis = ReferenceSkeleton.FindBoneIndex(TEXT("pelvis"));
		const FVector ReferencePelvis = PoseTranslation(ReferencePose, Pelvis);
		const FTransform PosedPelvis = PosedBone(*BodyMesh, TEXT("pelvis"));
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("%s pelvis cm: reference %s, posed %s"),
			Label,
			*ReferencePelvis.ToString(),
			*PosedPelvis.GetTranslation().ToString());

		float FarthestCm = 0.f;
		FName FarthestBone = NAME_None;
		for (int32 BoneIndex = 0; BoneIndex < ReferenceSkeleton.GetNum(); ++BoneIndex)
		{
			if (!ReferencePose.IsValidIndex(BoneIndex))
			{
				continue;
			}
			const FName BoneName = ReferenceSkeleton.GetBoneName(BoneIndex);
			const FTransform Posed = PosedBone(*BodyMesh, BoneName);
			const float MovedCm = FVector::Distance(
				Posed.GetTranslation(),
				ReferencePose[BoneIndex].GetTranslation());
			if (MovedCm >= FarthestCm)
			{
				FarthestCm = MovedCm;
				FarthestBone = BoneName;
			}
		}
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("%s farthest bone: %s moved %.1f cm from its reference pose"),
			Label,
			*FarthestBone.ToString(),
			FarthestCm);

		auto RotationFromReference = [&ReferenceSkeleton, &ReferencePose, BodyMesh](const TCHAR* Bone)
		{
			const int32 ReferenceIndex = ReferenceSkeleton.FindBoneIndex(Bone);
			if (!ReferencePose.IsValidIndex(ReferenceIndex))
			{
				return -1.f;
			}
			return RotationDegrees(ReferencePose[ReferenceIndex], PosedBone(*BodyMesh, Bone));
		};
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("%s left leg rotation deg: thigh %.1f, foot %.1f"),
			Label,
			RotationFromReference(TEXT("thigh_l")),
			RotationFromReference(TEXT("foot_l")));

		UE_LOG(
			LogSolid,
			Warning,
			TEXT("%s left leg scale: thigh %s, calf %s, foot %s"),
			Label,
			*PosedBone(*BodyMesh, TEXT("thigh_l")).GetScale3D().ToString(),
			*PosedBone(*BodyMesh, TEXT("calf_l")).GetScale3D().ToString(),
			*PosedBone(*BodyMesh, TEXT("foot_l")).GetScale3D().ToString());
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("%s foot cm: %s"),
			Label,
			*PosedBone(*BodyMesh, TEXT("foot_l")).GetTranslation().ToString());

		BodyMesh->UpdateBounds();
		UE_LOG(
			LogSolid,
			Warning,
			TEXT("%s bounds extent cm: %s"),
			Label,
			*BodyMesh->Bounds.GetBox().GetExtent().ToString());
	}
}

UIKRigDefinition* ASolidNpc::MakeRetargetRig(USkeletalMesh* Mesh)
{
	if (!Mesh)
	{
		return nullptr;
	}

	UIKRigDefinition* Rig = NewObject<UIKRigDefinition>(GetTransientPackage());
	UIKRigController* Controller = UIKRigController::GetController(Rig);
	if (!Controller || !Controller->SetSkeletalMesh(Mesh))
	{
		return nullptr;
	}

	const bool bMakeHuman2 = UsesMakeHuman2Skeleton(Mesh);
	const FSolidNpcRetargetChain MakeHuman2Chains[] = {
		{ TEXT("Spine"), TEXT("spine05"), TEXT("spine01") },
		{ TEXT("LeftArm"), TEXT("clavicle_L"), TEXT("wrist_L") },
		{ TEXT("RightArm"), TEXT("clavicle_R"), TEXT("wrist_R") },
		{ TEXT("LeftLeg"), TEXT("upperleg01_L"), TEXT("foot_L") },
		{ TEXT("RightLeg"), TEXT("upperleg01_R"), TEXT("foot_R") },
		{ TEXT("Head"), TEXT("neck01"), TEXT("head") },
	};
	static_assert(UE_ARRAY_COUNT(MakeHuman2Chains) == RetargetChainCount, "MakeHuman 2 chain count");

	Controller->SetRetargetRoot(bMakeHuman2 ? TEXT("root") : TEXT("pelvis"));
	for (int32 Index = 0; Index < RetargetChainCount; ++Index)
	{
		const FSolidNpcRetargetChain& Chain = bMakeHuman2 ? MakeHuman2Chains[Index] : RetargetChain(Index);
		const FName Added = Controller->AddRetargetChain(
			Chain.Name,
			Chain.StartBone,
			Chain.EndBone,
			NAME_None);
		if (Added.IsNone())
		{
			return nullptr;
		}
	}
	return Rig;
}

UIKRetargeter* ASolidNpc::MakeIdleRetargeter(USkeletalMesh* Viking, USkeletalMesh* Figure)
{
	if (!Viking || !Figure)
	{
		return nullptr;
	}

	UIKRigDefinition* SourceRig = MakeRetargetRig(Viking);
	UIKRigDefinition* TargetRig = MakeRetargetRig(Figure);
	UIKRetargeter* Retargeter = NewObject<UIKRetargeter>(GetTransientPackage());
	UIKRetargeterController* Controller = UIKRetargeterController::GetController(Retargeter);
	if (!SourceRig || !TargetRig || !Controller)
	{
		return nullptr;
	}

	Controller->SetIKRig(ERetargetSourceOrTarget::Source, SourceRig);
	Controller->SetIKRig(ERetargetSourceOrTarget::Target, TargetRig);
	Controller->SetPreviewMesh(ERetargetSourceOrTarget::Source, Viking);
	Controller->SetPreviewMesh(ERetargetSourceOrTarget::Target, Figure);
	const int32 PelvisOp = Controller->AddRetargetOp(TEXT("/Script/IKRig.IKRetargetPelvisMotionOp"));
	const int32 ChainOp = Controller->AddRetargetOp(TEXT("/Script/IKRig.IKRetargetFKChainsOp"));
	if (PelvisOp == INDEX_NONE || ChainOp == INDEX_NONE)
	{
		return nullptr;
	}

	Controller->AutoMapChains(EAutoMapChainType::Exact, true);
	HoldPelvisTranslation(
		*Controller,
		PelvisOp,
		UsesMakeHuman2Skeleton(Figure) ? TEXT("root") : TEXT("pelvis"));
	DriveEveryChain(*Controller, ChainOp);

	UIKRetargetFKChainsController* Chains =
		Cast<UIKRetargetFKChainsController>(Controller->GetOpController(ChainOp));
	if (!Chains || Chains->GetSettings().ChainsToRetarget.Num() != RetargetChainCount)
	{
		return nullptr;
	}
	return Retargeter;
}

bool ASolidNpc::ApplyRetargetedIdle(
	UPoseableMeshComponent* BodyMesh,
	USkeletalMesh* Figure,
	UAnimSequence* Idle,
	const float TimeSeconds)
{
	USkeletalMesh* Viking = SolidContentLookup::FindVikingMesh();
	if (!BodyMesh || !Figure || !Idle || !Viking)
	{
		return false;
	}

	FSolidNpcIdleDrive& Drive = IdleDrives.FindOrAdd(this);
	if (!Drive.bReady)
	{
		UIKRetargeter* Retargeter = MakeIdleRetargeter(Viking, Figure);
		if (!Retargeter)
		{
			return false;
		}

		Drive.Retargeter.Reset(Retargeter);
		Drive.Idle.Reset(Idle);
		FRetargetInitParameters Init;
		Init.SourceSkeletalMesh = Viking;
		Init.TargetSkeletalMesh = Figure;
		Init.RetargeterAsset = Retargeter;
		Drive.Processor.Initialize(Init);
		Drive.bReady = Drive.Processor.IsInitialized();
		if (!Drive.bReady)
		{
			return false;
		}
	}

	FAnimPoseEvaluationOptions Options;
	Options.OptionalSkeletalMesh = Viking;
	Options.bExtractRootMotion = false;
	Options.bIncorporateRootMotionIntoPose = true;
	Options.bShouldRetarget = false;
	FAnimPose SourcePose;
	UAnimPoseExtensions::GetAnimPoseAtTime(Idle, TimeSeconds, Options, SourcePose);

	const FRetargetSkeleton& SourceSkeleton = Drive.Processor.GetSkeleton(ERetargetSourceOrTarget::Source);
	TArray<FTransform> SourceComponentPose;
	SourceComponentPose.SetNum(SourceSkeleton.BoneNames.Num());
	for (int32 BoneIndex = 0; BoneIndex < SourceSkeleton.BoneNames.Num(); ++BoneIndex)
	{
		SourceComponentPose[BoneIndex] = UAnimPoseExtensions::GetBonePose(
			SourcePose,
			SourceSkeleton.BoneNames[BoneIndex],
			EAnimPoseSpaces::World);
		SourceComponentPose[BoneIndex].SetScale3D(FVector::OneVector);
	}

	FRetargetProfile Profile;
	Profile.FillProfileWithAssetSettings(Drive.Retargeter.Get());
	FRetargetRunParameters Params;
	Params.SourceGlobalPose = &SourceComponentPose;
	Params.Profile = &Profile;
	const TArray<FTransform>& TargetPose = Drive.Processor.RunRetargeter(Params);

	const FRetargetSkeleton& TargetSkeleton = Drive.Processor.GetSkeleton(ERetargetSourceOrTarget::Target);
	const int32 BoneCount = FMath::Min(TargetSkeleton.BoneNames.Num(), TargetPose.Num());
	for (int32 BoneIndex = 0; BoneIndex < BoneCount; ++BoneIndex)
	{
		BodyMesh->SetBoneTransformByName(
			TargetSkeleton.BoneNames[BoneIndex],
			TargetPose[BoneIndex],
			EBoneSpaces::ComponentSpace);
	}
	BodyMesh->RefreshBoneTransforms();
	CopyPoseToWornMeshes();
	if (TimeSeconds == 0.f)
	{
		LogIdlePose(BodyMesh, Figure, SourceSkeleton, SourceComponentPose, TargetSkeleton, TargetPose);
	}
	return BoneCount > 0;
}
#else
UIKRigDefinition* ASolidNpc::MakeRetargetRig(USkeletalMesh*)
{
	return nullptr;
}
#endif
