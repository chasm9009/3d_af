// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "actors/Portal_actor.h"
#include "GameFramework/Actor.h"
#include "Portal_manager.generated.h"

UCLASS()
///The portal manager is responsible for managing 2 portals
class PROJECT_CTHULHU_API APortal_manager : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	APortal_manager();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;
private:
	
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UChildActorComponent> PortalComp0;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UChildActorComponent> PortalComp1;
	
	UPROPERTY()
	TObjectPtr<APortal_actor> Portals[2];
};
