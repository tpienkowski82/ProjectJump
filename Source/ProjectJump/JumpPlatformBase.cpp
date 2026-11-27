#include "JumpPlatformBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AJumpPlatformBase::AJumpPlatformBase()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		Mesh->SetStaticMesh(CubeFinder.Object);
	}
	Mesh->SetRelativeScale3D(PlatformSize / 100.0);
}

void AJumpPlatformBase::SetDefaultMaterial(const TCHAR* AssetPath)
{
	ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> MatFinder(AssetPath);
	if (MatFinder.Get())
	{
		Mesh->SetMaterial(0, MatFinder.Get());
	}
}

void AJumpPlatformBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Mesh->SetRelativeScale3D(PlatformSize / 100.0);
}
void AJumpPlatformBase::BeginPlay()
{
	Super::BeginPlay();
	if (Mesh && Mesh->GetMaterial(0))
	{
		DynMat = Mesh->CreateAndSetMaterialInstanceDynamic(0);
	}
}

void AJumpPlatformBase::SetPulse(float Value)
{
	if (DynMat && !FMath::IsNearlyEqual(Value, CurrentPulse, 0.01f))
	{
		CurrentPulse = Value;
		DynMat->SetScalarParameterValue(TEXT("Pulse"), Value);
	}
}
