// (C) Xrisofor

#include "ModKit.h"
#include "SteamWorkshop.h"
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

#pragma region Find Mods
void UModKit::FindMods(bool bSync, bool bSteamWorkshop)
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
    AllModAssets.Empty();

    // Стандартный поиск модов из папки Mods
    const FString TargetDir = GetModsDirectory();
    if (IFileManager::Get().DirectoryExists(*TargetDir))
        IFileManager::Get().FindFiles(ModFoldersQueue, *(TargetDir / TEXT("*")), false, true);

    // Подтягиваем моды из Steam Workshop
    if (bSteamWorkshop)
    {
        USteamWorkshop* Workshop = GetSteamWorkshop();
        if (Workshop && Workshop->IsAvailable())
        {
            TArray<FString> WorkshopPaths = Workshop->GetInstalledPaths();
            for (const FString& WPath : WorkshopPaths)
                ModFoldersQueue.Add(WPath);
        }
    }

    TotalModsCount = ModFoldersQueue.Num();
    CurrentScannedCount = 0;
    
    if (bSync)
    {
        while (ModFoldersQueue.Num() > 0)
            ProcessNextMod();
        FinishScan(EModScanResult::Success);
    }
    else
    {
        if (ModFoldersQueue.Num() > 0)
            ProcessNextMod();
        else
            FinishScan(EModScanResult::Success);
    }
}

TSharedPtr<IPlugin> UModKit::GetModPlugin(const FString& Path) const
{
    // Этот мод уже есть в системе?
    TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(Path);
    if (Plugin.IsValid())
        return Plugin;

    // Если нет, то регистрируем
    if (FPaths::DirectoryExists(Path))
    {
        TArray<FString> UPluginFiles;
        IFileManager::Get().FindFiles(UPluginFiles, *(Path / TEXT("*.uplugin")), true, false);

        if (UPluginFiles.Num() > 0)
        {
            const FString UPluginFilePath = Path / UPluginFiles[0];
            const FString PluginName = FPaths::GetBaseFilename(UPluginFiles[0]);

            // Считывание плагина, и монтируем
            if (IPluginManager::Get().AddToPluginsList(UPluginFilePath))
            {
                IPluginManager::Get().MountNewlyCreatedPlugin(PluginName);
                return IPluginManager::Get().FindPlugin(PluginName);
            }
            else
                UE_LOG(LogModKit, Warning, TEXT("AddToPluginsList failed for: %s"), *UPluginFilePath);
        }
    }

    return nullptr;
}

void UModKit::ProcessNextMod()
{
    if (ModFoldersQueue.Num() == 0)
    {
        FinishScan(EModScanResult::Success);
        return;
    }

    CurrentScannedCount++;
    const FString FolderName = ModFoldersQueue.Pop();
    const TSharedPtr<IPlugin> Plugin = GetModPlugin(FolderName);
    
    if (!Plugin.IsValid())
    {
        if (!bIsSync)
        {
            if (GetWorld())
                GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UModKit::ProcessNextMod);
            else
                FinishScan(EModScanResult::Failed);
        }
        return;
    }
    
    FMod NewMod;
    NewMod.Name = Plugin->GetName();
    NewMod.FriendlyName = Plugin->GetDescriptor().FriendlyName;
    NewMod.Description = Plugin->GetDescriptor().Description;
    NewMod.Author = Plugin->GetDescriptor().CreatedBy;
    NewMod.Version = Plugin->GetDescriptor().VersionName;
    NewMod.bIsBetaVersion = Plugin->GetDescriptor().bIsBetaVersion;

    const FString IconPath = GetModIconPath(Plugin.ToSharedRef());
    if (FPaths::FileExists(IconPath))
    {
        if (UTexture2D* IconTexture = UKismetRenderingLibrary::ImportFileAsTexture2D(this, IconPath))
        {
            NewMod.IconBrush.SetResourceObject(IconTexture);
            NewMod.IconBrush.ImageSize = FVector2D(IconTexture->GetSizeX(), IconTexture->GetSizeY());
        }
    }

    AllMods.Add(NewMod);
    
    FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
    IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

    FString PluginContentPath = Plugin->GetMountedAssetPath();
    if (PluginContentPath.EndsWith(TEXT("/")))
        PluginContentPath.LeftChopInline(1);
    AssetRegistry.ScanPathsSynchronous({ PluginContentPath }, true);
    
    FARFilter Filter;
    Filter.PackagePaths.Add(FName(*PluginContentPath));
    Filter.bRecursivePaths = true;

    TArray<FAssetData> RawAssets;
    AssetRegistry.GetAssets(Filter, RawAssets);

    for (const FAssetData& Asset : RawAssets)
    {
        FModAssetData Data;
        Data.ModName = NewMod.Name;
        Data.AssetData = Asset;
        AllModAssets.Add(Data);
    }

    OnModsScanProgress.Broadcast(CurrentScannedCount, TotalModsCount, NewMod);
    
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
    bIsScanning = false;
    bIsSync = false;
    ModFoldersQueue.Empty();
    TotalModsCount = 0;
    CurrentScannedCount = 0;
    OnModsScanCompleted.Broadcast(Result);
}
#pragma endregion

