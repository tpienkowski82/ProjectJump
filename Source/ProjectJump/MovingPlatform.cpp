#include "MovingPlatform.h"
#include "Components/StaticMeshComponent.h"

AMovingPlatform::AMovingPlatform()
{
	PrimaryActorTick.bCanEverTick = true;
	PlatformSize = FVector(400.0, 400.0, 40.0);
	SetDefaultMaterial(TEXT("/Game/Course/Materials/MI_Platform_Moving.MI_Platform_Moving"));
}

void AMovingPlatform::BeginPlay()
{
	Super::BeginPlay();

	StartLocation = GetActorLocation();
	// Rotation only: the root mesh carries PlatformSize scale, which must NOT scale the offset.
	EndLocation = StartLocation + GetActorQuat().RotateVector(TargetOffset);
	TravelLength = FVector::Dist(StartLocation, EndLocation);
	Alpha = 0.0f;
	Direction = 1.0f;
	PauseRemaining = InitialDelay;
}

void AMovingPlatform::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (TravelLength < 1.0f)
	{
		return;
	}

	if (PauseRemaining > 0.0f)
	{
		PauseRemaining -= DeltaSeconds;
		return;
	}

	Alpha += Direction * (Speed * DeltaSeconds) / TravelLength;
	if (Alpha >= 1.0f)
	{
		Alpha = 1.0f;
		Direction = -1.0f;
		PauseRemaining = PauseAtEnds;
	}
	else if (Alpha <= 0.0f)
	{
		Alpha = 0.0f;
		Direction = 1.0f;
		PauseRemaining = PauseAtEnds;
	}

	const float A = bEaseInOut ? FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f) : Alpha;
	// Moving the actor moves the mesh (the root), so CharacterMovement carries the player standing on it.
	SetActorLocation(FMath::Lerp(StartLocation, EndLocation, A));
}