// (C) Xrisofor

#include "ModKitModule.h"
#include "Interfaces/IPluginManager.h"

void FModKitModule::StartupModule()
{
}

void FModKitModule::ShutdownModule()
{
}

FString FModKitModule::GetPluginBaseDir()
{
	if (TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("ModKit")))
		return Plugin->GetBaseDir();
	
	return FString();
}

IMPLEMENT_MODULE(FModKitModule, ModKit)