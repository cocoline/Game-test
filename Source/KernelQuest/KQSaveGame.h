// Kernel Quest - sauvegarde
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "KQTypes.h"
#include "KQSaveGame.generated.h"

UCLASS()
class UKQSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static const TCHAR* SlotName() { return TEXT("KernelQuest"); }

	UPROPERTY()
	int32 Version = 1;

	UPROPERTY()
	FKQGameData Data;
};
