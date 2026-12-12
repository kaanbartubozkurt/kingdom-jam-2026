#include "ScapegoatFullGame.h"

#include "Components/CapsuleComponent.h"
#include "Components/ChildActorComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TriggerBox.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "KingdomJam.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ScapegoatPropArt.h"

namespace
{
	const FName DayTags[] = { TEXT("Day01"), TEXT("Day02"), TEXT("Day03"), TEXT("Day04"), TEXT("Day05") };
	const FName PersistentTag(TEXT("Persistent"));
	constexpr int32 FestivalDayCount = UE_ARRAY_COUNT(DayTags);

	int32 ReadFestivalDay(const AActor& Actor)
	{
		int32 Day = Actor.ActorHasTag(PersistentTag) ? FestivalDayCount + 1 : 0;
		for (int32 Index = 0; Index < FestivalDayCount; ++Index)
		{
			if (Actor.ActorHasTag(DayTags[Index]))
			{
				if (Day != 0)
				{
					return INDEX_NONE;
				}
				Day = Index + 1;
			}
		}
		return Day;
	}

	AActor* FestivalParent(const AActor& Actor)
	{
		AActor* Parent = Actor.GetParentActor();
		return Parent ? Parent : Actor.GetAttachParentActor();
	}

	bool IsProtected(const AActor& Actor)
	{
		return Actor.IsA<ACharacter>() || Actor.ActorHasTag(TEXT("CourtyardFloor"))
			|| Actor.ActorHasTag(TEXT("CourtyardBoundary"));
	}

	TArray<AActor*> FestivalChildren(const AActor& Actor)
	{
		TArray<AActor*> AttachedActors;
		Actor.GetAttachedActors(AttachedActors);
		TArray<AActor*> SpawnedChildren;
		Actor.GetAllChildActors(SpawnedChildren, false);
		AttachedActors.Append(SpawnedChildren);
		return AttachedActors;
	}

	void ClearFestivalVelocity(UPrimitiveComponent& Body)
	{
		Body.SetPhysicsLinearVelocity(FVector::ZeroVector);
		Body.SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	}
}

bool AScapegoatFullGame::DiscoverFestivalSets()
{
	bool bAnyDayTags = false;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor& Actor = **It;
		const int32 Day = ReadFestivalDay(Actor);
		if (Day == 0 || Day > FestivalDayCount)
		{
			continue;
		}
		bAnyDayTags = true;
		if (Day == INDEX_NONE)
		{
			UE_LOG(LogKingdomJam, Warning, TEXT("SG10 conflicting festival Actor Tags on %s"), *Actor.GetPathName());
			continue;
		}
		if (IsProtected(Actor))
		{
			UE_LOG(LogKingdomJam, Warning, TEXT("SG10 protected actor %s must not have a day tag"), *Actor.GetPathName());
			continue;
		}
		const AActor* Parent = FestivalParent(Actor);
		const int32 ParentDay = Parent ? ReadFestivalDay(*Parent) : 0;
		if (ParentDay != 0 && ParentDay <= FestivalDayCount)
		{
			continue;
		}

		// Treat each attachment tree as a unit so it can be restored without moving any unmanaged child.
		TArray<AActor*> Members{ &Actor };
		bool bValidSet = true;
		for (int32 Index = 0; Index < Members.Num(); ++Index)
		{
			AActor* Member = Members[Index];
			if (ReadFestivalDay(*Member) != Day || IsProtected(*Member))
			{
				UE_LOG(LogKingdomJam, Warning, TEXT("SG10 managed tree %s has incompatible child %s; leaving tree unchanged"),
					*Actor.GetPathName(), *Member->GetPathName());
				bValidSet = false;
				break;
			}
			for (AActor* Child : FestivalChildren(*Member))
			{
				if (IsValid(Child))
				{
					Members.AddUnique(Child);
				}
			}
		}
		if (!bValidSet)
		{
			continue;
		}

		FFestivalSet& Set = FestivalSets.AddDefaulted_GetRef();
		Set.Day = Day;
		for (AActor* Member : Members)
		{
			FFestivalActor& Saved = Set.Actors.AddDefaulted_GetRef();
			Saved.Actor = Member;
			Saved.Transform = Member->GetActorTransform();
			Saved.bCollision = Member->GetActorEnableCollision();
			Saved.bHidden = Member->IsHidden();
			Saved.bTicks = Member->IsActorTickEnabled();
			TInlineComponentArray<UActorComponent*> Components(Member);
			for (UActorComponent* Component : Components)
			{
				FFestivalComponent& State = Saved.Components.AddDefaulted_GetRef();
				State.Component = Component;
				State.bTicks = Component->IsComponentTickEnabled();
				if (USceneComponent* Scene = Cast<USceneComponent>(Component))
				{
					State.AttachParent = Scene->GetAttachParent();
					State.AttachSocket = Scene->GetAttachSocketName();
					State.Transform = State.AttachParent.IsValid() ? Scene->GetRelativeTransform() : Scene->GetComponentTransform();
					State.bHidden = Scene->bHiddenInGame;
					State.bVisible = Scene->GetVisibleFlag();
				}
				if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
				{
					const FBodyInstance* Body = Primitive->GetBodyInstance(NAME_None, false);
					State.Collision = Body ? Body->GetCollisionEnabled(false) : Primitive->GetCollisionEnabled();
					State.CollisionProfile = Primitive->GetCollisionProfileName();
					State.CollisionResponses = Primitive->GetCollisionResponseToChannels();
					State.ObjectType = Primitive->GetCollisionObjectType();
					State.bGeneratesOverlaps = Primitive->GetGenerateOverlapEvents();
					State.bSimulates = Primitive->Mobility == EComponentMobility::Movable
						&& (Primitive->IsSimulatingPhysics() || (Body && Body->bSimulatePhysics));
					if (State.bSimulates)
					{
						if (AStaticMeshActor* Prop = Cast<AStaticMeshActor>(Member); Prop && Prop->GetStaticMeshComponent() == Primitive)
						{
							RegisterImpactProp(*Prop, false);
						}
					}
				}
			}
		}
		DisableFestivalSet(Set);
	}
	return bAnyDayTags;
}