#pragma region Mods
FMod UModKit::GetMod(const FString& ModName) const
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

TArray<TSharedRef<IPlugin>> UModKit::GetDiscoveredModPlugins()
{
    TArray<TSharedRef<IPlugin>> ModPlugins;
    const FString ModsDir = FPaths::ProjectModsDir();

    // Получаем все обнаруженные плагины
    for (const TSharedRef<IPlugin>& Plugin : IPluginManager::Get().GetDiscoveredPlugins())
    {
        if (Plugin->GetBaseDir().StartsWith(ModsDir))
            ModPlugins.Add(Plugin);
    }

    return ModPlugins;
}

FString UModKit::GetModIconPath(const TSharedRef<IPlugin>& Plugin)
{
    return FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources/Icon128.png"));
}
#pragma endregion

#pragma region Assets
TArray<FModAssetData> UModKit::GetAssets(const FString& ModName, TSubclassOf<UObject> FilterClass)
{
    // Получаем класс для фильтра
    UClass* Class = FilterClass.Get();
    
    // Если класс не задан, то возвращаем все
    if (!Class || Class == UObject::StaticClass())
    {
        return AllModAssets.FilterByPredicate([&ModName](const FModAssetData& Asset){
            return ModName.IsEmpty() || Asset.ModName == ModName;
        });
    }
    
    // Если это не карта, список собирается
    TSet<FName> DerivedClassNames;
    if (Class != UWorld::StaticClass())
    {
        FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
        AssetRegistryModule.Get().GetDerivedClassNames({ Class->GetFName() }, TSet<FName>(), DerivedClassNames);
    }
    
    return AllModAssets.FilterByPredicate([this, &ModName, Class, &DerivedClassNames](const FModAssetData& Asset){
        if (!ModName.IsEmpty() && Asset.ModName != ModName)
            return false;

        return DoesAssetMatchClass(Asset.AssetData, Class, DerivedClassNames);
    });
}

bool UModKit::IsAssetFromMod(const FAssetData& Asset, const FString& ModName) const
{
    // Ищем все ассеты, после проверяем имя мода, а так же сам ассет (с помощью имени пакета)
    for (const FModAssetData& ModAsset : AllModAssets)
    {
        if (ModAsset.ModName == ModName && ModAsset->PackageName == Asset.PackageName)
            return true;
    }
    
    return false;
}

