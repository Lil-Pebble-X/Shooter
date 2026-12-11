// Fill out your copyright notice in the Description page of Project Settings.


#include "ZombieCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "BaseAbilitySystemComponent.h"
#include "BaseAttributeSet.h"
#include "Components/WidgetComponent.h"
#include "ShooterUserWidget.h"
#include "ShooterAbilitySystemLibrary.h"
#include "demo.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "ZombieAIController.h"
#include "ShooterGameplayTags.h"

// Sets default values
AZombieCharacter::AZombieCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	
	GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	GetMesh()->bEnableUpdateRateOptimizations = true; // URO: zombies that are small on screen skip animation frames (update + evaluation).

	// Skip pushing bones to physics bodies on URO interpolated frames (only on evaluated frames).
	// Trade-off: hit boxes for Visibility traces can lag up to 2 frames behind the visible pose.
	GetMesh()->bSkipKinematicUpdateWhenInterpolating = true;

	// Skip bounds updates on URO interpolated frames (only on evaluated frames).
	// Trade-off: bounds can lag up to 2 frames, so fast-moving limbs near the screen edge may be culled or cast shadows late.
	GetMesh()->bSkipBoundsUpdateWhenInterpolating = true;

	// Living zombies don't need mesh physics bodies: all hits land on the capsule, and the mesh ignores Pawn.
	// NoCollision skips creating the physics state, so bones are never pushed to bodies (neither from animation nor from movement).
	// MulticastHandleDeath switches to QueryAndPhysics, which recreates the bodies for the ragdoll.
	// Re-evaluate if we add headshots or radial damage, since those would need mesh bodies.
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	AbilitySystemComponent = CreateDefaultSubobject<UBaseAbilitySystemComponent>("AbilitySystemComponent");
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = true;

	AttributeSet = CreateDefaultSubobject<UBaseAttributeSet>("AttributeSet");

	HealthBar = CreateDefaultSubobject<UWidgetComponent>("HealthBar");
	HealthBar->SetupAttachment(GetRootComponent());
}

void AZombieCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (!HasAuthority()) return;
	ZombieAIController = Cast<AZombieAIController>(NewController);
	if (!ZombieAIController || !BehaviorTree) return;
	ZombieAIController->RunBehaviorTree(BehaviorTree);

	if (UBlackboardComponent* BB = ZombieAIController->GetBlackboardComponent())
	{
		BB->SetValueAsBool(FName("RangedAttacker"), CharacterClass != ECharacterClass::Zombie);
		BB->SetValueAsVector(FName("HomeLocation"), GetActorLocation());   // ¡û ÐÂÔö
	}
}

void AZombieCharacter::HighlightActor()
{
	GetMesh()->SetRenderCustomDepth(true);	
	GetMesh()->SetCustomDepthStencilValue(CUSTOM_DEPTH_RED);

}

void AZombieCharacter::UnHighlightActor()
{
	GetMesh()->SetRenderCustomDepth(false);	
}

// Called when the game starts or when spawned
void AZombieCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		InitAbilityActorInfo();
		UShooterAbilitySystemLibrary::GiveStartupAbilities(this, AbilitySystemComponent, CharacterClass);
	}

	if (UShooterUserWidget* ShooterUserWidget = Cast<UShooterUserWidget>(HealthBar->GetUserWidgetObject()))
	{
		ShooterUserWidget->SetWidgetController(this);
	}

	if(const UBaseAttributeSet* ShooterAS = Cast<UBaseAttributeSet>(AttributeSet))
	{
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(ShooterAS->GetHealthAttribute()).AddLambda(
			[this](const FOnAttributeChangeData& Data) 
			{
				OnHealthChanged.Broadcast(Data.NewValue);
			}
		);
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(ShooterAS->GetMaxHealthAttribute()).AddLambda(
			[this](const FOnAttributeChangeData& Data)
			{
				OnMaxHealthChanged.Broadcast(Data.NewValue);
			}
		);

		OnHealthChanged.Broadcast(ShooterAS->GetHealth());
		OnMaxHealthChanged.Broadcast(ShooterAS->GetMaxHealth());
	}
	
}

void AZombieCharacter::InitAbilityActorInfo()
{
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	Cast<UBaseAbilitySystemComponent>(AbilitySystemComponent)->AbilityActorInfoSet();

	if (HasAuthority())
	{
		InitializeDefaultAttributes();
	}
	BindAttributeDelegates();
}

void AZombieCharacter::InitializeDefaultAttributes() const
{
	UShooterAbilitySystemLibrary::InitializeDefaultAttributes(this, CharacterClass, Level, AbilitySystemComponent);
}

void AZombieCharacter::Die()
{
	if (bDead)
	{
		return;
	}
	SetLifeSpan(LifeSpan);
	Super::Die();
}

void AZombieCharacter::SetCombatTarget_Implementation(AActor* InCombatTarget)
{
	CombatTarget = InCombatTarget;
}

AActor* AZombieCharacter::GetCombatTarget_Implementation() const
{
	return CombatTarget;
}

// Called every frame
void AZombieCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

// Called to bind functionality to input
void AZombieCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

int32 AZombieCharacter::GetPlayerLevel()
{
	return Level;
}

