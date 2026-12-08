// PlayerCharacter.cpp
// Implementation of the cube player: builds the cube + camera in the
// constructor, then binds WASD / mouse input to movement functions.

#include "Player/PlayerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dialogue/DialogueConversation.h" // the per-NPC conversation asset
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NPC/NPC.h"
#include "Player/LearningToCodePlayerController.h"
#include "UObject/ConstructorHelpers.h"

// Namespace for the localized text keys (LOCTEXT) used in this file.
#define LOCTEXT_NAMESPACE "APlayerCharacter"

APlayerCharacter::APlayerCharacter()
{
	// ---------------------------------------------------------------
	// 1. Collision capsule (inherited from ACharacter, always the root)
	// ---------------------------------------------------------------
	// CharacterMovementComponent REQUIRES a capsule to slide around the
	// world with. The engine's default capsule is 34x88 (player-sized);
	// we resize it to 50x50 so it matches our 100cm cube exactly —
	// what you see is what collides.
	GetCapsuleComponent()->InitCapsuleSize(50.f, 50.f);

	// ---------------------------------------------------------------
	// 2. The visible cube
	// ---------------------------------------------------------------
	CubeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CubeMesh"));
	CubeMesh->SetupAttachment(RootComponent); // hang it off the capsule root

	// Load the engine's built-in 100x100x100cm cube mesh.
	// ConstructorHelpers runs at load time (not in the game loop), which is
	// the only safe way to reference an asset from a constructor.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeAsset.Succeeded())
	{
		CubeMesh->SetStaticMesh(CubeAsset.Object);
	}

	// The capsule already handles physics collisions, so let the cube mesh
	// ignore collisions to avoid double-collision weirdness.
	CubeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// ---------------------------------------------------------------
	// 3. Camera: spring arm behind the cube + camera on its tip
	// ---------------------------------------------------------------
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 350.f;      // how far behind the cube the camera sits (cm)
	CameraBoom->bUsePawnControlRotation = true; // arm pitches up/down with the mouse
	CameraBoom->bDoCollisionTest = false;     // never yank the camera forward at walls

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	// Attach to the spring arm's built-in end socket (where the arm tip is).
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false; // the arm already handles rotation

	// ---------------------------------------------------------------
	// 4. Rotation rules
	// ---------------------------------------------------------------
	// Let the mouse yaw rotate the whole cube, so it always faces where
	// you look. Pitch is left to the spring arm only (the cube itself
	// never tilts up/down).
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	// The character should NOT auto-turn to face its movement direction —
	// the mouse is steering, not the movement.
	GetCharacterMovement()->bOrientRotationToMovement = false;

	// ---------------------------------------------------------------
	// 5. Movement feel
	// ---------------------------------------------------------------
	MoveSpeed = 600.f;                        // cm/s (a bit faster than the default 600 walk speed)
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f; // stops snappily, not icy

	// ---------------------------------------------------------------
	// 6. Multiplayer
	// ---------------------------------------------------------------
	// THE key multiplayer flag. Without it this pawn would only exist on
	// the server and every client would see an empty world. With it, the
	// server spawns one cube per player and the engine copies (replicates)
	// each one to every connected client automatically.
	bReplicates = true;

	// Movement replication comes free with CharacterMovementComponent:
	// the owning client predicts its own cube, the server validates it,
	// and the result is broadcast to everyone else. Nothing else needed.
}

void APlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Re-apply the speed here too, so if MoveSpeed was tweaked in the
	// editor (Blueprint defaults), it still takes effect at runtime.
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// "MoveForward", "MoveRight", "Turn" and "LookUp" are input AXIS NAMES
	// we defined ourselves in Config/DefaultInput.ini (W/S, A/D, MouseX,
	// MouseY). Binding an axis means: every frame, call my function with
	// the current -1..+1 value of that axis.
	PlayerInputComponent->BindAxis("MoveForward", this, &APlayerCharacter::MoveForward);
	PlayerInputComponent->BindAxis("MoveRight", this, &APlayerCharacter::MoveRight);
	PlayerInputComponent->BindAxis("Turn", this, &APlayerCharacter::Turn);
	PlayerInputComponent->BindAxis("LookUp", this, &APlayerCharacter::LookUp);

	// BindAction is the button-style cousin of BindAxis: fire my function on
	// the exact moment the key goes down (IE_Pressed). "Interact" = E, which
	// we defined in Config/DefaultInput.ini.
	PlayerInputComponent->BindAction("Interact", IE_Pressed, this, &APlayerCharacter::Interact);
}

// True while the owning player is mid-conversation: we freeze movement
// and look, Mass Effect style (the wheel wants your full attention).
static bool IsPlayerInDialogue(const APawn* Pawn)
{
	const ALearningToCodePlayerController* PC =
		Cast<ALearningToCodePlayerController>(Pawn->GetController());
	return PC && PC->IsDialogueOpen();
}

void APlayerCharacter::MoveForward(float Value)
{
	if (IsPlayerInDialogue(this))
	{
		return;
	}

	// Push the character along its own forward direction (which the mouse
	// keeps pointed where we're looking). Value is +1 for W, -1 for S.
	AddMovementInput(GetActorForwardVector(), Value);
}

