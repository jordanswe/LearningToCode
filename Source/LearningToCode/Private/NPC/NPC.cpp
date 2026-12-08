// NPC.cpp

#include "NPC/NPC.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"     // world-space UI (lives in the UMG module now)
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/PlayerCharacter.h"
#include "UI/InteractPromptWidget.h"
#include "UObject/ConstructorHelpers.h"

// Small file-local helper: "is this pawn the player who sits at THIS
// machine's keyboard?" Index 0 = the local player. On a dedicated server
// there is no local player, so it returns null and nothing matches —
// exactly right, since servers don't render UI.
static bool IsLocalPlayerPawn(const UObject* WorldContextObject, const APawn* OtherPawn)
{
	return OtherPawn != nullptr && OtherPawn == UGameplayStatics::GetPlayerCharacter(WorldContextObject, 0);
}

ANPC::ANPC()
{
	// The NPC is a level-placed actor, but it must be net-relevant so the
	// client can pass it as an argument in the ServerInteract RPC.
	bReplicates = true;

	// We rotate the UI label every frame to keep it facing the camera.
	PrimaryActorTick.bCanEverTick = true;

	// Plain scene root so the cube, sphere and label hang off one point.
	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	// The cube body — same engine asset the player cube uses.
	CubeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CubeMesh"));
	CubeMesh->SetupAttachment(RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeAsset.Succeeded())
	{
		CubeMesh->SetStaticMesh(CubeAsset.Object);
	}

	// The interaction trigger sphere.
	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(RootComponent);

	InteractionRadius = 250.f;
	InteractionSphere->SetSphereRadius(InteractionRadius);

	// Trigger behavior: detect overlaps only. Ignore everything physically
	// (no pushing), but OverLAP pawns so walking into the bubble fires the
	// overlap events.
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECollisionChannel::ECC_Pawn, ECollisionResponse::ECR_Overlap);
	InteractionSphere->SetGenerateOverlapEvents(true);

	// Debug: draw the sphere wireframe in the editor even when this NPC is
	// NOT selected, so you can see the interaction size while placing them.
	InteractionSphere->bDrawOnlyIfSelected = false;

	// The visible body: a SKELETAL mesh, defaulting to the UE5 mannequin.
	// Feet sit at the cube's bottom edge (-50 from center) so it stands
	// on the same ground line. No collision — the trigger sphere and the
	// cube handle all the physics.
	BodyMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(RootComponent);
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -50.f));
	BodyMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f)); // mesh faces +Y → turn to actor forward
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MannyAsset(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
	if (MannyAsset.Succeeded())
	{
		BodyMesh->SetSkeletalMeshAsset(MannyAsset.Object);
		DefaultBodyMesh = MannyAsset.Object;
	}

	// Default idle loop (MM_Idle from the mannequin pack).
	IdleAnimation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle")));

	// The floating "Press E to Interact" label.
	InteractPrompt = CreateDefaultSubobject<UWidgetComponent>(TEXT("InteractPrompt"));
	InteractPrompt->SetupAttachment(RootComponent);
	// Default spot: 150cm above the cube center. Select this component in
	// the Details scene tree and drag it — the position saves per NPC.
	InteractPrompt->SetRelativeLocation(FVector(0.f, 0.f, 150.f));

	// Default label widget: the EDITABLE Widget Blueprint asset — find it in
	// the Content Browser under UI (WBP_InteractPrompt) and double-click to
	// restyle it in the UMG designer. If that asset is missing (e.g. brand
	// new project) we fall back to the pure-C++ widget class.
	static ConstructorHelpers::FObjectFinder<UClass> PromptWidgetBP(TEXT("WidgetBlueprint'/Game/UI/WBP_InteractPrompt.WBP_InteractPrompt_C'"));
	InteractPrompt->SetWidgetClass(PromptWidgetBP.Succeeded() ? static_cast<UClass*>(PromptWidgetBP.Object) : UInteractPromptWidget::StaticClass());

	InteractPrompt->SetDrawSize(FVector2D(260.f, 40.f)); // label size in px (=cm at default scale)
	InteractPrompt->SetCollisionEnabled(ECollisionEnabled::NoCollision); // it's UI, not physics
	InteractPrompt->SetTwoSided(false); // we billboard it to face the camera anyway
	InteractPrompt->SetVisibility(false); // hidden until the local player walks in

	// Defaults — editable in the editor per NPC.
	InteractPromptText = FText::FromString(TEXT("Press E to Interact"));
}

