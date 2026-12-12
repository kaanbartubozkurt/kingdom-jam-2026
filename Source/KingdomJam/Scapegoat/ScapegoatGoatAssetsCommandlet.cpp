#include "ScapegoatGoatAssetsCommandlet.h"

#if WITH_EDITOR
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace1D.h"
#include "Animation/Skeleton.h"
#include "AnimGraphNode_BlendSpacePlayer.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_Slot.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Factories/AnimBlueprintFactory.h"
#include "Engine/SkeletalMesh.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "ScapegoatGoatAnimation.h"
#include "UObject/SavePackage.h"

namespace
{
	constexpr TCHAR AnimationFolder[] = TEXT("/Game/Scapegoat/Art/Characters/Goat/Animation/");
	constexpr TCHAR MeshPath[] = TEXT("/Game/Scapegoat/Art/Characters/Goat/Rig/SK_Goat.SK_Goat");

	template <typename AssetType>
	AssetType* LoadGoatAnimation(const TCHAR* Name)
	{
		return LoadObject<AssetType>(nullptr, *(FString(AnimationFolder) + Name + TEXT(".") + Name), nullptr, LOAD_NoWarn);
	}

	bool SaveAsset(UObject& Asset)
	{
		UPackage* Package = Asset.GetOutermost();
		Package->MarkPackageDirty();
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(),
			FPackageName::GetAssetPackageExtension());
		return UPackage::SavePackage(Package, &Asset, *Filename, Args);
	}

	bool BindInput(UEdGraph& Graph, UEdGraphPin* Pin, FName Property, int32 Y)
	{
		if (!Pin)
		{
			return false;
		}
		FGraphNodeCreator<UK2Node_VariableGet> Creator(Graph);
		UK2Node_VariableGet* Getter = Creator.CreateNode();
		Getter->VariableReference.SetSelfMember(Property);
		Getter->NodePosX = -232;
		Getter->NodePosY = Y;
		Creator.Finalize();
		return Graph.GetSchema()->TryCreateConnection(Getter->GetValuePin(), Pin);
	}

	bool BuildGraph(UAnimBlueprint& Blueprint, UBlendSpace1D& Locomotion)
	{
		TArray<UEdGraph*> Graphs;
		Blueprint.GetAllGraphs(Graphs);
		for (UEdGraph* Graph : Graphs)
		{
			UAnimGraphNode_Root* Output = nullptr;
			for (UEdGraphNode* Node : Graph->Nodes)
			{
				if ((Output = Cast<UAnimGraphNode_Root>(Node)))
				{
					break;
				}
			}
			if (!Output)
			{
				continue;
			}
			FGraphNodeCreator<UAnimGraphNode_BlendSpacePlayer> BlendCreator(*Graph);
			UAnimGraphNode_BlendSpacePlayer* Player = BlendCreator.CreateNode();
			Player->Node.SetBlendSpace(&Locomotion);
			Player->NodePosX = 0;
			BlendCreator.Finalize();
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
			Slot->Node.SlotName = UScapegoatGoatAnimation::ActionSlot;
			Slot->Node.bAlwaysUpdateSourcePose = true;
			Slot->NodePosX = 290;
			SlotCreator.Finalize();
			Output->NodePosX = 540;
			return BindInput(*Graph, Player->FindPin(TEXT("X")),
					GET_MEMBER_NAME_CHECKED(UScapegoatGoatAnimation, GroundGait), 8)
				&& BindInput(*Graph, Player->FindPin(TEXT("PlayRate")),
					GET_MEMBER_NAME_CHECKED(UScapegoatGoatAnimation, StrideRate), 84)
				&& Graph->GetSchema()->TryCreateConnection(Player->FindPin(TEXT("Pose")), Slot->FindPin(TEXT("Source")))
				&& Graph->GetSchema()->TryCreateConnection(Slot->FindPin(TEXT("Pose")), Output->FindPin(TEXT("Result")));
		}
		return false;
	}
}
#endif

int32 UScapegoatGoatAssetsCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, MeshPath);
	if (!Mesh || !Mesh->GetSkeleton())
	{
		UE_LOG(LogTemp, Error, TEXT("SG-21 import SK_Goat before constructing the animation graph."));
		return 1;
	}
	USkeleton* Skeleton = Mesh->GetSkeleton();
	Skeleton->RegisterSlotNode(UScapegoatGoatAnimation::ActionSlot);

	const TCHAR* Gaits[] = { TEXT("A_Goat_Idle"), TEXT("A_Goat_Walk"), TEXT("A_Goat_Run"), TEXT("A_Goat_Sprint") };
	UBlendSpace1D* Locomotion = LoadGoatAnimation<UBlendSpace1D>(TEXT("BS_Goat_Locomotion"));
	if (!Locomotion)
	{
		UPackage* Package = CreatePackage(*(FString(AnimationFolder) + TEXT("BS_Goat_Locomotion")));
		Locomotion = NewObject<UBlendSpace1D>(Package, TEXT("BS_Goat_Locomotion"), RF_Public | RF_Standalone);
		Locomotion->SetSkeleton(Skeleton);
		FBlendParameter& Axis = const_cast<FBlendParameter&>(Locomotion->GetBlendParameter(0));
		Axis.DisplayName = TEXT("Ground Gait");
		Axis.Min = 0.f;
		Axis.Max = 3.f;
		Axis.GridNum = 3;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Gaits); ++Index)
		{
			UAnimSequence* Sequence = LoadGoatAnimation<UAnimSequence>(Gaits[Index]);
			if (!Sequence || Sequence->GetSkeleton() != Skeleton
				|| Locomotion->AddSample(Sequence, FVector(Index, 0, 0)) == INDEX_NONE)
			{
				UE_LOG(LogTemp, Error, TEXT("SG-21 could not add %s to the blend space."), Gaits[Index]);
				return 1;
			}
		}
		Locomotion->ValidateSampleData();
		Locomotion->ResampleData();
		FAssetRegistryModule::AssetCreated(Locomotion);
	}

	UAnimBlueprint* Blueprint = LoadGoatAnimation<UAnimBlueprint>(TEXT("ABP_Goat"));
	if (!Blueprint)
	{
		UAnimBlueprintFactory* Factory = NewObject<UAnimBlueprintFactory>();
		Factory->ParentClass = UScapegoatGoatAnimation::StaticClass();
		Factory->TargetSkeleton = Skeleton;
		UPackage* Package = CreatePackage(*(FString(AnimationFolder) + TEXT("ABP_Goat")));
		Blueprint = Cast<UAnimBlueprint>(static_cast<UFactory*>(Factory)->FactoryCreateNew(
			UAnimBlueprint::StaticClass(), Package, TEXT("ABP_Goat"), RF_Public | RF_Standalone, nullptr, GWarn));
		if (!Blueprint || !BuildGraph(*Blueprint, *Locomotion))
		{
			UE_LOG(LogTemp, Error, TEXT("SG-21 could not connect the goat animation graph."));
			return 1;
		}
		Blueprint->SetPreviewMesh(Mesh);
		FAssetRegistryModule::AssetCreated(Blueprint);
	}

	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	UScapegoatGoatAnimation* Defaults = Blueprint->GeneratedClass
		? Cast<UScapegoatGoatAnimation>(Blueprint->GeneratedClass->GetDefaultObject()) : nullptr;
	if (!Defaults || Blueprint->Status == BS_Error)
	{
		return 1;
	}
	Defaults->Headbutt = LoadGoatAnimation<UAnimSequence>(TEXT("A_Goat_Headbutt"));
	Defaults->Jump = LoadGoatAnimation<UAnimSequence>(TEXT("A_Goat_Jump"));
	Defaults->Land = LoadGoatAnimation<UAnimSequence>(TEXT("A_Goat_Land"));
	Defaults->Damage = LoadGoatAnimation<UAnimSequence>(TEXT("A_Goat_Damage"));
	Defaults->Bleat = LoadGoatAnimation<UAnimSequence>(TEXT("A_Goat_Bleat"));
	if (!Defaults->Headbutt || !Defaults->Jump || !Defaults->Land || !Defaults->Damage || !Defaults->Bleat)
	{
		UE_LOG(LogTemp, Error, TEXT("SG-21 is missing one or more goat action sequences."));
		return 1;
	}
	return SaveAsset(*Skeleton) && SaveAsset(*Locomotion) && SaveAsset(*Blueprint) ? 0 : 1;
#else
	return 1;
#endif
}
