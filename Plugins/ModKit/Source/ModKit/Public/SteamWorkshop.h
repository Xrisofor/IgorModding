// (C) Xrisofor

#pragma once

#include "CoreMinimal.h"
#include "Templates/UniquePtr.h"

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
THIRD_PARTY_INCLUDES_START
#if PLATFORM_WINDOWS
#pragma warning(push)
#pragma warning(disable: 4996)
#endif

#include "ThirdParty/Steamworks/Steamv151/sdk/public/steam/steam_api.h"
#include "ThirdParty/Steamworks/Steamv151/sdk/public/steam/isteamugc.h"
#include "ThirdParty/Steamworks/Steamv151/sdk/public/steam/isteamremotestorage.h"

#if PLATFORM_WINDOWS
#pragma warning(pop)
#endif
THIRD_PARTY_INCLUDES_END
#endif

#include "SteamWorkshop.generated.h"

USTRUCT(BlueprintType)
struct FModWorkshopItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Mod Kit|Workshop")
	int64 ModId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Mod Kit|Workshop")
	FString InstallPath;

	UPROPERTY(BlueprintReadOnly, Category = "Mod Kit|Workshop")
	bool bIsInstalled = false;

	UPROPERTY(BlueprintReadOnly, Category = "Mod Kit|Workshop")
	bool bIsDownloading = false;

	UPROPERTY(BlueprintReadOnly, Category = "Mod Kit|Workshop")
	bool bNeedsUpdate = false;

	bool IsValid() const { return ModId > 0; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnModWorkshopDownloadProgress, int64, ModId, float, Progress, int64, BytesDownloaded, int64, TotalBytes);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnModWorkshopDownloadCompleted, int64, ModId, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnModWorkshopSubscriptionsChanged);

UCLASS(BlueprintType)
class MODKIT_API USteamWorkshop : public UObject
{
	GENERATED_BODY()

public:
	USteamWorkshop();
	virtual void PostInitProperties() override;
	virtual void BeginDestroy() override;

#pragma region Status & Queries
	// Проверяет, доступен ли Steam Workshop на текущей платформе
	// Checks whether Steam Workshop is available on the current platform
	UFUNCTION(BlueprintPure, Category = "Mod Kit|Workshop")
	bool IsAvailable() const;
	
	// Возвращает список всех модов, на которые оформлена подписка, включая их текущее состояние загрузки и установки
	// Returns all subscribed mods, including their current download and installation states
	UFUNCTION(BlueprintCallable, Category = "Mod Kit|Workshop")
	TArray<FModWorkshopItem> GetAllSubscribedMods();
	
	// Возвращает пути к папкам установленных модов, которые не требуют обновления
	// Returns the installation paths of installed mods that do not require an update
	UFUNCTION(BlueprintCallable, Category = "Mod Kit|Workshop")
	TArray<FString> GetInstalledPaths();
#pragma endregion

#pragma region Downloading
	// Запускает загрузку или обновление мода по его Steam Workshop ID. Возвращает результат отправки запроса на загрузку
	// Starts downloading or updating a mod by its Steam Workshop ID. Returns whether the download request was successfully queued
	UFUNCTION(BlueprintCallable, Category = "Mod Kit|Workshop")
	bool DownloadMod(int64 ModId);
	
	// Проверяет все активные подписки и запускает загрузку или обновление модов, которые отсутствуют на диске или устарели
	// Checks all active subscriptions and starts downloading or updating mods that are missing or outdated
	UFUNCTION(BlueprintCallable, Category = "Mod Kit|Workshop")
	void SyncSubscriptions();

	// Вызывается при обновлении прогресса загрузки мода. Передаёт ID мода, прогресс от 0 до 1, количество загруженных байт и общий размер
	// Called when a mod's download progress is updated. Provides the mod ID, progress from 0 to 1, downloaded bytes, and total size
	UPROPERTY(BlueprintAssignable, Category = "Mod Kit|Workshop")
	FOnModWorkshopDownloadProgress OnDownloadProgress;

	// Вызывается после завершения загрузки или установки мода. Передаёт ID мода и результат операции
	// Called when a mod's download or installation is completed. Provides the mod ID and the operation result
	UPROPERTY(BlueprintAssignable, Category = "Mod Kit|Workshop")
	FOnModWorkshopDownloadCompleted OnDownloadCompleted;
	
	// Вызывается при изменении списка подписок Steam Workshop
	// Called when the Steam Workshop subscription list changes
	UPROPERTY(BlueprintAssignable, Category = "Mod Kit|Workshop")
	FOnModWorkshopSubscriptionsChanged OnSubscriptionsChanged;
	
private:
	FTimerHandle ProgressTimerHandle;
	int64 CurrentlyDownloadingModId = 0;

	void UpdateDownloadProgress();
	void StopProgressTimer();
#pragma endregion

private:
#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	void InitializeCallbacks();

	void OnItemDownloaded(DownloadItemResult_t* Callback);
	TUniquePtr<CCallback<USteamWorkshop, DownloadItemResult_t>> CallbackItemDownloaded;

	void OnItemInstalled(ItemInstalled_t* Callback);
	TUniquePtr<CCallback<USteamWorkshop, ItemInstalled_t>> CallbackItemInstalled;
	
	void OnItemSubscribed(RemoteStoragePublishedFileSubscribed_t* Callback);
	TUniquePtr<CCallback<USteamWorkshop, RemoteStoragePublishedFileSubscribed_t>> CallbackItemSubscribed;

	void OnItemUnsubscribed(RemoteStoragePublishedFileUnsubscribed_t* Callback);
	TUniquePtr<CCallback<USteamWorkshop, RemoteStoragePublishedFileUnsubscribed_t>> CallbackItemUnsubscribed;
#endif
};