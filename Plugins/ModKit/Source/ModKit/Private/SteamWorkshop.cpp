// (C) Xrisofor

#include "SteamWorkshop.h"
#include "Logging/LogMacros.h"
#include "TimerManager.h"
#include "Engine/World.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogModKitWorkshop, Log, All);

#pragma region Init
USteamWorkshop::USteamWorkshop()
{
}

void USteamWorkshop::PostInitProperties()
{
	Super::PostInitProperties();

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	// Не трогаем Steam API при создании CDO на старте движка
	if (!HasAnyFlags(RF_ClassDefaultObject) && IsAvailable())
		InitializeCallbacks();
#endif
}

void USteamWorkshop::BeginDestroy()
{
	// Остановка таймера прогресса скачивания
	StopProgressTimer();

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	// Остановка всех каллбеков
	CallbackItemDownloaded.Reset();
	CallbackItemInstalled.Reset();
	CallbackItemSubscribed.Reset();
	CallbackItemUnsubscribed.Reset();
#endif

	Super::BeginDestroy();
}

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
void USteamWorkshop::InitializeCallbacks()
{
	// Создания каллбеков на скачивание, установку, подписку и отписку Steam UGC
	if (!CallbackItemDownloaded.IsValid())
		CallbackItemDownloaded = MakeUnique<CCallback<USteamWorkshop, DownloadItemResult_t>>(this, &USteamWorkshop::OnItemDownloaded);
	if (!CallbackItemInstalled.IsValid())
		CallbackItemInstalled = MakeUnique<CCallback<USteamWorkshop, ItemInstalled_t>>(this, &USteamWorkshop::OnItemInstalled);
	if (!CallbackItemSubscribed.IsValid())
		CallbackItemSubscribed = MakeUnique<CCallback<USteamWorkshop, RemoteStoragePublishedFileSubscribed_t>>(this, &USteamWorkshop::OnItemSubscribed);
	if (!CallbackItemUnsubscribed.IsValid())
		CallbackItemUnsubscribed = MakeUnique<CCallback<USteamWorkshop, RemoteStoragePublishedFileUnsubscribed_t>>(this, &USteamWorkshop::OnItemUnsubscribed);
}
#endif
#pragma endregion

#pragma region Status & Queries
bool USteamWorkshop::IsAvailable() const
{
#if PLATFORM_WINDOWS
#if PLATFORM_64BITS
	if (GetModuleHandleW(TEXT("steam_api64.dll")) == nullptr)
#else
	if (GetModuleHandleW(TEXT("steam_api.dll")) == nullptr)
#endif
	{
		return false;
	}
#endif

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	return SteamAPI_IsSteamRunning() && (SteamUGC() != nullptr);
#else
	return false;
#endif
}

TArray<FModWorkshopItem> USteamWorkshop::GetAllSubscribedMods()
{
	TArray<FModWorkshopItem> Result;

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	if (!IsAvailable()) return Result;

	// Получаем кол-во всех подписанных предметов
	const uint32 NumSubscribed = SteamUGC()->GetNumSubscribedItems();
	if (NumSubscribed == 0) return Result;

	// Получаем все подписанные предметы
	TArray<PublishedFileId_t> SubscribedIds;
	SubscribedIds.SetNum(NumSubscribed);
	SteamUGC()->GetSubscribedItems(SubscribedIds.GetData(), NumSubscribed);

	for (PublishedFileId_t ItemId : SubscribedIds)
	{
		// Получаем текущее состояние предмета
		const uint32 ItemState = SteamUGC()->GetItemState(ItemId);

		FModWorkshopItem Item;
		Item.ModId = static_cast<int64>(ItemId);
		Item.bIsInstalled = (ItemState & k_EItemStateInstalled) != 0;
		Item.bIsDownloading = (ItemState & k_EItemStateDownloading) != 0;
		Item.bNeedsUpdate = (ItemState & k_EItemStateNeedsUpdate) != 0;

		if (Item.bIsInstalled)
		{
			uint64 SizeOnDisk = 0;
			char FolderPath[1024];
			uint32 Timestamp = 0;

			// Установлен ли предмет, если да, то возвращаем путь до папки
			if (SteamUGC()->GetItemInstallInfo(ItemId, &SizeOnDisk, FolderPath, sizeof(FolderPath), &Timestamp))
				Item.InstallPath = UTF8_TO_TCHAR(FolderPath);
		}

		Result.Add(Item);
	}
#endif

	return Result;
}

