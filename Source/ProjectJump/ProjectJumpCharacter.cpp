// Copyright Epic Games, Inc. All Rights Reserved.
#include "Animation/AnimationAsset.h"
#include "Materials/MaterialInstanceDynamic.h"

static int32 GLedgeDbg = 0;
#include "ProjectJumpCharacter.h"
#include "EngineUtils.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "ProjectJump.h"
#include "Materials/MaterialInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Animation/AnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Engine/Engine.h"
#include "JumpAudio.h"
#include "PJSettings.h"
#include "JumpCourseSubsystem.h"
#include "PowerUpPickup.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "KillZone.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"

AProjectJumpCharacter::AProjectJumpCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	{
		ConstructorHelpers::FObjectFinderOptional<UMaterialInterface> TronFinder(TEXT("/Game/Course/Materials/M_TronCharacter.M_TronCharacter"));
		if (TronFinder.Get())
		{
			TronMaterial = TronFinder.Get();
		}
	}

	PrimaryActorTick.bCanEverTick = true;

	// Sprint input (Enhanced Input): no Blueprint edit needed.
	// (the sprint action/context are created at runtime in SetupPlayerInputComponent - a default-subobject IMC
	//  kept pointing at the CDO's action in the Blueprint child, so its key mapping never reached the bound action)

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void AProjectJumpCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AProjectJumpCharacter::JumpPressed);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AProjectJumpCharacter::JumpReleased);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Canceled, this, &AProjectJumpCharacter::JumpReleased);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AProjectJumpCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AProjectJumpCharacter::Look);

		// Sprint: runtime-created action + mapping context (root cause fix, see constructor note)
		if (!SprintAction)
		{
			SprintAction = NewObject<UInputAction>(this, TEXT("IA_SprintRuntime"));
			SprintAction->ValueType = EInputActionValueType::Boolean;
			SprintContext = NewObject<UInputMappingContext>(this, TEXT("IMC_SprintRuntime"));
			SprintContext->MapKey(SprintAction, EKeys::LeftShift);
			SprintContext->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
		}
		if (SprintAction)
		{
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &AProjectJumpCharacter::SprintStart);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AProjectJumpCharacter::SprintEnd);
			EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AProjectJumpCharacter::SprintEnd);
		}

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AProjectJumpCharacter::Look);

		if (const APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			{
				if (SprintContext) { Sub->AddMappingContext(SprintContext, 1); }
			}
		}
	}
	else
	{
		UE_LOG(LogProjectJump, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AProjectJumpCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AProjectJumpCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	const float Sens = PJSettings::GetMouseSensitivity();
	DoLook(LookAxisVector.X * Sens, LookAxisVector.Y * Sens);
}

void AProjectJumpCharacter::DoMove(float Right, float Forward)
{
	LedgeMoveInput = FVector2D(Right, Forward);
	if (LedgeState != ELedgeState::None) { return; }
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AProjectJumpCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AProjectJumpCharacter::DoJumpStart()
{
	// signal the character to jump
	JumpPressed();
}

void AProjectJumpCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	JumpReleased();
}

void AProjectJumpCharacter::BeginPlay()
{
	Super::BeginPlay();

	BaseJumpZ = GetCharacterMovement()->JumpZVelocity;
	if (WalkSpeed <= 0.0f) { WalkSpeed = GetCharacterMovement()->MaxWalkSpeed; }
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	if (FParse::Param(FCommandLine::Get(), TEXT("PJMannequin")))
	{
		bUseMannequinFallback = true;
	}

	if (bUseMannequinFallback && GetMesh())
	{
		// Restore the stock UE5 Quinn mannequin with its default materials.
		if (USkeletalMesh* Quinn = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple")))
		{
			GetMesh()->SetSkeletalMesh(Quinn);
		}
		if (UClass* AnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")))
		{
			GetMesh()->SetAnimInstanceClass(AnimClass);
		}
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -89.f), FRotator(0.f, -90.f, 0.f));
		// Default Quinn materials are kept (no Tron glow).

	}
	else if (GetMesh() && !FParse::Param(FCommandLine::Get(), TEXT("PJNoMetaHuman")) && !FParse::Param(FCommandLine::Get(), TEXT("PJAnimTest")) && !FParse::Param(FCommandLine::Get(), TEXT("PJOutfit")) && SetupMetaHuman()) {}
	else if (GetMesh() && FParse::Param(FCommandLine::Get(), TEXT("PJAnimTest"))) { if (UAnimationAsset* A = LoadObject<UAnimationAsset>(nullptr, TEXT("/Game/Characters/Hero/Anims/MM_Idle_HERO.MM_Idle_HERO"))) { GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode); GetMesh()->PlayAnimation(A, true); } }
	else if (GetMesh() && FParse::Param(FCommandLine::Get(), TEXT("PJOutfit")))
	{
		// Textured climber outfit (Poly Haven CC0 linen / denim / leather), region-masked on the mannequin's rest-pose position.
		if (UMaterialInterface* Outfit = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Characters/Outfit/M_ClimberOutfit.M_ClimberOutfit")))
		{
			for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
			{
				GetMesh()->SetMaterial(Slot, Outfit);
			}
		}
	}
}




bool AProjectJumpCharacter::SetupMetaHuman()
{
	UClass* MHClass = LoadClass<AActor>(nullptr, TEXT("/Game/Characters/MetaHuman/MHC_Climber/BP_MHC_Climber.BP_MHC_Climber_C"));
	USkeletalMesh* Manny = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	UClass* AnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"));
	if (!MHClass || !Manny || !AnimClass || !GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("PJMH setup failed (class %d manny %d abp %d) - keeping current character"), MHClass != nullptr, Manny != nullptr, AnimClass != nullptr);
		return false;
	}
	USkeletalMeshComponent* Driver = GetMesh();
	Driver->SetSkeletalMesh(Manny);
	Driver->SetAnimInstanceClass(AnimClass);
	Driver->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -89.f), FRotator(0.f, -90.f, 0.f));
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Driver->SetCastShadow(false);
	Driver->SetVisibility(false, false);

	FActorSpawnParameters P;
	P.Owner = this;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* MH = GetWorld()->SpawnActor<AActor>(MHClass, Driver->GetComponentTransform(), P);
	if (!MH)
	{
		Driver->SetVisibility(true, false);
		Driver->SetCastShadow(true);
		UE_LOG(LogTemp, Warning, TEXT("PJMH spawn failed - showing mannequin"));
		return true;
	}
	MH->SetActorEnableCollision(false);
	MH->AttachToComponent(Driver, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	TArray<USkeletalMeshComponent*> Skels;
	MH->GetComponents<USkeletalMeshComponent>(Skels);
	int32 Led = 0;
	for (USkeletalMeshComponent* S : Skels)
	{
		S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		const USkeletalMesh* SM = S->GetSkeletalMeshAsset();
		const bool bFace = S->GetName().Contains(TEXT("Face")) || (SM && SM->GetName().Contains(TEXT("Face")));
		// Fab MetaHuman outfit (Hoodie / Cargo Pants / Hightops) keeps its authored colours: no runtime tint.
		if (SM) // face too: neck/head bones follow, facial bones stay at rest
		{
			S->SetLeaderPoseComponent(Driver, true);
			++Led;
		}
		UE_LOG(LogTemp, Log, TEXT("PJMH comp %s mesh %s face %d"), *S->GetName(), *GetNameSafe(SM), bFace);
	}
	MetaHumanActor = MH;
	UE_LOG(LogTemp, Log, TEXT("PJMH MetaHuman player active: %s (%d components follow ABP_Unarmed)"), *MH->GetName(), Led);
	return true;
}

void AProjectJumpCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (MetaHumanActor) { MetaHumanActor->Destroy(); MetaHumanActor = nullptr; }
	Super::EndPlay(Reason);
}

// ------------------------------------------------------------------ sprint + power-ups
void AProjectJumpCharacter::SprintStart()
{
	bSprinting = true;
	UE_LOG(LogTemp, Log, TEXT("PJ SprintStart"));
	if (GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround() && GetVelocity().SizeSquared2D() > 100.0f * 100.0f)
	{
		JumpAudio::Play2D(this, TEXT("sprint"), 0.5f);
	}
}
void AProjectJumpCharacter::SprintEnd() { bSprinting = false; }

void AProjectJumpCharacter::ApplyBoost(EPowerUpType Type, float Multiplier, float Duration)
{
	if (Type == EPowerUpType::SpeedBoost)
	{
		SpeedMult = FMath::Max(SpeedTimeLeft > 0.0f ? SpeedMult : 1.0f, Multiplier);
		SpeedTimeLeft = Duration;
	}
	else if (Type == EPowerUpType::JumpBoost)
	{
		JumpMult = FMath::Max(JumpTimeLeft > 0.0f ? JumpMult : 1.0f, Multiplier);
		JumpTimeLeft = Duration;
	}
}

void AProjectJumpCharacter::ClearBoosts()
{
	SpeedMult = 1.0f; SpeedTimeLeft = 0.0f;
	JumpMult = 1.0f; JumpTimeLeft = 0.0f;
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->MaxWalkSpeed = bSprinting ? SprintSpeed : WalkSpeed;
		CMC->JumpZVelocity = BaseJumpZ;
	}
}

// ------------------------------------------------------------------ health
float AProjectJumpCharacter::ApplyHazardDamage(float Amount, FVector FromLocation, float KnockbackHorizontal, float KnockbackUp)
{
	if (Amount <= 0.0f || Health <= 0.0f || InvulnLeft > 0.0f) { return 0.0f; }

	const float Dealt = FMath::Min(Amount, Health);
	Health -= Dealt;
	InvulnLeft = InvulnTime;
	DamageFlash = 1.0f;
	UE_LOG(LogTemp, Log, TEXT("PJHEALTH hit -%.0f -> %.0f/%.0f"), Dealt, Health, MaxHealth);

	if (KnockbackHorizontal > 0.0f || KnockbackUp > 0.0f)
	{
		FVector Dir = GetActorLocation() - FromLocation;
		Dir.Z = 0.0;
		if (!Dir.Normalize()) { Dir = -GetActorForwardVector(); }
		LaunchCharacter(Dir * KnockbackHorizontal + FVector(0.0, 0.0, KnockbackUp), true, true);
	}

	if (Health <= 0.0f)
	{
		Die();
	}
	else
	{
		JumpAudio::Play2D(this, TEXT("hit"), 0.9f, FMath::FRandRange(0.95f, 1.05f));
	}
	return Dealt;
}

void AProjectJumpCharacter::Heal(float Amount, float OverSeconds)
{
	if (Amount <= 0.0f || Health <= 0.0f) { return; }
	if (OverSeconds <= 0.01f)
	{
		Health = FMath::Min(MaxHealth, Health + Amount);
		HealFlash = 1.0f;
	}
	else
	{
		HealPool += Amount;
		HealRate = FMath::Max(HealRate, Amount / OverSeconds);
	}
	UE_LOG(LogTemp, Log, TEXT("PJHEALTH heal +%.0f (over %.1fs) -> %.0f/%.0f (pool %.0f)"), Amount, OverSeconds, Health, MaxHealth, HealPool);
}

