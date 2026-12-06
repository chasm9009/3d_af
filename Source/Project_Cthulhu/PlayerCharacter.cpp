#include "PlayerCharacter.h"

#include "EnhancedInputComponent.h"
#include "Components/CapsuleComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputMappingContext.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Interfaces/InteractableInterface.h"
#include "DrawDebugHelpers.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"

APlayerCharacter::APlayerCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    //TODO: change to manny collision shapes
    GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f); // tune to taste
    
    // Setup default manny
    MannySkeletalMesh = LoadObject<USkeletalMesh>(nullptr,
        TEXT("/Game/ControlRig/Characters/Mannequins/Meshes/SKM_Manny.SKM_Manny"));

    MannyAnimClass = LoadClass<UAnimInstance>(nullptr,
        TEXT("/Game/ControlRig/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C"));
    
    if (USkeletalMeshComponent* MeshComp = GetMesh())
    {
        if (MannySkeletalMesh)
        {
            MeshComp->SetSkeletalMesh(MannySkeletalMesh);
        }
        if (MannyAnimClass)
        {
            MeshComp->SetAnimInstanceClass(MannyAnimClass);
        }
        MeshComp->SetRelativeLocation(FVector(0.f, 0.f, -96.f)); // -capsule half height
        MeshComp->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
    }
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));

    if (USkeletalMeshComponent* MeshComp = GetMesh())
    {
        Camera->SetupAttachment(MeshComp, TEXT("head")); // attach to head bone/socket
    }
    else
    {
        Camera->SetupAttachment(RootComponent);
    }

    Camera->SetRelativeLocation(FVector(5.f, 15.f, 0.f)); 
    Camera->SetRelativeRotation(FRotator::ZeroRotator);
    Camera->bUsePawnControlRotation = true;

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw   = false;
    bUseControllerRotationRoll  = false;
    
    //setup player input
    GetCharacterMovement()->bOrientRotationToMovement = true; // rotate to face movement direction while walking/running
    GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f); // how fast the body catches up while moving

    GetCharacterMovement()->MaxWalkSpeed = 600.f;
    GetCharacterMovement()->JumpZVelocity = 300.f;
    GetCharacterMovement()->AirControl = 0.2f;
    GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
    
    MappingContext = LoadObject<UInputMappingContext>(nullptr,
        TEXT("/Game/Control_mappings/PlayerMappings.PlayerMappings"));

    MoveAction = LoadObject<UInputAction>(nullptr,
        TEXT("/Game/Control_mappings/Move.Move"));

    LookAction = LoadObject<UInputAction>(nullptr,
        TEXT("/Game/Control_mappings/Look.Look"));

    JumpAction = LoadObject<UInputAction>(nullptr,
        TEXT("/Game/Control_mappings/Jump.Jump"));
    InteractAction = LoadObject<UInputAction>(nullptr,
        TEXT("/Game/Control_mappings/Interact.Interact"));
    
}

