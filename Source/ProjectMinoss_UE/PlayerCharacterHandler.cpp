// Fill out your copyright notice in the Description page of Project Settings.


#include "PlayerCharacterHandler.h"

#include "GeneratorPuzzleActor.h"
#include "NoiseMakerComponent.h"
#include "PlayerControllerHandler.h"
#include "HealthComponent.h"

namespace
{
	/** Marks the player as the last one to touch this object (used by LastHandler noise attribution). */
	void MarkNoiseHandler(UPrimitiveComponent* Comp, AActor* Handler)
	{
		AActor* Owner = Comp ? Comp->GetOwner() : nullptr;
		if (UNoiseMakerComponent* Noise = Owner ? Owner->FindComponentByClass<UNoiseMakerComponent>() : nullptr)
		{
			Noise->SetLastHandler(Handler);
		}
	}
}


// Sets default values
APlayerCharacterHandler::APlayerCharacterHandler()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	
	GetCapsuleComponent()->SetCapsuleRadius(50.5f);
	GetCapsuleComponent()->SetCapsuleHalfHeight(100.0f);
	GetCapsuleComponent()->InitCapsuleSize(50.0f, 100.0f);
	
	GetMesh()->SetSkeletalMeshAsset(SkeletalMesh);
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -100.0f));
	
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(FName("SpringArm"));
	SpringArm->SetupAttachment(RootComponent);
	
	Camera = CreateDefaultSubobject<UCameraComponent>(FName("Camera"));
	Camera->SetupAttachment(SpringArm);
	
	// 1. Le Controller ne fait plus pivoter 
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	bUseControllerRotationYaw = false;
	// 2. Player se tourne vers la direction de son déplacement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	// 3. La perche de caméra suit la souris
	SpringArm->bUsePawnControlRotation = true;
	// 4. La caméra se rapproche au lieu de traverser les murs
	SpringArm->bDoCollisionTest = true;
	
	PhysicsHandle = CreateDefaultSubobject<UPhysicsHandleComponent>(TEXT("PhysicsHandle"));
	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));
	
	AddTickPrerequisiteComponent(GetMesh());// l'actor tick après l'anim
	PhysicsHandle->AddTickPrerequisiteActor(this);
}

// Called when the game starts or when spawned
void APlayerCharacterHandler::BeginPlay()
{
	Super::BeginPlay();

	if (Health)
	{
		Health->OnRevived.AddUniqueDynamic(this, &APlayerCharacterHandler::HandleRevived);
	}
}

// Called every frame
void APlayerCharacterHandler::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UPrimitiveComponent* Held = PhysicsHandle->GetGrabbedComponent();
	if (!Held) return;
	
	if (!IsValid(Held))
	{
		// La caisse a été détruite pendant le transport (étape 5) : on lâche
		PhysicsHandle->ReleaseComponent();
	}
	else
	{
		// Le point cible suit Megan, dans la direction de la caméra
		// PhysicsHandle->SetTargetLocation(GetActorLocation() + Camera->GetForwardVector() * HoldDistance);
		
		// Held->IgnoreActorWhenMoving(this, true);
		// Held->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		
		USkeletalMeshComponent* MeshComp = GetMesh();
		const FTransform HandTrans = MeshComp->GetSocketTransform(TEXT("GrabSocket"),RTS_World);
		
		PhysicsHandle->SetTargetLocationAndRotation(HandTrans.GetLocation(),HandTrans.Rotator());
	}

	if (SpringArm)
	{
		FVector Offset = SpringArm->TargetOffset;
		Offset.Z = FMath::IsNearlyZero(Offset.Z, 0.1f)
		   ? 0.f
		   : FMath::FInterpTo(Offset.Z, 0.f, DeltaTime, CrouchCameraInterpSpeed);
		SpringArm->TargetOffset = Offset;
	}
}

