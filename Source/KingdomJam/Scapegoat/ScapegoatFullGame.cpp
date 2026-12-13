#include "ScapegoatFullGame.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "KingdomJam.h"
#include "KingdomJamCharacter.h"
#include "ScapegoatAudio.h"
#include "ScapegoatFestivalVfx.h"
#include "ScapegoatGuard.h"
#include "ScapegoatHUD.h"
#include "ScapegoatKing.h"
#include "ScapegoatKingAnimation.h"
#include "Sound/SoundBase.h"

namespace
{
	const FName DevBCourtyardMap(TEXT("/Game/Scapegoat/Maps/L_Courtyard"));
	constexpr TCHAR DevBCourtyardOption[] = TEXT("SG29A");
	constexpr TCHAR IntentionalPropLayoutOption[] = TEXT("SG30B");
	constexpr TCHAR FestivalDepthOption[] = TEXT("SG33");
	constexpr TCHAR AirSlamOption[] = TEXT("SG35AirSlam");
	constexpr TCHAR RoyalFartOption[] = TEXT("SG35Fart");
	constexpr TCHAR GoatcatcherOption[] = TEXT("SG38");
	constexpr TCHAR ChaosCatcherOption[] = TEXT("SG44B");
	constexpr TCHAR LegacyFinaleTimerOption[] = TEXT("SG43LegacyTimer");
	constexpr TCHAR CompactFestivalPacingOption[] = TEXT("SG49BPacing");
	constexpr float CompactFireDuration = 27.f;
	constexpr float CompactLaunchOffset = 17.f;
	constexpr double FinaleCelebrationSeconds = 2.5;
	constexpr double FinalePressureSeconds = 4.0;
	constexpr float BoardSeconds = 1.15f;
	constexpr float ArmLength = 226.f;
	const FName CatapultTintParameter(TEXT("Color"));
	const FLinearColor Wood(0.39f, 0.19f, 0.061f);
	const FLinearColor Hay(0.85f, 0.64f, 0.17f);
	const FLinearColor FinaleMint(0.22f, 0.92f, 0.52f);
	const FLinearColor Red(1.f, 0.14f, 0.06f);
	const TCHAR* AimNames[] = { TEXT("LEFT"), TEXT("CENTER"), TEXT("RIGHT") };

	float ReadBoundedTuning(const FString& Options, const TCHAR* Key, float Default, float Minimum, float Maximum)
	{
		float Value = Default;
		const FString Text = UGameplayStatics::ParseOption(Options, Key);
		return Text.IsNumeric() && LexTryParseString(Value, *Text) && FMath::IsFinite(Value)
			? FMath::Clamp(Value, Minimum, Maximum) : Default;
	}
}

AScapegoatFullGame::AScapegoatFullGame()
{
	RoundDuration = 180.f;
	PracticeEndsAt = 20.f;
	GuardEndsAt = 55.f;
	FireEndsAt = 90.f;
	PatrolEndsAt = 105.f;
	DemonstrationRest = 3.2f;
}

void AScapegoatFullGame::OpenReleaseCourtyard(const UObject* WorldContext, bool bEnableGoatcatcher, bool bUseCompactPacing)
{
	FString Options = FString::Printf(TEXT("game=ScapegoatFull?%s?SG21C?SG22?SG27Story?%s?SG28Comedy?%s?%s?%s?%s"),
		DevBCourtyardOption, IntentionalPropLayoutOption, FestivalDepthOption, AirSlamOption, RoyalFartOption, ChaosCatcherOption);
	if (bEnableGoatcatcher)
	{
		Options.AppendChar(TEXT('?'));
		Options.Append(GoatcatcherOption);
	}
	if (bUseCompactPacing)
	{
		Options.AppendChar(TEXT('?'));
		Options.Append(CompactFestivalPacingOption);
	}
	UGameplayStatics::OpenLevel(WorldContext, DevBCourtyardMap, true, Options);
}

