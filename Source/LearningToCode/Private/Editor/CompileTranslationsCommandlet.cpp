// CompileTranslationsCommandlet.cpp
// Translations/<culture>.csv  ->  Content/Localization/Game/<culture>/Game.locres
// See CompileTranslationsCommandlet.h for the format.

#include "Editor/CompileTranslationsCommandlet.h"

#include "HAL/FileManager.h"
#include "Internationalization/TextKey.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Split one CSV line into fields. Handles "quoted, fields" and "" escapes.
static TArray<FString> ParseCsvFields(const FString& Line)
{
	TArray<FString> Fields;
	FString Current;
	bool bInQuotes = false;

	for (int32 i = 0; i < Line.Len(); ++i)
	{
		const TCHAR C = Line[i];

		if (bInQuotes)
		{
			if (C == TEXT('"'))
			{
				if (i + 1 < Line.Len() && Line[i + 1] == TEXT('"'))
				{
					Current += TEXT('"'); // doubled quote = literal quote
					++i;
				}
				else
				{
					bInQuotes = false;
				}
			}
			else
			{
				Current += C;
			}
		}
		else if (C == TEXT('"'))
		{
			bInQuotes = true;
		}
		else if (C == TEXT(','))
		{
			Fields.Add(Current);
			Current.Empty();
		}
		else
		{
			Current += C;
		}
	}

	Fields.Add(Current);
	return Fields;
}

// Compile one culture's CSV into a .locres the engine can load.
static int32 CompileCultureCsv(const FString& CsvPath, const FString& Culture)
{
	FString FileContents;
	if (!FFileHelper::LoadFileToString(FileContents, *CsvPath))
	{
		UE_LOG(LogTemp, Error, TEXT("CompileTranslations: could not read %s"), *CsvPath);
		return -1;
	}

	// Strip a UTF-8 BOM if the editor that saved the CSV added one.
	if (FileContents.StartsWith(TEXT("\xFEFF")))
	{
		FileContents = FileContents.Mid(1);
	}

	// The engine loads <Content>/Localization/Game/<culture>/Game.locres —
	// the FOLDER name becomes the locres "target" name, so the file must
	// be named after its folder.
	const FString LocResPath = FPaths::ProjectContentDir()
		/ TEXT("Localization/Game") / Culture / TEXT("Game.locres");

	FTextLocalizationResource Resource;
	int32 Added = 0, Skipped = 0;

	TArray<FString> Lines;
	FileContents.ParseIntoArrayLines(Lines);

	for (const FString& Line : Lines)
	{
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#")))
		{
			continue; // blank line or comment
		}

		const TArray<FString> Fields = ParseCsvFields(Line);

		// Header row: skip it wherever it appears.
		if (Fields.Num() >= 2 && Fields[1].Equals(TEXT("Key"), ESearchCase::IgnoreCase))
		{
			continue;
		}

		if (Fields.Num() < 4 || Fields[0].IsEmpty() || Fields[1].IsEmpty())
		{
			++Skipped;
			continue;
		}

		if (Fields[3].IsEmpty())
		{
			continue; // untranslated rows just fall back to the source text
		}

		Resource.AddEntry(
			FTextKey(*Fields[0]), FTextKey(*Fields[1]),
			Fields[2], Fields[3], /*Priority=*/0,
			FTextKey(*LocResPath));
		++Added;
	}

	if (Added == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("CompileTranslations: %s had no usable rows."), *CsvPath);
		return 0;
	}

	TUniquePtr<FArchive> Ar(IFileManager::Get().CreateFileWriter(*LocResPath));
	if (!Ar)
	{
		UE_LOG(LogTemp, Error, TEXT("CompileTranslations: could not write %s"), *LocResPath);
		return -1;
	}

	if (!Resource.SaveToArchive(*Ar, FTextKey(*LocResPath)))
	{
		UE_LOG(LogTemp, Error, TEXT("CompileTranslations: failed to serialize %s"), *LocResPath);
		return -1;
	}
	Ar->Close();

	UE_LOG(LogTemp, Display, TEXT("CompileTranslations: %s -> %s (%d strings, %d skipped)."),
		*CsvPath, *LocResPath, Added, Skipped);

	return Added;
}

int32 UCompileTranslationsCommandlet::Main(const FString& Params)
{
	Super::Main(Params);

	const FString TranslationsDir = FPaths::ProjectDir() / TEXT("Translations");

	TArray<FString> CsvFiles;
	IFileManager::Get().FindFiles(CsvFiles, *(TranslationsDir / TEXT("*.csv")), true, false);

	if (CsvFiles.IsEmpty())
	{
		UE_LOG(LogTemp, Display, TEXT("CompileTranslations: no CSVs found in %s — nothing to do."), *TranslationsDir);
		return 0;
	}

	int32 Failures = 0;
	for (const FString& CsvFile : CsvFiles)
	{
		const FString Culture = FPaths::GetBaseFilename(CsvFile); // fr.csv -> "fr"
		if (CompileCultureCsv(TranslationsDir / CsvFile, Culture) < 0)
		{
			++Failures;
		}
	}

	return Failures == 0 ? 0 : 1;
}