// Called to bind functionality to input
void APlayerCharacterHandler::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered,this,&APlayerCharacterHandler::PlayerMovement);
		Input->BindAction(RunAction, ETriggerEvent::Triggered,this,&APlayerCharacterHandler::PlayerRun);
		Input->BindAction(LookAction, ETriggerEvent::Triggered,this,&APlayerCharacterHandler::PlayerLook);
		Input->BindAction(CrouchAction, ETriggerEvent::Triggered,this,&APlayerCharacterHandler::PlayerCrouch);
		Input->BindAction(InteractAction, ETriggerEvent::Started,   this, &APlayerCharacterHandler::Interacte);
		Input->BindAction(InteractAction, ETriggerEvent::Completed, this, &APlayerCharacterHandler::StopInteracte);
		
		if (SkillCheckAction)
		{
			Input->BindAction(SkillCheckAction, ETriggerEvent::Started, this, &APlayerCharacterHandler::SubmitSkillCheck);
		}
		
		if (GrabAction)
		{
			// Started : un seul appel par clic
			Input->BindAction(GrabAction, ETriggerEvent::Started, this, &APlayerCharacterHandler::Grab);
		}
		if (ThrowAction)
		{

			Input->BindAction(ThrowAction, ETriggerEvent::Started, this,&APlayerCharacterHandler::Throw);
		}
	}
}

void APlayerCharacterHandler::PlayerMovement(const FInputActionValue& Value)
{
	if (bIsInteracting || bMovementLocked)
	{
		return;
	}
	const FVector2D MoveVector = Value.Get<FVector2D>();

	if (Controller)
	{
		const FRotator YawRotation(0.f,Controller->GetControlRotation().Yaw,0.f);
		
		const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		
		const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
		
		AddMovementInput(Forward,MoveVector.X);
		AddMovementInput(Right,MoveVector.Y);
	}
}

void APlayerCharacterHandler::PlayerRun(const FInputActionValue& Value)
{
	const bool Run = Value.Get<bool>();

	if (Controller)
	{
		if (Run)
		{
			GetCharacterMovement()->MaxWalkSpeed = 600.f;
		}
		else
		{
			GetCharacterMovement()->MaxWalkSpeed = 300.f;
		}
	}
}

void APlayerCharacterHandler::PlayerLook(const FInputActionValue& Value)
{
	const FVector2D LookVector = Value.Get<FVector2D>();

	if (Controller)
	{
		AddControllerYawInput(LookVector.X);
		AddControllerPitchInput(LookVector.Y);
	}
}

void APlayerCharacterHandler::PlayerCrouch(const FInputActionValue& Value)
{
	if (bIsInteracting || bMovementLocked)
	{
		return;
	}
	const bool crouch = Value.Get<bool>();
	
	if (Controller)
	{
		if (crouch)
		{
			Crouch();
		}
		else
		{
			UnCrouch();
		}
	}
}

void APlayerCharacterHandler::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	if (SpringArm)
	{
		SpringArm->TargetOffset.Z += ScaledHalfHeightAdjust;
	}
}

void APlayerCharacterHandler::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	
	if (SpringArm)
	{
		SpringArm->TargetOffset.Z -= ScaledHalfHeightAdjust;
	}
}

AActor* APlayerCharacterHandler::FindInteractable() const
{
	FHitResult Hit;
	if (!TraceFromCamera(InteractRange, Hit))
	{
		return nullptr;
	}
	
	AActor* HitActor = Hit.GetActor();
	if (!HitActor || !HitActor->Implements<UInteractable>())
	{
		return nullptr;
	}
	
	if (FVector::Dist(GetActorLocation(), Hit.ImpactPoint) >InteractRange)
	{
		return nullptr;
	}
	
	return HitActor;
}

bool APlayerCharacterHandler::TraceFromCamera(float Range, FHitResult& OutHit) const
{
	if (!Camera || !SpringArm)
	{
		return false;
	}
	// Le rayon part de la caméra, derrière Megan : on ajoute la longueurdu bras

	const FVector Start = Camera->GetComponentLocation();
	const float TraceLength = SpringArm->TargetArmLength + Range;
	const FVector End = Start + Camera->GetForwardVector() * TraceLength;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, Start,
	End, ECC_Interaction, Params);

	DrawDebugLine(GetWorld(), Start, End, bHit ? FColor::Green :

	FColor::Red, false, 1.f);
	return bHit;
}

