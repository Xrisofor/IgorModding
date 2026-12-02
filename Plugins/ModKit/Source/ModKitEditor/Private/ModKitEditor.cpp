// (C) Xrisofor

#include "ModKitEditor.h"

#include "ModKit.h"
#include "ModKitEditorStyle.h"
#include "ModPluginWizardDefinition.h"
#include "ModMetadataObject.h"
#include "ModPackageHandler.h"
#include "ModPublishHandler.h"

#include "PropertyEditorModule.h"
#include "IDetailsView.h"
#include "PlatformInfo.h"
#include "Interfaces/IProjectManager.h"
#include "ProjectDescriptor.h"

#include "IPluginBrowser.h"
#include "ISourceControlOperation.h"
#include "SourceControlOperations.h"
#include "ISourceControlProvider.h"
#include "ISourceControlModule.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "UObject/ObjectRedirector.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Widgets/Notifications/SNotificationList.h"

#include "ToolMenus.h"
#include "Framework/Application/SlateApplication.h"
#include "Interfaces/IPluginManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/MessageDialog.h"

#include "Widgets/SWindow.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"

#include "EditorStyleSet.h"
#define DEFAULT_EDITOR_STYLE FEditorStyle
#define GET_EDITOR_STYLE_NAME FEditorStyle::GetStyleSetName()

#define LOCTEXT_NAMESPACE "FModKitEditorModule"

#pragma region Startup & Shutdown Module | Register Menus
void FModKitEditorModule::StartupModule()
{
	FModKitEditorStyle::Initialize();

	// Запускаем Steam с помощью steam_appid.txt. Если этого не нужно, просто закомментировать (пока-что)
	FString AppId;
	if (GConfig->GetString(TEXT("OnlineSubsystemSteam"), TEXT("SteamDevAppId"), AppId, GEngineIni) && !AppId.IsEmpty())
		FFileHelper::SaveStringToFile(AppId, *GetSteamAppIdPath());

	UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FModKitEditorModule::RegisterMenus));

	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(HelloNeighborCreateNewModTabName,
		FOnSpawnTab::CreateRaw(this, &FModKitEditorModule::OnSpawnCreateTab))
		.SetDisplayName(LOCTEXT("CreateNewModTabTitle", "New Game Mod"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);

	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropertyModule.RegisterCustomClassLayout(
		"ModMetadataObject",
		FOnGetDetailCustomizationInstance::CreateStatic(&FModPluginMetadataCustomization::MakeInstance)
	);
	PropertyModule.NotifyCustomizationModuleChanged();
}

void FModKitEditorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);
	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(HelloNeighborCreateNewModTabName);
	FModKitEditorStyle::Shutdown();

	if (FModuleManager::Get().IsModuleLoaded("PropertyEditor"))
	{
		FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
		PropertyModule.UnregisterCustomClassLayout("ModMetadataObject");
	}
	
	SteamAPI_Shutdown();
	
	// Удаляем steam_appid.txt
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	FString Path = GetSteamAppIdPath();
    
	if (PlatformFile.FileExists(*Path))
		PlatformFile.DeleteFile(*Path);
}

void FModKitEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	UToolMenu* Toolbar = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar");
	if (Toolbar)
	{
		FToolMenuSection& Section = Toolbar->FindOrAddSection("ModKitEditor");
		
		// Создаем кнопку на тулбаре "Создать мод"
		FToolMenuEntry CreateModEntry = FToolMenuEntry::InitToolBarButton(
			"CreateModButton",
			FUIAction(FExecuteAction::CreateRaw(this, &FModKitEditorModule::CreateButtonClicked)),
			LOCTEXT("CreateModLabel", "Create Mod"),
			LOCTEXT("CreateModTooltip", "Create a new mod using templates"),
			FSlateIcon(FModKitEditorStyle::Get().GetStyleSetName(), "ModKitEditor.CreateNewMod")
		);
		Section.AddEntry(CreateModEntry);
		
		// Создаем комб. кнопку "Упаковать мод"
		FToolMenuEntry PackageEntry = FToolMenuEntry::InitComboButton(
			"PackageMenu", 
			FUIAction(),
			FOnGetContent::CreateRaw(this, &FModKitEditorModule::GenerateModMenu, false),
			LOCTEXT("PackageMod", "Package Mod"),
			LOCTEXT("PackageModTooltip", "Select a mod and platform to package"),
			FSlateIcon(FModKitEditorStyle::Get().GetStyleSetName(), "ModKitEditor.PackageMod")
		);
		Section.AddEntry(PackageEntry);
		
		// Если Steam запущен, и пользователь залогиненный
		if (SteamAPI_Init() && SteamUser()->BLoggedOn())
		{
			// Создаем комб. кнопку "Опубликовать мод"
			FToolMenuEntry PublishEntry = FToolMenuEntry::InitComboButton(
				"PublicationMenu", 
				FUIAction(),
				FOnGetContent::CreateRaw(this, &FModKitEditorModule::GenerateModMenu, true),
				LOCTEXT("PublishMod", "Upload Mod"),
				LOCTEXT("PublishModTooltip", "Upload your mods to the Workshop"),
				FSlateIcon(FModKitEditorStyle::Get().GetStyleSetName(), "ModKitEditor.PublicationMod")
			);
			
			Section.AddEntry(PublishEntry);
		}
	}
	
	UToolMenus::Get()->RefreshAllWidgets();
}
#pragma endregion 

