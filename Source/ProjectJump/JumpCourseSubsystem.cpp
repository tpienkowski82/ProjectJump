#include "JumpCourseSubsystem.h"
#include "Checkpoint.h"
#include "ProjectJumpCharacter.h"
#include "JumpAudio.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectJump.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerStart.h"
#include "ScatterActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

bool UJumpCourseSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UJumpCourseSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	StartTimeSeconds = InWorld.GetTimeSeconds();
	bCompleted = false;
	Falls = 0;
	Deaths = 0;
	ActiveOrder = -1;
	ActiveCheckpoint.Reset();

	for (TActorIterator<APlayerStart> It(&InWorld); It; ++It)
	{
		PlayerStartTransform = It->GetActorTransform();
		bHasPlayerStart = true;
		break;
	}

	InWorld.GetTimerManager().SetTimer(FallTimer, this, &UJumpCourseSubsystem::CheckFallDepth, 0.25f, true);
	if (FParse::Param(FCommandLine::Get(), TEXT("PJFoliageAudit")))
	{
		InWorld.GetTimerManager().SetTimer(AuditTimer, this, &UJumpCourseSubsystem::RunFoliageAudit, 5.0f, false);
	}
}

void UJumpCourseSubsystem::CheckFallDepth()
{
	UWorld* World = GetWorld();
	ACharacter* Char = World ? UGameplayStatics::GetPlayerCharacter(World, 0) : nullptr;
	if (!Char) { return; }
	float RefZ = bHasPlayerStart ? PlayerStartTransform.GetLocation().Z : 0.0f;
	if (ACheckpoint* Checkpoint = ActiveCheckpoint.Get()) { RefZ = Checkpoint->GetRespawnLocation().Z; }
	const float Z = Char->GetActorLocation().Z;
	if (Z < SafetyKillZ || Z < RefZ - FallRespawnDepth)
	{
		// fell off the course / into the lake (backup for the water volume): same as dying - full-health respawn at the last checkpoint
		if (AProjectJumpCharacter* PJ = Cast<AProjectJumpCharacter>(Char)) { PJ->KillInstantly(); }
		else { RespawnCharacter(Char, ERespawnReason::Death); }
	}
}

bool UJumpCourseSubsystem::SetCheckpoint(ACheckpoint* Checkpoint)
{
	if (!Checkpoint || Checkpoint == ActiveCheckpoint.Get() || Checkpoint->Order < ActiveOrder)
	{
		return false;
	}
	ActiveCheckpoint = Checkpoint;
	ActiveOrder = Checkpoint->Order;
	UE_LOG(LogProjectJump, Log, TEXT("Checkpoint '%s' (order %d) activated"), *Checkpoint->GetName(), Checkpoint->Order);
	return true;
}

void UJumpCourseSubsystem::RespawnCharacter(ACharacter* Character, ERespawnReason Reason)
{
	if (!Character)
	{
		return;
	}

	FVector Location = Character->GetActorLocation();
	FRotator Rotation = Character->GetActorRotation();
	bool bFound = false;

	if (ACheckpoint* Checkpoint = ActiveCheckpoint.Get())
	{
		Location = Checkpoint->GetRespawnLocation() + FVector(0.0, 0.0, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Rotation = FRotator(0.0, Checkpoint->GetActorRotation().Yaw, 0.0);
		bFound = true;
	}
	else if (bHasPlayerStart)
	{
		Location = PlayerStartTransform.GetLocation();
		Rotation = FRotator(0.0, PlayerStartTransform.Rotator().Yaw, 0.0);
		bFound = true;
	}

	if (!bFound)
	{
		return;
	}

	if (Reason == ERespawnReason::Death) { ++Deaths; } else { ++Falls; }
	UE_LOG(LogTemp, Log, TEXT("PJMUSIC after respawn: music playing=%d"), JumpAudio::IsMusicPlaying() ? 1 : 0);
	if (AProjectJumpCharacter* PJ = Cast<AProjectJumpCharacter>(Character))
	{
		PJ->ClearBoosts();
		if (Reason == ERespawnReason::Death) { PJ->ResetHealth(); }
		else if (Reason == ERespawnReason::Fall) { PJ->ApplyFallPenalty(); }
	}
	if (Reason == ERespawnReason::Fall) { JumpAudio::Play2D(this, TEXT("splash"), 0.7f); }
	Character->TeleportTo(Location, Rotation, false, true);
	Character->GetCharacterMovement()->StopMovementImmediately();
	if (AController* Controller = Character->GetController())
	{
		Controller->SetControlRotation(Rotation);
	}
	JumpAudio::Play2D(this, TEXT("respawn"), 0.6f);

	if (GEngine && Reason != ERespawnReason::Death)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Orange, FString::Printf(TEXT("Respawned (falls: %d)"), Falls));
	}
	UE_LOG(LogProjectJump, Log, TEXT("Respawned %s (reason %d, falls: %d, deaths: %d)"), *Character->GetName(), (int32)Reason, Falls, Deaths);
}

