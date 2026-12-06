// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "MultiplayerHelper.generated.h"

/**
 * 
 */
UCLASS(BlueprintInternalUseOnly, Category = "MultiplayerHelper")
class PROJECT_CTHULHU_API UMultiplayerHelper : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
	//UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MultiplayerHelper")
	//bool IsServer(UObject* WorldContextObject);
	//UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MultiplayerHelper")
	//bool IsOnline(UObject* WorldContextObject);
	//UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MultiplayerHelper")
	//bool IsClient(UObject* WorldContextObject);
	//UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MultiplayerHelper")
	//bool IsHost(UObject* WorldContextObject);
};
