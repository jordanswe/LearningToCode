// ReputationHudWidget.h
// Small top-of-screen HUD showing your standing: friendly / rude counts
// and what the locals think of you. The numbers come straight from the
// replicated PlayerState, so they're always in sync with the server.
//
// Built entirely in C++ (no widget asset needed) and spawned by the
// PlayerController for the local player only.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ReputationHudWidget.generated.h"

class ALearningToCodePlayerController;
class UTextBlock;

UCLASS()
class LEARNINGTOCODE_API UReputationHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Set by the controller at creation.
	UPROPERTY(BlueprintReadWrite, Category = "Reputation")
	ALearningToCodePlayerController* OwningController = nullptr;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	// Push new numbers into the labels (only when they actually change —
	// no point re-formatting FText every frame).
	void Refresh(int32 Friendly, int32 Rude);

	UPROPERTY()
	TObjectPtr<UTextBlock> FriendlyText;

	UPROPERTY()
	TObjectPtr<UTextBlock> RudeText;

	// "Still unknown" / "Known as kind" / "Known as rude".
	UPROPERTY()
	TObjectPtr<UTextBlock> StandingText;

	// Last values we displayed.
	int32 LastFriendly = INDEX_NONE;
	int32 LastRude = INDEX_NONE;

	// Same thresholds the NPC greetings use (ANPC defaults).
	static constexpr int32 FriendlyStandingThreshold = 2;
	static constexpr int32 RudeStandingThreshold = -2;
};