void APlayerCharacterHandler::Interacte()
{
	if (bIsInteracting || bMovementLocked)
	{
		return;
	}
	AActor* Target = FindInteractable();
	
	if (!Target)
	{
		return;
	}
	
	//Generateur Interact system 
	if (AGeneratorPuzzleActor* Generator = Cast<AGeneratorPuzzleActor>(Target))
	{
		const bool bCanRepair = !Generator->IsRepaired()
			&& !Generator->IsBeingRepaired()
			&& !PhysicsHandle->GetGrabbedComponent()      // mains libres
			&& !GetCharacterMovement()->IsFalling();      // au sol
		if (!bCanRepair)
		{
			return;
		}
		
		CurrentGenerator = Generator;
		Generator->OnRepairStopped.AddUniqueDynamic(this, &APlayerCharacterHandler::HandleGeneratorStopped);
		BeginLockedInteraction(Generator);
	}
	
	IInteractable::Execute_Interact(Target, this);
}

void APlayerCharacterHandler::StopInteracte()
{
	if (AGeneratorPuzzleActor* Generator = CurrentGenerator.Get())
	{
		// Le générateur diffuse OnRepairStopped  HandleGeneratorStopped  EndLockedInteraction
		IInteractable::Execute_StopInteract(Generator, this);
	}

	// Sécurité si le générateur n'a rien diffusé (ou a été détruit)
	EndLockedInteraction();
}

void APlayerCharacterHandler::SubmitSkillCheck()
{
	if (AGeneratorPuzzleActor* Generator = CurrentGenerator.Get())
	{
		Generator->SubmitSkillCheck(this);
	}
}

void APlayerCharacterHandler::HandleGeneratorStopped(AGeneratorPuzzleActor* StoppedGenerator)
{
	// Réparation terminée, générateur détruit, ou relâchement de la touche
	if (StoppedGenerator == CurrentGenerator.Get())
	{
		EndLockedInteraction();
	}
}

void APlayerCharacterHandler::BeginLockedInteraction(AActor* Target)
{
	bIsInteracting = true;

	// Arrêt net : pas de glissade
	GetCharacterMovement()->StopMovementImmediately();

	// Le personnage se tourne vers le générateur
	FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.f;
	if (!ToTarget.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
	}
}

void APlayerCharacterHandler::EndLockedInteraction()
{
	if (!bIsInteracting)
	{
		return;
	}

	if (AGeneratorPuzzleActor* Generator = CurrentGenerator.Get())
	{
		Generator->OnRepairStopped.RemoveDynamic(this, &APlayerCharacterHandler::HandleGeneratorStopped);
	}
	CurrentGenerator.Reset();

	bIsInteracting = false;
}

void APlayerCharacterHandler::Grab()
{
	if (bMovementLocked)
	{
		return;
	}

	// Le même bouton attrape et pose
	if (PhysicsHandle->GetGrabbedComponent())
	{
		Release();
		return;
	}
	
	FHitResult Hit;
	if (!TraceFromCamera(GrabRange, Hit))
	{
		return;
	}
	
	// On n'attrape que ce que le moteur physique déplace
	UPrimitiveComponent* Target = Hit.GetComponent();
	if (!Target || !Target->IsSimulatingPhysics())
	{
		return;
	}
	
	if (Target->GetMass() > MaxGrabMassKg)
	{
		if (APlayerControllerHandler* PC = Cast<APlayerControllerHandler>(GetController()))
		{
			PC->ShowHUDMessage(FText::FromString(
				FString::Printf(TEXT("Trop lourd"), 3.f)));
		}
		return;
	}
	Target->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Target->SetCollisionResponseToChannel(ECC_Interaction, ECR_Ignore);
	Target->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	PhysicsHandle->bInterpolateTarget = true;
	PhysicsHandle->SetLinearStiffness(3000.f);   // à ajuster
	PhysicsHandle->SetLinearDamping(200.f);
	PhysicsHandle->SetAngularStiffness(3000.f);
	PhysicsHandle->SetAngularDamping(200.f);
	PhysicsHandle->SetInterpolationSpeed(30.f);
	
	PhysicsHandle->GrabComponentAtLocationWithRotation(
		Target, NAME_None, Target->GetComponentLocation(), Target->GetComponentRotation());
	MarkNoiseHandler(Target, this);
}