void AScapegoatFullGame::DisableFestivalSet(FFestivalSet& Set)
{
	const bool bWasActive = Set.bActive;
	Set.bActive = false;
	Set.bWaitingForClearance = false;
	for (const FFestivalActor& Saved : Set.Actors)
	{
		if (AActor* Actor = Saved.Actor.Get())
		{
			Actor->SetActorEnableCollision(false);
			Actor->SetActorHiddenInGame(true);
			Actor->SetActorTickEnabled(false);
			for (const FFestivalComponent& State : Saved.Components)
			{
				UActorComponent* Component = State.Component.Get();
				if (!Component)
				{
					continue;
				}
				Component->SetComponentTickEnabled(false);
				if (USceneComponent* Scene = Cast<USceneComponent>(Component))
				{
					Scene->SetHiddenInGame(true);
				}
				if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
				{
					const FBodyInstance* Body = Primitive->GetBodyInstance(NAME_None, false);
					if (Primitive->IsSimulatingPhysics() || (Body && Body->bSimulatePhysics))
					{
						ClearFestivalVelocity(*Primitive);
						Primitive->SetSimulatePhysics(false);
					}
					ResetImpactProp(*Primitive);
				}
			}
		}
	}
	if (bWasActive)
	{
		RestoreFestivalTransforms(Set);
		NotifyFestivalSet(Set);
	}
}

