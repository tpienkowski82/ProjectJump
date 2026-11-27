#include "RotatingPlatform.h"

ARotatingPlatform::ARotatingPlatform()
{
	PrimaryActorTick.bCanEverTick = true;
	PlatformSize = FVector(450.0, 450.0, 40.0);
	SetDefaultMaterial(TEXT("/Game/Course/Materials/MI_Platform_Rotating.MI_Platform_Rotating"));
}

void ARotatingPlatform::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FVector Axis = RotationAxis.GetSafeNormal();
	if (Axis.IsNearlyZero() || FMath::IsNearlyZero(DegreesPerSecond))
	{
		return;
	}

	const FQuat Delta(Axis, FMath::DegreesToRadians(DegreesPerSecond * DeltaSeconds));
	if (bAxisInLocalSpace)
	{
		AddActorLocalRotation(Delta);
	}
	else
	{
		AddActorWorldRotation(Delta);
	}
}