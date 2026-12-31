#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FactoryTwinGameMode.generated.h"

/** Minimal GameMode configuring the operator camera controller for FactoryTwin. */
UCLASS()
class FACTORYTWIN_API AFactoryTwinGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFactoryTwinGameMode();
};