void AScapegoatFullGame::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	bLegacyFinaleTimer = UGameplayStatics::HasOption(Options, LegacyFinaleTimerOption);
	const FName ArenaMap = GetArenaMap();
	const bool bRealCourtyard = ArenaMap == DevBCourtyardMap && UGameplayStatics::HasOption(Options, DevBCourtyardOption);
	bGoatcatcherEnabled = (ArenaMap == DevBCourtyardMap || ArenaMap == Super::GetArenaMap())
		&& UGameplayStatics::HasOption(Options, GoatcatcherOption);
	const bool bProductionCourtyard = ArenaMap == Super::GetArenaMap() || bRealCourtyard;
	bFocusedHeadbutt = bProductionCourtyard && UGameplayStatics::HasOption(Options, TEXT("SG21C"));
	bUseSkeletalGuards = bFocusedHeadbutt && UGameplayStatics::HasOption(Options, TEXT("SG22"));
	bPlayerExperience = bFocusedHeadbutt || UGameplayStatics::HasOption(Options, TEXT("SG21B"));
	bStory = bPlayerExperience && UGameplayStatics::HasOption(Options, TEXT("SG22"))
		&& UGameplayStatics::HasOption(Options, TEXT("SG27Story"));
	bSkipOpening = UGameplayStatics::HasOption(Options, TEXT("SG27SkipOpening"));
	bBleatDistraction = bProductionCourtyard && !UGameplayStatics::HasOption(Options, TEXT("SG15NoBleat"));
	bPropChainReactions = bProductionCourtyard && !UGameplayStatics::HasOption(Options, TEXT("SG15ClassicProps"));
	bKingFrustration = bProductionCourtyard && !UGameplayStatics::HasOption(Options, TEXT("SG15NoFrustration"));
	bFestivalSabotage = bProductionCourtyard && !UGameplayStatics::HasOption(Options, TEXT("SG17ClassicFestival"));
	bIntentionalPropLayout = bRealCourtyard && bFestivalSabotage
		&& UGameplayStatics::HasOption(Options, IntentionalPropLayoutOption);
	bChaosCatcherTuning = bIntentionalPropLayout && UGameplayStatics::HasOption(Options, ChaosCatcherOption);
	bOrganicFestival = bFocusedHeadbutt && bFestivalSabotage && UGameplayStatics::HasOption(Options, TEXT("SG28Organic"));
	bComedyPhysics = bUseSkeletalGuards && UGameplayStatics::HasOption(Options, TEXT("SG28Comedy"));
	bFestivalDepth = bIntentionalPropLayout && bComedyPhysics
		&& UGameplayStatics::HasOption(Options, FestivalDepthOption);
	bCompactFestivalPacing = bFestivalDepth && UGameplayStatics::HasOption(Options, CompactFestivalPacingOption);
	if (bCompactFestivalPacing)
	{
		// Move the existing phase durations and finale deadlines together after Trial by Fire.
		const float TimeSaved = FireEndsAt - GuardEndsAt - CompactFireDuration;
		FireEndsAt -= TimeSaved;
		PatrolEndsAt -= TimeSaved;
		CatapultStartsAt -= TimeSaved;
		EndingStartsAt -= TimeSaved;
		RoundDuration -= TimeSaved;
		LaunchOffset = CompactLaunchOffset;
	}
	bAirSlamEnabled = bRealCourtyard && bFocusedHeadbutt && UGameplayStatics::HasOption(Options, AirSlamOption);
	bRoyalFartEnabled = bRealCourtyard && bFocusedHeadbutt && UGameplayStatics::HasOption(Options, RoyalFartOption);
	if (bComedyPhysics)
	{
		ComedyStrength = ReadBoundedTuning(Options, TEXT("SG28Heavy"), ComedyStrength, 1.4f, 1.7f);
		ComedyDownSeconds = ReadBoundedTuning(Options, TEXT("SG28Down"), ComedyDownSeconds, 1.5f, 2.2f);
		ComedyLift = ReadBoundedTuning(Options, TEXT("SG28Lift"), ComedyLift, 1.f, 1.5f);
		ComedySpin = ReadBoundedTuning(Options, TEXT("SG28Spin"), ComedySpin, 1.f, 1.5f);
		UE_LOG(LogKingdomJam, Display, TEXT("SG28B comedy physics: heavy %.2f, down %.2fs, lift %.2f, spin %.2f"),
			ComedyStrength, ComedyDownSeconds, ComedyLift, ComedySpin);
	}
	if (bFestivalSabotage)
	{
		MaxMomentumKnockback = 1010.f;
		MaxMomentumPropImpulse = 1450.f;
		PropImpulseLift = 0.15f;
		GuardFreeShoveScale = 0.46f;
		StrongImpactThreshold = 0.66f;
		ImpactTiltDegrees = 28.f;
		ImpactStumbleDistance = 13.f;
		TacticalBleatRange = 625.f;
		GuardDistractionDuration = 1.4f;
		TacticalBleatCooldown = 8.5f;
		LandingBurstDuration = 0.72f;
	}
	if (bFocusedHeadbutt)
	{
		ConfigureDynamicImpacts();
	}
}

void AScapegoatFullGame::StartPlay()
{
	if (bChaosCatcherTuning)
	{
		// Let the existing day groups snapshot the props before gameplay starts.
		SpawnChaosProps();
	}
	const bool bHasAuthoredGroups = DiscoverFestivalSets();
	RoundAudio->EnableFestivalAudio(FestivalCrowdGain);
	Super::StartPlay();
	if (GetRoundState() == EScapegoatRound::Playing || GetRoundState() == EScapegoatRound::Opening)
	{
		if (bPlayerExperience)
		{
			// The viewport survives travel and may still be ignoring gameplay input from the main menu.
			if (APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->IsLocalController())
			{
				FInputModeGameOnly Input;
				Input.SetConsumeCaptureMouseDown(false);
				Player->SetInputMode(Input);
				Player->bShowMouseCursor = false;
				Player->FlushPressedKeys();
			}
		}
		if (!bHasAuthoredGroups && bUseGreyboxFestivalGroups && GetArenaMap() == Super::GetArenaMap())
		{
			SpawnFestivalPlaceholders();
			DiscoverFestivalSets();
		}
		// BeginPlay scripts may enable their own ticks or collision.
		for (FFestivalSet& Set : FestivalSets)
		{
			DisableFestivalSet(Set);
		}
		if (GetRoundState() == EScapegoatRound::Opening)
		{
			OpeningStartedAt = GetWorld()->GetTimeSeconds();
			if (StageStoryScene())
			{
				RoundAudio->RequestVoice(EScapegoatCue::Intro);
				TickOpening(0.0);
			}
			else
			{
				SkipOpening();
			}
		}
		else
		{
			BeginFestivalDay(1, GetElapsed());
		}
	}
}

FName AScapegoatFullGame::GetArenaMap() const
{
	return FName(*UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()));
}

FString AScapegoatFullGame::GetArenaOptions() const
{
	FString Options = FString::Printf(TEXT("game=%s"), *GetClass()->GetPathName());
	if (GetArenaMap() == DevBCourtyardMap && UGameplayStatics::HasOption(OptionsString, DevBCourtyardOption))
	{
		Options.AppendChar(TEXT('?'));
		Options.Append(DevBCourtyardOption);
	}
	if (bLegacyFinaleTimer)
	{
		Options.AppendChar(TEXT('?'));
		Options.Append(LegacyFinaleTimerOption);
	}
	if (bIntentionalPropLayout)
	{
		Options.AppendChar(TEXT('?'));
		Options.Append(IntentionalPropLayoutOption);
	}
	if (bFestivalDepth)
	{
		Options.AppendChar(TEXT('?'));
		Options.Append(FestivalDepthOption);
	}
	for (const TCHAR* EnabledOption : {bAirSlamEnabled ? AirSlamOption : nullptr, bRoyalFartEnabled ? RoyalFartOption : nullptr,
		bGoatcatcherEnabled ? GoatcatcherOption : nullptr, bChaosCatcherTuning ? ChaosCatcherOption : nullptr,
		bCompactFestivalPacing ? CompactFestivalPacingOption : nullptr})
	{
		if (EnabledOption)
		{
			Options.AppendChar(TEXT('?'));
			Options.Append(EnabledOption);
		}
	}
	Options += bBleatDistraction ? TEXT("") : TEXT("?SG15NoBleat");
	Options += bPropChainReactions ? TEXT("") : TEXT("?SG15ClassicProps");
	Options += bKingFrustration ? TEXT("") : TEXT("?SG15NoFrustration");
	Options += bFestivalSabotage ? TEXT("") : TEXT("?SG17ClassicFestival");
	Options += bFocusedHeadbutt ? TEXT("?SG21C") : bPlayerExperience ? TEXT("?SG21B") : TEXT("");
	Options += bStory ? TEXT("?SG27Story?SG27SkipOpening") : TEXT("");
	Options += bOrganicFestival ? TEXT("?SG28Organic") : TEXT("");
	if (bComedyPhysics)
	{
		Options += FString::Printf(TEXT("?SG28Comedy?SG28Heavy=%g?SG28Down=%g?SG28Lift=%g?SG28Spin=%g"),
			ComedyStrength, ComedyDownSeconds, ComedyLift, ComedySpin);
	}
	return Options;
}

