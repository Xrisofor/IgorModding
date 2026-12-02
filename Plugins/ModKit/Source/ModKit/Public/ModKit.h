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
    // Выполняет поиск всех модов в папке Mods. При синхронном сканировании результат доступен сразу после вызова (возможен кратковременный фриз). При асинхронном сканировании обработка выполняется по одному моду за тик, о завершении сообщает OnModsScanCompleted
    // Searches for all mods in the Mods folder. With synchronous scanning, results are available immediately after the call (a brief freeze may occur). With asynchronous scanning, mods are processed one per tick, and completion is reported through OnModsScanCompleted
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    void FindMods(bool bSync = true, bool bSteamWorkshop = false);
    
    UPROPERTY(BlueprintAssignable, Category = "Mod Kit")
    FOnModsScanProgress OnModsScanProgress;
    
    // Делегат завершения поиска модов
    // Delegate for mod scan completion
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
    // Возвращает путь к папке mods, Android и iOS возвращают путь к папке сохранения, в которой находится Mods
    // Returns the path to the mods folder, Android and iOS return the path to the save folder where Mods is located
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    FString GetModsDirectory() const;
    
    // Возвращает все найденные моды
    // Returns all discovered mods
    UFUNCTION(BlueprintPure, Category = "Mod Kit")
    const TArray<FMod>& GetAllMods() const { return AllMods; }
    
    // Выполняет поиск мода по названию, а не по FriendlyName
    // Searches for a mod by name, not by FriendlyName
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    FMod GetMod(const FString& ModName) const;
    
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
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    TArray<FModAssetData> GetAssets(const FString& ModName, TSubclassOf<UObject> FilterClass);
    
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    TArray<FModAssetData> GetAllAssets(TSubclassOf<UObject> FilterClass) { return GetAssets(TEXT(""), FilterClass); };
    
    UFUNCTION(BlueprintPure, Category = "Mod Kit")
    bool IsAssetFromMod(const FAssetData& Asset, const FString& ModName) const;
    
    UFUNCTION(BlueprintCallable, Category = "Mod Kit", meta = (DeterminesOutputType = "ExpectedClass"))
    UClass* LoadAssetClass(const FModAssetData& Asset, TSubclassOf<UObject> ExpectedClass);
    
    UFUNCTION(BlueprintCallable, Category = "Mod Kit", meta = (DeterminesOutputType = "ExpectedClass"))
    UObject* LoadAssetObject(const FModAssetData& Asset, TSubclassOf<UObject> ExpectedClass);
    
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    void SetActiveAsset(FName Slot, const FModAssetData& Asset);
    
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    bool GetActiveAsset(FName Slot, FModAssetData& OutAsset);
    
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    bool HasActiveAsset(FName Slot) const;
    
    UFUNCTION(BlueprintCallable, Category = "Mod Kit")
    void ClearActiveAsset(FName Slot);
    
private:
    bool DoesAssetMatchClass(const FAssetData& Asset, UClass* Class) const;
    bool DoesAssetMatchClass(const FAssetData& Asset, UClass* Class, const TSet<FName>& DerivedClassNames) const;
#pragma endregion
    
#pragma region Steam Workshop
public:
    UFUNCTION(BlueprintPure, Category = "Mod Kit")
    USteamWorkshop* GetSteamWorkshop();
    
private:
    UPROPERTY()
    USteamWorkshop* SteamWorkshop = nullptr;
#pragma endregion
};