TArray<FString> USteamWorkshop::GetInstalledPaths()
{
	TArray<FString> Paths;

#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	if (!IsAvailable()) return Paths;

	// Получаем кол-во всех подписанных предметов
	const uint32 NumSubscribed = SteamUGC()->GetNumSubscribedItems();
	if (NumSubscribed == 0) return Paths;

	// Получаем все подписанные предметы
	TArray<PublishedFileId_t> SubscribedIds;
	SubscribedIds.SetNum(NumSubscribed);
	SteamUGC()->GetSubscribedItems(SubscribedIds.GetData(), NumSubscribed);

	for (PublishedFileId_t ItemId : SubscribedIds)
	{
		// Получаем текущее состояние предмета
		const uint32 ItemState = SteamUGC()->GetItemState(ItemId);

		if ((ItemState & k_EItemStateInstalled) && !(ItemState & k_EItemStateNeedsUpdate))
		{
			uint64 SizeOnDisk = 0;
			char FolderPath[1024];
			uint32 Timestamp = 0;

			// Установлен ли предмет, если да, то возвращаем путь до папки
			if (SteamUGC()->GetItemInstallInfo(ItemId, &SizeOnDisk, FolderPath, sizeof(FolderPath), &Timestamp))
				Paths.Add(UTF8_TO_TCHAR(FolderPath));
		}
	}
#endif

	return Paths;
}
#pragma endregion

#pragma region Downloading
bool USteamWorkshop::DownloadMod(int64 ModId)
{
#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	if (!IsAvailable())
	{
		UE_LOG(LogModKitWorkshop, Warning, TEXT("Cannot download mod %lld: Steam is not running!"), ModId);
		return false;
	}

	// Ещё раз подписываемся на каллбеки, если вдруг какой-то будет не валидным
	InitializeCallbacks();

	// Начинаем скачивание, преобразуя ModId в PublishedFileId
	const PublishedFileId_t SteamId = static_cast<PublishedFileId_t>(ModId);
	const bool bStarted = SteamUGC()->DownloadItem(SteamId, true);

	if (bStarted)
	{
		UE_LOG(LogModKitWorkshop, Log, TEXT("Download successfully queued for mod: %lld"), ModId);
		CurrentlyDownloadingModId = ModId;

		// Запускаем таймер на обновление прогресса установки
		if (UObject* Outer = GetOuter())
		{
			if (UWorld* World = Outer->GetWorld())
			{
				World->GetTimerManager().SetTimer(
					ProgressTimerHandle, 
					this, 
					&USteamWorkshop::UpdateDownloadProgress, 
					0.1f, 
					true
				);
			}
		}
	}
	else
	{
		UE_LOG(LogModKitWorkshop, Warning, TEXT("Steam failed to queue download for mod: %lld"), ModId);
	}

	return bStarted;
#else
	return false;
#endif
}

void USteamWorkshop::SyncSubscriptions()
{
#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	if (!IsAvailable()) return;

	InitializeCallbacks();

	// Получаем кол-во всех подписанных предметов
	const uint32 NumSubscribed = SteamUGC()->GetNumSubscribedItems();
	if (NumSubscribed == 0) return;

	// Получаем все подписанные предметы
	TArray<PublishedFileId_t> SubscribedIds;
	SubscribedIds.SetNum(NumSubscribed);
	SteamUGC()->GetSubscribedItems(SubscribedIds.GetData(), NumSubscribed);

	for (PublishedFileId_t ItemId : SubscribedIds)
	{
		// Получаем текущее состояние предмета
		const uint32 ItemState = SteamUGC()->GetItemState(ItemId);
		const bool bNeedsDownload = !(ItemState & k_EItemStateInstalled) || (ItemState & k_EItemStateNeedsUpdate);

		// Если нуждается в установке, то начинаем скачивание с высоким приоритетом 
		if (bNeedsDownload)
		{
			UE_LOG(LogModKitWorkshop, Log, TEXT("Mod %llu needs download or update. Requesting..."), ItemId);
			SteamUGC()->DownloadItem(ItemId, true);
		}
	}
#endif
}