void ANPC::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Push the exposed radius onto the component so the editor redraws the
	// wireframe the instant you change the number.
	InteractionSphere->SetSphereRadius(InteractionRadius);

	// Same live treatment for the body's facing yaw — scrub BodyFacingYaw
	// and watch the model turn in the viewport.
	if (BodyMesh)
	{
		BodyMesh->SetRelativeRotation(FRotator(0.f, BodyFacingYaw, 0.f));
	}

	// Editor preview: refresh the label text too (harmless no-op if the
	// widget hasn't been created yet in this context).
	if (UInteractPromptWidget* Prompt = Cast<UInteractPromptWidget>(InteractPrompt->GetWidget()))
	{
		Prompt->SetPromptText(InteractPromptText);
	}
}

void ANPC::BeginPlay()
{
	Super::BeginPlay();

	// Hook the overlap events. AddDynamic connects a UFUNCTION member to a
	// dynamic (Blueprint-compatible) multicast delegate.
	InteractionSphere->OnComponentBeginOverlap.AddDynamic(this, &ANPC::OnInteractionBeginOverlap);
	InteractionSphere->OnComponentEndOverlap.AddDynamic(this, &ANPC::OnInteractionEndOverlap);

	// THE SPAWN-INSIDE FIX: a pawn that is ALREADY inside the sphere when
	// these handlers connect (the player spawns ~2.6m away, well within the
	// 3m bubble) never fires a BeginOverlap event — the overlap state
	// predates the listeners. Without this, E stays dead until you walk out
	// and back in (which finally fires a fresh BEGIN event). Seed the state
	// by hand, and again after a short delay for pawns that spawn a beat
	// after us.
	SeedInteractionOverlaps();
	GetWorldTimerManager().SetTimer(SeedOverlapsTimer, this,
		&ANPC::SeedInteractionOverlaps, 0.5f, false);

	// Push our per-NPC text into the widget instance.
	UInteractPromptWidget* Prompt = Cast<UInteractPromptWidget>(InteractPrompt->GetWidget());
	if (Prompt == nullptr)
	{
		InteractPrompt->InitWidget(); // create the widget if it isn't up yet
		Prompt = Cast<UInteractPromptWidget>(InteractPrompt->GetWidget());
	}
	if (Prompt)
	{
		Prompt->SetPromptText(InteractPromptText);
	}

	// Start hidden: the label only appears for players inside the trigger.
	InteractPrompt->SetVisibility(false);

	// ----- Body: skeletal mannequin, red, idling -----
	// NPCs placed in a level BEFORE the body became skeletal still have
	// their cube marked visible in the saved map, so hide it here (runs
	// on every machine).
	if (BodyMesh && BodyMesh->GetSkeletalMeshAsset())
	{
		// Live-apply the facing yaw so you can dial it in the viewport.
		BodyMesh->SetRelativeRotation(FRotator(0.f, BodyFacingYaw, 0.f));

		if (CubeMesh)
		{
			CubeMesh->SetHiddenInGame(true);
		}

		ApplyBodyTint(BodyTint);

		// The idle animation loops forever until a dialogue beat
		// overrides it (SetDialogueAppearance) — PlayAnimation(anim, true)
		// is UE 5.8's looping play call.
		if (UAnimSequenceBase* Idle = IdleAnimation.LoadSynchronous())
		{
			BodyMesh->PlayAnimation(Idle, true);
		}
	}
}

void ANPC::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Billboard the label so it always faces the local player's camera.
	// (UE 5.8 removed the old bFaceCamera flag from WidgetComponent, so we
	// rotate it ourselves: point it from the label toward the camera.)
	if (!bPromptVisibleForLocalPlayer)
	{
		return; // not visible -> nothing to face
	}

	APlayerController* LocalPC = UGameplayStatics::GetPlayerController(this, 0);
	if (LocalPC == nullptr)
	{
		return; // dedicated server: no camera to face
	}

	FVector CameraLocation;
	FRotator CameraRotation;
	LocalPC->GetPlayerViewPoint(CameraLocation, CameraRotation);

	const FVector FacingDirection = CameraLocation - InteractPrompt->GetComponentLocation();
	if (!FacingDirection.IsNearlyZero())
	{
		InteractPrompt->SetWorldRotation(FacingDirection.Rotation());
	}
}

void ANPC::OnInteractionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APawn* OtherPawn = Cast<APawn>(OtherActor);
	if (OtherPawn == nullptr)
	{
		return; // ignore anything that isn't a pawn
	}

	// TEMP debug: who is crossing the boundary, on which machine?
	UE_LOG(LogTemp, Display, TEXT("Interact: %s BEGAN overlap with %s (server=%s)"),
		*GetName(), *OtherPawn->GetName(), HasAuthority() ? TEXT("yes") : TEXT("no"));

	// --- SERVER duty: remember who is inside (used to validate E presses) ---
	if (HasAuthority())
	{
		OverlappingPawns.Add(OtherPawn);
	}

	// --- LOCAL duty: is this MY player? Only then show the label. ---
	// The overlap event fires on EVERY machine for EVERY player; this check
	// makes each machine react only to its own local player entering, which
	// is what makes the UI show for one player and not the others.
	if (IsLocalPlayerPawn(this, OtherPawn))
	{
		bPromptVisibleForLocalPlayer = true;
		InteractPrompt->SetVisibility(true);

		// Tell the player character which NPC it can talk to, so the E key
		// knows what to send to the server.
		if (APlayerCharacter* Player = Cast<APlayerCharacter>(OtherPawn))
		{
			Player->SetInteractTarget(this);
		}
	}
}