UClass* UModKit::LoadAssetClass(const FModAssetData& Asset, TSubclassOf<UObject> ExpectedClass)
{
    if (!Asset.IsValid())
        return nullptr;
    
    // Ищем ассет по указанному UObject и пытаемся его загрузить
    FString GeneratedClassPath;
    if (Asset->GetTagValue(FBlueprintTags::GeneratedClassPath, GeneratedClassPath))
    {
        FSoftObjectPath SoftPath(GeneratedClassPath);
        UClass* LoadedClass = Cast<UClass>(SoftPath.TryLoad());

        if (LoadedClass && (!ExpectedClass || LoadedClass->IsChildOf(ExpectedClass)))
            return LoadedClass;
    }
    
    return nullptr;
}

UObject* UModKit::LoadAssetObject(const FModAssetData& Asset, TSubclassOf<UObject> ExpectedClass)
{
    if (!Asset.IsValid())
        return nullptr;
    
    // Ищем ассет по указанному UObject и пытаемся его загрузить
    UObject* LoadedObject = Asset->GetAsset();
    if (LoadedObject && (!ExpectedClass || LoadedObject->IsA(ExpectedClass)))
        return LoadedObject;
    
    return nullptr;
}

void UModKit::SetActiveAsset(FName Slot, const FModAssetData& Asset)
{
    // Добавляем новый ассет, если вдруг он не валидны, то удаляем
    // На случай, если мы меняем Sosed, и он не валидный больше
    if (Asset.IsValid())
        ActiveSlots.FindOrAdd(Slot) = Asset;
    else 
        ActiveSlots.Remove(Slot);
}

bool UModKit::GetActiveAsset(FName Slot, FModAssetData& OutAsset)
{
    // Поиск ассета по имени слота
    if (const FModAssetData* Asset = ActiveSlots.Find(Slot))
    {
        OutAsset = *Asset;
        return true;
    }
    
    return false;
}

bool UModKit::HasActiveAsset(FName Slot) const
{
    const FModAssetData* Asset = ActiveSlots.Find(Slot);
    return Asset != nullptr && Asset->IsValid();
}

void UModKit::ClearActiveAsset(FName Slot)
{
    if (ActiveSlots.Contains(Slot))
        ActiveSlots.Remove(Slot);
}

bool UModKit::DoesAssetMatchClass(const FAssetData& Asset, UClass* Class) const
{
    // Класс не задан
    if (!Class)
        return false;
    
    // Если это не карта, список собирается
    TSet<FName> DerivedClassNames;
    if (Class != UWorld::StaticClass())
    {
        FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
        AssetRegistryModule.Get().GetDerivedClassNames({ Class->GetFName() }, TSet<FName>(), DerivedClassNames);
    }

    return DoesAssetMatchClass(Asset, Class, DerivedClassNames);
}

bool UModKit::DoesAssetMatchClass(const FAssetData& Asset, UClass* Class, const TSet<FName>& DerivedClassNames) const
{
    // Класс не задан
    if (!Class)
        return false;
    
    const FName AssetClassName = Asset.AssetClass;
    
    // Это карта?
    if (Class == UWorld::StaticClass())
    {
        static const FName NAME_World(TEXT("World"));
        return AssetClassName == NAME_World;
    }
    
    // Это блюпринт?
    static const FName NAME_Blueprint(TEXT("Blueprint"));
    static const FName NAME_BlueprintGeneratedClass(TEXT("BlueprintGeneratedClass"));

    if (AssetClassName == NAME_Blueprint || AssetClassName == NAME_BlueprintGeneratedClass)
    {
        const FName GeneratedClassName(*(Asset.AssetName.ToString() + TEXT("_C")));
        return DerivedClassNames.Contains(GeneratedClassName);
    }
    
    // Это что-то другое?
    return DerivedClassNames.Contains(AssetClassName) || AssetClassName == Class->GetFName();
}
#pragma endregion

#pragma region Steam Workshop
USteamWorkshop* UModKit::GetSteamWorkshop()
{
    if (!SteamWorkshop)
        SteamWorkshop = NewObject<USteamWorkshop>(this);

    return SteamWorkshop;
}
#pragma endregion