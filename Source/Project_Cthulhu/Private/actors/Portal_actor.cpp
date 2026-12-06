// Fill out your copyright notice in the Description page of Project Settings.

#include "actors/Portal_actor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"
#include "../../PlayerCharacter.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Components/BoxComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"


// Get the transform of the local portal frame
static FTransform PortalFrame(const UStaticMeshComponent* Mesh)
{
	return FTransform(Mesh->GetComponentQuat(), Mesh->GetComponentLocation());
}

// Flip through the plane's local X axis (180)
static FVector FlipV(const FVector& V)
{
	return FVector(V.X, -V.Y, -V.Z);
}

// Tag clones such that they are not tracked by other portals.
static const FName PortalCloneTag(TEXT("PortalClone"));

APortal_actor::APortal_actor()
{
	// Tick setup
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	portalMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalMesh"));
	portalMeshComponent->SetupAttachment(Root);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	//create a cube idealy it should have the same depth as the lenght of the clipping plane on the player charater
	if (CubeAsset.Succeeded())
	{
		portalMesh = CubeAsset.Object;
		portalMeshComponent->SetStaticMesh(portalMesh);
	}
	
	portalMeshComponent->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	portalMeshComponent->SetRelativeScale3D(FVector(2.f, 2.f, 0.2f)); // 200 x 200 x 20 units
	portalMeshComponent->SetCastShadow(false);
	portalMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// setup camera that captures the perspective from the players view.
	portalCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("PortalCapture"));
	portalCapture->SetupAttachment(Root);
	portalCapture->bEnableClipPlane = false;
	portalCapture->bCaptureEveryFrame = false;
	portalCapture->bCaptureOnMovement = false;
	portalCapture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;

	// Setup base material
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> portalMaterialAsset(TEXT("/Game/materials/portal/Portal_material.Portal_material"));
	if (portalMaterialAsset.Succeeded())
	{
		PortalBaseMaterial = portalMaterialAsset.Object;
	}
	
	//create a box in-front that when entered objs are tracked and cloned.
	frontTriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("FrontTriggerBox"));
	frontTriggerBox->SetupAttachment(Root);
	frontTriggerBox->SetBoxExtent(FVector(150.f, 100.f, 100.f));
	frontTriggerBox->SetRelativeLocation(FVector(-150.f, 0.f, 0.f));
	// back box has the same purpose as the front just the other direction
	backTriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("BackTriggerBox"));
	backTriggerBox->SetupAttachment(Root);
	backTriggerBox->SetBoxExtent(FVector(50.f, 100.f, 100.f));
	backTriggerBox->SetRelativeLocation(FVector(50.f, 0.f, 0.f));
	// Configure both boxes
	for (UBoxComponent* Box : { frontTriggerBox.Get(), backTriggerBox.Get() })
	{
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
		Box->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
		Box->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
		Box->SetHiddenInGame(false); // Debug display
	}
}

void APortal_actor::BeginPlay()
{
	Super::BeginPlay();
	
	frontTriggerBox->OnComponentBeginOverlap.AddDynamic(this, &APortal_actor::OnFrontBegin);
	frontTriggerBox->OnComponentEndOverlap.AddDynamic(this, &APortal_actor::OnFrontEnd);
	//disable rendering on dedicated servers
	bRenderless = (GetNetMode() == NM_DedicatedServer);
	if (!bRenderless)
	{
		InitRendering(); 
	}
}

void APortal_actor::InitRendering()
{	
	int32 SizeX = 1920, SizeY = 1080;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		int32 VX = 0, VY = 0;
		PC->GetViewportSize(VX, VY);
		if (VX > 0 && VY > 0) { SizeX = VX; SizeY = VY; }
	}
	// Setup the rendering target 
	portalRenderTarget = NewObject<UTextureRenderTarget2D>(this);
	portalRenderTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
	portalRenderTarget->bAutoGenerateMips = false;
	portalRenderTarget->InitAutoFormat(SizeX, SizeY);
	portalRenderTarget->UpdateResourceImmediate(true);
	// this was fucking hell thank god and in many ways still not good enough.
	auto& PP = portalCapture->PostProcessSettings;
	PP.bOverride_ReflectionMethod = true;
	PP.ReflectionMethod = EReflectionMethod::Lumen;
	PP.bOverride_DynamicGlobalIlluminationMethod = true;
	PP.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
	PP.bOverride_LumenSceneDetail = true;
	PP.LumenSceneDetail = 2.f;
	PP.bOverride_LumenFinalGatherQuality = true;
	PP.LumenFinalGatherQuality = 2.f;
	portalCapture->bAlwaysPersistRenderingState = true;
	portalCapture->TextureTarget = portalRenderTarget;
	// create a material that uses the created render target.
	if (PortalBaseMaterial)
	{
		PortalMID = UMaterialInstanceDynamic::Create(PortalBaseMaterial, this);
		PortalMID->SetTextureParameterValue(TEXT("PortalTexture"), portalRenderTarget);
		portalMeshComponent->SetMaterial(0, PortalMID);
	}
	portalCapture->HideComponent(portalMeshComponent);

	bRenderingInitialised = true;
}