FText AScapegoatFullGame::GetFestivalEventTitle() const
{
	switch (FestivalDay)
	{
	case 1: return NSLOCTEXT("ScapegoatFestival", "Opening", "Opening Ceremony");
	case 2: return NSLOCTEXT("ScapegoatFestival", "Duel", "Royal Duel");
	case 3: return NSLOCTEXT("ScapegoatFestival", "Fire", "Trial by Fire");
	case 4: return NSLOCTEXT("ScapegoatFestival", "Chaos", "Royal Chaos");
	case 5: return NSLOCTEXT("ScapegoatFestival", "Finale", "The Grand Finale");
	default: return FText::GetEmpty();
	}
}

const TCHAR* AScapegoatFullGame::GetFestivalActLabel() const
{
	static const TCHAR* Acts[] = { TEXT(""), TEXT("ACT I"), TEXT("ACT II"), TEXT("ACT III"), TEXT("ACT IV"), TEXT("ACT V") };
	return Acts[FMath::Clamp(FestivalDay, 0, 5)];
}

FVector AScapegoatFullGame::GetKingApproachGoal() const
{
	if (UsesOrganicFestival() && GetPhase() == ECourtyardPhase::Practice && !WasCeremonySpoiled() && !CeremonyStarts.IsEmpty())
	{
		return CeremonyStarts[0];
	}
	return Super::GetKingApproachGoal();
}

float AScapegoatFullGame::GetFestivalTransitionRemaining() const
{
	return GetRoundState() == EScapegoatRound::Playing && bFestivalTransitionPending
		? FMath::Max(0.f, static_cast<float>(FestivalTransitionEndsAt - GetElapsed())) : 0.f;
}

void AScapegoatFullGame::BeginFestivalDay(int32 Day, double Elapsed)
{
	FestivalDay = Day;
	DayStartedAt = Elapsed;
	FestivalTransitionEndsAt = Elapsed + FMath::Max(0.f, FestivalTransitionDuration);
	bFestivalTransitionPending = true;
	NextFestivalActivationCheck = Elapsed;
	UpdateFestivalActors(Elapsed);
	RoundAudio->PlayFestivalDay(Day, FestivalBell.Get(), FestivalBellGain);
	const FText Title = GetFestivalEventTitle();
	UE_LOG(LogKingdomJam, Display, TEXT("SG10 Day %d at %.2fs: %s, goat %.0f HP"),
		Day, Elapsed, *Title.ToString(), Goat->GetScapegoatHealth());
	OnFestivalDayStarted.Broadcast(Day, Title);
}

void AScapegoatFullGame::AdvanceFestival(double Elapsed)
{
	int32 Day = 5;
	if (Elapsed < CatapultStartsAt)
	{
		Day = Elapsed < PracticeEndsAt ? 1 : Elapsed < GuardEndsAt ? 2 : Elapsed < FireEndsAt ? 3 : 4;
	}
	if (Day != FestivalDay)
	{
		BeginFestivalDay(Day, Elapsed);
	}
	else
	{
		UpdateFestivalActors(Elapsed);
	}
	if (bFestivalTransitionPending && Elapsed >= FestivalTransitionEndsAt)
	{
		bFestivalTransitionPending = false;
		UE_LOG(LogKingdomJam, Display, TEXT("SG10 Day %d transition complete at %.2fs"), FestivalDay, Elapsed);
		OnFestivalTransitionFinished.Broadcast(FestivalDay);
	}
}

bool AScapegoatFullGame::DrivesKingForSequence() const
{
	return GetElapsed() >= CatapultStartsAt;
}

