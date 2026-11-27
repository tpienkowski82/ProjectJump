// Project Jump - common base for all obstacle-course platforms.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JumpPlatformBase.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/** Base class: a movable cube mesh (/Engine/BasicShapes/Cube) scaled to PlatformSize. */
UCLASS(Abstract)
class PROJECTJUMP_API AJumpPlatformBase : public AActor
{
	GENERATED_BODY()

public:
	AJumpPlatformBase();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** Drives the 'Pulse' scalar parameter of the Tron platform material (0 = normal, 1 = white-hot flash). Safe to call every frame. */
	UFUNCTION(BlueprintCallable, Category = "Platform")
	void SetPulse(float Value);

	/** The visible/solid platform mesh. You can swap the mesh or material in a Blueprint child or in the Details panel. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Platform")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Size of the platform in centimeters (X, Y, Z). The default cube is 100 cm, so the mesh scale is Size / 100. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Platform")
	FVector PlatformSize = FVector(400.0, 400.0, 40.0);

protected:
	/** Runtime dynamic material instance of slot 0 (created in BeginPlay). */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DynMat;
	float CurrentPulse = -1.0f;
	/** Sets a default material for the mesh if the asset exists (used by subclasses, call from constructor only). */
	void SetDefaultMaterial(const TCHAR* AssetPath);
};