void APortal_actor::EndPlay(const EEndPlayReason::Type Reason)
{
	//cleanup when destroyed
	for (auto& Pair : Tracked)
	{
		if (AActor* C = Pair.Value.Clone.Get()) C->Destroy();
	}
	Tracked.Empty();
	Super::EndPlay(Reason);
}

void APortal_actor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	
	UpdateTracked();

	if (bRenderless) return;
	if (!PlayerController) PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController || !PlayerController->IsLocalController()) return;
	if (!localPlayer) localPlayer = PlayerController->GetLocalPlayer();
	if (!localCharacterController)
	{
		localCharacterController = Cast<APlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	}
	if (!portalMeshComponent || !portalCapture || !portalRenderTarget || !localCharacterController
		|| !linkedPortal || !localPlayer || !PlayerController)
	{
		return;
	}
	//update the portal render target size as if that is not done the portal will look wrong
	int32 VX, VY;
	PlayerController->GetViewportSize(VX, VY);
	if (VX > 0 && VY > 0 && (VX != portalRenderTarget->SizeX || VY != portalRenderTarget->SizeY))
	{
		portalRenderTarget->ResizeTarget(VX, VY);
	}

	APlayerCameraManager* Cam = PlayerController->PlayerCameraManager;
	if (!Cam) return;

	const FTransform portalATransform = PortalFrame(portalMeshComponent);
	const FTransform portalBTransform = PortalFrame(linkedPortal->portalMeshComponent);

	// 1. Camera position in As frame, flipped
	const FVector LocalPos = FlipV(portalATransform.InverseTransformPosition(Cam->GetCameraLocation()));

	// 2. Camera orientation in As frame, flipped
	const FRotator CamRot = Cam->GetCameraRotation();
	const FVector LocalFwd = FlipV(portalATransform.InverseTransformVectorNoScale(CamRot.Vector()));
	const FVector LocalUp  = FlipV(portalATransform.InverseTransformVectorNoScale(FRotationMatrix(CamRot).GetUnitAxis(EAxis::Z)));

	// 3. Re-apply in Bs frame
	const FVector  NewPos = portalBTransform.TransformPosition(LocalPos);
	const FVector  NewFwd = portalBTransform.TransformVectorNoScale(LocalFwd);
	const FVector  NewUp  = portalBTransform.TransformVectorNoScale(LocalUp);
	const FRotator NewRot = FRotationMatrix::MakeFromXZ(NewFwd, NewUp).Rotator();
	//update the scene capture in relation to the local players camera and the portal transform
	USceneCaptureComponent2D& Cap = linkedPortal->GetPortalCapture();
	Cap.SetWorldLocationAndRotation(NewPos, NewRot);

	// Clip plane at the linked portal.
	// Clipping is used such that everything before the portal is not captured by the SCENECAPTURE 
	const UStaticMeshComponent* LinkedMesh = linkedPortal->portalMeshComponent;
	const FVector LinkedPlaneNormal = LinkedMesh->GetUpVector();
	const FVector LinkedPlaneBase   = LinkedMesh->GetComponentLocation();

	const FVector CapToLinkedPlane = NewPos - LinkedPlaneBase;
	const bool bCapIsBehindPlane = FVector::DotProduct(CapToLinkedPlane, LinkedPlaneNormal) < 0.0f;
	const FVector ClipNormal = bCapIsBehindPlane ? LinkedPlaneNormal : -LinkedPlaneNormal;
	// Offset the clipping plane by half the the portal mesh thickness else there will be a clipping artifact, because the capture will happen inside the linked portal mesh 
	const float HalfThickness = 50.f * LinkedMesh->GetComponentScale().Z;
	const float Offset = bAutoClipOffset ? HalfThickness : ClipPlaneOffset;

	Cap.bEnableClipPlane = bUseClipPlane;
	Cap.ClipPlaneNormal  = ClipNormal;
	Cap.ClipPlaneBase    = LinkedPlaneBase - ClipNormal * Offset;
	//project the clipping plane
	FSceneViewProjectionData ProjData;
	if (localPlayer->ViewportClient && localPlayer->GetProjectionData(localPlayer->ViewportClient->Viewport, ProjData))
	{
		Cap.bUseCustomProjectionMatrix = true;
		Cap.CustomProjectionMatrix = ProjData.ProjectionMatrix;
	}
	else
	{
		Cap.bUseCustomProjectionMatrix = false;
		Cap.FOVAngle = Cam->GetFOVAngle();
	}

	Cap.TextureTarget = portalRenderTarget;
	Cap.CaptureScene();
}