void AScapegoatFullGame::SpawnArena()
{
	Super::SpawnArena();
	if (!King)
	{
		return;
	}
	if (bFestivalSabotage)
	{
		SpawnSabotageProps();
	}

	KingHalfHeight = King->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	BaseAnchor = AtFloor(FindAnchor(TEXT("CatapultBase")), 0.f);
	Pivot = BaseAnchor + FVector(0.f, 0.f, 59.f);
	Seat = BaseAnchor + FVector(0.f, 0.f, SeatHeight + KingHalfHeight);
	const auto Piece = [&](UStaticMesh* Mesh, const FVector& Position, const FVector& Scale, const FLinearColor& Color)
	{
		AStaticMeshActor* Actor = SpawnShape(Mesh, Position, Scale, Color);
		if (Actor)
		{
			Actor->SetActorHiddenInGame(true);
			SetPieces.Add(Actor);
		}
		return Actor;
	};

	const FVector CenterLandingAnchor = AtFloor(FindAnchor(TEXT("CatapultSafeLanding")), 0.f);
	bLongCatapult = GetArenaMap() == DevBCourtyardMap
		&& FVector::DistSquared2D(BaseAnchor, CenterLandingAnchor) >= FMath::Square(3000.);
	if (!bLongCatapult || !SpawnFinalCatapult())
	{
		Piece(CubeMesh, BaseAnchor + FVector(0.f, 0.f, 18.f), FVector(2.42f, 1.95f, 0.36f), Wood);
		for (const float X : { -82.f, 82.f })
		{
			Piece(CubeMesh, BaseAnchor + FVector(X, 0.f, 49.f), FVector(0.33f, 1.55f, 0.67f), Wood);
		}
		Piece(CubeMesh, BaseAnchor + FVector(0.f, 0.f, SeatHeight - 4.f), FVector(0.92f, 0.8f, 0.12f), Hay);
		Arm = Piece(CubeMesh, Pivot, FVector(ArmLength / 100.f, 0.24f, 0.19f), FLinearColor(0.59f, 0.28f, 0.06f));

		for (const FName Tag : { FName(TEXT("CatapultLeftControl")), FName(TEXT("CatapultRightControl")) })
		{
			const FVector Point = AtFloor(FindAnchor(Tag), 0.f);
			Piece(CubeMesh, Point + FVector(0.f, 0.f, 27.f), FVector(0.91f, 0.83f, 0.54f), Wood);
			const FVector Rest = Point + FVector(0.f, 0.f, 66.f);
			Controls.Add(Piece(CubeMesh, Rest, FVector(0.77f, 0.66f, 0.29f), Hay));
			ControlRest.Add(Rest);
		}
	}

	UStaticMesh* HayLanding = bLongCatapult ? LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Scapegoat/Art/Environment/HayLanding/SM_HayLanding.SM_HayLanding")) : nullptr;
	UStaticMesh* StoneLanding = bLongCatapult ? LoadObject<UStaticMesh>(nullptr,
		TEXT("/Game/Scapegoat/Art/Environment/StoneLanding/SM_StoneLanding.SM_StoneLanding")) : nullptr;

	for (const FName Tag : { FName(TEXT("CatapultLeftLanding")), FName(TEXT("CatapultSafeLanding")), FName(TEXT("CatapultRightLanding")) })
	{
		const FVector Point = AtFloor(FindAnchor(Tag), 0.f);
		const bool bHay = LandingAnchors.Num() == 1;
		LandingAnchors.Add(Point);
		LandingMarkers.Add(Piece(CylinderMesh, Point + FVector(0.f, 0.f, 3.f), FVector(3.2f, 3.2f, 0.06f), bHay ? FinaleMint : Red));
		float& SurfaceHeight = LandingSurfaceHeights.AddDefaulted_GetRef();
		if (UStaticMesh* Mesh = bHay ? HayLanding : StoneLanding)
		{
			if (AStaticMeshActor* Visual = Piece(Mesh, Point, FVector::OneVector, Wood))
			{
				Visual->Tags.Add(TEXT("ScapegoatLandingVisual"));
				Visual->GetStaticMeshComponent()->SetMaterial(0, Mesh->GetMaterial(0));
				Visual->GetStaticMeshComponent()->SetCanEverAffectNavigation(false);
				// Heights of the rendered surfaces at their floor-pivot center, measured on LOD 0.
				SurfaceHeight = bHay ? 80.34f : 61.78f;
			}
		}
		if (bHay && SurfaceHeight == 0.f)
		{
			for (const float X : { -91.f, 91.f })
			{
				Piece(CubeMesh, Point + FVector(X, 16.f, 22.f), FVector(0.53f, 1.8f, 0.44f), Hay);
			}
		}
	}
	if (bLongCatapult)
	{
		FlightDuration = 3.65f;
		FlightArcHeight = 970.f;
		FlightTumbleDegrees = 720.f;
		FlightTrailDuration = 0.46f;
		LandingBurstDuration = 0.96f;
		const FLinearColor Slate(0.13f, 0.14f, 0.18f);
		for (const int32 Index : { 0, 2 })
		{
			if (LandingSurfaceHeights[Index] > 0.f)
			{
				continue;
			}
			for (const float Side : { -1.f, 1.f })
			{
				Piece(CubeMesh, LandingAnchors[Index] + FVector(Side * 112.f, 5.f, 26.f),
					FVector(0.63f, 1.53f, 0.52f), Slate);
			}
		}
	}
	RefreshAim();
}

