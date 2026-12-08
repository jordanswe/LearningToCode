// NPC.h
// A placeable interactable NPC: a cube with a trigger sphere around it and
// a floating "Press E to Interact" label above it.
//
// Drag it into any level (or make a Blueprint subclass of it):
//   - InteractionRadius  : size of the trigger sphere (live debug wireframe)
//   - InteractPromptText : the words on the floating label
//   - InteractPrompt     : click this component in the Details tree and drag
//                          it in the viewport to position the label per NPC
//
// Multiplayer design:
//   - The label is shown CLIENT-SIDE, only when the LOCAL player's pawn is
//     inside the trigger (each machine decides for its own player).
//   - The server separately tracks who is inside, so pressing E can be
//     validated there (see APlayerCharacter::ServerInteract).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NPC.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UWidgetComponent;
class UDataTable;
class USkeletalMesh;
class UAnimSequenceBase;

UCLASS()
class LEARNINGTOCODE_API ANPC : public AActor
{
	GENERATED_BODY()

public:
	ANPC();

	// Radius of the interaction trigger sphere, in cm.
	// EditAnywhere = editable in the editor: on the placed actor's Details
	// panel AND in any Blueprint subclass of this class.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Interaction", meta = (ClampMin = "25.0"))
	float InteractionRadius;

	// The words shown on the floating label while a player stands in the
	// trigger. Editable per NPC — that's your per-NPC UI text.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Interaction")
	FText InteractPromptText;

	// The conversation this NPC runs when interacted with — ONE data
	// asset that controls everything: the line table, the reputation
	// greetings, and their thresholds (see DialogueConversation.h).
	// Leave None and pressing E just prints the old "interacted" message.
	// New character? Duplicate DA_CubeMerchant and point it at a new table.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Dialogue")
	TObjectPtr<class UDialogueConversation> Dialogue;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	// Runs in the EDITOR every time a property changes (and once at spawn).
	// Pushes InteractionRadius onto the sphere so the debug wireframe
	// resizes LIVE while you scrub the number.
	virtual void OnConstruction(const FTransform& Transform) override;

	// The visible body: a SKELETAL mesh (defaults to the UE5 mannequin).
	// Pick any skeletal mesh here — the IdleAnimation below loops under it.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Visual")
	TObjectPtr<class USkeletalMeshComponent> BodyMesh;

	// The idle animation that loops forever under the body (default:
	// MM_Idle from the mannequin pack). Pick any AnimSequence.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Visual")
	TSoftObjectPtr<class UAnimSequenceBase> IdleAnimation;

	// Recolors the body (the mannequin's "Color" parameter multiplies the
	// textures). Default red so the NPC is instantly told from players.
	// White = the model's own colors.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Visual")
	FLinearColor BodyTint = FLinearColor(0.8f, 0.05f, 0.05f, 1.f);

	// Which way THIS mesh points, relative to the actor's forward.
	// SKM_Manny_Simple faces +Y, so -90 turns it forward. If the model
	// ends up looking BACKWARD, set 90 instead.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Visual")
	float BodyFacingYaw = -90.f;

	// The old cube body — kept for compatibility but hidden in game while
	// the skeletal body is shown.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Visual")
	UStaticMeshComponent* CubeMesh;

	// The interaction trigger. QueryOnly collision: detects overlaps but
	// doesn't physically push the player around.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Interaction")
	USphereComponent* InteractionSphere;

	// The floating UI label. VisibleAnywhere = you can SELECT the component
	// in the Details panel's scene tree and move it around the viewport —
	// that's how you position the label per NPC. Its world position is saved
	// with the level.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|UI")
	UWidgetComponent* InteractPrompt;

private:
	// Bound to the sphere's overlap begin/end events in BeginPlay.
	UFUNCTION()
	void OnInteractionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	// SERVER-side list of pawns currently inside the trigger. The server
	// uses it to validate "press E" requests (see IsPawnOverlapping).
	TArray<TWeakObjectPtr<APawn>> OverlappingPawns;

	// True on the machine where the LOCAL player is inside the trigger —
	// drives label visibility and the billboard rotation in Tick.
	bool bPromptVisibleForLocalPlayer = false;

public:
	// Server-side check: is this pawn currently inside our trigger?
	bool IsPawnOverlapping(const APawn* Pawn) const;

	// Re-runs the begin-overlap logic for pawns already inside the sphere
	// (their BEGIN event fired before our handlers were listening).
	void SeedInteractionOverlaps();

	FTimerHandle SeedOverlapsTimer;

	// ----- Dialogue appearance (model swap + talking animation) -----
	// A dialogue row can swap the body's model/animation/tint for its
	// beat; ClearDialogueAppearance restores the defaults above.
	void SetDialogueAppearance(const TSoftObjectPtr<USkeletalMesh>& Model,
		const TSoftObjectPtr<UAnimSequenceBase>& Animation,
		const FLinearColor& Tint);

	// Back to the default body + idle + tint.
	void ClearDialogueAppearance();

private:
	// Paints the body with a tint (dynamic material instance on slot 0).
	void ApplyBodyTint(const FLinearColor& Tint);

	// The mesh the constructor loaded (restored when a dialogue ends).
	TWeakObjectPtr<USkeletalMesh> DefaultBodyMesh;
};