void APortal_actor::SetLinkedPortal(APortal_actor& portal)
{
	linkedPortal = &portal;
}

void APortal_actor::SetLocalPlayerCamera(APlayerCharacter& player)
{
	localCharacterController = &player;
}

// rendering a portal is expensive as hell because basically you are capturing your own camera twice.
// this is made to make sure it does not happen.
bool APortal_actor::TraceToPortal(FCollisionQueryParams& TraceParams)
{
	if (!localCharacterController || !portalMesh || !portalMesh->GetRenderData()) return false;

	const FVector Start = localCharacterController->GetActorLocation();

	const FStaticMeshLODResources& LOD = portalMesh->GetRenderData()->LODResources[0];
	const FPositionVertexBuffer& PosBuffer = LOD.VertexBuffers.PositionVertexBuffer;
	const FTransform& ComponentXform = portalMeshComponent->GetComponentTransform();
	FHitResult HitResult;
	for (uint32 i = 0; i < PosBuffer.GetNumVertices(); ++i)
	{
		const FVector LocalPos = FVector(PosBuffer.VertexPosition(i));
		const FVector WorldPos = ComponentXform.TransformPosition(LocalPos);
		if (GetWorld()->LineTraceSingleByChannel(HitResult, Start, WorldPos, ECC_Visibility, TraceParams))
		{
			return true;
		}
	}
	return false;
}

bool APortal_actor::IsInFront(const FVector& WorldLoc) const
{
	return FVector::DotProduct(WorldLoc - portalMeshComponent->GetComponentLocation(),
	                           portalMeshComponent->GetUpVector()) > 0.f;
}

// Same math as the camera code, applied to a full transform
FTransform APortal_actor::TransformThroughPortal(const FTransform& In) const
{
	const FTransform portalATransform = PortalFrame(portalMeshComponent);
	const FTransform portalBTransform = PortalFrame(linkedPortal->portalMeshComponent);
	const FQuat FlipQ(FVector::XAxisVector, PI);

	const FVector P = portalBTransform.TransformPosition(FlipV(portalATransform.InverseTransformPosition(In.GetLocation())));
	const FQuat   Q = portalBTransform.GetRotation() * FlipQ * portalATransform.GetRotation().Inverse() * In.GetRotation();
	return FTransform(Q.GetNormalized(), P, In.GetScale3D());
}

// Direction and velocity from this portals side to the linked portals side
FVector APortal_actor::MapVelToLinked(const FVector& V) const
{
	const FTransform portalATransform = PortalFrame(portalMeshComponent);
	const FTransform portalBTransform = PortalFrame(linkedPortal->portalMeshComponent);
	return portalBTransform.TransformVectorNoScale(FlipV(portalATransform.InverseTransformVectorNoScale(V)));
}