void ANPC::OnInteractionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APawn* OtherPawn = Cast<APawn>(OtherActor);
	if (OtherPawn == nullptr)
	{
		return;
	}

	// TEMP debug: who is leaving, on which machine?
	UE_LOG(LogTemp, Display, TEXT("Interact: %s ENDED overlap with %s (server=%s)"),
		*GetName(), *OtherPawn->GetName(), HasAuthority() ? TEXT("yes") : TEXT("no"));

	// --- SERVER duty: remove from the inside-list. ---
	if (HasAuthority())
	{
		OverlappingPawns.RemoveAll([OtherPawn](const TWeakObjectPtr<APawn>& Weak)
		{
			return Weak.Get() == OtherPawn || Weak.Get() == nullptr;
		});
	}

	// --- LOCAL duty: my player left -> hide the label again. ---
	if (IsLocalPlayerPawn(this, OtherPawn))
	{
		bPromptVisibleForLocalPlayer = false;
		InteractPrompt->SetVisibility(false);

		if (APlayerCharacter* Player = Cast<APlayerCharacter>(OtherPawn))
		{
			Player->ClearInteractTarget(this);
		}
	}
}

bool ANPC::IsPawnOverlapping(const APawn* Pawn) const
{
	for (const TWeakObjectPtr<APawn>& WeakPawn : OverlappingPawns)
	{
		if (WeakPawn.Get() == Pawn)
		{
			return true;
		}
	}
	return false;
}

// Catch up on pawns that were already inside the sphere when our overlap
// handlers connected: the physics scene knows about the overlap, but the
// BEGIN event fired before anyone was listening. Re-running the begin
// handler for each pawn inside restores both the server's inside-list and
// the local player's E-target + prompt.
void ANPC::SeedInteractionOverlaps()
{
	TArray<AActor*> AlreadyInside;
	InteractionSphere->GetOverlappingActors(AlreadyInside);

	for (AActor* Other : AlreadyInside)
	{
		if (Cast<APawn>(Other) != nullptr)
		{
			OnInteractionBeginOverlap(InteractionSphere, Other, nullptr, 0, false, FHitResult());
		}
	}
}

// ---------------------------------------------------------------------
// Dialogue appearance: a conversation beat can swap the body's model,
// loop a different animation, and recolor it; ClearDialogueAppearance
// restores the default mannequin + idle + tint.
// ---------------------------------------------------------------------

void ANPC::ApplyBodyTint(const FLinearColor& Tint)
{
	if (BodyMesh == nullptr)
	{
		return;
	}

	// A dynamic material instance is a private copy of the body's
	// material — recoloring it never touches other users of the mesh.
	if (UMaterialInstanceDynamic* Mid = BodyMesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Tint);
		Mid->SetVectorParameterValue(TEXT("BaseColor"), Tint);
	}
}

void ANPC::SetDialogueAppearance(const TSoftObjectPtr<USkeletalMesh>& Model,
	const TSoftObjectPtr<UAnimSequenceBase>& Animation,
	const FLinearColor& Tint)
{
	if (BodyMesh == nullptr)
	{
		return;
	}

	if (USkeletalMesh* LoadedMesh = Model.IsNull() ? nullptr : Model.LoadSynchronous())
	{
		BodyMesh->SetSkeletalMeshAsset(LoadedMesh);
	}

	ApplyBodyTint(Tint);

	// The beat's animation loops while the line is on screen; rows
	// without one fall back to the idle.
	UAnimSequenceBase* Anim = Animation.IsNull() ? nullptr : Animation.LoadSynchronous();
	if (Anim == nullptr)
	{
		Anim = IdleAnimation.LoadSynchronous();
	}
	if (Anim != nullptr)
	{
		BodyMesh->PlayAnimation(Anim, true);
	}
}

void ANPC::ClearDialogueAppearance()
{
	if (BodyMesh == nullptr)
	{
		return;
	}

	// Back to the constructor's default mannequin, tint and idle.
	if (USkeletalMesh* Default = DefaultBodyMesh.Get())
	{
		BodyMesh->SetSkeletalMeshAsset(Default);
	}

	ApplyBodyTint(BodyTint);

	if (UAnimSequenceBase* Idle = IdleAnimation.LoadSynchronous())
	{
		BodyMesh->PlayAnimation(Idle, true);
	}
}
