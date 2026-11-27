#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScatterActor.generated.h"

class UStaticMesh;
class UHierarchicalInstancedStaticMeshComponent;

/** Holds hierarchical instanced meshes (trees, rocks, grass...) so the build script can scatter thousands of them cheaply. */
UCLASS()
class PROJECTJUMP_API AScatterActor : public AActor
{
	GENERATED_BODY()

public:
	AScatterActor();

	/** Adds a HISM component for Mesh and fills it with the given transforms. Returns the number of instances. */
	UFUNCTION(BlueprintCallable, Category = "Scatter")
	int32 AddMeshInstances(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, float CullDistanceEnd, bool bCastShadow, bool bCollision);

	UPROPERTY(VisibleAnywhere, Category = "Scatter")
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Components;
};