// The inverse from above. The linked portals side back to this portals side
FVector APortal_actor::MapVelFromLinked(const FVector& V) const
{
	const FTransform portalATransform = PortalFrame(portalMeshComponent);
	const FTransform portalBTransform = PortalFrame(linkedPortal->portalMeshComponent);
	return portalATransform.TransformVectorNoScale(FlipV(portalBTransform.InverseTransformVectorNoScale(V)));
}
// This method is used when an object inters the front collision box
AActor* APortal_actor::SpawnCloneOf(AActor* original)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	
	AActor* Clone = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Clone) return nullptr;
	// This is for multiplayer, where this is meant for each individual computer to calculate the clone
	Clone->SetReplicates(false);
	//
	Clone->Tags.Add(PortalCloneTag);
	
	const bool bHasPhysics = HasAuthority();
	
	auto MakeCopy = [&](UStaticMeshComponent* meshComponent, bool bIsRoot) -> UStaticMeshComponent*
	{
		//create an exact copy of the static mesh component
		UStaticMeshComponent* result = NewObject<UStaticMeshComponent>(Clone);
		result->SetMobility(EComponentMobility::Movable);
		result->SetStaticMesh(meshComponent->GetStaticMesh());
		for (int32 i = 0; i < meshComponent->GetNumMaterials(); ++i)
		{
			result->SetMaterial(i, meshComponent->GetMaterial(i));
		}
		result->SetCastShadow(meshComponent->CastShadow);
		if (bHasPhysics && bIsRoot)
		{
			// Keep a valid physics collision setup (a simulating body must have one), but start with
			// every response set to Ignore. UpdateTracked switches it on only while the original
			// actually straddles the portal plane.
			result->SetCollisionEnabled(meshComponent->GetCollisionEnabled());
			result->SetCollisionObjectType(meshComponent->GetCollisionObjectType());
			// EXTREMELY important. Added as a way to ignore the collision on floors as if 2 floors act on the same mesh it gets bouncy.
			result->SetCollisionResponseToAllChannels(ECR_Ignore);
		}
		else
		{
			result->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return result;
	};
	UStaticMeshComponent* SrcRoot = Cast<UStaticMeshComponent>(original->GetRootComponent());
	USceneComponent* CloneRoot = nullptr;
	if (SrcRoot)
	{
		CloneRoot = MakeCopy(SrcRoot, true);
	}
	else
	{
		CloneRoot = NewObject<USceneComponent>(Clone, TEXT("CloneRoot"));
		CloneRoot->SetMobility(EComponentMobility::Movable);
	}
	Clone->SetRootComponent(CloneRoot);
	CloneRoot->RegisterComponent();
	//bind the transforms together
	Clone->SetActorTransform(TransformThroughPortal(original->GetActorTransform()), false, nullptr, ETeleportType::TeleportPhysics);

	// Attach remaining mesh components to the root
	TArray<UStaticMeshComponent*> SrcMeshes;
	original->GetComponents<UStaticMeshComponent>(SrcMeshes);
	for (UStaticMeshComponent* staticMeshComponent : SrcMeshes)
	{
		if (staticMeshComponent == SrcRoot) continue;
		UStaticMeshComponent* MeshComponent = MakeCopy(staticMeshComponent, false);
		MeshComponent->SetupAttachment(CloneRoot);
		MeshComponent->RegisterComponent();
		MeshComponent->SetRelativeTransform(staticMeshComponent->GetComponentTransform().GetRelativeTransform(original->GetActorTransform()));
	}
	// This part is for skeletal meshes where the copy has to replicate the originals pose, this is done via a leader-pose link.
	if (!bRenderless)
	{
		TArray<USkeletalMeshComponent*> SrcSkels;
		original->GetComponents<USkeletalMeshComponent>(SrcSkels);
		for (USkeletalMeshComponent* skeletalMehsComponent : SrcSkels)
		{
			if (!skeletalMehsComponent->GetSkeletalMeshAsset()) continue;

			USkeletalMeshComponent* MeshComponent = NewObject<USkeletalMeshComponent>(Clone);
			MeshComponent->SetSkeletalMeshAsset(skeletalMehsComponent->GetSkeletalMeshAsset());
			for (int32 i = 0; i < skeletalMehsComponent->GetNumMaterials(); ++i)
			{
				MeshComponent->SetMaterial(i, skeletalMehsComponent->GetMaterial(i));
			}
			//almost the same setup as for static meshes
			MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			MeshComponent->SetCastShadow(skeletalMehsComponent->CastShadow);
			MeshComponent->SetupAttachment(CloneRoot);
			MeshComponent->RegisterComponent();
			MeshComponent->SetRelativeTransform(skeletalMehsComponent->GetComponentTransform().GetRelativeTransform(original->GetActorTransform()));
			MeshComponent->SetLeaderPoseComponent(skeletalMehsComponent, /*bForceUpdate*/ true); // right pose on the very first frame
			MeshComponent->AddTickPrerequisiteComponent(skeletalMehsComponent); // original updates its pose first

			// The first-person camera sits in the head, so the capture camera is inside the clones head
			MeshComponent->HideBoneByName(TEXT("head"), PBO_None);
		}
	}

	// setup the physics, for the clone to replicate it need things disabled or else
	// force like gravity or linear damping is applied 2 times.
	if (bHasPhysics && SrcRoot && SrcRoot->IsSimulatingPhysics())
	{
		UStaticMeshComponent* StaticMeshComponent = Cast<UStaticMeshComponent>(CloneRoot);
		StaticMeshComponent->SetEnableGravity(false);
		StaticMeshComponent->SetLinearDamping(0.f);
		StaticMeshComponent->SetAngularDamping(0.f);
		StaticMeshComponent->SetSimulatePhysics(true);
		StaticMeshComponent->SetMassOverrideInKg(NAME_None, SrcRoot->GetMass(), true);
		StaticMeshComponent->SetNotifyRigidBodyCollision(true);      
		StaticMeshComponent->OnComponentHit.AddDynamic(this, &APortal_actor::OnCloneHit);
	}
	return Clone;
}

