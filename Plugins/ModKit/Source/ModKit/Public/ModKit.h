// (C) Xrisofor

#pragma once

#include "CoreMinimal.h"
#include "AssetData.h"
#include "Styling/SlateBrush.h"
#include "Engine/Blueprint.h"
#include "ModKit.generated.h"

USTRUCT(BlueprintType)
struct FMod
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    FString Name;

    UPROPERTY(BlueprintReadWrite)
    FString FriendlyName;

    UPROPERTY(BlueprintReadWrite)
    FString Description;

    UPROPERTY(BlueprintReadWrite)
    FString Author;

    UPROPERTY(BlueprintReadWrite)
    FString Version;

    UPROPERTY(BlueprintReadWrite)
    bool bIsBetaVersion = false;

    UPROPERTY(BlueprintReadWrite)
    FSlateBrush IconBrush;
    
    bool IsValid() const { return !Name.IsEmpty(); }
};

USTRUCT(BlueprintType)
struct FModAssetData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    FString ModName;
    
    UPROPERTY(BlueprintReadWrite)
    FAssetData AssetData;

    bool IsValid() const { return AssetData.IsValid(); }
    
    operator const FAssetData&() const { return AssetData; }
    const FAssetData* operator ->() const { return &AssetData; }
    FAssetData* operator ->() { return &AssetData; }
};

UENUM(BlueprintType)
enum class EModScanResult : uint8 {
    Success,
    Failed
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnModsScanProgress, int32, Progress, int32, Total, const FMod&, CurrentMod);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnModsScanCompleted, EModScanResult, Result);

class USteamWorkshop;

UCLASS(meta = (DisplayName = "Mod Kit Subsystem"))
class MODKIT_API UModKit : public UGameInstanceSubsystem
{
    GENERATED_BODY()

#pragma region Find Mods
public:
    // Запускает сканирование модов. Поддерживает синхронный и асинхронный режимы, а также поиск модов в Steam Workshop
    // Starts mod scanning. Supports synchronous and asynchronous modes, as well as scanning Steam Workshop mods
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    void FindMods(bool bSync = true, bool bSteamWorkshop = false);
    
    // Вызывается после обработки очередного найденного мода. Передаёт количество обработанных модов, общее количество и данные текущего мода
    // Called after each discovered mod is processed. Provides the number of processed mods, the total number of mods, and the current mod's data
    UPROPERTY(BlueprintAssignable, Category = "Mod Kit")
    FOnModsScanProgress OnModsScanProgress;
    
    // Вызывается после завершения сканирования модов и передаёт результат операции
    // Called when mod scanning is completed and provides the scan result
    UPROPERTY(BlueprintAssignable, Category = "Mod Kit")
    FOnModsScanCompleted OnModsScanCompleted;
    
private:
    bool bIsScanning = false;
    bool bIsSync = false;
    
    // Прогресс асинхронного сканирования
    int32 TotalModsCount = 0;
    int32 CurrentScannedCount = 0;
    TArray<FString> ModFoldersQueue;

    TSharedPtr<class IPlugin> GetModPlugin(const FString& Path) const;
    void ProcessNextMod();
    void FinishScan(EModScanResult Result);
#pragma endregion
    
#pragma region Mods
public:
    // Возвращает путь к директории Mods. На Android и iOS используется директория сохранений проекта
    // Returns the path to the Mods directory. On Android and iOS, the project's Saved directory is used
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    FString GetModsDirectory() const;
    
    // Возвращает список модов, обнаруженных при последнем сканировании
    // Returns the list of mods discovered during the last scan
    UFUNCTION(BlueprintPure, Category = "Mod Kit")
    const TArray<FMod>& GetAllMods() const { return AllMods; }
    
    // Находит мод по внутреннему имени (Name)
    // Finds a mod by its internal name (Name)
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    FMod GetMod(const FString& ModName) const;
    
    static TArray<TSharedRef<class IPlugin>> GetDiscoveredModPlugins();
    static FString GetModIconPath(const TSharedRef<class IPlugin>& Plugin);
    
private:
    // Список всех найденных модов
    UPROPERTY()
    TArray<FMod> AllMods;
    
    // Список всех найденных ассетов в модах
    UPROPERTY()
    TArray<FModAssetData> AllModAssets;
    
    // Карта активных слотов
    UPROPERTY()
    TMap<FName, FModAssetData> ActiveSlots;
#pragma endregion
    
#pragma region Assets
public:
    // Ищет ассеты по имени мода и классу. Если имя мода не указано, поиск выполняется среди всех модов
    // Searches for assets by mod name and class. If no mod name is specified, all mods are searched
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    TArray<FModAssetData> GetAssets(const FString& ModName, TSubclassOf<UObject> FilterClass);
    
    // Возвращает ассеты всех найденных модов с учётом фильтра по классу
    // Returns assets from all discovered mods, filtered by class
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    TArray<FModAssetData> GetAllAssets(TSubclassOf<UObject> FilterClass) { return GetAssets(TEXT(""), FilterClass); };
    
    // Проверяет, принадлежит ли ассет указанному моду
    // Checks whether the asset belongs to the specified mod
    UFUNCTION(BlueprintPure, Category = "Mod Kit")
    bool IsAssetFromMod(const FAssetData& Asset, const FString& ModName) const;
    
    // Загружает класс Blueprint из ассета, если он соответствует указанному классу или наследуется от него
    // Loads the Blueprint class from the asset if it matches or derives from the specified class
    UFUNCTION(BlueprintCallable, Category = "Mod Kit", meta = (DeterminesOutputType = "ExpectedClass"))
    UClass* LoadAssetClass(const FModAssetData& Asset, TSubclassOf<UObject> ExpectedClass);
    
    // Загружает объект из ассета, если он соответствует указанному классу
    // Loads the object from the asset if it matches the specified class
    UFUNCTION(BlueprintCallable, Category = "Mod Kit", meta = (DeterminesOutputType = "ExpectedClass"))
    UObject* LoadAssetObject(const FModAssetData& Asset, TSubclassOf<UObject> ExpectedClass);
    
    // Назначает ассет активным для указанного слота. Если ассет невалиден, слот очищается
    // Assigns the asset to the specified active slot. If the asset is invalid, the slot is cleared
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    void SetActiveAsset(FName Slot, const FModAssetData& Asset);
    
    // Получает активный ассет из указанного слота
    // Retrieves the active asset from the specified slot
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    bool GetActiveAsset(FName Slot, FModAssetData& OutAsset);
    
    // Проверяет, содержит ли указанный слот валидный активный ассет
    // Checks whether the specified slot contains a valid active asset
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    bool HasActiveAsset(FName Slot) const;
    
    // Очищает указанный слот активного ассета
    // Clears the specified active asset slot
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    void ClearActiveAsset(FName Slot);
    
private:
    bool DoesAssetMatchClass(const FAssetData& Asset, UClass* Class) const;
    bool DoesAssetMatchClass(const FAssetData& Asset, UClass* Class, const TSet<FName>& DerivedClassNames) const;
#pragma endregion
    
#pragma region Steam Workshop
public:
    // Возвращает объект Steam Workshop, создавая его при первом обращении
    // Returns the Steam Workshop object, creating it on first access
    UFUNCTION(BlueprintPure, Category = "Mod Kit")
    USteamWorkshop* GetSteamWorkshop();
    
private:
    UPROPERTY()
    USteamWorkshop* SteamWorkshop = nullptr;
#pragma endregion
};