void APlayerCharacterHandler::Release()
{
	UPrimitiveComponent* Held = PhysicsHandle->GetGrabbedComponent();
	if (!Held)
	{
		return;
	}
	PhysicsHandle->ReleaseComponent();
	MarkNoiseHandler(Held, this);   // the blame window starts when the player lets go

	// 1) Point d'atterrissage (sous l'objet, ou décalé à droite si le joueur gêne)
	FVector DropLocation;
	FindDropLocation(Held, DropLocation);

	// 2) Vitesse initiale : l'objet tombe et dérive juste ce qu'il faut pour atterrir au point cible
	const FVector From = Held->GetComponentLocation();
	const FVector DeltaXY(DropLocation.X - From.X, DropLocation.Y - From.Y, 0.f);
	const float FallHeight = From.Z - DropLocation.Z;
	const float Gravity = FMath::Abs(GetWorld()->GetGravityZ());

	FVector InitialVelocity = FVector::ZeroVector;
	if (FallHeight > 1.f && Gravity > KINDA_SMALL_NUMBER && !DeltaXY.IsNearlyZero(1.f))
	{
		const float FallTime = FMath::Sqrt(2.f * FallHeight / Gravity); // t = √(2h/g)
		InitialVelocity = DeltaXY / FallTime;
	}
	Held->SetPhysicsLinearVelocity(InitialVelocity);
	Held->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);

	// 3) Collisions : Interaction/Camera reviennent tout de suite
	Held->SetCollisionResponseToChannel(ECC_Interaction, ECR_Block);
	Held->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);

	// 4) Le Pawn reste ignoré pendant la chute, puis est réactivé dès qu'il n'y a plus de chevauchement avec la capsule
	PendingRestore.AddUnique(Held);
	if (!GetWorldTimerManager().IsTimerActive(RestoreTimer))
	{
		GetWorldTimerManager().SetTimer(
		   RestoreTimer, this, &APlayerCharacterHandler::TryRestorePawnCollision, 0.1f, true);
	}
}

void APlayerCharacterHandler::Throw()
{
	if (bIsInteracting || bMovementLocked)
	{
		return;
	}
	
	UPrimitiveComponent* Held = PhysicsHandle->GetGrabbedComponent();
	if (!Held)
	{

		return;

	}
	// D'abord lâcher : sinon le Physics Handle retient la caisse etannule l'impulsion
	ReleaseAfterThrow();
	// bVelChange = true : ThrowSpeed est la vitesse donnée, quelle que soit la masse

	Held->AddImpulse(Camera->GetForwardVector() * ThrowSpeed, NAME_None,true);
}

void APlayerCharacterHandler::ReleaseAfterThrow()
{
	UPrimitiveComponent* Held = PhysicsHandle->GetGrabbedComponent();
	if (!Held)
	{
		return;
	}
	PhysicsHandle->ReleaseComponent();
	MarkNoiseHandler(Held, this);

	Held->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Held->SetCollisionResponseToChannel(ECC_Interaction, ECR_Block);
	Held->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
}

bool APlayerCharacterHandler::FindDropLocation(UPrimitiveComponent* Held, FVector& OutLocation)
{
    const FVector CompLoc = Held->GetComponentLocation();
    const FBoxSphereBounds B = Held->Bounds;

    // Distance entre le pivot du composant et le bas de l'objet
    const float BottomOffset = CompLoc.Z - (B.Origin.Z - B.BoxExtent.Z);
    const FVector Right = GetActorRightVector();

    FCollisionQueryParams Params(SCENE_QUERY_STAT(DropTrace), false, this);
    Params.AddIgnoredComponent(Held);

    bool bHasFallback = false;
    FVector Fallback = CompLoc;

    for (int32 i = 0; i <= DropMaxSideSteps; ++i)
    {
       const FVector Shift = Right * (DropSideStep * i);
       const FVector Start = B.Origin + Shift;
       const FVector End   = Start - FVector(0.f, 0.f, DropTraceDistance);

       FHitResult Hit;
       if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
       {
          continue; // pas de sol sous ce point
       }

       const FVector Candidate(
          CompLoc.X + Shift.X,
          CompLoc.Y + Shift.Y,
          Hit.ImpactPoint.Z + BottomOffset + DropClearance);

       if (i == 0)
       {
          Fallback = Candidate;      // point de dépose "naturel"
          bHasFallback = true;
       }

       if (IsSpotFree(Held, Candidate))
       {
          OutLocation = Candidate;
          return true;
       }
    }

    OutLocation = bHasFallback ? Fallback : CompLoc;
    return false;
}