void APortal_actor::OnFrontBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this || OtherActor == linkedPortal || !linkedPortal) 
		return;
	if (OtherActor->ActorHasTag(PortalCloneTag)) 
		return; 

	USceneComponent* RootComponent = OtherActor->GetRootComponent();
	if (!RootComponent || RootComponent->Mobility != EComponentMobility::Movable) 
		return;
	if (Tracked.Contains(OtherActor)) 
		return;
	// ignore things starting behind the portal
	if (!IsInFront(ProbeLocation(OtherActor))) 
		return; 

	FPortalTracked Entry;
	Entry.Clone = SpawnCloneOf(OtherActor);
	Entry.bWasInFront = true;
	// add to a map of tracked actors
	Tracked.Add(OtherActor, Entry);
	UE_LOG(LogTemp, Warning, TEXT("[%s] TRACK %s"), *GetName(), *OtherActor->GetName());
}

// The clone touched something.
void APortal_actor::OnCloneHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (!HitComp) 
		return;
	
	const bool bMeaningful = OtherActor
		&& (OtherActor->IsA<APawn>() || (OtherComp && OtherComp->IsSimulatingPhysics()));

	if (!bMeaningful)
	{
		if (OtherComp && !bCloneCollidesWithStatic)
		{
			const ECollisionChannel CollisionChannel = OtherComp->GetCollisionObjectType();
			// ignore level geometry like wall and floors
			//TODO: find a better solution as wall and floors might not allign on both sides of the portat
			if (!LearnedIgnoredChannels.Contains((uint8)CollisionChannel))
			{
				LearnedIgnoredChannels.Add((uint8)CollisionChannel);
				UE_LOG(LogTemp, Warning, TEXT("[%s] Clone now ignores object type %d (from %s)"),
					*GetName(), (int32)CollisionChannel, OtherActor ? *OtherActor->GetName() : TEXT("none"));
			}
			HitComp->SetCollisionResponseToChannel(CollisionChannel, ECR_Ignore);
		}
		return;
	}

	AActor* CloneActor = HitComp->GetOwner();
	for (auto& Pair : Tracked)
	{
		if (Pair.Value.Clone.Get() == CloneActor)
		{
			Pair.Value.bHitThisFrame = true;
			UE_LOG(LogTemp, Warning, TEXT("[%s] CLONE HIT %s / %s"), *GetName(),
				*OtherActor->GetName(), OtherComp ? *OtherComp->GetName() : TEXT("none"));
			break;
		}
	}
}
// when actor exits it is removed from the tracked list
void APortal_actor::OnFrontEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor) return;
	if (FPortalTracked* Entry = Tracked.Find(OtherActor))
	{
		UE_LOG(LogTemp, Warning, TEXT("[%s] UNTRACK %s"), *GetName(), *OtherActor->GetName());
		if (AActor* Actor = Entry->Clone.Get()) Actor->Destroy();
		Tracked.Remove(OtherActor);
	}
}