void AScapegoatFullGame::UpdateGuards()
{
	const double Now = GetElapsed();
	AdvanceFestival(Now);
	if (Now < CatapultStartsAt)
	{
		Super::UpdateGuards();
		if (bFestivalSabotage)
		{
			UpdateSabotage();
		}
		if (bGoatcatcherEnabled && GetRoundState() == EScapegoatRound::Playing)
		{
			UpdateGoatcatcher();
		}
		return;
	}

	if (Stage == EScapegoatFinaleStage::Dormant)
	{
		RetireGoatcatcher();
		Stage = EScapegoatFinaleStage::Approach;
		King->CancelWarning();
		for (AStaticMeshActor* Piece : SetPieces)
		{
			if (IsValid(Piece))
			{
				Piece->SetActorHiddenInGame(false);
			}
		}
		const double ThrowTime = FinalSeat ? ThrowSeconds : 0.0;
		const double LastApproach = EndingStartsAt - ThrowTime - FlightDuration - MinimumAimWindow - BoardSeconds - 0.3;
		BoardingDeadline = FMath::Max(Now, FMath::Min(CatapultStartsAt + BoardingTimeout, LastApproach));
		RoundAudio->RequestVoice(EScapegoatCue::Catapult);
		UE_LOG(LogKingdomJam, Display, TEXT("SG08 phase %.2fs: CATAPULT FINALE"), Now);
	}

	if (bFestivalDepth && Stage != EScapegoatFinaleStage::Ending)
	{
		UpdateFinaleGuards();
	}

	if (CelebrationEndsAt >= 0.0)
	{
		if (Stage == EScapegoatFinaleStage::Landed && Now >= CelebrationEndsAt - FinaleCelebrationSeconds + LandingViewHoldSeconds)
		{
			BeginEnding();
		}
		if (Now >= CelebrationEndsAt)
		{
			FinishRound(EScapegoatRound::Victory);
		}
		return;
	}

	// Absolute phase boundaries remain authoritative when an encounter was missed or delayed.
	if (Now >= EndingStartsAt && Stage != EScapegoatFinaleStage::Ending)
	{
		if (Stage != EScapegoatFinaleStage::Landed)
		{
			if (Stage != EScapegoatFinaleStage::Flight)
			{
				BeginFlight(Now);
			}
			ResolveLanding();
		}
		if (GetRoundState() == EScapegoatRound::Playing && CelebrationEndsAt < 0.0)
		{
			BeginEnding();
		}
		return;
	}

	switch (Stage)
	{
	case EScapegoatFinaleStage::Approach:
	{
		const FVector Forward = CatapultForward();
		const FVector Access = GetBoardingAccess();
		const FVector Position = King->GetActorLocation();
		FVector Destination = Access;
		if (FinalSeat && !bReachedBoardingFlank)
		{
			// Approach the rear-facing throne around the outside of the chassis.
			const FVector Side = CatapultYaw.GetRightVector();
			const FVector Flank = BaseAnchor + Side * BoardingSideClearance + Forward * 135.;
			bReachedBoardingFlank = FVector::DotProduct(Position - BaseAnchor, Side) >= BoardingSideClearance - 12.;
			Destination = bReachedBoardingFlank ? Access : Flank;
		}
		else if (bLongCatapult && !bReachedBoardingFlank)
		{
			// Route past the chassis before turning onto the boarding side.
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
			const FVector Flank = BaseAnchor - Right * 221.f - Forward * 150.f;
			bReachedBoardingFlank = FVector::DotProduct(Position - BaseAnchor, Forward) <= -100.f
				|| FVector::DistSquared2D(Position, Flank) <= FMath::Square(60.);
			if (!bReachedBoardingFlank)
			{
				Destination = Flank;
			}
		}
		const FVector ToAccess = Destination - Position;
		const bool bReached = (!bLongCatapult || bReachedBoardingFlank)
			&& ToAccess.SizeSquared2D() <= FMath::Square(52.f);
		if (bReached || Now >= BoardingDeadline)
		{
			BeginBoarding(Now, !bReached);
		}
		else
		{
			King->AddMovementInput(ToAccess.GetSafeNormal2D());
		}
		break;
	}
	case EScapegoatFinaleStage::Boarding:
	{
		const double Alpha = FMath::Clamp((Now - StageStartedAt) / BoardSeconds, 0.0, 1.0);
		const double Ease = FMath::SmoothStep(0.0, 1.0, Alpha);
		FVector Destination = Seat;
		if (FinalSeat)
		{
			const FQuat Facing = GetSeatFacing();
			Destination = GetSeatedKingLocation(Facing, FQuat::Identity);
			King->SetActorRotation(FQuat::Slerp(BoardFacing, Facing, Ease));
		}
		FVector Position = FMath::Lerp(BoardFrom, Destination, Ease);
		Position.Z += 53.0 * FMath::Sin(Alpha * PI);
		King->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
		if (Now >= StageEndsAt)
		{
			BeginAim(Now);
		}
		break;
	}
	case EScapegoatFinaleStage::Aiming:
		UpdateControls(Now);
		if (Now >= StageEndsAt)
		{
			StartThrow(Now);
		}
		break;
	case EScapegoatFinaleStage::Throwing:
		UpdateControls(Now);
		if (Now >= StageEndsAt)
		{
			BeginFlight(Now);
		}
		else
		{
			UpdateThrow(FMath::Clamp((Now - StageStartedAt) / (StageEndsAt - StageStartedAt), 0.0, 1.0));
		}
		break;
	case EScapegoatFinaleStage::Flight:
	{
		const float Alpha = GetFlightProgress();
		if (FinalSeat)
		{
			King->SetActorRotation(FQuat::Slerp(FlightFacing, FlightHeading, FMath::SmoothStep(.05f, .65f, Alpha)));
		}
		King->SetActorLocation(GetFlightPosition(Alpha), false, nullptr, ETeleportType::TeleportPhysics);
		const float Tumble = FlightTumbleDegrees * FMath::SmoothStep(0.f, 1.f, Alpha);
		const float Wobble = bLongCatapult ? FMath::Sin(Alpha * 4.f * PI) * FMath::Sin(Alpha * PI) * 25.f
			: FMath::Sin(Alpha * PI) * 13.f;
		const FQuat Pose = FRotator(Tumble, 0.f, Wobble).Quaternion();
		const FQuat ReleaseTilt = FQuat::Slerp(FlightReleaseTilt, FQuat::Identity, FMath::SmoothStep(0.f, .30f, Alpha));
		King->GetPresentationRoot()->SetRelativeRotation(Pose * ReleaseTilt * FlightVisualRest);
		if (Now >= StageEndsAt)
		{
			ResolveLanding();
		}
		break;
	}
	default:
		break;
	}
}

bool AScapegoatFullGame::IsFinaleGuardPressuring() const
{
	return bFestivalDepth && Stage == EScapegoatFinaleStage::Aiming && IsValid(Guard)
		&& !bFinaleGuardDrivenOff && GetElapsed() < StageStartedAt + FinalePressureSeconds;
}

bool AScapegoatFullGame::CanDistractGuard(const ACharacter& Attacker) const
{
	return Super::CanDistractGuard(Attacker) || (&Attacker == Guard.Get() && IsFinaleGuardPressuring());
}

void AScapegoatFullGame::OnGuardDisrupted(const ACharacter& Attacker)
{
	if (&Attacker == Guard.Get() && IsFinaleGuardPressuring())
	{
		bFinaleGuardDrivenOff = true;
		UE_LOG(LogKingdomJam, Display, TEXT("SG33 finale guard driven off at %.2fs"), GetElapsed());
	}
}

