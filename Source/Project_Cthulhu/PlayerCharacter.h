#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "InputAction.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "PlayerCharacter.generated.h"

class UPlayerLocalController;
class UStaticMeshComponent;
class UInputMappingContext;


USTRUCT(BlueprintType)
struct FHeadPoseWeights
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) float Base = 0.f;
	UPROPERTY(BlueprintReadOnly) float Up = 0.f;
	UPROPERTY(BlueprintReadOnly) float Down = 0.f;
	UPROPERTY(BlueprintReadOnly) float Left = 0.f;
	UPROPERTY(BlueprintReadOnly) float Right = 0.f;
	UPROPERTY(BlueprintReadOnly) float UpLeft = 0.f;
	UPROPERTY(BlueprintReadOnly) float UpRight = 0.f;
	UPROPERTY(BlueprintReadOnly) float DownLeft = 0.f;
	UPROPERTY(BlueprintReadOnly) float DownRight = 0.f;
};

UCLASS(Config=Game, Blueprintable)
class PROJECT_CTHULHU_API APlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	APlayerCharacter();
	virtual void BeginPlay() override;
	UFUNCTION(BlueprintCallable, Category = "Animation")
	FHeadPoseWeights GetHeadPoseWeights() const { return HeadPoseWeights; }

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(EditDefaultsOnly, Category = "Character|Manny")
	TObjectPtr<USkeletalMesh> MannySkeletalMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Character|Manny")
	TSubclassOf<UAnimInstance> MannyAnimClass;

	UPROPERTY(VisibleAnywhere, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* Camera;

	UPROPERTY(EditAnywhere, Category = "EnhancedInput")
	UInputMappingContext* MappingContext;
	// head movement varibles
	UPROPERTY(BlueprintReadOnly, Category = "Animation")
	FHeadPoseWeights HeadPoseWeights = FHeadPoseWeights();
	// input actions

	UPROPERTY(EditAnywhere, Category = "EnhancedInput")
	UInputAction* MoveAction;

	UPROPERTY(EditAnywhere, Category = "EnhancedInput")
	UInputAction* LookAction;

	UPROPERTY(EditAnywhere, Category = "EnhancedInput")
	UInputAction* JumpAction;

	UPROPERTY(EditAnywhere, Category = "EnhancedInput")
	UInputAction* PitchAction;
	
	UPROPERTY(EditAnywhere, Category = "EnhancedInput")
	UInputAction* InteractAction;
	UPROPERTY(EditAnywhere, Category = "Head Look")
	float MaxHeadYaw = 90.f;

	UPROPERTY(EditAnywhere, Category = "Head Look")
	float TurnThreshold = 75.f;

	UPROPERTY(EditAnywhere, Category = "Head Look")
	float TurnSettleAngle = 5.f;

	UPROPERTY(EditAnywhere, Category = "Head Look")
	float TurnSpeed = 360.f;

	UPROPERTY(BlueprintReadOnly, Category = "Head Look")
	bool bIsTurning = false;

	UPROPERTY(BlueprintReadOnly, Category = "Head Look")
	float TurnDirection = 0.f;
	void MoveMethod(const FInputActionValue& Value);
	void LookMethod(const FInputActionValue& Value);
	void JumpMethod(const FInputActionValue& Value);
	UPROPERTY(EditAnywhere, Category = "Interaction")
	float InteractionRange = 100.f;
	void InteractMethod(const FInputActionValue& Value);
	
};

