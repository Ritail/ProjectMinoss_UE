// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "EnhancedInputComponent.h"
#include "Blueprint/UserWidget.h"
#include "Interactable.h"
#include "Killable.h"
#include "PhysicsEngine/PhysicsHandleComponent.h"
#include "ProjectMinossCollision.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "PlayerCharacterHandler.generated.h"
class AGeneratorPuzzleActor;
class UHealthComponent;

UCLASS()
class PROJECTMINOSS_UE_API APlayerCharacterHandler : public ACharacter, public IKillable
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	APlayerCharacterHandler();
	
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	/** IKillable: the enemy calls this when its kill lands. Marks the player dead, which makes
	 *  AMinossGameMode reset the game. */
	virtual void Kill_Implementation(AActor* Killer) override;

	/** IKillable : l'ennemi commence sa mise à mort, le joueur ne peut plus bouger. */
	virtual void OnKillStarted_Implementation(AActor* Killer) override;

	/** IKillable : la mise à mort a échoué (ennemi étourdi, reset...), le joueur peut rebouger. */
	virtual void OnKillCancelled_Implementation(AActor* Killer) override;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsMovementLocked() const { return bMovementLocked; }

	UFUNCTION(BlueprintPure, Category="Health")
	UHealthComponent* GetHealth() const;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	UPROPERTY(VisibleAnywhere, Category = "Grab")
	TObjectPtr<UPhysicsHandleComponent> PhysicsHandle;

	/** Death flag the game mode listens to. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Health")
	TObjectPtr<UHealthComponent> Health;
	
	// --- Paramètres de dépose ---
	UPROPERTY(EditAnywhere, Category="Grab|Drop") float DropTraceDistance = 500.f; // portée du raycast vers le sol
	UPROPERTY(EditAnywhere, Category="Grab|Drop") float DropSideStep      = 20.f;  // décalage à droite par essai (cm)
	UPROPERTY(EditAnywhere, Category="Grab|Drop") int32 DropMaxSideSteps  = 10;    // nombre d'essais
	UPROPERTY(EditAnywhere, Category="Grab|Drop") float DropClearance     = 2.f;   // marge au-dessus du sol (cm)

	bool FindDropLocation(UPrimitiveComponent* Held, FVector& OutLocation);
	bool IsSpotFree(UPrimitiveComponent* Held, const FVector& Location);
	void TryRestorePawnCollision();

	// Objets posés qui ignorent encore le Pawn
	TArray<TWeakObjectPtr<UPrimitiveComponent>> PendingRestore;
	FTimerHandle RestoreTimer;
	
	// Plus la valeur est basse, plus la transition est lente
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Crouch")
	float CrouchCameraInterpSpeed = 8.f;
	
	// Classe du widget à afficher (à choisir dans le Blueprint du perso)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI")
	TSubclassOf<UUserWidget> DeathWidgetClass;

	// Instance créée (évite les doublons et permet de la retirer ensuite)
	UPROPERTY()
	TObjectPtr<UUserWidget> DeathWidgetInstance;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	TObjectPtr<USkeletalMesh> SkeletalMesh;
	//Camera
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	USpringArmComponent* SpringArm;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	UCameraComponent* Camera;
	
	//Input Action
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UInputAction> RunAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UInputAction> LookAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> GrabAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInputAction> ThrowAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UInputAction> SkillCheckAction;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	TObjectPtr<UInputAction> TestAcion;
	
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta =
	(AllowPrivateAccess = "true"))
	float InteractRange = 250.f;
	UPROPERTY(EditDefaultsOnly, Category = "Grab", meta =
(AllowPrivateAccess = "true", ClampMin = "0", Units = "cm"))
	float GrabRange = 250.f;
	UPROPERTY(EditDefaultsOnly, Category = "Grab", meta =
	(AllowPrivateAccess = "true", ClampMin = "0", Units = "cm"))
	float HoldDistance = 200.f;
	UPROPERTY(EditDefaultsOnly, Category = "Grab", meta =
	(AllowPrivateAccess = "true", ClampMin = "0", Units = "kg"))
	float MaxGrabMassKg = 50.f;
	// Vitesse donnée à la caisse lancée, quelle que soit sa masse
	UPROPERTY(EditDefaultsOnly, Category = "Grab", meta =

	(AllowPrivateAccess = "true", ClampMin = "0"))
	float ThrowSpeed = 1500.f;
	
	
	UPROPERTY(VisibleInstanceOnly, Category = "Interaction")
	bool bIsInteracting = false;
	
	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsInteracting() const { return bIsInteracting; }
	
	TWeakObjectPtr<AGeneratorPuzzleActor> CurrentGenerator;

	// Bloqué pendant la mise à mort et après la mort : pas de déplacement, saut, accroupi ni interaction.
	// La caméra reste libre.
	UPROPERTY(VisibleInstanceOnly, Category = "Interaction")
	bool bMovementLocked = false;

	void SetMovementLocked(bool bLocked);

	// Reset sans sauvegarde : HealthComponent::Revive rend le contrôle
	UFUNCTION()
	void HandleRevived();
	
	void StopInteracte();
	void SubmitSkillCheck();

	void BeginLockedInteraction(AActor* Target);
	void EndLockedInteraction();

	UFUNCTION()
	void HandleGeneratorStopped(AGeneratorPuzzleActor* StoppedGenerator);
	
	// Fonctions d'input : pas de UFUNCTION (TP 1 ter, 2.2)
	void Grab();
	void Release();
	void ReleaseAfterThrow();
	void Throw();
	
	UFUNCTION()
	void PlayerMovement(const FInputActionValue& Value);
	
	UFUNCTION()
	void PlayerRun(const FInputActionValue& Value);
	
	UFUNCTION()
	void PlayerLook(const FInputActionValue& Value);
	
	UFUNCTION()
	void PlayerCrouch(const FInputActionValue& Value);
	
	void Interacte();
	
	
	
	// Renvoie l'acteur interactable visé, ou nullptr
	AActor* FindInteractable() const;
	
	UFUNCTION(BlueprintCallable)
	FText GetInteractionText() const;
	
	// Renvoie true si le rayon a touché quelque chose (résultat dans OutHit).
	bool TraceFromCamera(float Range, FHitResult& OutHit) const;
	
	void DeathPlayer();
};