#pragma region Generate Mod Menu & Fill Platform Sub Menu
TSharedRef<SWidget> FModKitEditorModule::GenerateModMenu(bool bIsPublishMenu)
{
	FMenuBuilder MenuBuilder(true, nullptr);
	TArray<TSharedRef<IPlugin>> AllMods = UModKit::GetDiscoveredModPlugins();

	if (AllMods.Num() == 0)
	{
		MenuBuilder.AddMenuEntry(LOCTEXT("NoModsFound", "No mods found"), FText::GetEmpty(), FSlateIcon(), FUIAction());
		return MenuBuilder.MakeWidget();
	}

	for (const TSharedRef<IPlugin>& ModPlugin : AllMods)
	{
		const FString& ModName = ModPlugin->GetName();
		MenuBuilder.AddSubMenu(
			FText::FromString(ModName),
			FText::Format(LOCTEXT("ModSubMenuT", "Options for {0}"), FText::FromString(ModName)),
			FNewMenuDelegate::CreateRaw(this, &FModKitEditorModule::FillPlatformSubMenu, ModPlugin, bIsPublishMenu),
			false,
			FSlateIcon(FModKitEditorStyle::Get().GetStyleSetName(), "ModKitEditor.ModFolder")
		);
	}

	return MenuBuilder.MakeWidget();
}