void AProjectJumpCharacter::ResetHealth()
{
	ReleaseLedge(false);
	LedgeCooldown = LedgeSpawnLockout;
	Health = MaxHealth;
	HealPool = 0.0f; HealRate = 0.0f;
	InvulnLeft = RespawnInvulnTime;
	bHealthInit = true;
}

void AProjectJumpCharacter::ApplyFallPenalty()
{
	ReleaseLedge(false);
	LedgeCooldown = LedgeSpawnLockout;
	Health = FMath::Max(1.0f, Health - FallDamage);
	DamageFlash = FMath::Max(DamageFlash, 0.6f);
	InvulnLeft = RespawnInvulnTime;
	UE_LOG(LogTemp, Log, TEXT("PJHEALTH fall penalty -%.0f -> %.0f/%.0f"), FallDamage, Health, MaxHealth);
}

void AProjectJumpCharacter::KillInstantly()
{
	if (!GetWorld()) { return; }
	UE_LOG(LogTemp, Log, TEXT("PJHEALTH water/kill volume -> instant death (health was %.0f)"), Health);
	JumpAudio::Play2D(this, TEXT("splash"), 0.8f);
	Health = 0.0f;
	InvulnLeft = 0.0f;
	Die();
}

void AProjectJumpCharacter::Die()
{
	ReleaseLedge(false);
	LedgeCooldown = LedgeSpawnLockout;
	UE_LOG(LogTemp, Log, TEXT("PJHEALTH died -> respawn with full health"));
	DamageFlash = 1.0f;
	JumpAudio::Play2D(this, TEXT("death"), 0.9f);
	ShowDeathMessage();
	if (UJumpCourseSubsystem* Course = GetWorld() ? GetWorld()->GetSubsystem<UJumpCourseSubsystem>() : nullptr)
	{
		Course->RespawnCharacter(this, ERespawnReason::Death);
	}
	else
	{
		ResetHealth();
	}
}

void AProjectJumpCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	JumpAudio::Play2D(this, TEXT("jump"), 0.55f, FMath::FRandRange(0.95f, 1.08f));
	++JumpCount;
}

void AProjectJumpCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float Impact = FMath::Abs(PrevVelZ);
	if (Impact > 150.0f)
	{
		JumpAudio::Play2D(this, TEXT("land"), FMath::Clamp(Impact / 900.0f, 0.25f, 0.9f), FMath::FRandRange(0.95f, 1.05f));
	}
	StepAccum = 0.0f;
}

void AProjectJumpCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UCharacterMovementComponent* CMC = GetCharacterMovement();
	if (!CMC) { return; }

	if (!bHealthInit) { Health = MaxHealth; bHealthInit = true; }
	if (WalkSpeed <= 0.0f) { WalkSpeed = CMC->MaxWalkSpeed; }
	if (BaseJumpZ <= 0.0f) { BaseJumpZ = CMC->JumpZVelocity; }

	if (SpeedTimeLeft > 0.0f) { SpeedTimeLeft -= DeltaSeconds; if (SpeedTimeLeft <= 0.0f) { SpeedTimeLeft = 0.0f; SpeedMult = 1.0f; } }
	if (JumpTimeLeft > 0.0f) { JumpTimeLeft -= DeltaSeconds; if (JumpTimeLeft <= 0.0f) { JumpTimeLeft = 0.0f; JumpMult = 1.0f; } }

	// sprint and speed boost multiply (capped), eased so start/stop never pops
	const float Target = FMath::Min((bSprinting ? SprintSpeed : WalkSpeed) * SpeedMult, FMath::Max(MaxCombinedSpeed, WalkSpeed));
	CMC->MaxWalkSpeed = FMath::FInterpTo(CMC->MaxWalkSpeed, Target, DeltaSeconds, SpeedInterpRate);
	CMC->JumpZVelocity = BaseJumpZ * JumpMult;

	// health bookkeeping
	if (InvulnLeft > 0.0f) { InvulnLeft = FMath::Max(0.0f, InvulnLeft - DeltaSeconds); }
	DamageFlash = FMath::Max(0.0f, DamageFlash - DeltaSeconds * 1.6f);
	HealFlash = FMath::Max(0.0f, HealFlash - DeltaSeconds * 1.2f);
	DeathMessageTime = FMath::Max(0.0f, DeathMessageTime - DeltaSeconds);
	if (HealPool > 0.0f && Health > 0.0f)
	{
		const float Step = FMath::Min(HealPool, HealRate * DeltaSeconds);
		const float Before = Health;
		Health = FMath::Min(MaxHealth, Health + Step);
		HealPool -= Step;
		HealFlash = FMath::Max(HealFlash, 0.5f);
		if (Health >= MaxHealth) { HealPool = 0.0f; }
		if (HealPool <= 0.0f) { HealRate = 0.0f; }
		(void)Before;
	}

	// footsteps + remembered fall speed (for the landing thud)
	const FVector Vel = GetVelocity();
	PrevVelZ = Vel.Z;

	// hold-to-repeat jump: re-jump shortly after landing while Jump is still held
	if (CMC->IsMovingOnGround()) { GroundedTime += DeltaSeconds; } else { GroundedTime = 0.0f; }
	if (bJumpHeld && LedgeState == ELedgeState::None && Health > 0.0f && GroundedTime >= 0.05f && !bPressedJump && CanJump())
	{
		GroundedTime = 0.0f;
		Jump();
	}
	static const bool bAutoJumpTestFlag = FParse::Param(FCommandLine::Get(), TEXT("PJAutoJumpTest"));
	if (bAutoJumpTestFlag) { AutoJumpTestTick(DeltaSeconds); }

	// ledge grab / mantle
	static const bool bLedgeTestFlag = FParse::Param(FCommandLine::Get(), TEXT("PJLedgeTest"));
	if (bLedgeTestFlag) { LedgeTestTick(DeltaSeconds); }
	// dev: -PJTurretHover=N parks the (flying, invulnerable-ish) player in front of TurretBot_N so its fire interval can be read from the log
	{
		static int32 HoverIdx = -2; static float HoverT = 0.0f; static bool bHoverDone = false;
		if (HoverIdx == -2) { HoverIdx = -1; FParse::Value(FCommandLine::Get(), TEXT("PJTurretHover="), HoverIdx); }
		if (HoverIdx >= 0 && !bHoverDone)
		{
			HoverT += DeltaSeconds;
			if (HoverT > 1.5f)
			{
				for (TActorIterator<AActor> It(GetWorld()); It; ++It)
				{
					if (It->GetName() == FString::Printf(TEXT("TurretBot_%d"), HoverIdx))
					{
						const FVector TL = It->GetActorLocation();
						FVector Fwd = It->GetActorForwardVector(); Fwd.Z = 0.0; Fwd.Normalize();
						GetCharacterMovement()->SetMovementMode(MOVE_Flying);
						TeleportTo(TL + Fwd * 700.0f + FVector(0, 0, 60), GetActorRotation());
						Health = MaxHealth;
						UE_LOG(LogTemp, Log, TEXT("PJTURRET hover: parked at %s for turret %d (z=%.0f)"), *GetActorLocation().ToString(), HoverIdx, TL.Z);
						break;
					}
				}
				bHoverDone = true;
			}
		}
	}
	if (LedgeCooldown > 0.0f) { LedgeCooldown = FMath::Max(0.0f, LedgeCooldown - DeltaSeconds); }
	if (LedgeState != ELedgeState::None)
	{
		TickLedge(DeltaSeconds);
		return;
	}
	if (bLedgeGrabEnabled && LedgeCooldown <= 0.0f && Health > 0.0f && CMC->IsFalling() && IsPlayerControlled() && Vel.Z <= LedgeMaxRiseSpeed)
	{
		if (TryLedgeGrab()) { return; }
	}
	if (IsPlayerControlled() && CMC->IsMovingOnGround())
	{
		const float Speed2D = Vel.Size2D();
		if (Speed2D > 120.0f)
		{
			StepAccum += Speed2D * DeltaSeconds;
			const float Stride = bSprinting ? 260.0f : 200.0f;
			if (StepAccum >= Stride)
			{
				StepAccum = 0.0f;
				JumpAudio::Play2D(this, TEXT("step"), 0.30f, FMath::FRandRange(0.85f, 1.15f));
			}
		}
	}
}