void APortal_actor::UpdateTracked()
{
	if (!linkedPortal || Tracked.Num() == 0) return;

	TArray<AActor*> ToTeleport;
	for (auto MapEntry = Tracked.CreateIterator(); MapEntry; ++MapEntry)
	{
		FPortalTracked& Entry = MapEntry.Value();
		AActor* Src = MapEntry.Key().Get();
		AActor* Clone = Entry.Clone.Get();
		if (!Src)
		{
			if (Clone) Clone->Destroy();
			MapEntry.RemoveCurrent();
			continue;
		}
		//if the obj is not if front anymore it need to be teleported 
		const bool bFront = IsInFront(ProbeLocation(Src));
		if (!bFront && Entry.bWasInFront && HasAuthority())
		{
			ToTeleport.Add(Src);
		}
		Entry.bWasInFront = bFront;

		if (!Clone) continue;

		UPrimitiveComponent* SrcPrim   = Cast<UPrimitiveComponent>(Src->GetRootComponent());
		UPrimitiveComponent* ClonePrim = Cast<UPrimitiveComponent>(Clone->GetRootComponent());
		const bool bCanLink = HasAuthority() && SrcPrim && ClonePrim
			&& SrcPrim->IsSimulatingPhysics() && ClonePrim->IsSimulatingPhysics();


		bool bCrossing = false;
		//TODO: ugly filp this shit
		//TODO: generally this is ass this entire block needs to be redone
		if (bCanLink)
		{
			const FBox Box = Src->GetComponentsBoundingBox();
			const FVector N = portalMeshComponent->GetUpVector();
			const float Dist  = FVector::DotProduct(Box.GetCenter() - portalMeshComponent->GetComponentLocation(), N);
			const float Reach = FVector::DotProduct(Box.GetExtent(), N.GetAbs());
			bCrossing = FMath::Abs(Dist) <= Reach;

			if (bCrossing != Entry.bCloneActive)
			{
				Entry.bCloneActive = bCrossing;
				if (bCrossing)
				{
					ClonePrim->SetCollisionResponseToChannels(SrcPrim->GetCollisionResponseToChannels());
					if (!bCloneCollidesWithStatic)
					{
						ClonePrim->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
					}
					for (const uint8 Ch : LearnedIgnoredChannels)
					{
						ClonePrim->SetCollisionResponseToChannel((ECollisionChannel)Ch, ECR_Ignore);
					}
				}
				else
				{
					ClonePrim->SetCollisionResponseToAllChannels(ECR_Ignore);
				}
			}
		}


		// Whatever velocity the clone has been impacted by forces vs. what we gave it came from contacts on the far side.
		if (bCanLink && bCrossing && !Entry.bNeedsInit && Entry.bHitThisFrame)
		{
			const FVector dLin = ClonePrim->GetPhysicsLinearVelocity() - Entry.ExpectedLinVel;
			const FVector dAng = ClonePrim->GetPhysicsAngularVelocityInDegrees() - Entry.ExpectedAngVel;
			if (dLin.SizeSquared() > FMath::Square(FeedbackDeadzone))
			{
				UE_LOG(LogTemp, Warning, TEXT("[%s] FEEDBACK on %s dLin=%s"), *GetName(), *Src->GetName(), *dLin.ToString());
			}
			
			// A dead zone is used for small noise that could compound.
			if (dLin.SizeSquared() > FMath::Square(FeedbackDeadzone))
			{
				const FVector Add = (MapVelFromLinked(dLin) * FeedbackGain).GetClampedToMaxSize(MaxFeedbackSpeed);
				SrcPrim->SetPhysicsLinearVelocity(Add, /*bAddToCurrent*/ true);
			}
			if (dAng.SizeSquared() > FMath::Square(FeedbackDeadzone))
			{
				const FVector Add = (MapVelFromLinked(dAng) * FeedbackGain).GetClampedToMaxSize(MaxFeedbackSpeed);
				SrcPrim->SetPhysicsAngularVelocityInDegrees(Add, /*bAddToCurrent*/ true);
			}
		}

		// Put the clone where the original says it should be
		Clone->SetActorTransform(TransformThroughPortal(Src->GetActorTransform()), false, nullptr, ETeleportType::TeleportPhysics);

		// Give it the originals velocity for the next physics step
		if (bCanLink)
		{
			Entry.ExpectedLinVel = MapVelToLinked(SrcPrim->GetPhysicsLinearVelocity());
			Entry.ExpectedAngVel = MapVelToLinked(SrcPrim->GetPhysicsAngularVelocityInDegrees());
			ClonePrim->SetPhysicsLinearVelocity(Entry.ExpectedLinVel);
			ClonePrim->SetPhysicsAngularVelocityInDegrees(Entry.ExpectedAngVel);
			Entry.bNeedsInit = false;
		}
		Entry.bHitThisFrame = false;
	}

	// Teleport after 
	// iterating moving the actor fires OnFrontEnd, which edits the map
	//TODO: also fix this block it is hard to read
	for (AActor* Src : ToTeleport)
	{
		if (Src->IsA<ACharacter>())
		{
			GetWorld()->GetTimerManager().SetTimerForNextTick(
				[WeakThis = TWeakObjectPtr<APortal_actor>(this), WeakSrc = TWeakObjectPtr<AActor>(Src)]()
				{
					APortal_actor* Portal = WeakThis.Get();
					AActor* Actor = WeakSrc.Get();
					if (Portal && Actor && Portal->linkedPortal && !Portal->IsInFront(Portal->ProbeLocation(Actor)))
					{
						Portal->TeleportThrough(Actor);
					}
				});
		}
		else
		{
			TeleportThrough(Src);
		}
	}
}

