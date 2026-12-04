// (C) Xrisofor

#include "ModPluginWizardDefinition.h"
#include "ModKitModule.h"
#include "ModKitEditorStyle.h"

#include "Interfaces/IPluginManager.h"
#include "PluginDescriptor.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SBoxPanel.h"

FModPluginWizardDefinition::FModPluginWizardDefinition()
{
	PluginBaseDir = FModKitModule::GetPluginBaseDir();
	PopulateTemplatesSource();
}

FText FModPluginWizardDefinition::GetInstructions() const
{
	return FText::FromString(TEXT("Select the content you want to first create in your mod, then give your mod a name to create it."));
}

bool FModPluginWizardDefinition::GetPluginIconPath(FString& OutIconPath) const
{
	OutIconPath = PluginBaseDir / TEXT("Resources/Icon128.png");
	return true;
}

void FModPluginWizardDefinition::OnTemplateSelectionChanged(TArray<TSharedRef<FPluginTemplateDescription>> InSelectedItems, ESelectInfo::Type SelectInfo)
{
	CurrentTemplateDefinition.Reset();
	
	if (InSelectedItems.Num() > 0)
		CurrentTemplateDefinition = InSelectedItems[0];
}

TArray<TSharedPtr<FPluginTemplateDescription>> FModPluginWizardDefinition::GetSelectedTemplates() const
{
	TArray<TSharedPtr<FPluginTemplateDescription>> Selection;
	
	if (CurrentTemplateDefinition.IsValid())
		Selection.Add(CurrentTemplateDefinition);
	
	return Selection;
}

TSharedPtr<class SWidget> FModPluginWizardDefinition::GetCustomHeaderWidget()
{
	return SNew(SHorizontalBox)
	+ SHorizontalBox::Slot()
	.AutoWidth()
	[
		SNew(SImage)
		.Image(FModKitEditorStyle::Get().GetBrush("ModKitEditor.ModIcon"))
	];
}

EHostType::Type FModPluginWizardDefinition::GetPluginModuleDescriptor() const
{
	return CurrentTemplateDefinition.IsValid() ? CurrentTemplateDefinition->ModuleDescriptorType : EHostType::Runtime;
}

ELoadingPhase::Type FModPluginWizardDefinition::GetPluginLoadingPhase() const
{
	return CurrentTemplateDefinition.IsValid() ? CurrentTemplateDefinition->LoadingPhase : ELoadingPhase::Default;
}

bool FModPluginWizardDefinition::GetTemplateIconPath(TSharedRef<FPluginTemplateDescription> InTemplate, FString& OutIconPath) const
{
	const FString TemplateIcon = FPaths::Combine(InTemplate->OnDiskPath, TEXT("Resources/Icon128.png"));
	if (FPaths::FileExists(TemplateIcon))
	{
		OutIconPath = TemplateIcon;
		return true;
	}

	OutIconPath = FPaths::Combine(PluginBaseDir, TEXT("Resources/Icon128.png"));
	return true;
}

TArray<FString> FModPluginWizardDefinition::GetFoldersForSelection() const
{
	TArray<FString> SelectedFolders;
	
	if (CurrentTemplateDefinition.IsValid())
		SelectedFolders.Add(GetFolderForTemplate(CurrentTemplateDefinition.ToSharedRef()));
	
	return SelectedFolders;
}

void FModPluginWizardDefinition::PopulateTemplatesSource()
{
	const FString TemplatesDir = FPaths::Combine(PluginBaseDir, TEXT("Templates"));
	if (!FPaths::DirectoryExists(TemplatesDir))
	{
		return;
	}

	TArray<FString> SubDirs;
	IFileManager::Get().FindFiles(SubDirs, *(TemplatesDir / TEXT("*")), false, true);
	SubDirs.Sort();

	for (const FString& DirName : SubDirs)
	{
		const FString TemplatePath = TemplatesDir / DirName;
		TArray<FString> UPluginFiles;
		IFileManager::Get().FindFiles(UPluginFiles, *(TemplatePath / TEXT("*.template")), true, false);
		if (UPluginFiles.Num() == 0)
			continue;

		FPluginDescriptor Descriptor;
		FText FailReason;
		const FString DescriptorPath = TemplatePath / UPluginFiles[0];
		if (!Descriptor.Load(DescriptorPath, FailReason))
		{
			UE_LOG(LogTemp, Warning, TEXT("ModKit: failed to load template descriptor '%s': %s"), *DescriptorPath, *FailReason.ToString());
			continue;
		}

		const FText DisplayName = Descriptor.FriendlyName.IsEmpty()
			? FText::FromString(DirName)
			: FText::FromString(Descriptor.FriendlyName);
		const FText Description = FText::FromString(Descriptor.Description);

		TemplateDefinitions.Add(MakeShared<FPluginTemplateDescription>(
			DisplayName, Description, TemplatePath, Descriptor.bCanContainContent, EHostType::Runtime));
	}
}

void FModPluginWizardDefinition::PluginCreated(const FString& PluginName, bool bWasSuccessful) const
{
    if (!bWasSuccessful) return;

	if (TSharedPtr<IPlugin> NewPlugin = IPluginManager::Get().FindPlugin(PluginName))
	{
		const FString PluginBaseDirOnDisk = NewPlugin->GetBaseDir();
		
		TArray<FString> TemplateFiles;
		IFileManager::Get().FindFiles(TemplateFiles, *(PluginBaseDirOnDisk / TEXT("*.template")), true, false);
		for (const FString& FileName : TemplateFiles)
			IFileManager::Get().Delete(*(PluginBaseDirOnDisk / FileName));
		
		const FString ExpectedDescriptor = PluginName + TEXT(".uplugin");
		TArray<FString> UPluginFiles;
		IFileManager::Get().FindFiles(UPluginFiles, *(PluginBaseDirOnDisk / TEXT("*.uplugin")), true, false);
		for (const FString& FileName : UPluginFiles)
		{
			if (!FileName.Equals(ExpectedDescriptor, ESearchCase::IgnoreCase))
				IFileManager::Get().Delete(*(PluginBaseDirOnDisk / FileName));
		}
	}
    
    FString ProjectFilePath = FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath());
    FString ProjectJsonStr;
    if (!FFileHelper::LoadFileToString(ProjectJsonStr, *ProjectFilePath)) return;
    
    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ProjectJsonStr);
    if (!FJsonSerializer::Deserialize(Reader, JsonObject) || !JsonObject.IsValid()) return;
    
    if (JsonObject->HasField("AdditionalPluginDirectories"))
    {
        JsonObject->RemoveField("AdditionalPluginDirectories");
        FString OutputString;
        TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
        if (FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer))
            FFileHelper::SaveStringToFile(OutputString, *ProjectFilePath);
    }
}