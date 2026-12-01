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
class IGORMODDING_API USteamWorkshop : public UObject
{
	GENERATED_BODY()

public:
	USteamWorkshop();
	virtual void BeginDestroy() override;

#pragma region Status & Queries
	UFUNCTION(BlueprintPure, Category = "Mod Kit|Workshop")
	bool IsAvailable() const;
	
	UFUNCTION(BlueprintCallable, Category = "Mod Kit|Workshop")
	TArray<FModWorkshopItem> GetAllSubscribedMods();
	
	UFUNCTION(BlueprintCallable, Category = "Mod Kit|Workshop")
	TArray<FString> GetInstalledPaths();
#pragma endregion

#pragma region Downloading
	UFUNCTION(BlueprintCallable, Category = "Mod Kit|Workshop")
	bool DownloadMod(int64 ModId);
	
	UFUNCTION(BlueprintCallable, Category = "Mod Kit|Workshop")
	void SyncSubscriptions();

	UPROPERTY(BlueprintAssignable, Category = "Mod Kit|Workshop")
	FOnModWorkshopDownloadProgress OnDownloadProgress;

	UPROPERTY(BlueprintAssignable, Category = "Mod Kit|Workshop")
	FOnModWorkshopDownloadCompleted OnDownloadCompleted;
	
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