bool AScapegoatFullGame::RestoreFestivalTransforms(const FFestivalSet& Set)
{
	for (const FFestivalActor& Saved : Set.Actors)
	{
		if (const AActor* Actor = Saved.Actor.Get())
		{
			for (const AActor* Child : FestivalChildren(*Actor))
			{
				if (IsValid(Child) && !Set.Actors.ContainsByPredicate([Child](const FFestivalActor& Member)
					{ return Member.Actor.Get() == Child; }))
				{
					return false;
				}
			}
		}
	}
	for (const FFestivalActor& Saved : Set.Actors)
	{
		const AActor* Actor = Saved.Actor.Get();
		if (!Actor)
		{
			continue;
		}
		for (const FFestivalComponent& State : Saved.Components)
		{
			USceneComponent* Scene = Cast<USceneComponent>(State.Component.Get());
			if (!Scene || Scene->Mobility != EComponentMobility::Movable)
			{
				continue;
			}
			if (USceneComponent* Parent = State.AttachParent.Get())
			{
				if (Scene->GetAttachParent() != Parent || Scene->GetAttachSocketName() != State.AttachSocket)
				{
					Scene->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, State.AttachSocket);
				}
				Scene->SetRelativeTransform(State.Transform, false, nullptr, ETeleportType::TeleportPhysics);
			}
			else
			{
				if (Scene->GetAttachParent())
				{
					Scene->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
				}
				Scene->SetWorldTransform(Scene == Actor->GetRootComponent() ? Saved.Transform : State.Transform,
					false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
	return true;
}

bool AScapegoatFullGame::CanActivateFestivalSet(const FFestivalSet& Set) const
{
	for (const FFestivalActor& Saved : Set.Actors)
	{
		if (!Saved.Actor.IsValid() || !Saved.bCollision)
		{
			continue;
		}
		for (const FFestivalComponent& State : Saved.Components)
		{
			const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(State.Component.Get());
			if (!Primitive || State.Collision == ECollisionEnabled::NoCollision)
			{
				continue;
			}
			// Conservative bounds work for authored simple/complex collision without enabling it for the test.
			const FBox Bounds = Primitive->Bounds.GetBox().ExpandBy(1.f);
			for (TActorIterator<ACharacter> Character(GetWorld()); Character; ++Character)
			{
				if (Bounds.Intersect(Character->GetCapsuleComponent()->Bounds.GetBox()))
				{
					return false;
				}
			}
			const FCollisionObjectQueryParams PhysicsBodies(ECC_PhysicsBody);
			if (GetWorld()->OverlapAnyTestByObjectType(Bounds.GetCenter(), FQuat::Identity, PhysicsBodies,
				FCollisionShape::MakeBox(Bounds.GetExtent())))
			{
				return false;
			}
		}
	}
	return true;
}

void AScapegoatFullGame::ActivateFestivalSet(FFestivalSet& Set)
{
	Set.bActive = true;
	Set.bWaitingForClearance = false;
	for (const FFestivalActor& Saved : Set.Actors)
	{
		if (AActor* Actor = Saved.Actor.Get())
		{
			for (const FFestivalComponent& State : Saved.Components)
			{
				if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(State.Component.Get()))
				{
					if (Primitive->GetCollisionProfileName() != State.CollisionProfile)
					{
						Primitive->SetCollisionProfileName(State.CollisionProfile, false);
					}
					if (FBodyInstance* Body = Primitive->GetBodyInstance(NAME_None, false))
					{
						Body->SetCollisionEnabled(State.Collision);
					}
					if (Primitive->GetCollisionObjectType() != State.ObjectType)
					{
						Primitive->SetCollisionObjectType(State.ObjectType);
					}
					if (Primitive->GetCollisionResponseToChannels() != State.CollisionResponses)
					{
						Primitive->SetCollisionResponseToChannels(State.CollisionResponses);
					}
					Primitive->SetGenerateOverlapEvents(State.bGeneratesOverlaps);
				}
			}
			Actor->SetActorEnableCollision(Saved.bCollision);
			for (const FFestivalComponent& State : Saved.Components)
			{
				UActorComponent* Component = State.Component.Get();
				if (!Component)
				{
					continue;
				}
				if (USceneComponent* Scene = Cast<USceneComponent>(Component))
				{
					Scene->SetVisibility(State.bVisible);
					Scene->SetHiddenInGame(State.bHidden);
				}
				if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component); Primitive && State.bSimulates)
				{
					Primitive->SetSimulatePhysics(true);
					ClearFestivalVelocity(*Primitive);
				}
				Component->SetComponentTickEnabled(State.bTicks);
			}
			Actor->SetActorHiddenInGame(Saved.bHidden);
			Actor->SetActorTickEnabled(Saved.bTicks);
		}
	}
	NotifyFestivalSet(Set);
}

void AScapegoatFullGame::NotifyFestivalSet(const FFestivalSet& Set)
{
	for (const FFestivalActor& Saved : Set.Actors)
	{
		if (AActor* Actor = Saved.Actor.Get())
		{
			OnFestivalActorActivationChanged.Broadcast(Actor, Set.bActive);
		}
	}
}

void AScapegoatFullGame::UpdateFestivalActors(double Elapsed)
{
	if (Elapsed < NextFestivalActivationCheck)
	{
		return;
	}
	NextFestivalActivationCheck = TNumericLimits<double>::Max();
	for (FFestivalSet& Set : FestivalSets)
	{
		if (Set.bActive && Set.Day != FestivalDay)
		{
			DisableFestivalSet(Set);
		}
	}
	for (FFestivalSet& Set : FestivalSets)
	{
		if (Set.Day == FestivalDay && !Set.bActive && Set.Actors[0].Actor.IsValid())
		{
			const bool bRestored = RestoreFestivalTransforms(Set);
			if (bRestored && CanActivateFestivalSet(Set))
			{
				ActivateFestivalSet(Set);
			}
			else
			{
				NextFestivalActivationCheck = Elapsed + 0.12;
				if (!Set.bWaitingForClearance)
				{
					Set.bWaitingForClearance = true;
					UE_LOG(LogKingdomJam, Display, TEXT("SG10 activation delayed for %s: %s"),
						*Set.Actors[0].Actor->GetName(), bRestored ? TEXT("occupied footprint") : TEXT("unmanaged attachment"));
				}
			}
		}
	}
}

