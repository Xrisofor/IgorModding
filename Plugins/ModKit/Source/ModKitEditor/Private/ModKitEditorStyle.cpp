// (C) Xrisofor

#include "ModKitEditorStyle.h"
#include "Styling/SlateStyleRegistry.h"
#include "Framework/Application/SlateApplication.h"
#include "Interfaces/IPluginManager.h"

TSharedPtr< FSlateStyleSet > FModKitEditorStyle::StyleInstance = NULL;

void FModKitEditorStyle::Initialize()
{
	if (!StyleInstance.IsValid())
	{
		StyleInstance = Create();
		FSlateStyleRegistry::RegisterSlateStyle(*StyleInstance);
	}
}

void FModKitEditorStyle::Shutdown()
{
	FSlateStyleRegistry::UnRegisterSlateStyle(*StyleInstance);
	ensure(StyleInstance.IsUnique());
	StyleInstance.Reset();
}

FName FModKitEditorStyle::GetStyleSetName()
{
	static FName StyleSetName(TEXT("ModKitEditorStyle"));
	return StyleSetName;
}

#define IMAGE_BRUSH( RelativePath, ... ) FSlateImageBrush( Style->RootToContentDir( RelativePath, TEXT(".png") ), __VA_ARGS__ )

const FVector2D Icon18x16(18.0f, 16.0f);
const FVector2D Icon40x40(40.0f, 40.0f);
const FVector2D Icon80x80(80.0f, 80.0f);

TSharedRef< FSlateStyleSet > FModKitEditorStyle::Create()
{
	TSharedRef< FSlateStyleSet > Style = MakeShareable(new FSlateStyleSet("ModKitEditorStyle"));
	if (TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("ModKit")))
	{
		Style->SetContentRoot(Plugin->GetBaseDir() / TEXT("Resources"));
	}

	Style->Set("ModKitEditor.ModIcon", new IMAGE_BRUSH(TEXT("Icon128"), Icon80x80));
	
	Style->Set("ModKitEditor.CreateNewMod", new IMAGE_BRUSH(TEXT("CreateIcon_40x"), Icon40x40));
	Style->Set("ModKitEditor.PackageMod", new IMAGE_BRUSH(TEXT("PackageIcon_40x"), Icon40x40));
	Style->Set("ModKitEditor.PublicationMod", new IMAGE_BRUSH(TEXT("SteamIcon_40x"), Icon40x40));
	
	Style->Set("ModKitEditor.ModFolder", new IMAGE_BRUSH(TEXT("Folder"), Icon18x16));

	return Style;
}

#undef IMAGE_BRUSH
#undef BOX_BRUSH
#undef BORDER_BRUSH
#undef TTF_FONT
#undef OTF_FONT

void FModKitEditorStyle::ReloadTextures()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().GetRenderer()->ReloadTextureResources();
	}
}

const ISlateStyle& FModKitEditorStyle::Get()
{
	return *StyleInstance;
}
