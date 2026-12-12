#include "ScapegoatKingAssetsCommandlet.h"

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
#include "Factories/AnimBlueprintFactory.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ScapegoatKingAnimation.h"
#include "UObject/SavePackage.h"

namespace
{
	constexpr TCHAR KingRigPath[] = TEXT("/Game/Scapegoat/Art/Characters/King/Rig/");
	constexpr TCHAR KingAnimationPath[] = TEXT("/Game/Scapegoat/Art/Characters/King/Animation/");

	template<typename T>
	T* FindKingAsset(const TCHAR* Folder, const TCHAR* Name)
	{
		return LoadObject<T>(nullptr, *(FString(Folder) + Name + TEXT(".") + Name), nullptr, LOAD_NoWarn);
	}

	UPackage* CreateKingPackage(const TCHAR* Folder, const TCHAR* Name)
	{
		return CreatePackage(*(FString(Folder) + Name));
	}

	bool SaveKingAsset(UObject& Asset)
	{
		UPackage* Package = Asset.GetOutermost();
		Package->MarkPackageDirty();
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, &Asset,
			*FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension()), SaveArgs);
	}

	bool ConnectKingPin(UEdGraph& Graph, UEdGraphPin* From, UEdGraphPin* To)
	{
		return From && To && Graph.GetSchema()->TryCreateConnection(From, To);
	}

	bool ReadKingProperty(UEdGraph& Graph, UEdGraphPin* Dest, FName Property, int32 X, int32 Y)
	{
		FGraphNodeCreator<UK2Node_VariableGet> Creator(Graph);
		UK2Node_VariableGet* Getter = Creator.CreateNode();
		Getter->VariableReference.SetSelfMember(Property);
		Getter->NodePosX = X;
		Getter->NodePosY = Y;
		Creator.Finalize();
		return ConnectKingPin(Graph, Getter->GetValuePin(), Dest);
	}

	bool ConnectKingGraph(UAnimBlueprint& Blueprint, UBlendSpace1D& Space)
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
			Slot->Node.SlotName = UScapegoatKingAnimation::ActionSlot;
			Slot->Node.bAlwaysUpdateSourcePose = true;
			Slot->NodePosX = 270;
			SlotCreator.Finalize();
			FGraphNodeCreator<UAnimGraphNode_PoseSnapshot> SnapshotCreator(*Graph);
			UAnimGraphNode_PoseSnapshot* Snapshot = SnapshotCreator.CreateNode();
			Snapshot->Node.Mode = ESnapshotSourceMode::NamedSnapshot;
			Snapshot->Node.SnapshotName = UScapegoatKingAnimation::RecoveryPoseName;
			Snapshot->NodePosX = 270;
			Snapshot->NodePosY = 195;
			SnapshotCreator.Finalize();
			FGraphNodeCreator<UAnimGraphNode_TwoWayBlend> RecoveryCreator(*Graph);
			UAnimGraphNode_TwoWayBlend* Recovery = RecoveryCreator.CreateNode();
			Recovery->NodePosX = 535;
			RecoveryCreator.Finalize();
			Root->NodePosX = 780;
			return ReadKingProperty(*Graph, Player->FindPin(TEXT("X")),
					GET_MEMBER_NAME_CHECKED(UScapegoatKingAnimation, GroundGait), -250, 12)
				&& ReadKingProperty(*Graph, Player->FindPin(TEXT("PlayRate")),
					GET_MEMBER_NAME_CHECKED(UScapegoatKingAnimation, StrideRate), -250, 88)
				&& ReadKingProperty(*Graph, Recovery->FindPin(TEXT("Alpha")),
					GET_MEMBER_NAME_CHECKED(UScapegoatKingAnimation, RecoveryPoseWeight), 270, 286)
				&& ConnectKingPin(*Graph, Player->FindPin(TEXT("Pose")), Slot->FindPin(TEXT("Source")))
				&& ConnectKingPin(*Graph, Slot->FindPin(TEXT("Pose")), Recovery->FindPin(TEXT("A")))
				&& ConnectKingPin(*Graph, Snapshot->FindPin(TEXT("Pose")), Recovery->FindPin(TEXT("B")))
				&& ConnectKingPin(*Graph, Recovery->FindPin(TEXT("Pose")), Root->FindPin(TEXT("Result")));
		}
		return false;
	}

	bool BuildKingPhysics(USkeletalMesh& Mesh)
	{
		if (UPhysicsAsset* Existing = FindKingAsset<UPhysicsAsset>(KingRigPath, TEXT("PA_King")))
		{
			Mesh.SetPhysicsAsset(Existing);
			return true;
		}
		struct FBody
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
		const FBody Bodies[] = {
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
		const FReferenceSkeleton& Ref = Mesh.GetRefSkeleton();
		TArray<FTransform> Global = Ref.GetRefBonePose();
		for (int32 Index = 1; Index < Global.Num(); ++Index)
		{
			Global[Index] *= Global[Ref.GetParentIndex(Index)];
		}
		UPhysicsAsset* Physics = NewObject<UPhysicsAsset>(CreateKingPackage(KingRigPath, TEXT("PA_King")),
			TEXT("PA_King"), RF_Public | RF_Standalone);
		for (const FBody& Body : Bodies)
		{
			const int32 Index = Ref.FindBoneIndex(Body.Bone);
			const int32 End = Body.End ? Ref.FindBoneIndex(Body.End) : INDEX_NONE;
			const int32 Parent = Body.Parent ? Ref.FindBoneIndex(Body.Parent) : INDEX_NONE;
			if (Index == INDEX_NONE || (Body.End && End == INDEX_NONE) || (Body.Parent && Parent == INDEX_NONE))
			{
				UE_LOG(LogTemp, Error, TEXT("SG-22 missing physics joint %s."), Body.Bone);
				return false;
			}
			const FTransform& Frame = Global[Index];
			const FVector Centre = End == INDEX_NONE ? Body.Centre : (Frame.GetLocation() + Global[End].GetLocation()) * .5;
			const FVector Axis = End == INDEX_NONE ? Body.Axis : (Global[End].GetLocation() - Frame.GetLocation()).GetSafeNormal();
			USkeletalBodySetup* Setup = NewObject<USkeletalBodySetup>(Physics);
			Setup->BoneName = Body.Bone;
			Setup->DefaultInstance.SetMassOverride(Body.Mass, true);
			Setup->DefaultInstance.LinearDamping = 1.1f;
			Setup->DefaultInstance.AngularDamping = 3.2f;
			Setup->DefaultInstance.bUseCCD = true;
			FKSphylElem& Shape = Setup->AggGeom.SphylElems.AddDefaulted_GetRef();
			Shape.Center = Frame.InverseTransformPosition(Centre);
			Shape.Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Frame.InverseTransformVectorNoScale(Axis)).Rotator();
			Shape.Radius = Body.Radius;
			Shape.Length = Body.Length;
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
		// Closed art has overlapping belly, robe and cape. World collision remains
		// live for every body while self-contact cannot fire between overlapping shapes.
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
		UE_LOG(LogTemp, Display, TEXT("SG-22 physics built with %d bodies and %d constraints."),
			Physics->SkeletalBodySetups.Num(), Physics->ConstraintSetup.Num());
		return SaveKingAsset(*Physics);
	}
}
#endif

int32 UScapegoatKingAssetsCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	USkeletalMesh* Mesh = FindKingAsset<USkeletalMesh>(KingRigPath, TEXT("SK_King"));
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
		return BuildKingPhysics(*Mesh) && SaveKingAsset(*Mesh) ? 0 : 1;
	}
	USkeleton* Skeleton = Mesh->GetSkeleton();
	Skeleton->RegisterSlotNode(UScapegoatKingAnimation::ActionSlot);
	UBlendSpace1D* Space = FindKingAsset<UBlendSpace1D>(KingAnimationPath, TEXT("BS_King_Locomotion"));
	if (!Space)
	{
		Space = NewObject<UBlendSpace1D>(CreateKingPackage(KingAnimationPath, TEXT("BS_King_Locomotion")),
			TEXT("BS_King_Locomotion"), RF_Public | RF_Standalone);
		Space->SetSkeleton(Skeleton);
		FBlendParameter& Axis = const_cast<FBlendParameter&>(Space->GetBlendParameter(0));
		Axis.DisplayName = TEXT("Ground Gait");
		Axis.Min = 0;
		Axis.Max = 2;
		Axis.GridNum = 2;
		const TCHAR* Gaits[] = { TEXT("A_King_Idle"), TEXT("A_King_Walk"), TEXT("A_King_Run") };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Gaits); ++Index)
		{
			UAnimSequence* Clip = FindKingAsset<UAnimSequence>(KingAnimationPath, Gaits[Index]);
			if (!Clip || Space->AddSample(Clip, FVector(Index, 0, 0)) == INDEX_NONE)
			{
				UE_LOG(LogTemp, Error, TEXT("SG-22 cannot add gait %s."), Gaits[Index]);
				return 1;
			}
		}
		Space->ValidateSampleData();
		Space->ResampleData();
		FAssetRegistryModule::AssetCreated(Space);
	}

	UAnimBlueprint* Blueprint = FindKingAsset<UAnimBlueprint>(KingAnimationPath, TEXT("ABP_King"));
	if (!Blueprint)
	{
		UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
		Factory->ParentClass = UScapegoatKingAnimation::StaticClass();
		Factory->TargetSkeleton = Skeleton;
		Blueprint = Cast<UAnimBlueprint>(static_cast<UFactory*>(Factory)->FactoryCreateNew(
			UAnimBlueprint::StaticClass(), CreateKingPackage(KingAnimationPath, TEXT("ABP_King")), TEXT("ABP_King"),
			RF_Public | RF_Standalone, nullptr, GWarn));
		if (!Blueprint || !ConnectKingGraph(*Blueprint, *Space))
		{
			UE_LOG(LogTemp, Error, TEXT("SG-22 could not connect ABP_King."));
			return 1;
		}
		Blueprint->SetPreviewMesh(Mesh);
		FAssetRegistryModule::AssetCreated(Blueprint);
	}
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	UScapegoatKingAnimation* Defaults = Blueprint->GeneratedClass
		? Cast<UScapegoatKingAnimation>(Blueprint->GeneratedClass->GetDefaultObject()) : nullptr;
	if (!Defaults || Blueprint->Status == BS_Error)
	{
		return 1;
	}
	const UEnum* Actions = StaticEnum<EScapegoatKingAction>();
	for (int32 Index = 0; Index < Actions->NumEnums() - 1; ++Index)
	{
		const FString Name = TEXT("A_King_") + Actions->GetNameStringByIndex(Index);
		UAnimSequence* Clip = FindKingAsset<UAnimSequence>(KingAnimationPath, *Name);
		if (!Clip)
		{
			UE_LOG(LogTemp, Error, TEXT("SG-22 missing action %s."), *Name);
			return 1;
		}
		Defaults->Actions.Add(static_cast<EScapegoatKingAction>(Actions->GetValueByIndex(Index)), Clip);
	}
	// Animation stays usable if a project cannot build or load the optional physics asset.
	const bool bPresentation = SaveKingAsset(*Skeleton) && SaveKingAsset(*Space) && SaveKingAsset(*Blueprint);
	const bool bPhysics = BuildKingPhysics(*Mesh) && SaveKingAsset(*Mesh);
	return bPresentation && bPhysics ? 0 : 1;
#else
	return 1;
#endif
}
