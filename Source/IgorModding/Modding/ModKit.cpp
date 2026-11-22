// (C) Xrisofor

#include "ModKit.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Interfaces/IPluginManager.h"
#include "Logging/LogMacros.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "TimerManager.h"
#include "Brushes/SlateNoResource.h"
#include "Engine/BlueprintGeneratedClass.h"

DEFINE_LOG_CATEGORY_STATIC(LogModKit, Log, All);

void UModKit::FindMods(bool bSync)
{
    if (bIsScanning)
    {
        UE_LOG(LogModKit, Display, TEXT("Another scan attempt was made"));
        return;
    }
    
    UE_LOG(LogModKit, Display, TEXT("Finding mods..."));
    bIsScanning = true;
    bIsSync = bSync;
    
    AllMods.Empty();
    AllModMaps.Empty();
    AllModNeighbors.Empty();
    
    FString TargetDir = GetModsDirectory();
    if (!IFileManager::Get().DirectoryExists(*TargetDir))
    {
        IFileManager::Get().MakeDirectory(*TargetDir, true);
        FinishScan(EModScanResult::Success);
        return;
    }

    IFileManager::Get().FindFiles(ModFoldersQueue, *(TargetDir / TEXT("*")), false, true);
    
    // Sync
    if (bSync)
    {
        while (ModFoldersQueue.Num() > 0)
            ProcessNextMod();
        
        FinishScan(EModScanResult::Success);
        return;
    }
    
    // Async
    if (ModFoldersQueue.Num() > 0)
        ProcessNextMod();
    else
        FinishScan(EModScanResult::Success);
}

FMod UModKit::FindMod(const FString& ModName) const
{
    for (const FMod& Mod : AllMods)
    {
        if (Mod.Name == ModName)
            return Mod;
    }
    return FMod();
}

FString UModKit::GetModsDirectory() const
{
#if PLATFORM_ANDROID || PLATFORM_IOS
    return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Mods"));
#else
    return FPaths::ProjectModsDir();
#endif
}

void UModKit::ProcessNextMod()
{
    if (ModFoldersQueue.Num() == 0)
    {
        FinishScan(EModScanResult::Success);
        return;
    }

    FString FolderName = ModFoldersQueue.Pop();
    TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(FolderName);

    if (!Plugin.IsValid())
    {
        if (bIsSync)
            return;
        
        if (GetWorld())
            GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UModKit::ProcessNextMod);
        else
            FinishScan(EModScanResult::Failed);
        
        return;
    }
    
    FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
    IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();
    
    FString PluginContentPath = Plugin->GetMountedAssetPath();
    if (PluginContentPath.EndsWith(TEXT("/")))
        PluginContentPath.LeftChopInline(1);
    AssetRegistry.ScanPathsSynchronous({ PluginContentPath }, true);
    
    TSet<FTopLevelAssetPath> NeighborClassNames;
    {
        const TArray<FTopLevelAssetPath> RootClasses = { ASosed::StaticClass()->GetClassPathName() };
        TSet<FTopLevelAssetPath> ExcludeClasses;
        AssetRegistry.GetDerivedClassNames(RootClasses, ExcludeClasses, NeighborClassNames);
    }
    
    FMod NewMod;
    NewMod.Name = Plugin->GetName();
    NewMod.FriendlyName = Plugin->GetDescriptor().FriendlyName;
    NewMod.Description = Plugin->GetDescriptor().Description;
    NewMod.Author = Plugin->GetDescriptor().CreatedBy;
    NewMod.Version = Plugin->GetDescriptor().VersionName;
    NewMod.bIsBetaVersion = Plugin->GetDescriptor().bIsBetaVersion;
    
    FString IconPath = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources/Icon128.png"));
    if (FPaths::FileExists(IconPath))
    {
        UTexture2D* IconTexture = UKismetRenderingLibrary::ImportFileAsTexture2D(this, IconPath);
        if (IconTexture)
        {
            IconTexture->AddToRoot();
            NewMod.IconBrush.SetResourceObject(IconTexture);
            NewMod.IconBrush.ImageSize = FVector2D(IconTexture->GetSizeX(), IconTexture->GetSizeY());
        }
        else
        {
            NewMod.IconBrush.DrawAs = ESlateBrushDrawType::NoDrawType; 
            NewMod.IconBrush.ImageSize = FVector2D(128.f, 128.f);
        }
    }
    
    AllMods.Add(NewMod);
    
    FARFilter Filter;
    Filter.PackagePaths.Add(FName(*PluginContentPath));
    Filter.bRecursivePaths = true;
    
    Filter.ClassPaths.Add(UWorld::StaticClass()->GetClassPathName());
    Filter.ClassPaths.Add(UBlueprint::StaticClass()->GetClassPathName());
    Filter.ClassPaths.Add(UBlueprintGeneratedClass::StaticClass()->GetClassPathName());

    TArray<FAssetData> ModAssets;
    AssetRegistry.GetAssets(Filter, ModAssets);

    static const FName NAME_Blueprint = FName(TEXT("Blueprint"));
    static const FName NAME_BlueprintGeneratedClass = FName(TEXT("BlueprintGeneratedClass"));
    static const FName NAME_World = FName(TEXT("World"));
    
    for (const FAssetData& Asset : ModAssets)
    {
        FString CurrentObjectPath = Asset.GetSoftObjectPath().ToString();
        FName CurrentAssetClass = Asset.AssetClassPath.GetAssetName();
        
        UE_LOG(LogModKit, Display, TEXT("Class PackagePath=%s"), *Asset.PackagePath.ToString());
        UE_LOG(LogModKit, Display, TEXT("Asset AssetName=%s, AssetClass=%s"), *Asset.AssetName.ToString(), *CurrentAssetClass.ToString());

        FString ClassTextPath = CurrentObjectPath;
        if (CurrentAssetClass == UBlueprint::StaticClass()->GetFName())
            ClassTextPath = FString::Printf(TEXT("BlueprintGeneratedClass'%s'"), *(CurrentObjectPath + TEXT("_C")));
        
        UE_LOG(LogModKit, Display, TEXT("ClassPath=%s, ClassTextPath=%s"), *CurrentObjectPath, *ClassTextPath);
        
        if (CurrentAssetClass == NAME_World)
        {
            FModData NewMap;
            static_cast<FMod&>(NewMap) = NewMod; 
            NewMap.AssetData = Asset;
            AllModMaps.Add(NewMap);
        }
        else if (CurrentAssetClass == NAME_Blueprint || CurrentAssetClass == NAME_BlueprintGeneratedClass)
        {
            const FTopLevelAssetPath GeneratedClassPath(Asset.PackageName, FName(*(Asset.AssetName.ToString() + TEXT("_C"))));
            
            if (NeighborClassNames.Contains(GeneratedClassPath))
            {
                FModData NewNeighbor;
                static_cast<FMod&>(NewNeighbor) = NewMod;
                NewNeighbor.AssetData = Asset;
                AllModNeighbors.Add(NewNeighbor);
            }
        }
    }
    
    if (!bIsSync)
    {
        if (GetWorld())
            GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UModKit::ProcessNextMod);
        else
            FinishScan(EModScanResult::Failed);
    }
}

void UModKit::FinishScan(EModScanResult Result)
{
    if (!bIsScanning)
        return;
    
    ModFoldersQueue.Empty();
    
    bIsScanning = false;
    bIsSync = false;
    OnModsScanCompleted.Broadcast(Result);
}