void AScapegoatFullGame::UpdateFinaleGuards()
{
	const bool bCanPressure = Stage == EScapegoatFinaleStage::Approach || Stage == EScapegoatFinaleStage::Boarding
		|| IsFinaleGuardPressuring();
	for (int32 Index = 0; Index < 2; ++Index)
	{
		AScapegoatGuard* Skeletal = Cast<AScapegoatGuard>(Index == 0 ? Guard.Get() : PatrolGuard.Get());
		const AActor* Lever = GetAimControl(Index == 0 ? 1 : 0);
		if (!IsValid(Skeletal) || !Lever || IsCharacterDown(*Skeletal) || IsGuardDistracted(*Skeletal)
			|| !Skeletal->GetCharacterMovement()->IsMovingOnGround())
		{
			continue;
		}
		// Use the outer approaches. Keep the centre route and the lever itself clear.
		const FVector Offset = Index != 0 ? FVector(-125, -375, 0)
			: bCanPressure ? FVector(95, -115, 0) : FVector(150, -440, 0);
		const FVector Forward = CatapultForward();
		const FVector Goal = Lever->GetActorLocation() + (bLongCatapult
			? FVector::CrossProduct(FVector::UpVector, Forward) * Offset.X + Forward * Offset.Y : Offset);
		const FVector Position = Skeletal->GetActorLocation();
		const FVector Delta = Goal - Position;
		const bool bPressure = Index == 0 && bCanPressure;
		if (Delta.SizeSquared2D() <= FMath::Square(52.f))
		{
			if (bPressure)
			{
				Skeletal->FaceBetweenAttacks(Goat->GetActorLocation() - Position);
			}
			continue;
		}
		const UCapsuleComponent& Capsule = *Skeletal->GetCapsuleComponent();
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius() - 2.f,
			Capsule.GetScaledCapsuleHalfHeight() - 3.f);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ScapegoatFinaleGuard), false, Skeletal);
		const FCollisionResponseParams Responses(Capsule.GetCollisionResponseToChannels());
		const FVector Start = Position + FVector(0, 0, 4);
		const FVector Heading = Delta.GetSafeNormal2D();
		for (const float Angle : { 0.f, 55.f, -55.f, 90.f, -90.f })
		{
			const FVector Travel = Heading.RotateAngleAxis(Angle, FVector::UpVector);
			if (!GetWorld()->SweepTestByChannel(Start, Start + Travel * 78., FQuat::Identity,
				Capsule.GetCollisionObjectType(), Shape, Query, Responses))
			{
				Skeletal->FaceBetweenAttacks(Travel * 100.);
				Skeletal->AddMovementInput(Travel, bPressure ? .55f : .85f);
				break;
			}
		}
	}
}

