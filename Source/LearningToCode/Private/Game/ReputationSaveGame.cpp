// ReputationSaveGame.cpp

#include "Game/ReputationSaveGame.h"

FReputationEntry& UReputationSaveGame::FindOrAddEntry(const FString& PlayerName)
{
	for (FReputationEntry& Entry : Entries)
	{
		if (Entry.PlayerName == PlayerName)
		{
			return Entry;
		}
	}

	FReputationEntry& NewEntry = Entries.AddDefaulted_GetRef();
	NewEntry.PlayerName = PlayerName;
	return NewEntry;
}

const FReputationEntry* UReputationSaveGame::FindEntry(const FString& PlayerName) const
{
	return Entries.FindByPredicate([&PlayerName](const FReputationEntry& Entry)
	{
		return Entry.PlayerName == PlayerName;
	});
}
