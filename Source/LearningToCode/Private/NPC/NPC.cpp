// NPC.cpp

#include "NPC/NPC.h"

#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"     // world-space UI (lives in the UMG module now)
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Player/LearningToCodePlayerState.h"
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

	// Default conversation opening row (the CreateDialogueContent
	// commandlet assigns DT_Dialogue to the TestMap NPC).
	DialogueStartNode = TEXT("Start");
	DialogueStartNodeFriendly = TEXT("Start_Friendly");
	DialogueStartNodeRude = TEXT("Start_Rude");
}

void ANPC::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Push the exposed radius onto the component so the editor redraws the
	// wireframe the instant you change the number.
	InteractionSphere->SetSphereRadius(InteractionRadius);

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

FName ANPC::PickStartNodeForPlayer(const AController* PlayerController) const
{
	// Default greeting unless reputation says otherwise.
	FName StartNode = DialogueStartNode;

	// Reputation lives on the PlayerState (server copy is authoritative —
	// and this runs inside ServerInteract, which IS the server).
	if (const ALearningToCodePlayerState* Player = PlayerController ? PlayerController->GetPlayerState<ALearningToCodePlayerState>() : nullptr)
	{
		const int32 Score = Player->ReputationScore();

		if (Score >= FriendlyGreetingScoreThreshold && !DialogueStartNodeFriendly.IsNone())
		{
			StartNode = DialogueStartNodeFriendly;
		}
		else if (Score <= RudeGreetingScoreThreshold && !DialogueStartNodeRude.IsNone())
		{
			StartNode = DialogueStartNodeRude;
		}
	}

	return StartNode;
}