// ------------------------------------------------------------------ ledge grab + mantle
void AProjectJumpCharacter::JumpPressed() { bJumpHeld = true; Jump(); }
void AProjectJumpCharacter::JumpReleased() { bJumpHeld = false; StopJumping(); }

void AProjectJumpCharacter::AutoJumpTestTick(float DeltaSeconds)
{
	static float T = 0.0f; static int32 Phase = 0; static int32 Start = 0;
	T += DeltaSeconds;
	if (Phase == 0 && T > 3.0f && GetCharacterMovement()->IsMovingOnGround()) { Phase = 1; T = 0.0f; Start = JumpCount; UE_LOG(LogTemp, Warning, TEXT("PJAUTOJUMP holding jump at %s"), *GetActorLocation().ToString()); JumpPressed(); }
	else if (Phase == 1 && T >= 3.0f) { Phase = 2; T = 0.0f; JumpReleased(); UE_LOG(LogTemp, Warning, TEXT("PJAUTOJUMP released after 3.0s: jumps=%d"), JumpCount - Start); Start = JumpCount; }
	else if (Phase == 2 && T >= 2.0f) { Phase = 3; const int32 After = JumpCount - Start; UE_LOG(LogTemp, Warning, TEXT("PJAUTOJUMP after release extra jumps=%d -> %s"), After, After == 0 ? TEXT("PASS") : TEXT("FAIL")); if (APlayerController* PC = Cast<APlayerController>(GetController())) { PC->ConsoleCommand(TEXT("quit")); } }
}

void AProjectJumpCharacter::Jump()
{
	if (LedgeState == ELedgeState::Hanging) { bLedgePullRequested = true; return; }
	if (LedgeState == ELedgeState::Pulling) { return; }
	Super::Jump();
}

FVector AProjectJumpCharacter::LedgeInputWorld() const
{
	if (!GetController() || LedgeMoveInput.IsNearlyZero(0.05f)) { return FVector::ZeroVector; }
	const FRotator Yaw(0.0, GetController()->GetControlRotation().Yaw, 0.0);
	const FVector Fwd = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	return (Fwd * LedgeMoveInput.Y + Right * LedgeMoveInput.X).GetSafeNormal();
}