void APlayerCharacter::BeginPlay()
{
    Super::BeginPlay();
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    // standard setup to bind input actions
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
            ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
        {
            if (MappingContext)
            {
                Subsystem->AddMappingContext(MappingContext, 0);
            }
        }
    }

    if (!MoveAction || !LookAction || !JumpAction || !InteractAction)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red,
                TEXT("One or more Input Actions is null!"));
        }
        return;
    }

    if (UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent))
    {
        Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APlayerCharacter::MoveMethod);
        Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &APlayerCharacter::MoveMethod);
        Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &APlayerCharacter::LookMethod);
        Input->BindAction(JumpAction, ETriggerEvent::Triggered, this, &APlayerCharacter::JumpMethod);
        Input->BindAction(InteractAction, ETriggerEvent::Triggered, this, &APlayerCharacter::InteractMethod);
    }
}
// updated each frame
void APlayerCharacter::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    AController* MyController = GetController();
    if (!MyController) { return; }

    const FRotator ControlRot = MyController->GetControlRotation();

    // body catch-up 
    float YawDeg = FRotator::NormalizeAxis(ControlRot.Yaw - GetActorRotation().Yaw);

    if (GetVelocity().SizeSquared2D() > 1.f)
    {
        // When moving the head should follow the body
        // TODO: change this such that the player can run and the head looks in different to the movement direction.
        bIsTurning = false;
        const float Step = FMath::FInterpConstantTo(0.f, YawDeg, DeltaTime, TurnSpeed);
        AddActorWorldRotation(FRotator(0.f, Step, 0.f));
    }
    else
    {
        if (!bIsTurning && FMath::Abs(YawDeg) > TurnThreshold)
        {
            bIsTurning    = true;
            TurnDirection = FMath::Sign(YawDeg);
        }

        if (bIsTurning)
        {
            // Step is the current rotation that is applied when turning towards the camera direction
            const float Step = FMath::FInterpConstantTo(0.f, YawDeg, DeltaTime, TurnSpeed);
            AddActorWorldRotation(FRotator(0.f, Step, 0.f));
            // Stop from turning
            if (FMath::Abs(YawDeg - Step) <= TurnSettleAngle)
            {
                bIsTurning    = false;
                TurnDirection = 0.f;
            }
        }
    }

    // recompute after the body moved so head weights match this frame's pose
    YawDeg = FRotator::NormalizeAxis(ControlRot.Yaw - GetActorRotation().Yaw);
    const float PitchDeg = FRotator::NormalizeAxis(ControlRot.Pitch);

    // calculate offset from the center.
    const float x = FMath::Clamp(YawDeg   / MaxHeadYaw, -1.f, 1.f);
    const float y = FMath::Clamp(PitchDeg / 60.f,       -1.f, 1.f);
    
    const float _wRight = FMath::Clamp( x, 0.f, 1.f);
    const float _wLeft  = FMath::Clamp(-x, 0.f, 1.f);
    const float _wUp    = FMath::Clamp( y, 0.f, 1.f);
    const float _wDown  = FMath::Clamp(-y, 0.f, 1.f);
    const float _wHCtr  = 1.f - _wRight - _wLeft;
    const float _wVCtr  = 1.f - _wUp    - _wDown;
    // 9 variables are used and used by the animation system to blend the head poses.
    HeadPoseWeights.UpRight   = _wUp   * _wRight;
    HeadPoseWeights.UpLeft    = _wUp   * _wLeft;
    HeadPoseWeights.Up        = _wUp   * _wHCtr;
    HeadPoseWeights.DownRight = _wDown * _wRight;
    HeadPoseWeights.DownLeft  = _wDown * _wLeft;
    HeadPoseWeights.Down      = _wDown * _wLeft;
    HeadPoseWeights.Down      = _wDown * _wHCtr;
    HeadPoseWeights.Right     = _wVCtr * _wRight;
    HeadPoseWeights.Left      = _wVCtr * _wLeft;
    HeadPoseWeights.Base      = _wVCtr * _wHCtr;
}

void APlayerCharacter::MoveMethod(const FInputActionValue& Value)
{
    
    const FVector RawInput = Value.Get<FVector>();
    // Set the vector for movement
    const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
    const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
    const FVector Right   = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
    // Use standard movement from pawn
    AddMovementInput(Forward, RawInput.Y);
    AddMovementInput(Right, RawInput.X);
}

void APlayerCharacter::LookMethod(const FInputActionValue& Value)
{
    const FVector2D InputVal = Value.Get<FVector2D>();
    AddControllerYawInput(InputVal.X);
    AddControllerPitchInput(-InputVal.Y);
}

void APlayerCharacter::JumpMethod(const FInputActionValue& Value)
{
    Jump();
}

void APlayerCharacter::InteractMethod(const FInputActionValue& Value)
{
    UE_LOG(LogTemp, Warning, TEXT("1: InteractMethod called"));

    AController* PC = GetController();
    if (!PC) return;

    FVector Start;
    FRotator Rot;
    PC->GetPlayerViewPoint(Start, Rot);
    const FVector End = Start + Rot.Vector() * InteractionRange; // calculate the end of the interact ray

    UE_LOG(LogTemp, Warning, TEXT("2: Range = %f"), InteractionRange);
    DrawDebugLine(GetWorld(), Start, End, FColor::Green, false, 3.f); // show the interaction ray

    FHitResult Hit;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    // if the hit and the target implement a UInteractableInterface(custom made) call interact
    if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
    {
        AActor* Target = Hit.GetActor();
        UE_LOG(LogTemp, Warning, TEXT("3: Hit %s"), *GetNameSafe(Target));

        if (Target && Target->Implements<UInteractableInterface>())
        {
            UE_LOG(LogTemp, Warning, TEXT("4: Implements interface"));
            const bool bCan = IInteractableInterface::Execute_CanInteract(Target, this);
            UE_LOG(LogTemp, Warning, TEXT("5: CanInteract = %d"), bCan);
            if (bCan)
            {
                IInteractableInterface::Execute_Interact(Target, this);
            }
        }
    }
}
