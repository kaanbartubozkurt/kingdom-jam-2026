#include "ScapegoatKingAssetsCommandlet.h"
#include "ScapegoatGuardAssetsCommandlet.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace1D.h"
#include "Animation/Skeleton.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_PoseSnapshot.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_TwoWayBlend.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Factories/AnimBlueprintFactory.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Math/RotationMatrix.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ScapegoatGuard.h"
#include "ScapegoatGuardAnimation.h"
#include "ScapegoatKingAnimation.h"
#include "UObject/SavePackage.h"

namespace
{
	constexpr TCHAR KingRigPath[] = TEXT("/Game/Scapegoat/Art/Characters/King/Rig/");
	constexpr TCHAR KingAnimationPath[] = TEXT("/Game/Scapegoat/Art/Characters/King/Animation/");

	template<typename T>
	T* FindCharacterAsset(const TCHAR* Folder, const TCHAR* Name)
	{
		return LoadObject<T>(nullptr, *(FString(Folder) + Name + TEXT(".") + Name), nullptr, LOAD_NoWarn);
	}

	UPackage* CreateCharacterPackage(const TCHAR* Folder, const TCHAR* Name)
	{
		return CreatePackage(*(FString(Folder) + Name));
	}

	bool SaveCharacterAsset(UObject& Asset)
	{
		UPackage* Package = Asset.GetOutermost();
		Package->MarkPackageDirty();
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, &Asset,
			*FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension()), SaveArgs);
	}

	bool ConnectPosePin(UEdGraph& Graph, UEdGraphPin* From, UEdGraphPin* To)
	{
		return From && To && Graph.GetSchema()->TryCreateConnection(From, To);
	}

	bool ReadAnimationProperty(UEdGraph& Graph, UEdGraphPin* Dest, FName Property, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_VariableGet> Creator(Graph);
		UK2Node_VariableGet* Getter = Creator.CreateNode();
		Getter->VariableReference.SetSelfMember(Property);
		Getter->NodePosX = X;
		Getter->NodePosY = Y;
		Creator.Finalize();
		return ConnectPosePin(Graph, Getter->GetValuePin(), Dest);
	}

	template<typename TAnimation>
	bool ConnectCharacterGraph(UAnimBlueprint& Blueprint, UBlendSpace1D& Space)
	{
		TArray<UEdGraph*> Graphs;
		Blueprint.GetAllGraphs(Graphs);
		for (UEdGraph* Graph : Graphs)
		{
			UAnimGraphNode_Root* Root = nullptr;
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				if ((Root = Cast<UAnimGraphNode_Root>(Node)))
				{
					break;
				}
			}
			if (!Root)
			{
				continue;
			}
			FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> PlayerCreator(*Graph);
			UAnimGraphNode_BlendSpacePlayer* Player = PlayerCreator.CreateNode();
			Player->Node.SetBlendSpace(&Space);
			PlayerCreator.Finalize();
			for (FOptionalPinFromProperty& Pin : Player->ShowPinForProperties)
			{
				if (Pin.PropertyName == TEXT("PlayRate"))
				{
					Pin.bShowPin = true;
				}
			}
			Player->ReconstructNode();
			FGraphNodeCreator<UAnimGraphNode_Slot> SlotCreator(*Graph);
			UAnimGraphNode_Slot* Slot = SlotCreator.CreateNode();
			Slot->Node.SlotName = TAnimation::ActionSlot;
			Slot->Node.bAlwaysUpdateSourcePose = true;
			Slot->NodePosX = 270;
			SlotCreator.Finalize();
			FGraphNodeCreator<UAnimGraphNode_PoseSnapshot> SnapshotCreator(*Graph);
			UAnimGraphNode_PoseSnapshot* Snapshot = SnapshotCreator.CreateNode();
			Snapshot->Node.Mode = ESnapshotSourceMode::NamedSnapshot;
			Snapshot->Node.SnapshotName = TAnimation::RecoveryPoseName;
			Snapshot->NodePosX = 270;
			Snapshot->NodePosY = 195;
			SnapshotCreator.Finalize();
			FGraphNodeCreator<UAnimGraphNode_TwoWayBlend> RecoveryCreator(*Graph);
			UAnimGraphNode_TwoWayBlend* Recovery = RecoveryCreator.CreateNode();
			Recovery->NodePosX = 535;
			RecoveryCreator.Finalize();
			Root->NodePosX = 780;
			return ReadAnimationProperty(*Graph, Player->FindPin(TEXT("X")),
					GET_MEMBER_NAME_CHECKED(TAnimation, GroundGait), -250, 12)
				&& ReadAnimationProperty(*Graph, Player->FindPin(TEXT("PlayRate")),
					GET_MEMBER_NAME_CHECKED(TAnimation, StrideRate), -250, 88)
				&& ReadAnimationProperty(*Graph, Recovery->FindPin(TEXT("Alpha")),
					GET_MEMBER_NAME_CHECKED(TAnimation, RecoveryPoseWeight), 270, 286)
				&& ConnectPosePin(*Graph, Player->FindPin(TEXT("Pose")), Slot->FindPin(TEXT("Source")))
				&& ConnectPosePin(*Graph, Slot->FindPin(TEXT("Pose")), Recovery->FindPin(TEXT("A")))
				&& ConnectPosePin(*Graph, Snapshot->FindPin(TEXT("Pose")), Recovery->FindPin(TEXT("B")))
				&& ConnectPosePin(*Graph, Recovery->FindPin(TEXT("Pose")), Root->FindPin(TEXT("Result")));
		}
		return false;
	}

	struct FCharacterBody
	{
		const TCHAR* Bone;
		const TCHAR* Parent;
		const TCHAR* End; // Use the midpoint of the bind segment for limbs.
		FVector Centre;
		FVector Axis;
		float Radius;
		float Length;
		float Mass;
		float Swing;
		float Twist;
	};

	TArray<FTransform> GetComponentBindPose(const FReferenceSkeleton& Ref)
	{
		TArray<FTransform> Global = Ref.GetRefBonePose();
		for (int32 Index = 1; Index < Global.Num(); ++Index)
		{
			Global[Index] *= Global[Ref.GetParentIndex(Index)];
		}
		return Global;
	}

	bool BuildCharacterPhysics(USkeletalMesh& Mesh, const TCHAR* Folder, const TCHAR* Name,
		TConstArrayView<FCharacterBody> Bodies, float GeometryScale = 1.f, bool bCapsulesInComponentSpace = false)
	{
		if (UPhysicsAsset* Existing = FindCharacterAsset<UPhysicsAsset>(Folder, Name))
		{
			Mesh.SetPhysicsAsset(Existing);
			return true;
		}
		const FReferenceSkeleton& Ref = Mesh.GetRefSkeleton();
		const TArray<FTransform> Global = GetComponentBindPose(Ref);
		UPhysicsAsset* Physics = NewObject<UPhysicsAsset>(CreateCharacterPackage(Folder, Name),
			Name, RF_Public | RF_Standalone);
		for (const FCharacterBody& Body : Bodies)
		{
			const int32 Index = Ref.FindBoneIndex(Body.Bone);
			const int32 End = Body.End ? Ref.FindBoneIndex(Body.End) : INDEX_NONE;
			const int32 Parent = Body.Parent ? Ref.FindBoneIndex(Body.Parent) : INDEX_NONE;
			if (Index == INDEX_NONE || (Body.End && End == INDEX_NONE) || (Body.Parent && Parent == INDEX_NONE))
			{
				UE_LOG(LogTemp, Error, TEXT("%s missing physics joint %s."), Name, Body.Bone);
				return false;
			}
			const FTransform& Frame = Global[Index];
			const FVector Centre = End == INDEX_NONE ? Body.Centre * GeometryScale : (Frame.GetLocation() + Global[End].GetLocation()) * .5;
			const FVector Axis = End == INDEX_NONE ? Body.Axis : (Global[End].GetLocation() - Frame.GetLocation()).GetSafeNormal();
			USkeletalBodySetup* Setup = NewObject<USkeletalBodySetup>(Physics);
			Setup->BoneName = Body.Bone;
			Setup->DefaultInstance.SetMassOverride(Body.Mass, true);
			Setup->DefaultInstance.LinearDamping = 1.1f;
			Setup->DefaultInstance.AngularDamping = 3.2f;
			Setup->DefaultInstance.bUseCCD = GeometryScale == 1.f;
			FKSphylElem& Shape = Setup->AggGeom.SphylElems.AddDefaulted_GetRef();
			Shape.Center = Frame.InverseTransformPosition(Centre);
			Shape.Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Frame.InverseTransformVectorNoScale(Axis)).Rotator();
			// Chaos applies the bind bone's scale when it creates the capsule.
			const double CapsuleScale = bCapsulesInComponentSpace ? Frame.GetScale3D().GetAbsMax() : 1.;
			Shape.Radius = Body.Radius * GeometryScale / CapsuleScale;
			Shape.Length = Body.Length * GeometryScale / CapsuleScale;
			Setup->CreatePhysicsMeshes();
			Physics->SkeletalBodySetups.Add(Setup);
			if (Parent != INDEX_NONE)
			{
				UPhysicsConstraintTemplate* Joint = NewObject<UPhysicsConstraintTemplate>(Physics);
				FConstraintInstance& Constraint = Joint->DefaultInstance;
				Constraint.JointName = Body.Bone;
				Constraint.ConstraintBone1 = Body.Bone;
				Constraint.ConstraintBone2 = Body.Parent;
				Constraint.SetRefFrame(EConstraintFrame::Frame1, FTransform::Identity);
				Constraint.SetRefFrame(EConstraintFrame::Frame2, Frame.GetRelativeTransform(Global[Parent]));
				Constraint.SetLinearXLimit(LCM_Locked, 0);
				Constraint.SetLinearYLimit(LCM_Locked, 0);
				Constraint.SetLinearZLimit(LCM_Locked, 0);
				Constraint.SetAngularSwing1Limit(ACM_Limited, Body.Swing);
				Constraint.SetAngularSwing2Limit(ACM_Limited, Body.Swing);
				Constraint.SetAngularTwistLimit(ACM_Limited, Body.Twist);
				Constraint.SetDisableCollision(true);
				Physics->ConstraintSetup.Add(Joint);
			}
		}
		// Adjacent armour shapes overlap in the bind pose. Disable self-contact.
		for (int32 First = 0; First < Physics->SkeletalBodySetups.Num(); ++First)
		{
			for (int32 Second = First + 1; Second < Physics->SkeletalBodySetups.Num(); ++Second)
			{
				Physics->DisableCollision(First, Second);
			}
		}
		Physics->UpdateBodySetupIndexMap();
		Physics->UpdateBoundsBodiesArray();
		Mesh.SetPhysicsAsset(Physics);
		FAssetRegistryModule::AssetCreated(Physics);
		UE_LOG(LogTemp, Display, TEXT("%s built with %d bodies and %d constraints."),
			Name, Physics->SkeletalBodySetups.Num(), Physics->ConstraintSetup.Num());
		return SaveCharacterAsset(*Physics);
	}

	bool BuildKingPhysics(USkeletalMesh& Mesh)
	{
		const FCharacterBody Bodies[] = {
			{ TEXT("pelvis"), nullptr, nullptr, {0, 3, 60}, {0, 0, 1}, 28, 4, 17, 0, 0 },
			{ TEXT("chest"), TEXT("pelvis"), nullptr, {0, 8, 92}, {0, 0, 1}, 31, 16, 29, 34, 24 },
			{ TEXT("head"), TEXT("chest"), nullptr, {0, 1, 150}, {0, 0, 1}, 25, 30, 12, 39, 29 },
			{ TEXT("upperarm_l"), TEXT("chest"), TEXT("forearm_l"), {}, {}, 10, 9, 4, 105, 50 },
			{ TEXT("upperarm_r"), TEXT("chest"), TEXT("forearm_r"), {}, {}, 10, 9, 4, 105, 50 },
			{ TEXT("forearm_l"), TEXT("upperarm_l"), TEXT("hand_l"), {}, {}, 9, 13, 3, 82, 29 },
			{ TEXT("forearm_r"), TEXT("upperarm_r"), TEXT("hand_r"), {}, {}, 9, 13, 3, 82, 29 },
			{ TEXT("thigh_l"), TEXT("pelvis"), TEXT("shin_l"), {}, {}, 12, 10, 7, 68, 34 },
			{ TEXT("thigh_r"), TEXT("pelvis"), TEXT("shin_r"), {}, {}, 12, 10, 7, 68, 34 },
			{ TEXT("shin_l"), TEXT("thigh_l"), TEXT("foot_l"), {}, {}, 10, 5, 5, 75, 24 },
			{ TEXT("shin_r"), TEXT("thigh_r"), TEXT("foot_r"), {}, {}, 10, 5, 5, 75, 24 },
			{ TEXT("foot_l"), TEXT("shin_l"), nullptr, { -17, 4, 8 }, {0, 1, 0}, 7, 12, 2, 45, 28 },
			{ TEXT("foot_r"), TEXT("shin_r"), nullptr, { 17, 4, 8 }, {0, 1, 0}, 7, 12, 2, 45, 28 }
		};
		return BuildCharacterPhysics(Mesh, KingRigPath, TEXT("PA_King"), Bodies);
	}

	template<typename TAnimation, typename TAction>
	bool BuildCharacterAnimation(USkeletalMesh* Mesh, const TCHAR* AnimationPath, const TCHAR* Character)
	{
		const FString SpaceName = FString::Printf(TEXT("BS_%s_Locomotion"), Character);
		const FString BlueprintName = FString::Printf(TEXT("ABP_%s"), Character);
		const FString ClipPrefix = FString::Printf(TEXT("A_%s_"), Character);
		USkeleton* Skeleton = Mesh->GetSkeleton();
		Skeleton->RegisterSlotNode(TAnimation::ActionSlot);
		UBlendSpace1D* Space = FindCharacterAsset<UBlendSpace1D>(AnimationPath, *SpaceName);
		if (!Space)
		{
			Space = NewObject<UBlendSpace1D>(CreateCharacterPackage(AnimationPath, *SpaceName), *SpaceName, RF_Public | RF_Standalone);
			Space->SetSkeleton(Skeleton);
			FBlendParameter& Axis = const_cast<FBlendParameter&>(Space->GetBlendParameter(0));
			Axis.DisplayName = TEXT("Ground Gait");
			Axis.Min = 0;
			Axis.Max = 2;
			Axis.GridNum = 2;
			const TCHAR* Gaits[] = { TEXT("Idle"), TEXT("Walk"), TEXT("Run") };
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Gaits); ++Index)
			{
				const FString Name = ClipPrefix + Gaits[Index];
				UAnimSequence* Clip = FindCharacterAsset<UAnimSequence>(AnimationPath, *Name);
				if (!Clip || Space->AddSample(Clip, FVector(Index, 0, 0)) == INDEX_NONE)
				{
					UE_LOG(LogTemp, Error, TEXT("Cannot add gait %s."), *Name);
					return false;
				}
			}
			Space->ValidateSampleData();
			Space->ResampleData();
			FAssetRegistryModule::AssetCreated(Space);
		}

		UAnimBlueprint* Blueprint = FindCharacterAsset<UAnimBlueprint>(AnimationPath, *BlueprintName);
		if (!Blueprint)
		{
			UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
			Factory->ParentClass = TAnimation::StaticClass();
			Factory->TargetSkeleton = Skeleton;
			Blueprint = Cast<UAnimBlueprint>(static_cast<UFactory*>(Factory)->FactoryCreateNew(
				UAnimBlueprint::StaticClass(), CreateCharacterPackage(AnimationPath, *BlueprintName), *BlueprintName,
				RF_Public | RF_Standalone, nullptr, GWarn));
			if (!Blueprint || !ConnectCharacterGraph<TAnimation>(*Blueprint, *Space))
			{
				UE_LOG(LogTemp, Error, TEXT("Could not connect %s."), *BlueprintName);
				return false;
			}
			Blueprint->SetPreviewMesh(Mesh);
			FAssetRegistryModule::AssetCreated(Blueprint);
		}
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		TAnimation* Defaults = Blueprint->GeneratedClass
			? Cast<TAnimation>(Blueprint->GeneratedClass->GetDefaultObject()) : nullptr;
		if (!Defaults || Blueprint->Status == BS_Error)
		{
			return false;
		}
		const UEnum* Actions = StaticEnum<TAction>();
		for (int32 Index = 0; Index < Actions->NumEnums() - 1; ++Index)
		{
			const FString Name = ClipPrefix + Actions->GetNameStringByIndex(Index);
			UAnimSequence* Clip = FindCharacterAsset<UAnimSequence>(AnimationPath, *Name);
			if (!Clip)
			{
				UE_LOG(LogTemp, Error, TEXT("Missing action %s."), *Name);
				return false;
			}
			Defaults->Actions.Add(static_cast<TAction>(Actions->GetValueByIndex(Index)), Clip);
		}
		return SaveCharacterAsset(*Skeleton) && SaveCharacterAsset(*Space) && SaveCharacterAsset(*Blueprint);
	}

	constexpr TCHAR GuardRigPath[] = TEXT("/Game/Scapegoat/Art/Characters/Guardian/Rig/");
	constexpr TCHAR GuardAnimationPath[] = TEXT("/Game/Scapegoat/Art/Characters/Guardian/Animation/");

	bool BuildGuardGrip(USkeletalMesh& Mesh)
	{
		const FReferenceSkeleton& Ref = Mesh.GetRefSkeleton();
		const FName HandName(TEXT("hand_r"));
		const int32 Hand = Ref.FindBoneIndex(HandName);
		const int32 Grip = Ref.FindBoneIndex(TEXT("spear_grip"));
		const int32 TipAxis = Ref.FindBoneIndex(TEXT("spear_tip_axis"));
		if (Hand == INDEX_NONE || Grip == INDEX_NONE || TipAxis == INDEX_NONE)
		{
			UE_LOG(LogTemp, Error, TEXT("SG-23 missing guard hand or grip marker."));
			return false;
		}
		const TArray<FTransform> Global = GetComponentBindPose(Ref);
		USkeletalMeshSocket* Socket = Mesh.FindSocket(AScapegoatGuard::SpearSocket);
		if (!Socket)
		{
			Socket = NewObject<USkeletalMeshSocket>(&Mesh);
			Socket->SocketName = AScapegoatGuard::SpearSocket;
			Mesh.AddSocket(Socket);
		}
		const FVector Shaft = (Global[TipAxis].GetLocation() - Global[Grip].GetLocation()).GetSafeNormal();
		const FTransform ShaftFrame(FRotationMatrix::MakeFromZY(Shaft, FVector::ForwardVector).Rotator(),
			Global[Grip].GetLocation());
		const FTransform Relative = ShaftFrame.GetRelativeTransform(Global[Hand]);
		Socket->BoneName = HandName;
		Socket->RelativeLocation = Relative.GetLocation();
		Socket->RelativeRotation = Relative.Rotator();
		Socket->RelativeScale = Relative.GetScale3D();
		return true;
	}

	bool BuildGuardPhysics(USkeletalMesh& Mesh)
	{
		const FCharacterBody Bodies[] = {
			{ TEXT("pelvis"), nullptr, nullptr, {0, -4, 83}, {0, 0, 1}, 31, 10, 21, 0, 0 },
			{ TEXT("chest"), TEXT("pelvis"), nullptr, {0, -7, 136}, {0, 0, 1}, 37, 21, 33, 34, 24 },
			{ TEXT("head"), TEXT("chest"), nullptr, {0, -3, 191}, {0, 0, 1}, 16, 11, 12, 39, 29 }
		};
		return BuildCharacterPhysics(Mesh, GuardRigPath, TEXT("PA_Guard"), Bodies, AScapegoatGuard::SourceScale, true);
	}
}
#endif

int32 UScapegoatKingAssetsCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	USkeletalMesh* Mesh = FindCharacterAsset<USkeletalMesh>(KingRigPath, TEXT("SK_King"));
	if (!Mesh || !Mesh->GetSkeleton())
	{
		UE_LOG(LogTemp, Error, TEXT("SG-22 import the king before constructing its animation graph."));
		return 1;
	}
	if (FSkeletalMeshLODInfo* LOD = Mesh->GetLODInfo(0))
	{
		LOD->bAllowCPUAccess = true;
	}
	if (FParse::Param(*Params, TEXT("RoyalMeshOnly")))
	{
		return BuildKingPhysics(*Mesh) && SaveCharacterAsset(*Mesh) ? 0 : 1;
	}
	const bool bPresentation = BuildCharacterAnimation<UScapegoatKingAnimation, EScapegoatKingAction>(Mesh, KingAnimationPath, TEXT("King"));
	const bool bPhysics = BuildKingPhysics(*Mesh) && SaveCharacterAsset(*Mesh);
	return bPresentation && bPhysics ? 0 : 1;
#else
	return 1;
#endif
}

int32 UScapegoatGuardAssetsCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	USkeletalMesh* Mesh = FindCharacterAsset<USkeletalMesh>(GuardRigPath, TEXT("SK_Guard"));
	if (!Mesh || !Mesh->GetSkeleton())
	{
		UE_LOG(LogTemp, Error, TEXT("SG-23 import the guard before constructing its animation graph."));
		return 1;
	}
	if (FSkeletalMeshLODInfo* LOD = Mesh->GetLODInfo(0))
	{
		// Floor support uses the displayed guard pose during falls and get-ups.
		LOD->bAllowCPUAccess = true;
	}
	if (FParse::Param(*Params, TEXT("GuardMeshOnly")))
	{
		return BuildGuardGrip(*Mesh) && SaveCharacterAsset(*Mesh) ? 0 : 1;
	}
	const bool bPresentation = BuildCharacterAnimation<UScapegoatGuardAnimation, EScapegoatGuardAction>(Mesh, GuardAnimationPath, TEXT("Guard"));
	const bool bMesh = BuildGuardGrip(*Mesh) && BuildGuardPhysics(*Mesh) && SaveCharacterAsset(*Mesh);
	return bPresentation && bMesh ? 0 : 1;
#else
	return 1;
#endif
}
