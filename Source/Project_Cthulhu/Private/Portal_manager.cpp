// Fill out your copyright notice in the Description page of Project Settings.


#include "Portal_manager.h"
#include "actors/Portal_actor.h"
#include "Kismet/GameplayStatics.h"
#include "Components/SceneCaptureComponent2D.h"
///create 2 portals and place them.
APortal_manager::APortal_manager()
{
	PrimaryActorTick.bCanEverTick = true;
	
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	PortalComp0 = CreateDefaultSubobject<UChildActorComponent>(TEXT("Portal0"));
	PortalComp0->SetupAttachment(Root);
	PortalComp0->SetChildActorClass(APortal_actor::StaticClass());

	PortalComp1 = CreateDefaultSubobject<UChildActorComponent>(TEXT("Portal1"));
	PortalComp1->SetupAttachment(Root);
	PortalComp1->SetChildActorClass(APortal_actor::StaticClass());
	PortalComp1->SetRelativeLocation(FVector(2000.f, 0.f, 0.f));
}

// Called when the game starts or when spawned
void APortal_manager::BeginPlay()
{
	Super::BeginPlay();

	Portals[0] = Cast<APortal_actor>(PortalComp0->GetChildActor());
	Portals[1] = Cast<APortal_actor>(PortalComp1->GetChildActor());

	if (!Portals[0] || !Portals[1])
	{
		UE_LOG(LogTemp, Error, TEXT("Portal child actors are null"));
		return;
	}

	Portals[0]->SetLinkedPortal(*Portals[1]);
	Portals[1]->SetLinkedPortal(*Portals[0]);
	// Get the local player charters camera, such that the portals can change their senecaptures component positions relative the player cam. 
	if (APlayerCharacter* Player = Cast<APlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		Portals[0]->SetLocalPlayerCamera(*Player);
		Portals[1]->SetLocalPlayerCamera(*Player);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Player is not an APlayerCharacter"));
	}
}

// Called every frame
void APortal_manager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

