#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

class FSimpleCollisionForgeModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};