bool AProjectJumpCharacter::TryLedgeGrab()
{
	UWorld* W = GetWorld();
	UCapsuleComponent* Cap = GetCapsuleComponent();
	if (!W || !Cap) { { GLedgeDbg = 5; return false; } }
	const float R = Cap->GetScaledCapsuleRadius();
	const float HH = Cap->GetScaledCapsuleHalfHeight();
	const FVector Loc = GetActorLocation();
	const float FeetZ = Loc.Z - HH;
	const FVector Vel = GetVelocity();

	// travel direction: move input first, else where we are drifting
	FVector Dir = LedgeInputWorld();
	if (Dir.IsNearlyZero())
	{
		Dir = FVector(Vel.X, Vel.Y, 0.0);
		if (Dir.Size() < LedgeMinApproachSpeed) { { GLedgeDbg = 17; return false; } }
	}
	Dir.Z = 0.0; if (!Dir.Normalize()) { { GLedgeDbg = 19; return false; } }

	FCollisionQueryParams Params(SCENE_QUERY_STAT(PJLedge), false, this);
	auto Usable = [](const FHitResult& H)
	{
		const AActor* A = H.GetActor();
		return H.bBlockingHit && !H.bStartPenetrating && A && !A->IsA<AKillZone>() && !A->IsA<APawn>();
	};

	// 1) wall in front, probed at a few heights between the knees and the stretched-up hands
	FHitResult Wall; bool bWall = false;
	for (const float Rel : { 0.80f, 0.55f, 0.30f })
	{
		const float Z = FeetZ + FMath::Lerp(LedgeMinHeightAboveFeet - 40.0f, LedgeMaxHeightAboveFeet - 5.0f, Rel);
		const FVector S(Loc.X, Loc.Y, Z);
		FHitResult H;
		if (W->LineTraceSingleByChannel(H, S, S + Dir * (R + LedgeReach), ECC_Visibility, Params) && Usable(H) && H.ImpactNormal.Z < 0.45f)
		{
			Wall = H; bWall = true; break;
		}
	}
	if (!bWall) { { GLedgeDbg = 40; return false; } }
	FVector N(Wall.ImpactNormal.X, Wall.ImpactNormal.Y, 0.0);
	if (!N.Normalize()) { { GLedgeDbg = 42; return false; } }
	if (FVector::DotProduct(Dir, -N) < 0.30f) { { GLedgeDbg = 43; return false; } }       // must be heading INTO the wall, not sliding past it
	const FVector In = -N;                                             // pointing into the wall (= facing direction)

	// 2) a walkable top surface just inside the wall edge, inside the grab window
	const FVector TopXY = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, 0.0) + In * 12.0;
	const FVector TS(TopXY.X, TopXY.Y, FeetZ + LedgeMaxHeightAboveFeet + 25.0f);
	const FVector TE(TopXY.X, TopXY.Y, FeetZ + LedgeMinHeightAboveFeet - 25.0f);
	FHitResult Top;
	if (!W->LineTraceSingleByChannel(Top, TS, TE, ECC_Visibility, Params) || !Usable(Top)) { { GLedgeDbg = 51; return false; } }   // plain wall (start is inside it / no top in reach)
	UCharacterMovementComponent* CMC = GetCharacterMovement();
	if (Top.ImpactNormal.Z < 0.7f || (CMC && !CMC->IsWalkable(Top))) { { GLedgeDbg = 53; return false; } }
	const float LedgeZ = Top.ImpactPoint.Z;
	if (LedgeZ < FeetZ + LedgeMinHeightAboveFeet || LedgeZ > FeetZ + LedgeMaxHeightAboveFeet) { { GLedgeDbg = 55; return false; } }
	UPrimitiveComponent* Comp = Top.GetComponent();
	if (!Comp) { { GLedgeDbg = 57; return false; } }

	// 3) the wall face right under the lip (exact face + normal for the hang position)
	FVector Face = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, 0.0);
	{
		const FVector S(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, LedgeZ - 25.0f);
		FHitResult H;
		if (W->LineTraceSingleByChannel(H, S - In * 40.0, S + In * 40.0, ECC_Visibility, Params) && Usable(H))
		{
			Face = FVector(H.ImpactPoint.X, H.ImpactPoint.Y, 0.0);
			FVector N2(H.ImpactNormal.X, H.ImpactNormal.Y, 0.0);
			if (H.ImpactNormal.Z < 0.45f && N2.Normalize()) { N = N2; }
		}
	}
	const FVector Facing = -N;

	// 4) clearance: hanging pose, the climb column and the standing pose on top must all be free; the top must have floor under it
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(FMath::Max(1.0f, R - 2.0f), FMath::Max(1.0f, HH - 2.0f));
	const FVector HangPos(Face.X + N.X * (R + LedgeWallGap), Face.Y + N.Y * (R + LedgeWallGap), LedgeZ - LedgeHangGap - HH);
	const FVector StandPos(Face.X + Facing.X * LedgeStandInset, Face.Y + Facing.Y * LedgeStandInset, LedgeZ + HH + 2.0f);
	const FVector ColumnTop(HangPos.X, HangPos.Y, StandPos.Z);
	if (W->OverlapBlockingTestByChannel(HangPos, FQuat::Identity, ECC_Pawn, Shape, Params)) { { GLedgeDbg = 78; return false; } }
	if (W->OverlapBlockingTestByChannel(ColumnTop, FQuat::Identity, ECC_Pawn, Shape, Params)) { { GLedgeDbg = 79; return false; } }
	if (W->OverlapBlockingTestByChannel(StandPos, FQuat::Identity, ECC_Pawn, Shape, Params)) { { GLedgeDbg = 80; return false; } }
	{
		FHitResult H;
		const FVector FS(StandPos.X, StandPos.Y, StandPos.Z), FE(StandPos.X, StandPos.Y, LedgeZ - 30.0f);
		if (!W->LineTraceSingleByChannel(H, FS, FE, ECC_Visibility, Params) || !Usable(H) || FMath::Abs(H.ImpactPoint.Z - LedgeZ) > 25.0f || H.ImpactNormal.Z < 0.7f) { { GLedgeDbg = 84; return false; } }
	}

	// 5) go: everything is stored in the platform's local space so moving / rotating platforms carry us
	const FTransform T = Comp->GetComponentTransform();
	LedgeComp = Comp;
	LedgeStartLocal = T.InverseTransformPosition(Loc);
	LedgeHangLocal = T.InverseTransformPosition(HangPos);
	LedgeStandLocal = T.InverseTransformPosition(StandPos);
	LedgeFaceLocal = T.InverseTransformVectorNoScale(Facing);
	LedgeTime = 0.0f;
	bLedgePullRequested = false;
	LedgeState = ELedgeState::Hanging;
	++LedgeGrabCount;
	if (CMC)
	{
		LedgeSavedGravity = CMC->GravityScale > 0.0f ? CMC->GravityScale : 1.0f;
		CMC->GravityScale = 0.0f;
		CMC->StopMovementImmediately();
	}
	StopJumping();
	JumpAudio::Play2D(this, TEXT("land"), 0.55f, 0.72f);
	UE_LOG(LogTemp, Log, TEXT("PJLEDGE grab: comp=%s/%s ledgeTop=%.0f feet=%.0f from=(%.0f,%.0f,%.0f) hang=(%.0f,%.0f,%.0f) stand=(%.0f,%.0f,%.0f)"),
		*GetNameSafe(Comp->GetOwner()), *GetNameSafe(Comp), LedgeZ, FeetZ, Loc.X, Loc.Y, Loc.Z, HangPos.X, HangPos.Y, HangPos.Z, StandPos.X, StandPos.Y, StandPos.Z);
	return true;
}

