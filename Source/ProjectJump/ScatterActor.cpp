#include "ScatterActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"

AScatterActor::AScatterActor()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

int32 AScatterActor::AddMeshInstances(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, float CullDistanceEnd, bool bCastShadow, bool bCollision)
{
	if (!Mesh || Transforms.Num() == 0)
	{
		return 0;
	}
	UHierarchicalInstancedStaticMeshComponent* Comp = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transactional);
	Comp->SetStaticMesh(Mesh);
	Comp->SetMobility(EComponentMobility::Static);
	Comp->SetCastShadow(bCastShadow);
	Comp->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Comp->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	Comp->SetCanEverAffectNavigation(false);
	if (CullDistanceEnd > 0.f)
	{
		Comp->SetCullDistances(0, (int32)CullDistanceEnd);
	}
	Comp->SetupAttachment(GetRootComponent());
	AddInstanceComponent(Comp);
	Comp->RegisterComponent();
	Comp->AddInstances(Transforms, false, false, false);
	Components.Add(Comp);
	return Comp->GetInstanceCount();
}
