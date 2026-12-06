// Fill out your copyright notice in the Description page of Project Settings.


#include "DevGameMode.h"

#include "PlayerCharacter.h"

ADevGameMode::ADevGameMode()
{
	DefaultPawnClass = APlayerCharacter::StaticClass();
}
