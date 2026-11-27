#include "PowerUpPickup.h"
#include "ProjectJumpCharacter.h"
#include "JumpAudio.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "ProjectJump.h"

APowerUpPickup::APowerUpPickup()
{
	PrimaryActorTick.bCanEverTick = true;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	SetRootComponent(Trigger);
	Trigger->SetSphereRadius(110.0f);
	Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Trigger->SetGenerateOverlapEvents(true);
	Trigger->SetMobility(EComponentMobility::Movable);

	Spinner = CreateDefaultSubobject<USceneComponent>(TEXT("Spinner"));
	Spinner->SetupAttachment(Trigger);

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Spinner);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetCastShadow(false);
	Visual->SetRelativeLocation(FVector(0.0, 0.0, 0.0));

	Visual2 = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual2"));
	Visual2->SetupAttachment(Spinner);
	Visual2->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual2->SetCastShadow(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Trigger);
	Glow->SetIntensity(2500.0f);
	Glow->SetAttenuationRadius(450.0f);
	Glow->SetCastShadows(false);
	Glow->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (CubeFinder.Succeeded()) { SpeedMesh = CubeFinder.Object; }
	if (SphereFinder.Succeeded()) { JumpMesh = SphereFinder.Object; }
}

float APowerUpPickup::GetResolvedMultiplier() const
{
	if (Multiplier > 0.0f) { return Multiplier; }
	return Type == EPowerUpType::SpeedBoost ? 1.6f : 1.5f;
}

void APowerUpPickup::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const bool bSpeed = Type == EPowerUpType::SpeedBoost;
	const bool bHealth = Type == EPowerUpType::HealthRegen;
	const FLinearColor C = bHealth ? HealthColor : (bSpeed ? SpeedColor : JumpColor);
	if (bHealth)
	{
		// "+" sign: two flat bars, upright so it reads from the front while spinning
		Visual->SetStaticMesh(SpeedMesh);
		Visual->SetRelativeScale3D(FVector(0.65, 0.2, 0.2));
		Visual->SetRelativeRotation(FRotator::ZeroRotator);
		Visual2->SetStaticMesh(SpeedMesh);
		Visual2->SetRelativeScale3D(FVector(0.2, 0.2, 0.65));
		Visual2->SetRelativeRotation(FRotator::ZeroRotator);
		Visual2->SetVisibility(true);
	}
	else
	{
		Visual->SetStaticMesh(bSpeed ? SpeedMesh : JumpMesh);
		// speed = tilted diamond (cube), jump = ball; both ~ 60 cm
		Visual->SetRelativeScale3D(bSpeed ? FVector(0.45, 0.45, 0.45) : FVector(0.6, 0.6, 0.6));
		Visual->SetRelativeRotation(bSpeed ? FRotator(35.0, 0.0, 45.0) : FRotator::ZeroRotator);
		Visual2->SetVisibility(false);
	}
	if (BaseMaterial)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		MID->SetVectorParameterValue(TEXT("Color"), C);
		Visual->SetMaterial(0, MID);
		Visual2->SetMaterial(0, MID);
	}
	Glow->SetLightColor(C);
}

void APowerUpPickup::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &APowerUpPickup::OnOverlap);
	Clock = FMath::FRand() * 6.28f;
}

void APowerUpPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bCollected) { return; }
	Clock += DeltaSeconds;
	Spinner->SetRelativeLocation(FVector(0.0, 0.0, FMath::Sin(Clock * BobSpeed) * BobHeight));
	Spinner->AddLocalRotation(FRotator(0.0, SpinSpeed * DeltaSeconds, 0.0));
}

void APowerUpPickup::SetActive(bool bActive)
{
	bCollected = !bActive;
	Visual->SetVisibility(bActive);
	Visual2->SetVisibility(bActive && Type == EPowerUpType::HealthRegen);
	Glow->SetVisibility(bActive);
	Trigger->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void APowerUpPickup::OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	AProjectJumpCharacter* Char = Cast<AProjectJumpCharacter>(OtherActor);
	if (bCollected || !Char || !Char->IsPlayerControlled())
	{
		return;
	}

	FString Msg;
	FColor MsgColor = FColor::Orange;
	const TCHAR* Snd = TEXT("pickup_speed");
	if (Type == EPowerUpType::HealthRegen)
	{
		if (bOnlyWhenHurt && Char->GetHealthFraction() > 0.995f)
		{
			return; // keep it for later
		}
		Char->Heal(HealAmount, HealOverTime);
		Msg = FString::Printf(TEXT("Health +%.0f"), HealAmount);
		MsgColor = FColor::Green;
		Snd = TEXT("pickup_health");
	}
	else
	{
		Char->ApplyBoost(Type, GetResolvedMultiplier(), Duration);
		const bool bSpeed = Type == EPowerUpType::SpeedBoost;
		Msg = FString::Printf(TEXT("%s!  x%.2f for %.0fs"), bSpeed ? TEXT("Speed boost") : TEXT("Jump boost"), GetResolvedMultiplier(), Duration);
		MsgColor = bSpeed ? FColor::Orange : FColor::Magenta;
		Snd = bSpeed ? TEXT("pickup_speed") : TEXT("pickup_jump");
	}

	if (PickupSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PickupSound, GetActorLocation());
	}
	else
	{
		JumpAudio::PlayAt(this, Snd, GetActorLocation(), 0.9f, 1.0f, 800.0f, 4000.0f);
	}
	UE_LOG(LogProjectJump, Log, TEXT("PJPICKUP %s collected: %s"), *GetName(), *Msg);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, MsgColor, Msg);
	}
	SetActive(false);
	if (RespawnTime > 0.0f)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &APowerUpPickup::ReappearNow, RespawnTime, false);
	}
}

void APowerUpPickup::ReappearNow()
{
	SetActive(true);
}
