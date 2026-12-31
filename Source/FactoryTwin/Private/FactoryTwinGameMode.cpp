#include "FactoryTwinGameMode.h"
#include "FactoryTwinPlayerController.h"

AFactoryTwinGameMode::AFactoryTwinGameMode()
{
	PlayerControllerClass = AFactoryTwinPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}