float UJumpCourseSubsystem::GetElapsedSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? static_cast<float>(World->GetTimeSeconds() - StartTimeSeconds) : 0.0f;
}

void UJumpCourseSubsystem::CompleteCourse()
{
	if (bCompleted)
	{
		return;
	}
	bCompleted = true;
	JumpAudio::Play2D(this, TEXT("finish"), 0.9f);

	const float Elapsed = GetElapsedSeconds();
	const int32 Minutes = FMath::FloorToInt(Elapsed / 60.0f);
	const float Seconds = Elapsed - Minutes * 60.0f;
	const FString Msg = FString::Printf(TEXT("Course complete!  Time %d:%05.2f   Falls: %d   Deaths: %d"), Minutes, Seconds, Falls, Deaths);

	UE_LOG(LogProjectJump, Log, TEXT("%s"), *Msg);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 20.0f, FColor::Green, Msg, true, FVector2D(2.0f, 2.0f));
	}
}

void UJumpCourseSubsystem::RunFoliageAudit()
{
	UWorld* World = GetWorld();
	AScatterActor* SA = nullptr;
	for (TActorIterator<AScatterActor> It(World); It; ++It) { SA = *It; break; }
	if (!SA) { UE_LOG(LogTemp, Warning, TEXT("PJFOLIAGE no ScatterActor")); FPlatformMisc::RequestExit(false); return; }
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PJFoliageAudit), true);
	Params.AddIgnoredActor(SA);
	int32 Total = 0, Floating = 0, Orphan = 0, Buried = 0;
	TMap<FString, FIntPoint> ByMesh; // x = total, y = floating
	int32 Listed = 0;
	for (UHierarchicalInstancedStaticMeshComponent* Comp : SA->Components)
	{
		if (!Comp || !Comp->GetStaticMesh()) { continue; }
		const FBox LB = Comp->GetStaticMesh()->GetBounds().GetBox();
		const FString MName = Comp->GetStaticMesh()->GetName();
		for (int32 i = 0; i < Comp->GetInstanceCount(); ++i)
		{
			FTransform T;
			if (!Comp->GetInstanceTransform(i, T, true)) { continue; }
			const FBox WB = LB.TransformBy(T);
			const FVector C = WB.GetCenter(), E = WB.GetExtent();
			const float MinZ = T.GetLocation().Z + LB.Min.Z * T.GetScale3D().Z;   // base of the plant/rock at its origin (stem), un-rotated
			const FVector2D Offs[1] = { FVector2D(0, 0) };
			float BestGap = 1.0e9f; bool bAnyBuried = false;
			for (const FVector2D& O : Offs)
			{
				// walk down through every collision surface at this xy (sky -> bottom); evaluate against the instance's z range
				const float PX = T.GetLocation().X + O.X * E.X, PY = T.GetLocation().Y + O.Y * E.Y;
				float StartZ = 30000.0f;
				float TopBelow = -1.0e9f;    // highest surface at or below the top of the instance
				bool bSurfaceThrough = false; float AboveZ = 1.0e9f;
				for (int32 Iter = 0; Iter < 8; ++Iter)
				{
					FHitResult H;
					if (!World->LineTraceSingleByChannel(H, FVector(PX, PY, StartZ), FVector(PX, PY, -3000.0), ECC_Visibility, Params)) { break; }
					const float HZ = H.ImpactPoint.Z;
					if (HZ <= WB.Max.Z) { TopBelow = HZ; break; }
					AboveZ = HZ; StartZ = HZ - 0.5f;   // surface above the instance (slope rising past it / pad / overhang): keep going
				}
				if (TopBelow > -1.0e8f && AboveZ - WB.Max.Z < 600.0f) { bAnyBuried = true; BestGap = FMath::Min(BestGap, -1.0f); }   // terrain rises just above the instance: embedded in a slope, not hovering
				else if (TopBelow > -1.0e8f)
				{
					BestGap = FMath::Min(BestGap, FMath::Max(-1.0f, MinZ - TopBelow - 10.0f + 10.0f));   // gap between the base and the surface under it (<= 10 is fine)
					if (TopBelow >= MinZ - 10.0f) { bSurfaceThrough = true; }
				}
				else if (StartZ < 29999.0f)
				{
					bAnyBuried = true; BestGap = FMath::Min(BestGap, -1.0f);   // only surfaces above it: fully inside / under a surface
				}
				(void)bSurfaceThrough;
			}			++Total;
			FIntPoint& Slot = ByMesh.FindOrAdd(MName);
			++Slot.X;
			const bool bOrphan = BestGap > 1.0e8f;
			const bool bFloat = bOrphan || BestGap > 10.0f;
			if (bOrphan) { ++Orphan; }
			if (bAnyBuried && BestGap < 0.0f) { ++Buried; }
			if (bFloat)
			{
				++Floating; ++Slot.Y;
				if (Listed < 25) { ++Listed; { float SZ = 30000.0f; FString Hs; for (int32 q = 0; q < 6; ++q) { FHitResult H2; if (!World->LineTraceSingleByChannel(H2, FVector(T.GetLocation().X, T.GetLocation().Y, SZ), FVector(T.GetLocation().X, T.GetLocation().Y, -3000.0), ECC_Visibility, Params)) { break; } Hs += FString::Printf(TEXT(" %.0f(%s,n%.2f)"), H2.ImpactPoint.Z, H2.GetActor() ? *H2.GetActor()->GetName() : TEXT("-"), H2.ImpactNormal.Z); SZ = H2.ImpactPoint.Z - 0.5f; } UE_LOG(LogTemp, Warning, TEXT("PJFOLIAGE   hits: base=%.0f top=%.0f :%s"), MinZ, WB.Max.Z, *Hs); } UE_LOG(LogTemp, Warning, TEXT("PJFOLIAGE floating %s at (%.0f,%.0f,%.0f) gap=%.0f"), *MName, T.GetLocation().X, T.GetLocation().Y, T.GetLocation().Z, bOrphan ? -1.0f : BestGap); }
			}
		}
	}
	for (const TPair<FString, FIntPoint>& KV : ByMesh)
	{
		if (KV.Value.Y > 0) { UE_LOG(LogTemp, Warning, TEXT("PJFOLIAGE   %s: %d of %d floating"), *KV.Key, KV.Value.Y, KV.Value.X); }
	}
	UE_LOG(LogTemp, Warning, TEXT("PJFOLIAGE RESULT total=%d floating(>10cm above surface)=%d (no surface at all: %d) buried-in-surface=%d"), Total, Floating, Orphan, Buried);
	FPlatformMisc::RequestExit(false);
}