bool APlayerCharacterHandler::IsSpotFree(UPrimitiveComponent* Held, const FVector& Location)
{
    const FQuat Rot = Held->GetComponentQuat();

    // a) Chevauchement avec la capsule du joueur ?
    FCollisionQueryParams P(SCENE_QUERY_STAT(DropFreeCheck), false, this);
    if (GetCapsuleComponent()->ComponentOverlapComponent(Held, Location, Rot, P))
    {
       return false;
    }

    // b) Chevauchement avec le décor (évite de poser l'objet dans un mur)
    FComponentQueryParams CP(SCENE_QUERY_STAT(DropWorldCheck), this);
    CP.AddIgnoredComponent(Held);
    TArray<FOverlapResult> Overlaps;
    if (GetWorld()->ComponentOverlapMultiByChannel(Overlaps, Held, Location, Rot, ECC_WorldStatic, CP))
    {
       return false;
    }
    return true;
}

void APlayerCharacterHandler::TryRestorePawnCollision()
{
    FCollisionQueryParams P(SCENE_QUERY_STAT(RestoreCheck), false, this);

    for (int32 i = PendingRestore.Num() - 1; i >= 0; --i)
    {
       UPrimitiveComponent* Obj = PendingRestore[i].Get();
       if (!Obj)
       {
          PendingRestore.RemoveAt(i);
          continue;
       }
       if (!GetCapsuleComponent()->ComponentOverlapComponent(
              Obj, Obj->GetComponentLocation(), Obj->GetComponentQuat(), P))
       {
          Obj->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
          PendingRestore.RemoveAt(i);
       }
    }

    if (PendingRestore.IsEmpty())
    {
       GetWorldTimerManager().ClearTimer(RestoreTimer);
    }
}

FText APlayerCharacterHandler::GetInteractionText() const
{
	if (AActor* Target = FindInteractable())
	{
		return IInteractable::Execute_GetInteractionText(Target);
	}

	return FText::GetEmpty();
}

void APlayerCharacterHandler::DeathPlayer()
{
	// Évite d'ajouter le widget plusieurs fois
	if (DeathWidgetInstance || !DeathWidgetClass)
	{
		return;
	}
	
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	
	DeathWidgetInstance = CreateWidget<UUserWidget>(PC, DeathWidgetClass);
	if (DeathWidgetInstance)
	{
		DeathWidgetInstance->AddToViewport();
	}
}

UHealthComponent* APlayerCharacterHandler::GetHealth() const
{
	return Health;
}

void APlayerCharacterHandler::OnKillStarted_Implementation(AActor* Killer)
{
	SetMovementLocked(true);
}

void APlayerCharacterHandler::OnKillCancelled_Implementation(AActor* Killer)
{
	// Mort entre-temps : on reste bloqué jusqu'au rechargement / reset
	if (Health && Health->IsDead())
	{
		return;
	}
	SetMovementLocked(false);
}

void APlayerCharacterHandler::HandleRevived()
{
	SetMovementLocked(false);
}

void APlayerCharacterHandler::SetMovementLocked(bool bLocked)
{
	if (bMovementLocked == bLocked)
	{
		return;
	}
	bMovementLocked = bLocked;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bLocked)
	{
		// Lâche tout : réparation en cours et objet tenu
		StopInteracte();
		if (PhysicsHandle->GetGrabbedComponent())
		{
			Release();
		}

		// Arrêt net, et plus aucun déplacement (marche, saut, chute contrôlée)
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	else
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
}

void APlayerCharacterHandler::Kill_Implementation(AActor* Killer)
{
	SetMovementLocked(true);   // aussi sans montage de mise à mort
	DeathPlayer();   // gameplay-side death hook (still empty)
	if (Health)
	{
		Health->Die(Killer);   // AMinossGameMode::HandlePlayerDied -> ResetGame
	}
}