void AScapegoatFullGame::BeginBoarding(double Now, bool bAssisted)
{
	Stage = EScapegoatFinaleStage::Boarding;
	StageStartedAt = Now;
	StageEndsAt = Now + BoardSeconds;
	King->SetScriptedRide(true);
	BoardFrom = King->GetActorLocation();
	BoardFacing = King->GetActorQuat();
	if (FinalSeat)
	{
		ClearVisualImpact(*King->GetPresentationRoot());
		FlightVisualRest = King->GetPresentationRoot()->GetRelativeRotation().Quaternion();
		if (UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(King->GetMesh()->GetAnimInstance()))
		{
			Animation->HoldCatapultPose();
		}
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG08 boarding %.2fs: %s"), Now, bAssisted ? TEXT("guided recovery") : TEXT("reached platform"));
}

void AScapegoatFullGame::BeginAim(double Now)
{
	Stage = EScapegoatFinaleStage::Aiming;
	StageStartedAt = Now;
	const double ThrowTime = FinalSeat ? ThrowSeconds : 0.0;
	StageEndsAt = FMath::Min(FMath::Max(CatapultStartsAt + LaunchOffset, Now + MinimumAimWindow),
		FMath::Max(Now, EndingStartsAt - ThrowTime - FlightDuration - 0.3));
	for (AStaticMeshActor* Control : Controls)
	{
		if (Control)
		{
			UStaticMeshComponent* Mesh = Control->GetStaticMeshComponent();
			Mesh->SetCollisionObjectType(ECC_PhysicsBody);
			Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
			Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		}
	}
	RefreshAim();
	UE_LOG(LogKingdomJam, Display, TEXT("SG08 aiming %.2fs: %s, %.2fs available"), Now, AimNames[Aim], StageEndsAt - Now);
}

bool AScapegoatFullGame::TryHeadbuttInteraction(AActor& Target)
{
	if (Stage != EScapegoatFinaleStage::Aiming)
	{
		return false;
	}
	for (int32 Index = 0; Index < Controls.Num(); ++Index)
	{
		if (Controls[Index] != &Target)
		{
			continue;
		}
		const int32 PreviousAim = Aim;
		Aim = FMath::Clamp(Aim + (Index == 0 ? -1 : 1), 0, 2);
		if (Aim != PreviousAim)
		{
			RoundAudio->PlayFestivalEffect(EScapegoatCue::CatapultCrank, 0.75f);
		}
		ControlReturnAt[Index] = GetElapsed() + 0.24;
		UpdateControls(GetElapsed());
		RefreshAim();
		const TCHAR* TargetDescription = bFestivalSabotage ? (IsSafeLanding() ? TEXT("HAY SAVES THE GOAT") : TEXT("STONE HURTS THE GOAT"))
			: (IsSafeLanding() ? TEXT("HAY") : TEXT("UNSAFE"));
		ShowFeedback(FString::Printf(TEXT("AIM %s  /  %s"), AimNames[Aim], TargetDescription),
			IsSafeLanding() ? FinaleMint : Red);
		UE_LOG(LogKingdomJam, Display, TEXT("SG08 %s lever selected %s"), AimNames[Index == 0 ? 0 : 2], AimNames[Aim]);
		return true;
	}
	return false;
}

void AScapegoatFullGame::RefreshAim()
{
	for (int32 Index = 0; Index < LandingMarkers.Num(); ++Index)
	{
		if (LandingMarkers[Index])
		{
			const FLinearColor Color = Index == 1 ? FinaleMint : Red;
			LandingMarkers[Index]->GetStaticMeshComponent()->SetVectorParameterValueOnMaterials(CatapultTintParameter,
				FVector(Color * (Index == Aim ? 1.f : 0.28f)));
		}
	}
	if (Arm && !FinalSeat)
	{
		const float Yaw = (LandingAnchors[Aim] - BaseAnchor).Rotation().Yaw;
		const FRotator Orientation(Stage == EScapegoatFinaleStage::Flight ? 66.f : 13.f, Yaw, 0.f);
		Arm->SetActorLocationAndRotation(Pivot + Orientation.Vector() * (ArmLength * 0.36f), Orientation);
	}
	if (!FinalSeat && (Stage == EScapegoatFinaleStage::Aiming || Stage == EScapegoatFinaleStage::Flight))
	{
		King->SetActorRotation((LandingAnchors[Aim] - BaseAnchor).GetSafeNormal2D().Rotation());
	}
}

FVector AScapegoatFullGame::CatapultForward() const
{
	return (LandingAnchors[1] - BaseAnchor).GetSafeNormal2D();
}

FVector AScapegoatFullGame::LandingSurface() const
{
	return LandingAnchors[Aim] + FVector(0.f, 0.f, LandingSurfaceHeights[Aim]);
}

FVector AScapegoatFullGame::LandingPosition() const
{
	return LandingSurface() + FVector(0.f, 0.f, KingHalfHeight + 2.f);
}

float AScapegoatFullGame::GetFlightProgress() const
{
	return Stage == EScapegoatFinaleStage::Flight
		? static_cast<float>(FMath::Clamp((GetElapsed() - StageStartedAt) / FlightDuration, 0.0, 1.0)) : 0.f;
}

float AScapegoatFullGame::GetFlightTrailFraction() const
{
	return FMath::Clamp(FlightTrailDuration / FlightDuration, 0.f, 1.f);
}

FVector AScapegoatFullGame::GetFlightPosition(float Progress) const
{
	FVector Position = FMath::Lerp(FlightStart, FlightEnd, Progress);
	Position.Z += FlightArcHeight * 4.0 * Progress * (1.0 - Progress);
	return Position;
}

bool AScapegoatFullGame::GetCatapultBurst(FVector& Origin, float& Progress, FLinearColor& Color) const
{
	const double Age = GetWorld()->GetTimeSeconds() - CatapultBurstAt;
	const float Duration = bLandingBurst ? LandingBurstDuration : LaunchBurstDuration;
	if (CatapultBurstAt < 0.0 || Age >= Duration)
	{
		return false;
	}
	Progress = static_cast<float>(Age / Duration);
	Origin = bLandingBurst ? LandingSurface() + FVector(0.f, 0.f, 12.f) : Pivot;
	Color = bLandingBurst ? (IsSafeLanding() ? FinaleMint : Red) : Hay;
	return true;
}

void AScapegoatFullGame::BeginFlight(double Now)
{
	Stage = EScapegoatFinaleStage::Flight;
	StageStartedAt = Now;
	StageEndsAt = Now + FlightDuration;
	FlightEnd = LandingPosition();
	if (FinalSeat)
	{
		UpdateThrow(1.f);
		FlightStart = King->GetActorLocation();
		FlightFacing = King->GetActorQuat();
		FlightHeading = (FlightEnd - FlightStart).GetSafeNormal2D().Rotation().Quaternion();
		FlightReleaseTilt = King->GetPresentationRoot()->GetRelativeRotation().Quaternion() * FlightVisualRest.Inverse();
		if (UScapegoatKingAnimation* Animation = Cast<UScapegoatKingAnimation>(King->GetMesh()->GetAnimInstance()))
		{
			Animation->ReleaseCatapultPose(FlightDuration);
		}
	}
	else
	{
		FlightStart = Seat;
		King->SetScriptedRide(true);
		ClearVisualImpact(*King->GetPresentationRoot());
		FlightVisualRest = King->GetPresentationRoot()->GetRelativeRotation().Quaternion();
		King->PresentRoyalAction(EScapegoatKingAction::CatapultLaunch, FlightDuration);
	}
	CatapultBurstAt = GetWorld()->GetTimeSeconds();
	bLandingBurst = false;
	for (AStaticMeshActor* Control : Controls)
	{
		if (Control)
		{
			Control->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	RefreshAim();
	StartFinaleView();
	RoundAudio->RequestVoice(EScapegoatCue::Launch);
	RoundAudio->PlayFestivalEffect(EScapegoatCue::CatapultLaunch);
	if (ImpactShake)
	{
		ImpactShake->Play(CatapultShakeDegrees, 0.15f);
	}
	UE_LOG(LogKingdomJam, Display, TEXT("SG08 launch %.2fs: %s"), Now, AimNames[Aim]);
}

void AScapegoatFullGame::ResolveLanding()
{
	if (Stage != EScapegoatFinaleStage::Flight)
	{
		return;
	}
	Stage = EScapegoatFinaleStage::Landed;
	King->SetActorLocation(FlightEnd, false, nullptr, ETeleportType::TeleportPhysics);
	King->GetPresentationRoot()->SetRelativeRotation(FlightVisualRest);
	King->SetScriptedRide(false);
	if (LandingSurfaceHeights[Aim] > 0.f)
	{
		// The decorative surface has no collider. Hold the King on it through the result beat.
		King->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	}
	const bool bSafe = IsSafeLanding();
	CatapultBurstAt = GetWorld()->GetTimeSeconds();
	bLandingBurst = true;
	PresentBurst(EScapegoatBurst::Fall, LandingSurface() + FVector(0.f, 0.f, 9));
	const FVector TowardLanding = (FlightEnd - FlightStart).GetSafeNormal2D();
	PlayVisualImpact(*King, TowardLanding, bSafe ? (bFestivalSabotage ? 0.70f : 0.54f) : 1.f);
	King->PresentRoyalAction(EScapegoatKingAction::CatapultLand);
	UE_LOG(LogKingdomJam, Display, TEXT("SG08 landing %.2fs: %s %s, damage %.0f"),
		GetElapsed(), AimNames[Aim], bSafe ? TEXT("SAFE") : TEXT("UNSAFE"), bSafe ? 0.f : UnsafeLandingDamage);
	if (bSafe)
	{
		PlayFestivalVfx(EScapegoatVfx::RoyalConfetti, LandingSurface() + FVector(0.f, 0.f, 55));
		RoundAudio->PlayFestivalEffect(EScapegoatCue::HayLanding, 0.88f);
		RoundAudio->PlayCrowdReaction(1.f);
		ShowFeedback(bFestivalSabotage ? TEXT("ROYAL HAY DELIVERY") : TEXT("SAFE IN THE HAY"), FinaleMint);
	}
	else
	{
		if (bLongCatapult)
		{
			PlayFestivalVfx(EScapegoatVfx::HeavyImpact, LandingSurface() + FVector(0.f, 0.f, 14), 1.3f);
		}
		RoundAudio->PlayFestivalEffect(EScapegoatCue::KingFall);
		UGameplayStatics::ApplyDamage(King, UnsafeLandingDamage, nullptr, LandingMarkers[Aim], nullptr);
	}
	if (bLongCatapult && !bLegacyFinaleTimer && GetRoundState() == EScapegoatRound::Playing)
	{
		CelebrationEndsAt = GetElapsed() + FinaleCelebrationSeconds;
	}
}

void AScapegoatFullGame::BeginEnding()
{
	Stage = EScapegoatFinaleStage::Ending;
	RoundAudio->RequestVoice(EScapegoatCue::FinalBeat);
	RoundAudio->PlayCrowdReaction(0.9f);
	const FVector TowardGoat = (Goat->GetActorLocation() - King->GetActorLocation()).GetSafeNormal2D();
	King->SetActorRotation(TowardGoat.Rotation());
	ShowFeedback(TEXT("I'M STILL IMMORTAL!"), Hay);
	UE_LOG(LogKingdomJam, Display, TEXT("SG08 phase %.2fs: ENDING"), GetElapsed());
}

void AScapegoatFullGame::OnKingHeadbutted(bool bLaunched)
{
	if (Stage == EScapegoatFinaleStage::Ending && !bFinalHeadbutt)
	{
		bFinalHeadbutt = true;
		RoundAudio->TryBleat(0.82f, true);
		RoundAudio->PlayCrowdReaction(0.9f);
		ShowFeedback(TEXT("ONE LAST HEADBUTT"), FinaleMint);
		UE_LOG(LogKingdomJam, Display, TEXT("SG08 last headbutt %.2fs"), GetElapsed());
	}
}

const TCHAR* AScapegoatFullGame::GetArenaPhaseName() const
{
	if (Stage == EScapegoatFinaleStage::Dormant)
	{
		return Super::GetArenaPhaseName();
	}
	return Stage == EScapegoatFinaleStage::Ending ? TEXT("THE END") : TEXT("CATAPULT FINALE");
}

FString AScapegoatFullGame::GetFinaleStatus() const
{
	switch (Stage)
	{
	case EScapegoatFinaleStage::Approach: return TEXT("THE KING IS HEADING TO THE CATAPULT");
	case EScapegoatFinaleStage::Boarding: return TEXT("THE KING IS BOARDING");
	case EScapegoatFinaleStage::Aiming:
		if (bFestivalDepth && !IsSafeLanding())
		{
			return FString::Printf(TEXT("%s STONE / -%.0f HP / LAUNCH IN %.1fs"), AimNames[Aim],
				UnsafeLandingDamage, FMath::Max(0.0, StageEndsAt - GetElapsed()));
		}
		return FString::Printf(TEXT("%s / %s / LAUNCH IN %.1fs"), AimNames[Aim],
			IsSafeLanding() ? TEXT("SAFE HAY") : TEXT("UNSAFE"), FMath::Max(0.0, StageEndsAt - GetElapsed()));
	case EScapegoatFinaleStage::Throwing: return TEXT("LAUNCHING");
	case EScapegoatFinaleStage::Flight: return FString::Printf(TEXT("KING IN FLIGHT / %s"), AimNames[Aim]);
	case EScapegoatFinaleStage::Landed:
		if (bLongCatapult)
		{
			return IsSafeLanding() ? TEXT("HAY LANDING  /  0 HP")
				: FString::Printf(TEXT("STONE LANDING  /  -%.0f HP"), UnsafeLandingDamage);
		}
		if (bFestivalSabotage)
		{
			return IsSafeLanding() ? TEXT("THE KING HAS LANDED IN LUXURY") : TEXT("THE KING IS FINE. THE GOAT IS NOT.");
		}
		return IsSafeLanding() ? TEXT("SAFE LANDING") : TEXT("UNSAFE LANDING");
	case EScapegoatFinaleStage::Ending: return bFinalHeadbutt ? TEXT("SCAPEGOAT / ONE LAST HEADBUTT") : TEXT("SCAPEGOAT / STILL IMMORTAL!");
	default: return FString();
	}
}

float AScapegoatFullGame::GetCelebrationRemaining() const
{
	return CelebrationEndsAt >= 0.0 && GetRoundState() == EScapegoatRound::Playing
		? FMath::Max(0.f, static_cast<float>(CelebrationEndsAt - GetElapsed())) : 0.f;
}

float AScapegoatFullGame::GetAimFraction() const
{
	return Stage == EScapegoatFinaleStage::Aiming && StageEndsAt > StageStartedAt
		? static_cast<float>(FMath::Clamp((StageEndsAt - GetElapsed()) / (StageEndsAt - StageStartedAt), 0.0, 1.0)) : 0.f;
}

const AActor* AScapegoatFullGame::GetAimControl(int32 Index) const
{
	return Controls.IsValidIndex(Index) ? Controls[Index].Get() : nullptr;
}

const AActor* AScapegoatFullGame::GetLandingMarker(int32 Index) const
{
	return LandingMarkers.IsValidIndex(Index) ? LandingMarkers[Index].Get() : nullptr;
}
