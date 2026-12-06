// CompileTranslationsCommandlet.h
// The dashboard-free localization pipeline (UE 5.8 dropped the
// Localization Dashboard plugin from the base install):
//
//   Translations/<culture>.csv   (plain text — edit & translate freely)
//          │  -run=CompileTranslations
//          ▼
//   Content/Localization/Game/<culture>/Game.locres   (what the engine
//          loads automatically for that culture)
//
// CSV format, one row per string (quotes supported, first line = header):
//
//   Namespace,Key,Source,Translation
//   LearningToCode.Dialogue.CubeMerchant,Start.Text,"Well met...","Bien rencontré..."
//
// The Source column is only a reference for the translator — lookups go
// by Namespace + Key, which is why rewording the English never breaks a
// translation.
//
// Run with:
//   "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" ^
//     "D:\Unreal Projects\LearningToCode\LearningToCode.uproject" ^
//     -run=CompileTranslations -unattended -nosplash -stdout
//
// Then play in that culture:  -culture=fr   (or the SetLanguage console
// command at runtime).

#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "CompileTranslationsCommandlet.generated.h"

UCLASS()
class UCompileTranslationsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