void APlayerCharacter::MoveRight(float Value)
{
	if (IsPlayerInDialogue(this))
	{
		return;
	}

	// Same idea, sideways: +1 for D, -1 for A.
	AddMovementInput(GetActorRightVector(), Value);
}

void APlayerCharacter::Turn(float Value)
{
	if (IsPlayerInDialogue(this))
	{
		return;
	}

	// Feeds mouse X into the controller's yaw rotation. Because we set
	// bUseControllerRotationYaw = true, the cube spins with it.
	AddControllerYawInput(Value);
}

void APlayerCharacter::LookUp(float Value)
{
	if (IsPlayerInDialogue(this))
	{
		return;
	}

	// Feeds mouse Y into the controller's pitch. The spring arm follows
	// that pitch (bUsePawnControlRotation), so the camera looks up/down.
	AddControllerPitchInput(Value);
}

// ---------------------------------------------------------------------
// Interaction (E key)
// ---------------------------------------------------------------------

void APlayerCharacter::SetInteractTarget(ANPC* NewTarget)
{
	// Called by an NPC on the LOCAL client when our pawn enters its sphere.
	CurrentInteractTarget = NewTarget;
}

void APlayerCharacter::ClearInteractTarget(ANPC* OldTarget)
{
	// Only clear if it's the same NPC we're leaving — another NPC may have
	// become the target in the meantime (overlapping triggers).
	if (CurrentInteractTarget.Get() == OldTarget)
	{
		CurrentInteractTarget = nullptr;
	}
}

void APlayerCharacter::Interact()
{
	// Runs on the owning client only (it's input). Don't "do" the
	// interaction here — ask the SERVER to do it. That's the golden rule of
	// multiplayer: clients request, servers decide.
	if (CurrentInteractTarget.IsValid())
	{
		ServerInteract(CurrentInteractTarget.Get());
	}
}

void APlayerCharacter::ServerInteract_Implementation(AActor* TargetNPC)
{
	// We're on the SERVER now. Validate: is this pawn REALLY inside that
	// NPC's trigger right now? (Clients can lie or be out of sync.)
	ANPC* NPC = Cast<ANPC>(TargetNPC);
	if (NPC == nullptr || !NPC->IsPawnOverlapping(this))
	{
		return;
	}

	// Valid interaction. Confirm it on THIS player's screen with the Client
	// RPC — only the interacting player sees the result.
	if (ALearningToCodePlayerController* PC = Cast<ALearningToCodePlayerController>(GetController()))
	{
		if (NPC->Dialogue && NPC->Dialogue->ConversationTable)
		{
			// The NPC has a conversation asset: pop the dialogue wheel on
			// this player's screen (local UI — other players don't see it).
			// Reputation decides the greeting row (see the asset's
			// PickStartNodeForPlayer).
			PC->ClientOpenDialogue(
				NPC->Dialogue->ConversationTable,
				NPC->Dialogue->PickStartNodeForPlayer(GetController()),
				NPC);
		}
		else
		{
			const FText Message = FText::Format(
				LOCTEXT("InteractConfirm", "Player interacted with {0}"),
				FText::FromString(NPC->GetName()));
			PC->ClientShowMessage(Message, 5.f);
		}
	}
}

// ---------------------------------------------------------------------
// Multiplayer
// ---------------------------------------------------------------------

void APlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// This runs on the server (HasAuthority() == true). Clients never pick
	// colors themselves — they just receive CubeColor because it's a
	// replicated property. That's what keeps all machines in agreement.
	if (HasAuthority())
	{
		// Simple round-robin palette so every player's cube is distinct.
		static const FLinearColor Palette[] = {
			FLinearColor::Red,
			FLinearColor(0.f, 0.8f, 0.f),   // green
			FLinearColor(0.1f, 0.3f, 1.f),  // blue
			FLinearColor(1.f, 0.8f, 0.f),   // yellow
			FLinearColor(0.6f, 0.f, 0.8f),  // purple
			FLinearColor(0.f, 0.8f, 0.8f),  // cyan
		};
		static int32 NextColorIndex = 0;

		CubeColor = Palette[NextColorIndex % (sizeof(Palette) / sizeof(Palette[0]))];
		++NextColorIndex;

		// OnRep_ functions only fire on CLIENTS, so the server (which also
		// draws the game when it's a listen server) paints its own copy here.
		ApplyCubeColor();
	}
}

void APlayerCharacter::OnRep_CubeColor()
{
	// A new CubeColor just arrived from the server over the network.
	ApplyCubeColor();
}

void APlayerCharacter::ApplyCubeColor()
{
	if (!IsValid(CubeMesh))
	{
		return;
	}

	// The cube's material is SHARED by every BasicShapes mesh in the game,
	// so we can't edit it directly (that would recolor all cubes). Instead
	// we make a private copy per cube — a "dynamic material instance" —
	// and change only its Color parameter.
	if (UMaterialInstanceDynamic* ColorInstance = CubeMesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		ColorInstance->SetVectorParameterValue(TEXT("Color"), CubeColor);
	}
}

void APlayerCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Registers CubeColor as a property that should be sent to every client
	// that can see this pawn — including players who join later, who get
	// the current value the moment their cube spawns.
	DOREPLIFETIME(APlayerCharacter, CubeColor);
}

// Close the LOCTEXT namespace opened near the top of this file.
#undef LOCTEXT_NAMESPACE
