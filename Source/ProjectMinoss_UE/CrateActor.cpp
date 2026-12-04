// Fill out your copyright notice in the Description page of Project Settings.


#include "CrateActor.h"

// Sets default values
ACrateActor::ACrateActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh); // le composant qui simule DOIT être la racine
	// Object type PhysicsBody, bloque le monde et les pawns
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetSimulatePhysics(true);
	Mesh->SetLinearDamping(0.2f);
	Mesh->SetAngularDamping(1.f);
	// Pour la plaque de pression (étape 4)
	Mesh->SetGenerateOverlapEvents(true);
	Mesh->SetNotifyRigidBodyCollision(true);
	// Les caisses bougent (physique) : elles ne doivent pas trouer le navmesh.
	// Sinon chaque caisse découpe le maillage à sa position d'édition et l'IA ne trouve plus de chemin.
	Mesh->SetCanEverAffectNavigation(false);

	// Bruit pour l'ennemi. Réglages d'origine de la caisse : son dès 150 cm/s de choc
	// (3000 d'impulsion à 20 kg), volume max à 2000 cm/s (40000 à 20 kg), mais indépendants de la masse.
	Noise = CreateDefaultSubobject<UNoiseMakerComponent>(TEXT("Noise"));
	Noise->MinImpactSpeed = 150.f;
	Noise->LoudImpactSpeed = 2000.f;
	Noise->NoiseCooldown = 0.2f;
	// Une caisse renversée ou poussée par le joueur est mise sur son compte
	Noise->Attribution = ENoiseAttribution::LastHandler;
}

void ACrateActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	
	Mesh->SetMassOverrideInKg(NAME_None, MassKg, true);
}

// Called when the game starts or when spawned
void ACrateActor::BeginPlay()
{
	Super::BeginPlay();
	Mesh->OnComponentHit.AddDynamic(this, &ACrateActor::OnMeshHit);

	// Le son réglé sur la caisse passe au composant, qui le joue avec le bruit
	if (Noise && !Noise->ImpactSound)
	{
		Noise->ImpactSound = ImpactSound;
	}
}

void ACrateActor::OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const float Impulse = NormalImpulse.Size();
	// Pour régler les seuils : décommentez, posez, lâchez et lancez une caisse

	// UE_LOGFMT(LogTemp, Log, "{0} : impulsion {1}", GetName(),Impulse);

	if (Impulse < MinImpactImpulse)
	{

		return; // une caisse posée produit des hits faibles à chaque frame
	}
	// Le son et le bruit pour l'ennemi sont gérés par le composant Noise
	
	// Sans UHealthComponent sur l'autre acteur, l'appel ne fait rien
	if (OtherActor && OtherActor != this)
	{

		UGameplayStatics::ApplyDamage(OtherActor, Impulse *

		DamagePerImpulse, nullptr, this, nullptr);
	}
	if (bFragile && Impulse >= BreakImpulse)
	{
		// La casse s'entend toujours, même si le composant n'a pas encore traité ce choc
		if (Noise)
		{
			Noise->MakeNoiseHere(1.f, ImpactSound);
		}
		Destroy();
	}
}

// Called every frame
void ACrateActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

