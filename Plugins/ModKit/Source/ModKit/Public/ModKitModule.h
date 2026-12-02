// (C) Xrisofor

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class MODKIT_API FModKitModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	static FString GetPluginBaseDir();
};