void FModKitEditorModule::FillPlatformSubMenu(FMenuBuilder& MenuBuilder, TSharedRef<IPlugin> ModPlugin, bool bIsPublishMenu)
{
	const FString ModName = ModPlugin->GetName();
	const FProjectDescriptor* Project = IProjectManager::Get().GetCurrentProject();
	const bool bAllPlatforms = !Project || Project->TargetPlatforms.Num() == 0;

	for (const PlatformInfo::FPlatformInfo& Info : PlatformInfo::GetPlatformInfoArray())
	{
		if (Info.PlatformInfoName != Info.VanillaPlatformName) continue;

		if (Info.PlatformType != EBuildTargetType::Game) continue;
		if (!Info.bEnabledForUse) continue;
		if (Info.SDKStatus != PlatformInfo::EPlatformSDKStatus::Installed) continue;

		if (!bAllPlatforms && !Project->TargetPlatforms.Contains(Info.TargetPlatformName)) continue;

		const FString UatName = Info.UBTTargetId.ToString();

		if (bIsPublishMenu && UatName == TEXT("Android")) continue;

		FText Label = Info.DisplayName;
		FText Tooltip = FText::Format(LOCTEXT("BuildForPlatform", "Build for {0}"), Info.DisplayName);

		if (bIsPublishMenu)
		{
			const bool bIsPackaged = FModPackageHandler::IsModPackaged(ModName, UatName);

			Label = bIsPackaged ?
				FText::Format(LOCTEXT("UploadReady", "Upload {0}"), Info.DisplayName) :
				FText::Format(LOCTEXT("BuildAndUpload", "Build & Upload {0}"), Info.DisplayName);

			Tooltip = bIsPackaged ?
				LOCTEXT("UploadTip", "Files found for this platform. Ready to upload.") :
				LOCTEXT("BuildUploadTip", "No files found for this platform. Will build then upload.");
		}

		MenuBuilder.AddMenuEntry(
			Label, Tooltip,
			FSlateIcon(GET_EDITOR_STYLE_NAME, Info.GetIconStyleName(PlatformInfo::EPlatformIconSize::Normal)),
			FUIAction(FExecuteAction::CreateLambda([ModName, UatName, bIsPublishMenu]() {
				if (bIsPublishMenu)
					FModPublishHandler::Get().PublishMod(ModName, UatName);
				else
					FModPackageHandler::PackageMod(ModName, UatName, FString());
			}))
		);
	}

	MenuBuilder.AddMenuSeparator();

	MenuBuilder.AddMenuEntry(
		LOCTEXT("OpenInExplorer", "Open in Explorer"),
		LOCTEXT("OpenInExplorerTip", "Open the mod folder in file explorer"),
		FSlateIcon(FModKitEditorStyle::GetStyleSetName(), "ModKitEditor.ModFolder"),
		FUIAction(FExecuteAction::CreateLambda([ModPlugin]() {
			FPlatformProcess::ExploreFolder(*FPaths::ConvertRelativePathToFull(ModPlugin->GetBaseDir()));
		}))
	);

	MenuBuilder.AddMenuEntry(
		LOCTEXT("OpenPackagedFolder", "Open Packaged Folder"),
		LOCTEXT("OpenPackagedFolderTip", "Open the packaged mod output folder"),
		FSlateIcon(FModKitEditorStyle::GetStyleSetName(), "ModKitEditor.PackageMod"),
		FUIAction(
			FExecuteAction::CreateLambda([ModName]() {
				FPlatformProcess::ExploreFolder(*FPaths::ConvertRelativePathToFull(FModPackageHandler::GetPackagePath(ModName)));
			}),
			FCanExecuteAction::CreateLambda([ModName]() {
				return FPaths::DirectoryExists(FModPackageHandler::GetPackagePath(ModName));
			})
		)
	);

	MenuBuilder.AddMenuEntry(
		LOCTEXT("FixUpRedirectors", "Fix Up Redirectors"),
		LOCTEXT("FixUpRedirectorsTip", "Fix up all asset redirectors inside this mod"),
		FSlateIcon(GET_EDITOR_STYLE_NAME, "ContentBrowser.AssetActions.Duplicate"),
		FUIAction(FExecuteAction::CreateRaw(this, &FModKitEditorModule::FixUpRedirectors, ModPlugin))
	);

	MenuBuilder.AddMenuSeparator();

	MenuBuilder.AddMenuEntry(
		LOCTEXT("EditMod", "Edit Mod Properties..."),
		LOCTEXT("EditModTip", "Change name, description, author, etc."),
		FSlateIcon(FModKitEditorStyle::GetStyleSetName(), "ModKitEditor.CreateNewMod"),
		FUIAction(FExecuteAction::CreateLambda([this, ModPlugin]() {
			this->OpenModEditor(ModPlugin);
		}))
	);
}
#pragma endregion

#pragma region On Spawn Create Tab | Open Mod Editor
TSharedRef<SDockTab> FModKitEditorModule::OnSpawnCreateTab(const FSpawnTabArgs& SpawnTabArgs)
{
	TSharedPtr<IPluginWizardDefinition> WizardDefinition = MakeShareable(new FModPluginWizardDefinition());
	return IPluginBrowser::Get().SpawnPluginCreatorTab(SpawnTabArgs, WizardDefinition);
}