bool AScapegoatFullGame::IsFestivalActorActive(const AActor* Actor) const
{
	if (!IsValid(Actor))
	{
		return false;
	}
	for (const FFestivalSet& Set : FestivalSets)
	{
		if (Set.Actors.ContainsByPredicate([Actor](const FFestivalActor& Saved) { return Saved.Actor.Get() == Actor; }))
		{
			return Set.bActive;
		}
	}
	return true;
}

void AScapegoatFullGame::SpawnFestivalPlaceholders()
{
#if WITH_DEV_AUTOMATION_TESTS
	const bool bTestFixtures = FParse::Param(FCommandLine::Get(), TEXT("ScapegoatTestFestival"));
#endif
	const FLinearColor Colors[] = {
		FLinearColor(0.7f, 0.40f, 0.11f), FLinearColor(0.23f, 0.21f, 0.64f), FLinearColor(0.78f, 0.17f, 0.04f),
		FLinearColor(0.10f, 0.47f, 0.56f), FLinearColor(0.63f, 0.51f, 0.16f)
	};
	const FVector Origin = FindAnchor(TEXT("ArenaOrigin"));
	for (int32 Index = 0; Index < FestivalDayCount; ++Index)
	{
		const FVector Point = Origin + FVector(325.f * (Index - 2), -1045.f, 0.f);
		const bool bMovableCrate = Index == 1;
		if (AStaticMeshActor* Piece = SpawnShape(CubeMesh, AtFloor(Point, bMovableCrate ? 36.f : 57.f),
			bMovableCrate ? FVector(0.66f) : FVector(0.85f, 0.64f, 1.14f), Colors[Index], bMovableCrate))
		{
			Piece->Tags.Add(DayTags[Index]);
			Piece->Tags.Add(TEXT("ScapegoatFestivalPlaceholder"));
			UStaticMeshComponent* Mesh = Piece->GetStaticMeshComponent();
			if (bMovableCrate)
			{
				Mesh->SetMassOverrideInKg(NAME_None, 14.f, true);
				Mesh->SetNotifyRigidBodyCollision(true);
				Mesh->SetUseCCD(true);
				ScapegoatPropArt::Attach(*Piece, EScapegoatPropArt::Crate);
			}
			else
			{
				Mesh->SetCollisionProfileName(TEXT("BlockAll"));
			}
			if (Index == 2)
			{
				Mesh->SetMobility(EComponentMobility::Static);
				UChildActorComponent* Crown = NewObject<UChildActorComponent>(Piece);
				Piece->AddInstanceComponent(Crown);
				Crown->SetMobility(EComponentMobility::Static);
				Crown->SetupAttachment(Mesh);
				Crown->SetRelativeLocation(FVector(0.f, 0.f, 68.f));
				Crown->SetChildActorClass(ATriggerBox::StaticClass());
				Crown->RegisterComponent();
				if (ATriggerBox* Child = Cast<ATriggerBox>(Crown->GetChildActor()))
				{
					Child->Tags.Add(DayTags[Index]);
					Child->Tags.Add(TEXT("ScapegoatFestivalChild"));
					Child->SetActorHiddenInGame(false);
					Child->GetCollisionComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					UStaticMeshComponent* Ornament = NewObject<UStaticMeshComponent>(Child);
					Child->AddInstanceComponent(Ornament);
					Ornament->SetupAttachment(Child->GetRootComponent());
					Ornament->SetStaticMesh(CubeMesh);
					Ornament->SetMaterial(0, ShapeMaterial);
					Ornament->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Ornament->SetRelativeScale3D(FVector(0.7f, 0.7f, 0.3f));
#if WITH_DEV_AUTOMATION_TESTS
					if (bTestFixtures)
					{
						Ornament->PrimaryComponentTick.bCanEverTick = true;
						Ornament->PrimaryComponentTick.bStartWithTickEnabled = true;
					}
#endif
					Ornament->RegisterComponent();
					Ornament->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Colors[Index]));
				}
			}
		}
	}

#if WITH_DEV_AUTOMATION_TESTS
	if (bTestFixtures)
	{
		for (const double X : { -925.0, 925.0 })
		{
			if (AStaticMeshActor* Fixture = SpawnShape(CubeMesh, AtFloor(Origin + FVector(X, -1045.f, 0.f), 25.f),
				FVector(0.5f), FLinearColor(0.3f, 0.3f, 0.3f)))
			{
				Fixture->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
				if (X < 0.f)
				{
					Fixture->Tags.Add(PersistentTag);
				}
				else
				{
					Fixture->Tags.Append({ DayTags[0], DayTags[1], TEXT("ScapegoatFestivalConflict") });
				}
			}
		}
	}
#endif
}