// Probe location is used for finding the location that determines when an object should be teleported.
FVector APortal_actor::ProbeLocation(const AActor* Actor) const
{	
	//if obj contains a camera use camera location
	if (const UCameraComponent* Cam = Actor->FindComponentByClass<UCameraComponent>())
	{
		return Cam->GetComponentLocation();
	}
	// else just center
	return Actor->GetActorLocation();
}

void APortal_actor::TeleportCharacter(ACharacter* Char)
{
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	AController* Ctrl = Char->GetController();

	// Position goes through the portal 
	const FTransform NewTransform = TransformThroughPortal(Char->GetActorTransform());
	const FRotator NewActorRotation(0.f, NewTransform.Rotator().Yaw, 0.f);
	
	FRotator NewControlRot = FRotator::ZeroRotator;
	if (Ctrl)
	{
		NewControlRot = MapVelToLinked(Ctrl->GetControlRotation().Vector()).Rotation();
		NewControlRot.Roll = 0.f;
	}

	const FVector NewVel = Move ? MapVelToLinked(Move->Velocity) : FVector::ZeroVector;

	Char->TeleportTo(NewTransform.GetLocation(), NewActorRotation, /*bIsATest*/ false, /*bNoCheck*/ true);

	if (Move)
	{
		//update the velocity
		Move->Velocity = NewVel;
	}
	if (Ctrl)
	{
		//change the rotation relative to the portal
		Ctrl->SetControlRotation(NewControlRot);
		if (APlayerController* PC = Cast<APlayerController>(Ctrl))
		{
			PC->ClientSetRotation(NewControlRot);
		}
	}
}

void APortal_actor::TeleportThrough(AActor* Src)
{
	//if the actor is a character use TeleportCharacter instead is diffrent
	if (ACharacter* Char = Cast<ACharacter>(Src))
	{
		TeleportCharacter(Char);
		return;
	}
	const FTransform NewT = TransformThroughPortal(Src->GetActorTransform());
	//get mesh
	UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Src->GetRootComponent());
	//get velocity
	FVector LinVel = FVector::ZeroVector, AngVel = FVector::ZeroVector;
	const bool bSim = Prim && Prim->IsSimulatingPhysics(); //if the object is simulating Physics
	if (bSim)
	{
		//calculate the new velocity such that even when the portals do not have the same orientation the object goes through cleanly.
		const FTransform A = PortalFrame(portalMeshComponent);
		const FTransform B = PortalFrame(linkedPortal->portalMeshComponent);
		LinVel = B.TransformVectorNoScale(FlipV(A.InverseTransformVectorNoScale(Prim->GetPhysicsLinearVelocity())));
		AngVel = B.TransformVectorNoScale(FlipV(A.InverseTransformVectorNoScale(Prim->GetPhysicsAngularVelocityInDegrees())));
	}
	//set the new transform and velocity
	Src->SetActorTransform(NewT, false, nullptr, ETeleportType::TeleportPhysics);
	
	if (bSim)
	{
		Prim->SetPhysicsLinearVelocity(LinVel);
		Prim->SetPhysicsAngularVelocityInDegrees(AngVel);
	}
}