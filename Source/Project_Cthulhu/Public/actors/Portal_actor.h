#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../../PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Portal_actor.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

struct FPortalTracked
{
    TWeakObjectPtr<AActor> Clone;
    bool bWasInFront = true;
    FVector ExpectedLinVel = FVector::ZeroVector;
    FVector ExpectedAngVel = FVector::ZeroVector;
    bool bNeedsInit = true;      
    bool bCloneActive = false;  
    bool bHitThisFrame = false;
};
UCLASS()
class PROJECT_CTHULHU_API APortal_actor : public AActor
{
    GENERATED_BODY()
public:
    //standard
    APortal_actor();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;   
    virtual void Tick(float DeltaTime) override;
    //
    void SetLinkedPortal(APortal_actor& InPortal);
    void SetLocalPlayerCamera(APlayerCharacter& InPlayer);
    bool TraceToPortal(FCollisionQueryParams& Params);
    USceneCaptureComponent2D& GetPortalCapture() const { return *portalCapture; }
    void SetPortalCapture(USceneCaptureComponent2D& InPortalCapture) { portalCapture = &InPortalCapture; }

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USceneComponent> Root;
    UPROPERTY(EditAnywhere)
    TObjectPtr<UMaterialInterface> PortalBaseMaterial;
    UPROPERTY()
    TObjectPtr<UMaterialInstanceDynamic> PortalMID;
    UPROPERTY(VisibleAnywhere, Category = "Portal")
    UStaticMeshComponent* portalMeshComponent = nullptr;
    UPROPERTY(VisibleAnywhere, Category = "Portal")
    UStaticMesh* portalMesh = nullptr;
    UPROPERTY(VisibleAnywhere, Category = "Portal")
    USceneCaptureComponent2D* portalCapture = nullptr;
    UPROPERTY(VisibleAnywhere, Category = "Portal")
    UTextureRenderTarget2D* portalRenderTarget = nullptr;
    UPROPERTY(VisibleAnywhere, Category = "Portal")
    APortal_actor* linkedPortal = nullptr;          
    UPROPERTY(VisibleAnywhere, Category = "Portal")
    ULocalPlayer* localPlayer = nullptr;            
    UPROPERTY(VisibleAnywhere, Category = "Portal")
    APlayerController* PlayerController = nullptr;  
    UPROPERTY(VisibleAnywhere, Category = "Portal")
    APlayerCharacter* localCharacterController = nullptr;
    UPROPERTY(EditAnywhere, Category = "Portal|Debug") bool  bUseClipPlane = true;
    UPROPERTY(EditAnywhere, Category = "Portal|Debug") bool  bAutoClipOffset = true;
    UPROPERTY(EditAnywhere, Category = "Portal|Debug") float ClipPlaneOffset = 5.f; 
    
    UPROPERTY(EditAnywhere, Category = "Portal|Physics") bool  bCloneCollidesWithStatic = false;
    UPROPERTY(EditAnywhere, Category = "Portal|Physics") float FeedbackGain = 1.f;
    UPROPERTY(EditAnywhere, Category = "Portal|Physics") float FeedbackDeadzone = 5.f;
    UPROPERTY(EditAnywhere, Category = "Portal|Physics") float MaxFeedbackSpeed = 1000.f;
    // trigger volumes
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> frontTriggerBox;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> backTriggerBox;
    
    TMap<TWeakObjectPtr<AActor>, FPortalTracked> Tracked; 
    bool bRenderless = false;   
    bool bRenderingInitialised = false;
    TSet<uint8> LearnedIgnoredChannels; 
    // functions
    UFUNCTION()
    void OnFrontBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
                      int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
    UFUNCTION()
    void OnFrontEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
                    int32 OtherBodyIndex);
    
    UFUNCTION()
    void OnCloneHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
                    FVector NormalImpulse, const FHitResult& Hit);

    void InitRendering();

    AActor* SpawnCloneOf(AActor* original);
    FTransform TransformThroughPortal(const FTransform& In) const;
    bool IsInFront(const FVector& WorldLoc) const;
    /// update 
    void UpdateTracked();
    /// move static mesh seamlessly 
    void TeleportThrough(AActor* Src);
    
    FVector MapVelToLinked(const FVector& V) const;
    FVector MapVelFromLinked(const FVector& V) const;
    FVector ProbeLocation(const AActor* Actor) const;
    /// move character seamlessly 
    void TeleportCharacter(ACharacter* Char);
};