void FModKitEditorModule::OpenModEditor(TSharedRef<IPlugin> Plugin)
{
    UModMetadataObject* MetadataObject = NewObject<UModMetadataObject>();
	MetadataObject->TargetIconPath = UModKit::GetModIconPath(Plugin);
    MetadataObject->PopulateFromDescriptor(Plugin->GetDescriptor());
    MetadataObject->AddToRoot();

	FPropertyEditorModule& EditModule = FModuleManager::Get().GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
	TSharedRef<IDetailsView> PropertyView = EditModule.CreateDetailView(FDetailsViewArgs(false, false, false, FDetailsViewArgs::ActorsUseNameArea, true));
	PropertyView->SetObject(MetadataObject, true);

    TSharedPtr<SWindow> PropertiesWindow = SNew(SWindow)
        .SupportsMaximize(false)
        .SupportsMinimize(false)
        .SizingRule(ESizingRule::FixedSize)
        .ClientSize(FVector2D(700.0f, 575.0f))
        .Title(LOCTEXT("PluginMetadataTitle", "Mod Properties"));

    PropertiesWindow->SetContent(
		SNew(SBorder)
			.Padding(FMargin(8.0f, 8.0f))
			[
				SNew(SVerticalBox)

				+SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(5.0f, 10.0f, 5.0f, 5.0f))
				[
					SNew(STextBlock)
					.Font(DEFAULT_EDITOR_STYLE::GetFontStyle("DetailsView.CategoryFontStyle"))
					.Text(FText::FromString(Plugin->GetName()))
				]

				+ SVerticalBox::Slot()
				.Padding(5)
				[
					PropertyView
				]

				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(5)
				.HAlign(HAlign_Right)
				[
					SNew(SButton)
					.ContentPadding(FMargin(20.0f, 2.0f))
					.Text(LOCTEXT("OkButtonLabel", "Ok"))
					.OnClicked(FOnClicked::CreateRaw(this, &FModKitEditorModule::OnEditModFinished, MetadataObject, Plugin, PropertiesWindow))
				]
			]
    );

    FSlateApplication::Get().AddModalWindow(PropertiesWindow.ToSharedRef(), FGlobalTabmanager::Get()->GetRootWindow());
}

void FModKitEditorModule::FixUpRedirectors(TSharedRef<IPlugin> ModPlugin)
{
	FString MountedPath = ModPlugin->GetMountedAssetPath();
	if (MountedPath.EndsWith(TEXT("/")))
	{
		MountedPath.LeftChopInline(1);
	}

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	FARFilter Filter;
	Filter.PackagePaths.Add(FName(*MountedPath));
	Filter.bRecursivePaths = true;
	Filter.ClassNames.Add(UObjectRedirector::StaticClass()->GetFName());

	TArray<FAssetData> AssetDataList;
	AssetRegistryModule.Get().GetAssets(Filter, AssetDataList);

	TArray<UObjectRedirector*> Redirectors;
	for (const FAssetData& AssetData : AssetDataList)
	{
		if (UObjectRedirector* Redirector = Cast<UObjectRedirector>(AssetData.GetAsset()))
		{
			Redirectors.Add(Redirector);
		}
	}

	if (Redirectors.Num() > 0)
	{
		FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
		AssetToolsModule.Get().FixupReferencers(Redirectors);
	}
	else
	{
		FNotificationInfo Info(FText::Format(
			LOCTEXT("NoRedirectorsFound", "No redirectors found in {0}"),
			FText::FromString(ModPlugin->GetName())));
		Info.ExpireDuration = 4.0f;
		FSlateNotificationManager::Get().AddNotification(Info);
	}
}

FReply FModKitEditorModule::OnEditModFinished(UModMetadataObject* MetadataObject, TSharedRef<IPlugin> Plugin, TSharedPtr<SWindow> PropertiesWindow)
{
    FPluginDescriptor OldDescriptor = Plugin->GetDescriptor();
    FPluginDescriptor NewDescriptor = OldDescriptor;
	
    MetadataObject->CopyIntoDescriptor(NewDescriptor);
    MetadataObject->RemoveFromRoot();
	
    if (PropertiesWindow.IsValid())
        PropertiesWindow->RequestDestroyWindow();
	
    FString OldText;
    OldDescriptor.Write(OldText);
    FString NewText;
    NewDescriptor.Write(NewText);

    if (OldText.Compare(NewText, ESearchCase::CaseSensitive) != 0)
    {
        FString DescriptorFileName = Plugin->GetDescriptorFileName();
    	
        if (ISourceControlModule::Get().IsEnabled())
        {
            ISourceControlProvider& SourceControlProvider = ISourceControlModule::Get().GetProvider();
            TSharedPtr<ISourceControlState, ESPMode::ThreadSafe> SourceControlState = SourceControlProvider.GetState(DescriptorFileName, EStateCacheUsage::ForceUpdate);
            
            if (SourceControlState.IsValid() && SourceControlState->CanCheckout())
            {
                SourceControlProvider.Execute(ISourceControlOperation::Create<FCheckOut>(), DescriptorFileName);
            }
        }
    	
        FText FailReason;
        if (!Plugin->UpdateDescriptor(NewDescriptor, FailReason))
        {
            FMessageDialog::Open(EAppMsgType::Ok, FailReason);
        }
    }

    return FReply::Handled();
}
#pragma endregion

#undef LOCTEXT_NAMESPACE
IMPLEMENT_MODULE(FModKitEditorModule, ModKitEditor)