void USteamWorkshop::UpdateDownloadProgress()
{
#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
	// Остановка таймера, если нечего нет
	if (CurrentlyDownloadingModId == 0)
	{
		StopProgressTimer();
		return;
	}

	// Получаем текущее состояние предмета
	const PublishedFileId_t ModId = static_cast<PublishedFileId_t>(CurrentlyDownloadingModId);
	const uint32 ItemState = SteamUGC()->GetItemState(ModId);
	
	const bool bIsDownloading = (ItemState & k_EItemStateDownloading) != 0;
	const bool bIsInstalled = (ItemState & k_EItemStateInstalled) != 0;

	// Мы уже скачали, и установлены, то останавливаем таймер
	if (!bIsDownloading && bIsInstalled)
	{
		const int64 FinishedId = CurrentlyDownloadingModId;
		StopProgressTimer();
		OnDownloadProgress.Broadcast(FinishedId, 1.0f, 1, 1);
		OnDownloadCompleted.Broadcast(FinishedId, true);
		return;
	}

	uint64 BytesDownloaded = 0;
	uint64 BytesTotal = 0;

	// Получаем информацию об статусе загрузки
	if (SteamUGC()->GetItemDownloadInfo(ModId, &BytesDownloaded, &BytesTotal))
	{
		if (BytesTotal > 0)
		{
			const float Progress = static_cast<float>(BytesDownloaded) / static_cast<float>(BytesTotal);
			OnDownloadProgress.Broadcast(CurrentlyDownloadingModId, Progress, BytesDownloaded, BytesTotal);
		}
	}
#endif
}

void USteamWorkshop::StopProgressTimer()
{
	CurrentlyDownloadingModId = 0;

	if (UObject* Outer = GetOuter())
	{
		if (UWorld* World = Outer->GetWorld())
			World->GetTimerManager().ClearTimer(ProgressTimerHandle);
	}
}
#pragma endregion

#pragma region Callbacks
#if PLATFORM_WINDOWS || PLATFORM_LINUX || PLATFORM_MAC
void USteamWorkshop::OnItemDownloaded(DownloadItemResult_t* Callback)
{
	if (!Callback) return;

	const int64 FinishedId = static_cast<int64>(Callback->m_nPublishedFileId);
	const bool bSuccess = (Callback->m_eResult == k_EResultOK);

	if (bSuccess)
	{
		UE_LOG(LogModKitWorkshop, Log, TEXT("Mod %lld downloaded successfully!"), FinishedId);
	}
	else
	{
		UE_LOG(LogModKitWorkshop, Error, TEXT("Failed to download mod %lld. Steam EResult: %d"), FinishedId, static_cast<int32>(Callback->m_eResult));
	}
	
	if (FinishedId == CurrentlyDownloadingModId)
		StopProgressTimer();

	OnDownloadCompleted.Broadcast(FinishedId, bSuccess);
}

void USteamWorkshop::OnItemInstalled(ItemInstalled_t* Callback)
{
	if (!Callback) return;

	const int64 InstalledId = static_cast<int64>(Callback->m_nPublishedFileId);
	UE_LOG(LogModKitWorkshop, Log, TEXT("Mod %lld installed on disk"), InstalledId);

	if (InstalledId == CurrentlyDownloadingModId)
		StopProgressTimer();

	OnDownloadCompleted.Broadcast(InstalledId, true);
}

void USteamWorkshop::OnItemSubscribed(RemoteStoragePublishedFileSubscribed_t* Callback)
{
	if (!Callback) return;
	
	UE_LOG(LogModKitWorkshop, Log, TEXT("Subscribed to mod %llu via Steam Client. Starting download..."), Callback->m_nPublishedFileId);
	SteamUGC()->DownloadItem(Callback->m_nPublishedFileId, true);
	OnSubscriptionsChanged.Broadcast();
}

void USteamWorkshop::OnItemUnsubscribed(RemoteStoragePublishedFileUnsubscribed_t* Callback)
{
	if (!Callback) return;

	UE_LOG(LogModKitWorkshop, Log, TEXT("Unsubscribed from mod %llu via Steam Client"), Callback->m_nPublishedFileId);
	OnSubscriptionsChanged.Broadcast();
}
#endif
#pragma endregion