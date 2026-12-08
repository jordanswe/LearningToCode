// PlayerCharacter.h
// The "player" in this game: a cube you can see, walk around with WASD,
// and look around with the mouse.
//
// Quick Unreal terminology note:
//   - APlayerController = the "brain" that receives keyboard/mouse input.
//   - APawn / ACharacter  = the "body" in the world that the controller drives.
// This class is the body. The default APlayerController already forwards
// input here, so we don't need a custom controller class just to move.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "PlayerCharacter.generated.h"

// Forward declarations: the .cpp includes the real headers, this just lets
// the compiler know these class names exist (faster compile times).
class UStaticMeshComponent;
class USkeletalMesh;
class UAnimSequenceBase;
class USpringArmComponent;
class UCameraComponent;
class ANPC;

UCLASS()
class LEARNINGTOCODE_API APlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Constructor: runs once when the class is created. This is where we
	// build the object out of components (cube, camera arm, camera).
	APlayerCharacter();

	// How fast the cube moves along the ground, in cm per second.
	// EditAnywhere shows it in the editor's Details panel so you can tweak it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player|Movement")
	float MoveSpeed;

	// Called on the SERVER only, right after a player's controller takes
	// control of this pawn. The server is the "authority": it decides the
	// rules, then tells clients the result. We use it to assign colors.
	virtual void PossessedBy(AController* NewController) override;

	// The replication system calls this on every machine to ask "which
	// properties of mine need to be sent over the network?".
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ----- Interaction (called by NPCs on the LOCAL client) -----

	// Remember / forget which NPC the local player is standing in the
	// trigger of. Set by ANPC when the local pawn enters/leaves its sphere.
	void SetInteractTarget(ANPC* NewTarget);

	// TEMP debug: does the client side currently have an E-target?
	bool HasInteractTarget() const { return CurrentInteractTarget.IsValid(); }

	// "Interact" action (the E key) was pressed. Public so the auto-test
	// can simulate a keypress.
	void Interact();
	void ClearInteractTarget(ANPC* OldTarget);

protected:
	// Called once when the actor spawns in a level.
	virtual void BeginPlay() override;

	// Called by the engine when it wants this actor to bind its input.
	// This is where WASD and mouse get connected to our functions.
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// ----- Components (the pieces this actor is built from) -----

	// The cube you actually see. Note: the real collision is the invisible
	// capsule that ACharacter always has as its root; the cube is just visuals.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Visual")
	UStaticMeshComponent* CubeMesh;

	// A "spring arm" is an invisible boom that holds the camera behind the
	// player and smoothly follows it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Camera")
	USpringArmComponent* CameraBoom;

	// The actual camera view, attached to the end of the spring arm.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Camera")
	UCameraComponent* FollowCamera;

	// ----- Multiplayer -----

	// The cube's tint. "ReplicatedUsing" means: whenever the server changes
	// this value, send it to every client and then call OnRep_CubeColor()
	// there so their copy of the cube gets painted too.
	UPROPERTY(ReplicatedUsing = OnRep_CubeColor)
	FLinearColor CubeColor;

	// Runs on each client when a new CubeColor arrives from the server.
	UFUNCTION()
	void OnRep_CubeColor();

	// ----- Dialogue appearance (model swap + talking animation) -----
	// A dialogue row can swap the body's model/animation/tint for its
	// beat; ClearDialogueAppearance hands control back to the AnimBP.
public:
	void SetDialogueAppearance(const TSoftObjectPtr<USkeletalMesh>& Model,
		const TSoftObjectPtr<UAnimSequenceBase>& Animation,
		const FLinearColor& Tint);

	void ClearDialogueAppearance();

private:
	// The visible body: a SKELETAL mesh (the UE5 mannequin) driven by an
	// AnimBlueprint (ABP_Unarmed) so idle/walk/run blend from movement
	// speed automatically. The old cube stays hidden underneath.
	UPROPERTY(VisibleAnywhere, Category = "Player|Visual")
	TObjectPtr<class USkeletalMeshComponent> BodyMesh;

	// Which way THIS mesh points, relative to the actor's forward.
	// SKM_Manny_Simple's bounding box says its face points along +Y, so
	// -90 turns it to the actor's +X. If your model ends up looking
	// BACKWARD, you guessed the wrong side: set this to 90 instead.
	UPROPERTY(EditAnywhere, Category = "Player|Visual")
	float BodyFacingYaw = -90.f;

	// The mesh the constructor loaded (restored when a dialogue ends).
	TWeakObjectPtr<USkeletalMesh> DefaultBodyMesh;

	// The AnimBlueprint the constructor installed. A dialogue beat that
	// plays a raw animation flips the component into "single node" mode
	// (UE 5.8's PlayAnimation does that), which EVICTS the AnimBP — so
	// CloseDialogue must put it back, or walking animations are dead for
	// the rest of the session.
	UPROPERTY()
	TSubclassOf<UAnimInstance> DefaultAnimClass;

	// Paints the cube mesh with CubeColor. Used on the server AND clients.
	void ApplyCubeColor();

private:
	// ----- Input callbacks (each receives -1..+1 from an axis) -----

	// W / S axis.
	void MoveForward(float Value);

	// A / D axis.
	void MoveRight(float Value);

	// Mouse horizontal axis -> rotate the view (and the cube) left/right.
	void Turn(float Value);

	// Mouse vertical axis -> tilt the camera up/down.
	void LookUp(float Value);

	// Server RPC: validate the request, then confirm it on screen.
	// (UFUNCTION(Server) = when a client calls this, the body actually runs
	// on the SERVER, with the arguments shipped over the network.)
	UFUNCTION(Server, Reliable)
	void ServerInteract(AActor* TargetNPC);

	// The NPC we can currently interact with. A weak pointer because the
	// NPC could be destroyed while we're standing next to it.
	TWeakObjectPtr<ANPC> CurrentInteractTarget;
};