void AProjectJumpCharacter::ReleaseLedge(bool bDropped)
{
	if (LedgeState == ELedgeState::None) { return; }
	LedgeState = ELedgeState::None;
	LedgeComp.Reset();
	bLedgePullRequested = false;
	LedgeCooldown = FMath::Max(LedgeCooldown, bDropped ? LedgeRegrabCooldown : 0.25f);
	if (UCharacterMovementComponent* CMC = GetCharacterMovement())
	{
		CMC->GravityScale = LedgeSavedGravity;
		CMC->Velocity = FVector::ZeroVector;
		if (CMC->MovementMode != MOVE_Falling) { CMC->SetMovementMode(MOVE_Falling); }
	}
	UE_LOG(LogTemp, Log, TEXT("PJLEDGE release (%s) at (%.0f,%.0f,%.0f)"), bDropped ? TEXT("dropped") : TEXT("pulled up"), GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z);
}

void AProjectJumpCharacter::TickLedge(float DeltaSeconds)
{
	UPrimitiveComponent* C = LedgeComp.Get();
	if (!C || !C->IsCollisionEnabled() || Health <= 0.0f || !C->IsRegistered())
	{
		ReleaseLedge(true);    // platform vanished / died: let go
		return;
	}
	LedgeTime += DeltaSeconds;
	const FTransform T = C->GetComponentTransform();
	FVector Facing = T.TransformVectorNoScale(LedgeFaceLocal); Facing.Z = 0.0; Facing.Normalize();
	const FVector In = LedgeInputWorld();
	const bool bBack = !In.IsNearlyZero() && FVector::DotProduct(In, Facing) < -0.5f;
	const bool bFwd = !In.IsNearlyZero() && FVector::DotProduct(In, Facing) > 0.5f;
	bool bCrouchKey = false;
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		bCrouchKey = PC->IsInputKeyDown(EKeys::C) || PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
	}
	LedgeMoveInput = FVector2D::ZeroVector;      // refilled by DoMove while a stick/key is held

	FVector Local;
	if (LedgeState == ELedgeState::Hanging)
	{
		if ((bBack || bCrouchKey) && LedgeTime > 0.05f) { ReleaseLedge(true); return; }
		float A = FMath::Clamp(LedgeTime / FMath::Max(LedgeSnapTime, 0.01f), 0.0f, 1.0f);
		A = A * A * (3.0f - 2.0f * A);
		Local = FMath::Lerp(LedgeStartLocal, LedgeHangLocal, A);
		const bool bSnapped = LedgeTime >= LedgeSnapTime;
		if (bSnapped && (bLedgePullRequested || bFwd || (bLedgeAutoPullUp && LedgeTime >= LedgeSnapTime + LedgeAutoPullUpDelay)))
		{
			LedgeState = ELedgeState::Pulling;
			LedgeTime = 0.0f;
			LedgePullFromLocal = LedgeHangLocal;
			bLedgePullRequested = false;
			JumpAudio::Play2D(this, TEXT("jump"), 0.5f, 1.25f);
			UE_LOG(LogTemp, Log, TEXT("PJLEDGE pull-up start from (%.0f,%.0f,%.0f)"), GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z);
		}
	}
	else
	{
		const float A = FMath::Clamp(LedgeTime / FMath::Max(LedgePullUpDuration, 0.1f), 0.0f, 1.0f);
		const FVector Mid(LedgeHangLocal.X, LedgeHangLocal.Y, LedgeStandLocal.Z);
		const float Split = 0.6f;
		auto Ease = [](float X) { X = FMath::Clamp(X, 0.0f, 1.0f); return X * X * (3.0f - 2.0f * X); };
		Local = A < Split ? FMath::Lerp(LedgePullFromLocal, Mid, Ease(A / Split)) : FMath::Lerp(Mid, LedgeStandLocal, Ease((A - Split) / (1.0f - Split)));
		if (A >= 1.0f)
		{
			SetActorLocationAndRotation(T.TransformPosition(LedgeStandLocal), FRotator(0.0, Facing.Rotation().Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
			++LedgePullCount;
			UE_LOG(LogTemp, Log, TEXT("PJLEDGE pull-up done at (%.0f,%.0f,%.0f)"), GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z);
			ReleaseLedge(false);
			return;
		}
	}
	SetActorLocationAndRotation(T.TransformPosition(Local), FRotator(0.0, Facing.Rotation().Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* CMC = GetCharacterMovement()) { CMC->Velocity = FVector::ZeroVector; }
}

void AProjectJumpCharacter::LedgeTestTick(float Dt)
{
	UWorld* W = GetWorld();
	UCharacterMovementComponent* CMC = GetCharacterMovement();
	if (!W || !CMC) { return; }
	LtTime += Dt;
	auto Spawn = [&](const FVector& Center, const FVector& Scale) -> AActor*
	{
		FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator, P);
		if (!A) { return nullptr; }
		A->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		A->SetActorScale3D(Scale);
		A->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		return A;
	};
	auto Place = [&](const FVector& P, const FVector& V)
	{
		TeleportTo(P, FRotator(0.0, 0.0, 0.0), false, true);
		CMC->Velocity = V;
		CMC->SetMovementMode(MOVE_Falling);
	};
	switch (LtStep)
	{
	case 0:
		if (LtTime < 3.0f || !IsPlayerControlled()) { return; }
		LtBoxA = Spawn(FVector(50000, 50000, 4900), FVector(6, 6, 2));     // top at z=5000, west face x=49700
		LtBoxB = Spawn(FVector(50000, 52000, 4900), FVector(6, 6, 2));     // same, but it will spin
		LtBoxC = Spawn(FVector(50000, 55000, 5000), FVector(6, 6, 40));    // 4000 tall plain wall, top at z=7000
		UE_LOG(LogTemp, Log, TEXT("PJLEDGE test start; grabs so far %d"), LedgeGrabCount);
		LtGrabBase = LedgeGrabCount; LtPullBase = LedgePullCount;
		bLedgeAutoPullUp = true;
		Place(FVector(49600, 50000, 4956), FVector(350, 0, -50));
		LtT0 = LtTime; LtStep = 1;
		UE_LOG(LogTemp, Log, TEXT("PJLEDGE test A (static ledge, auto pull-up): start (49600,50000,4956) v=(350,0,-50)"));
		break;
	case 1:
		if (LtTime - LtT0 < 2.5f) { return; }
		{
			const FVector P = GetActorLocation();
			const bool bOnTop = P.X > 49700 && P.X < 50300 && FMath::Abs(P.Y - 50000) < 300 && P.Z > 5000 + 90 && P.Z < 5000 + 105;
			UE_LOG(LogTemp, Log, TEXT("PJLEDGE test A result: %s grabs=%d pulls=%d pos=(%.0f,%.0f,%.0f) onGround=%d onTop=%d"),
				(LedgeGrabCount - LtGrabBase == 1 && LedgePullCount - LtPullBase == 1 && bOnTop && CMC->IsMovingOnGround()) ? TEXT("PASS") : TEXT("FAIL"),
				LedgeGrabCount - LtGrabBase, LedgePullCount - LtPullBase, P.X, P.Y, P.Z, CMC->IsMovingOnGround() ? 1 : 0, bOnTop ? 1 : 0);
		}
		LtGrabBase = LedgeGrabCount; LtPullBase = LedgePullCount;
		bLedgeAutoPullUp = false; LtYaw = 0.0f; LtLoggedHang = false; LtPulled = false;
		Place(FVector(49600, 52000, 4956), FVector(350, 0, -50));
		LtT0 = LtTime; LtStep = 2;
		UE_LOG(LogTemp, Log, TEXT("PJLEDGE test B (spinning platform, hang 1.2s then Jump): start (49600,52000,4956)"));
		break;
	case 2:
		if (AActor* Box = LtBoxB.Get())
		{
			LtYaw += 45.0f * Dt;
			Box->SetActorRotation(FRotator(0.0, LtYaw, 0.0));
			const FVector Rel = Box->GetActorRotation().UnrotateVector(GetActorLocation() - Box->GetActorLocation());
			if (IsLedgeHanging())
			{
				if (LtHangSeen < 0.0f) { LtHangSeen = LtTime; }
				if (LtTime - LtHangSeen > 0.4f && !LtLoggedHang) { LtAnchor = Rel; LtLoggedHang = true; UE_LOG(LogTemp, Log, TEXT("PJLEDGE B hang start: platform yaw %.0f, local pos (%.0f,%.0f,%.0f)"), LtYaw, Rel.X, Rel.Y, Rel.Z); }
				if (LtTime - LtHangSeen > 1.6f && !LtPulled)
				{
					UE_LOG(LogTemp, Log, TEXT("PJLEDGE B hang end:   platform yaw %.0f, local pos (%.0f,%.0f,%.0f) drift=%.1f world=(%.0f,%.0f,%.0f)"), LtYaw, Rel.X, Rel.Y, Rel.Z, (Rel - LtAnchor).Size(), GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z);
					LtPulled = true; Jump();
				}
			}
			if (LtPulled && LedgePullCount - LtPullBase >= 1)
			{
				LtT0 = LtTime; LtStep = 3;
			}
			if (LtTime - LtT0 > 6.0f) { UE_LOG(LogTemp, Log, TEXT("PJLEDGE test B result: FAIL (timeout) grabs=%d pulls=%d"), LedgeGrabCount - LtGrabBase, LedgePullCount - LtPullBase); LtT0 = LtTime; LtStep = 3; }
		}
		break;
	case 3:
		if (AActor* Box = LtBoxB.Get()) { LtYaw += 45.0f * Dt; Box->SetActorRotation(FRotator(0.0, LtYaw, 0.0)); }
		if (LtTime - LtT0 < 1.2f) { return; }
		{
			const FVector P = GetActorLocation();
			const AActor* Box = LtBoxB.Get();
			const FVector Rel = Box ? Box->GetActorRotation().UnrotateVector(P - Box->GetActorLocation()) : FVector::ZeroVector;
			const bool bOnTop = FMath::Abs(Rel.X) < 300 && FMath::Abs(Rel.Y) < 300 && Rel.Z > 90 && Rel.Z < 215;
			UE_LOG(LogTemp, Log, TEXT("PJLEDGE test B result: %s grabs=%d pulls=%d local=(%.0f,%.0f,%.0f) onGround=%d"),
				(LedgeGrabCount - LtGrabBase == 1 && LedgePullCount - LtPullBase == 1 && bOnTop) ? TEXT("PASS") : TEXT("FAIL"),
				LedgeGrabCount - LtGrabBase, LedgePullCount - LtPullBase, Rel.X, Rel.Y, Rel.Z, CMC->IsMovingOnGround() ? 1 : 0);
		}
		LtGrabBase = LedgeGrabCount; LtPullBase = LedgePullCount;
		bLedgeAutoPullUp = true;
		Place(FVector(49600, 55000, 4956), FVector(350, 0, -50));
		LtT0 = LtTime; LtStep = 4;
		UE_LOG(LogTemp, Log, TEXT("PJLEDGE test C (4000cm plain wall, expect NO grab): start (49600,55000,4956)"));
		break;
	case 4:
		if (LtTime - LtT0 < 1.2f) { return; }
		UE_LOG(LogTemp, Log, TEXT("PJLEDGE test C result: %s grabs=%d pos=(%.0f,%.0f,%.0f)"), (LedgeGrabCount - LtGrabBase == 0) ? TEXT("PASS") : TEXT("FAIL"), LedgeGrabCount - LtGrabBase, GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z);
		LtGrabBase = LedgeGrabCount;
		LtT0 = LtTime; LtStep = 5; LtD = 0;
		break;
	case 5:
	{
		// test D: REAL run-up + Jump() from one thin slab to a higher slab (ledge hops used by the tall course): {step cm, gap cm}
		static const float DStep[] = { 175.0f, 190.0f, 185.0f, 90.0f };
		static const float DGap[] = { 120.0f, 140.0f, 100.0f, 300.0f };
		if (LtD >= 4) { LtStep = 7; break; }
		const float Step = DStep[LtD], Gap = DGap[LtD];
		const float Y = 58000.0f + LtD * 1500.0f;
		if (AActor* A = LtBoxD1.Get()) { A->Destroy(); }
		if (AActor* A = LtBoxD2.Get()) { A->Destroy(); }
		LtBoxD1 = Spawn(FVector(50000, Y, 4980), FVector(3, 3, 0.4f));                    // top z=5000, x 49850..50150
		LtBoxD2 = Spawn(FVector(50150 + Gap + 150, Y, 5000 + Step - 20), FVector(3, 3, 0.4f)); // top z=5000+Step
		LtGrabBase = LedgeGrabCount; LtPullBase = LedgePullCount; LtJumped = false;
		bLedgeAutoPullUp = true;
		Place(FVector(49880, Y, 5000 + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2), FVector(0, 0, 0)); LtJumpT = 0.0f; if (AController* TC = GetController()) { TC->SetControlRotation(FRotator::ZeroRotator); }
		LtT0 = LtTime; LtStep = 6;
		UE_LOG(LogTemp, Log, TEXT("PJLEDGE test D%d (jump from slab to +%.0f cm slab, gap %.0f cm): run-up from x=49880"), LtD, Step, Gap);
		break;
	}
	case 6:
	{
		static const float DStep[] = { 175.0f, 190.0f, 185.0f, 90.0f };
		static const float DGap[] = { 120.0f, 140.0f, 100.0f, 300.0f };
		const float Step = DStep[FMath::Min(LtD, 3)], Gap = DGap[FMath::Min(LtD, 3)];
		const float Y = 58000.0f + LtD * 1500.0f;
		{ static float NextTr = 0.0f; if (LtTime - LtT0 < 0.05f) { NextTr = 0.0f; } if (LtTime - LtT0 >= NextTr) { NextTr += 0.15f; const FVector Pp = GetActorLocation(); const FVector Vv = GetVelocity(); UE_LOG(LogTemp, Log, TEXT("PJLEDGE D trace t=%.2f pos=(%.0f,%.0f,%.0f) vel=(%.0f,%.0f,%.0f) state=%d ground=%d dbg=%d"), LtTime - LtT0, Pp.X, Pp.Y, Pp.Z, Vv.X, Vv.Y, Vv.Z, (int32)LedgeState, CMC->IsMovingOnGround() ? 1 : 0, GLedgeDbg); } }
		if (LtTime - LtT0 < 0.3f) { break; }
		if (!LtJumped || (LtTime - LtJumpT < 3.0f && !(CMC->IsMovingOnGround() && LtTime - LtJumpT > 0.3f))) { DoMove(0.0f, 1.0f); }   // same path as the real Move input (also feeds the ledge grab's heading)
		if (!LtJumped && GetActorLocation().X > 50150.0f - 40.0f) { LtJumped = true; LtJumpT = LtTime; Jump(); }
		if (LtTime - LtT0 > 5.0f)
		{
			const FVector P = GetActorLocation();
			const float X2 = 50150 + Gap + 150;
			const bool bOnTop = FMath::Abs(P.X - X2) < 160 && FMath::Abs(P.Y - Y) < 160 && P.Z > 5000 + Step + 80 && P.Z < 5000 + Step + 110;
			UE_LOG(LogTemp, Log, TEXT("PJLEDGE test D%d result: %s step=%.0f gap=%.0f grabs=%d pulls=%d pos=(%.0f,%.0f,%.0f) onGround=%d"), LtD,
				(bOnTop && CMC->IsMovingOnGround()) ? TEXT("PASS") : TEXT("FAIL"), Step, Gap, LedgeGrabCount - LtGrabBase, LedgePullCount - LtPullBase, P.X, P.Y, P.Z, CMC->IsMovingOnGround() ? 1 : 0);
			++LtD; LtStep = 5;
		}
		break;
	}
	case 7:
		UE_LOG(LogTemp, Log, TEXT("PJLEDGE test done"));
		LtStep = 8;
		FPlatformMisc::RequestExit(false);
		break;
	default: break;
	}
}
