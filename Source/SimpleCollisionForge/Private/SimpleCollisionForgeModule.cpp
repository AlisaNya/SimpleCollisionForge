#include "SimpleCollisionForgeModule.h"

#include "Modules/ModuleManager.h"
#include "SCFMenus.h"
#include "SCFToolWindow.h"

// Registration only. Anything new that needs registering gets its own class with Register() / Unregister() and is added here.

void FSimpleCollisionForgeModule::StartupModule()
{
	FSCFToolWindow::Register();
	FSCFMenus::Register();
}

void FSimpleCollisionForgeModule::ShutdownModule()
{
	FSCFToolWindow::Unregister();
	FSCFMenus::Unregister();
}

IMPLEMENT_MODULE(FSimpleCollisionForgeModule, SimpleCollisionForge)

// todo : new3 

// #include "CoreMinimal.h"
// #include "Modules/ModuleManager.h"
//
// #include "SCFEditorUtils.h"
// #include "SCFSettings.h"
// #include "SCFToolWindow.h"
//
// #include "AssetRegistry/AssetData.h"
// #include "ContentBrowserMenuContexts.h"
// #include "Engine/StaticMesh.h"
// #include "ToolMenus.h"
//
// // The Static Mesh Editor toolbar button is best-effort: if this header is missing in your engine version,
// // the button is simply not compiled; the Content Browser menu and Tools menu still work.
// #if __has_include("Toolkits/AssetEditorToolkitMenuContext.h")
// 	#include "Toolkits/AssetEditorToolkit.h"
// 	#include "Toolkits/AssetEditorToolkitMenuContext.h"
// 	#define SCF_HAS_TOOLKIT_CONTEXT 1
// #else
// 	#define SCF_HAS_TOOLKIT_CONTEXT 0
// #endif
//
// DEFINE_LOG_CATEGORY_STATIC(LogSCFModule, Log, All);
//
// #define LOCTEXT_NAMESPACE "SimpleCollisionForge"
//
// class FSimpleCollisionForgeModule : public IModuleInterface
// {
// public:
// 	virtual void StartupModule() override
// 	{
// 		UE_LOG(LogSCFModule, Log, TEXT("Simple Collision Forge module loaded (build with Slate buttons)."));
// 		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FSimpleCollisionForgeModule::RegisterMenus));
//
// 		ToolWindow.RegisterTab();
// 	}
//
// 	virtual void ShutdownModule() override
// 	{
// 		if (UObjectInitialized())
// 		{
// 			UToolMenus::UnRegisterStartupCallback(this);
// 			UToolMenus::UnregisterOwner(this);
// 		}
// 		ToolWindow.UnregisterTab();
// 	}
//
// private:
// 	void RegisterMenus()
// 	{
// 		FToolMenuOwnerScoped OwnerScoped(this);
// 		UToolMenus* Menus = UToolMenus::Get();
//
// 		// Level editor: Tools menu
// 		if (UToolMenu* Tools = Menus->ExtendMenu("LevelEditor.MainMenu.Tools"))
// 		{
// 			FToolMenuSection& Section = Tools->FindOrAddSection("SimpleCollisionForge", LOCTEXT("SCFSection", "Simple Collision Forge"));
// 			Section.AddMenuEntry(
// 				"SCFOpenWindow",
// 				LOCTEXT("OpenTool", "Simple Collision Forge..."),
// 				LOCTEXT("OpenToolTip", "Build simplified box collision from a mesh's planes or from vertex markers."),
// 				FSlateIcon(),
// 				FUIAction(FExecuteAction::CreateRaw(this, &FSimpleCollisionForgeModule::OpenWindow, (UStaticMesh*)nullptr)));
// 		}
//
// 		// Content Browser: right click on a Static Mesh
// 		if (UToolMenu* CB = Menus->ExtendMenu("ContentBrowser.AssetContextMenu.StaticMesh"))
// 		{
// 			FToolMenuSection& Section = CB->FindOrAddSection("GetAssetActions");
// 			Section.AddDynamicEntry("SCFContextEntries", FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& InSection)
// 			{
// 				const UContentBrowserAssetContextMenuContext* Ctx = InSection.FindContext<UContentBrowserAssetContextMenuContext>();
// 				if (!Ctx) { return; }
// 				TArray<FAssetData> Selected = Ctx->SelectedAssets;
// 				if (Selected.Num() == 0) { return; }
//
// 				InSection.AddMenuEntry(
// 					"SCFQuickGenerate",
// 					LOCTEXT("QuickGen", "Simple Collision Forge: Generate (current settings)"),
// 					LOCTEXT("QuickGenTip", "Detect planes and add thin box collision using the settings from the tool window."),
// 					FSlateIcon(),
// 					FUIAction(FExecuteAction::CreateLambda([Selected]()
// 					{
// 						const USCFToolSettings* S = GetDefault<USCFToolSettings>();
// 						for (const FAssetData& AD : Selected)
// 						{
// 							if (UStaticMesh* Mesh = Cast<UStaticMesh>(AD.GetAsset()))
// 							{
// 								const FSCFResult R = SCFEditorUtils::GenerateAuto(Mesh, *S);
// 								SCFEditorUtils::Toast(R.Message, R.bOk);
// 							}
// 						}
// 					})));
//
// 				InSection.AddMenuEntry(
// 					"SCFOpenFromBrowser",
// 					LOCTEXT("OpenFromCB", "Simple Collision Forge: Open tool"),
// 					LOCTEXT("OpenFromCBTip", "Open the tool window with this mesh as target."),
// 					FSlateIcon(),
// 					FUIAction(FExecuteAction::CreateLambda([this, Selected]()
// 					{
// 						UStaticMesh* Mesh = Cast<UStaticMesh>(Selected[0].GetAsset());
// 						OpenWindow(Mesh);
// 					})));
// 			}));
// 		}
//
// #if SCF_HAS_TOOLKIT_CONTEXT
// 		// Static Mesh Editor toolbar (menu name taken from the engine; if it differs in your version no button appears).
// 		if (UToolMenu* TB = Menus->ExtendMenu("AssetEditor.StaticMeshEditor.ToolBar"))
// 		{
// 			FToolMenuSection& Section = TB->FindOrAddSection("SimpleCollisionForge");
// 			Section.AddDynamicEntry("SCFToolbarButton", FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& InSection)
// 			{
// 				UAssetEditorToolkitMenuContext* Ctx = InSection.FindContext<UAssetEditorToolkitMenuContext>();
// 				if (!Ctx || !Ctx->Toolkit.IsValid()) { return; }
// 				UStaticMesh* Mesh = nullptr;
// 				if (const TArray<UObject*>* Objs = Ctx->Toolkit.Pin()->GetObjectsCurrentlyBeingEdited())
// 				{
// 					for (UObject* O : *Objs)
// 					{
// 						Mesh = Cast<UStaticMesh>(O);
// 						if (Mesh) { break; }
// 					}
// 				}
// 				if (!Mesh) { return; }
// 				TWeakObjectPtr<UStaticMesh> WeakMesh(Mesh);
// 				InSection.AddEntry(FToolMenuEntry::InitToolBarButton(
// 					"SCFOpenFromMeshEditor",
// 					FUIAction(FExecuteAction::CreateLambda([this, WeakMesh]() { OpenWindow(WeakMesh.Get()); })),
// 					LOCTEXT("MeshEditorBtn", "Simple Collision Forge"),
// 					LOCTEXT("MeshEditorBtnTip", "Generate simplified box collision for this mesh."),
// 					FSlateIcon()));
// 			}));
// 		}
// #endif
// 	}
//
// 	void OpenWindow(UStaticMesh* Mesh)
// 	{
// 		ToolWindow.Open(Mesh);
// 	}
//
// 	FSCFToolWindow ToolWindow;
// };
//
// IMPLEMENT_MODULE(FSimpleCollisionForgeModule, SimpleCollisionForge)
//
// #undef LOCTEXT_NAMESPACE


// todo : new2 (with error) -> if (SelectedPreset.IsValid()) { PresetCombo->SetSelectedItem(SelectedPreset, ESelectInfo::Direct); } 

// #include "CoreMinimal.h"
// #include "Modules/ModuleManager.h"
//
// #include "SCFEditorUtils.h"
// #include "SCFSettings.h"
// #include "SCFPreviewViewport.h"
// #include "SCFPresets.h"
// #include "SCFPickMode.h"            // SCF_PICKMODE
// #include "EditorModeManager.h"       // SCF_PICKMODE
//
// #include "AssetRegistry/AssetData.h"
// #include "ContentBrowserMenuContexts.h"
// #include "Engine/StaticMesh.h"
// #include "Framework/Application/SlateApplication.h"
// #include "IDetailsView.h"
// #include "PropertyEditorModule.h"
// #include "ToolMenus.h"
// #include "Widgets/Input/SButton.h"
// #include "Widgets/Input/SComboBox.h"
// #include "Widgets/Input/SEditableTextBox.h"
// #include "Widgets/Layout/SBox.h"
// #include "Widgets/Layout/SSplitter.h"
// #include "Widgets/SBoxPanel.h"
// #include "Framework/Docking/TabManager.h"
// #include "Widgets/Docking/SDockTab.h"
// #include "Widgets/SWindow.h"
// #include "Widgets/Text/STextBlock.h"
//
// // The Static Mesh Editor toolbar button is best-effort: if this header is missing in your engine version,
// // the button is simply not compiled; the Content Browser menu and Tools menu still work.
// #if __has_include("Toolkits/AssetEditorToolkitMenuContext.h")
// 	#include "Toolkits/AssetEditorToolkit.h"
// 	#include "Toolkits/AssetEditorToolkitMenuContext.h"
// 	#define SCF_HAS_TOOLKIT_CONTEXT 1
// #else
// 	#define SCF_HAS_TOOLKIT_CONTEXT 0
// #endif
//
// DEFINE_LOG_CATEGORY_STATIC(LogSCFModule, Log, All);
//
// #define LOCTEXT_NAMESPACE "SimpleCollisionForge"
//
// class FSimpleCollisionForgeModule : public IModuleInterface
// {
// public:
// 	virtual void StartupModule() override
// 	{
// 		UE_LOG(LogSCFModule, Log, TEXT("Simple Collision Forge module loaded (build with Slate buttons)."));
// 		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FSimpleCollisionForgeModule::RegisterMenus));
//
// 		// the tool is a dockable tab: drag it onto any tab well / dock area like other editor windows
// 		FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabId, FOnSpawnTab::CreateRaw(this, &FSimpleCollisionForgeModule::SpawnTab))
// 			.SetDisplayName(LOCTEXT("WindowTitle", "Simple Collision Forge"))
// 			.SetMenuType(ETabSpawnerMenuType::Hidden);
// 	}
//
// 	virtual void ShutdownModule() override
// 	{
// 		if (UObjectInitialized())
// 		{
// 			UToolMenus::UnRegisterStartupCallback(this);
// 			UToolMenus::UnregisterOwner(this);
// 		}
// 		if (FSlateApplication::IsInitialized())
// 		{
// 			FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabId);
// 		}
// 		if (TSharedPtr<SDockTab> T = Tab.Pin()) { T->RequestCloseTab(); }
// 		ViewportWidget.Reset();
// 		PresetCombo.Reset();
// 		DetailsView.Reset();
// 	}
//
// private:
// 	void RegisterMenus()
// 	{
// 		FToolMenuOwnerScoped OwnerScoped(this);
// 		UToolMenus* Menus = UToolMenus::Get();
//
// 		// Level editor: Tools menu
// 		if (UToolMenu* Tools = Menus->ExtendMenu("LevelEditor.MainMenu.Tools"))
// 		{
// 			FToolMenuSection& Section = Tools->FindOrAddSection("SimpleCollisionForge", LOCTEXT("SCFSection", "Simple Collision Forge"));
// 			Section.AddMenuEntry(
// 				"SCFOpenWindow",
// 				LOCTEXT("OpenTool", "Simple Collision Forge..."),
// 				LOCTEXT("OpenToolTip", "Build simplified box collision from a mesh's planes or from vertex markers."),
// 				FSlateIcon(),
// 				FUIAction(FExecuteAction::CreateRaw(this, &FSimpleCollisionForgeModule::OpenWindow, (UStaticMesh*)nullptr)));
// 		}
//
// 		// Content Browser: right click on a Static Mesh
// 		if (UToolMenu* CB = Menus->ExtendMenu("ContentBrowser.AssetContextMenu.StaticMesh"))
// 		{
// 			FToolMenuSection& Section = CB->FindOrAddSection("GetAssetActions");
// 			Section.AddDynamicEntry("SCFContextEntries", FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& InSection)
// 			{
// 				const UContentBrowserAssetContextMenuContext* Ctx = InSection.FindContext<UContentBrowserAssetContextMenuContext>();
// 				if (!Ctx) { return; }
// 				TArray<FAssetData> Selected = Ctx->SelectedAssets;
// 				if (Selected.Num() == 0) { return; }
//
// 				InSection.AddMenuEntry(
// 					"SCFQuickGenerate",
// 					LOCTEXT("QuickGen", "Simple Collision Forge: Generate (current settings)"),
// 					LOCTEXT("QuickGenTip", "Detect planes and add thin box collision using the settings from the tool window."),
// 					FSlateIcon(),
// 					FUIAction(FExecuteAction::CreateLambda([Selected]()
// 					{
// 						const USCFToolSettings* S = GetDefault<USCFToolSettings>();
// 						for (const FAssetData& AD : Selected)
// 						{
// 							if (UStaticMesh* Mesh = Cast<UStaticMesh>(AD.GetAsset()))
// 							{
// 								const FSCFResult R = SCFEditorUtils::GenerateAuto(Mesh, *S);
// 								SCFEditorUtils::Toast(R.Message, R.bOk);
// 							}
// 						}
// 					})));
//
// 				InSection.AddMenuEntry(
// 					"SCFOpenFromBrowser",
// 					LOCTEXT("OpenFromCB", "Simple Collision Forge: Open tool"),
// 					LOCTEXT("OpenFromCBTip", "Open the tool window with this mesh as target."),
// 					FSlateIcon(),
// 					FUIAction(FExecuteAction::CreateLambda([this, Selected]()
// 					{
// 						UStaticMesh* Mesh = Cast<UStaticMesh>(Selected[0].GetAsset());
// 						OpenWindow(Mesh);
// 					})));
// 			}));
// 		}
//
// #if SCF_HAS_TOOLKIT_CONTEXT
// 		// Static Mesh Editor toolbar (menu name taken from the engine; if it differs in your version no button appears).
// 		if (UToolMenu* TB = Menus->ExtendMenu("AssetEditor.StaticMeshEditor.ToolBar"))
// 		{
// 			FToolMenuSection& Section = TB->FindOrAddSection("SimpleCollisionForge");
// 			Section.AddDynamicEntry("SCFToolbarButton", FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& InSection)
// 			{
// 				UAssetEditorToolkitMenuContext* Ctx = InSection.FindContext<UAssetEditorToolkitMenuContext>();
// 				if (!Ctx || !Ctx->Toolkit.IsValid()) { return; }
// 				UStaticMesh* Mesh = nullptr;
// 				if (const TArray<UObject*>* Objs = Ctx->Toolkit.Pin()->GetObjectsCurrentlyBeingEdited())
// 				{
// 					for (UObject* O : *Objs)
// 					{
// 						Mesh = Cast<UStaticMesh>(O);
// 						if (Mesh) { break; }
// 					}
// 				}
// 				if (!Mesh) { return; }
// 				TWeakObjectPtr<UStaticMesh> WeakMesh(Mesh);
// 				InSection.AddEntry(FToolMenuEntry::InitToolBarButton(
// 					"SCFOpenFromMeshEditor",
// 					FUIAction(FExecuteAction::CreateLambda([this, WeakMesh]() { OpenWindow(WeakMesh.Get()); })),
// 					LOCTEXT("MeshEditorBtn", "Simple Collision Forge"),
// 					LOCTEXT("MeshEditorBtnTip", "Generate simplified box collision for this mesh."),
// 					FSlateIcon()));
// 			}));
// 		}
// #endif
// 	}
//
// 	void OpenWindow(UStaticMesh* Mesh)
// 	{
// 		USCFToolSettings* Settings = GetMutableDefault<USCFToolSettings>();
// 		if (Mesh)
// 		{
// 			Settings->TargetMesh = Mesh;
// 		}
// 		FGlobalTabmanager::Get()->TryInvokeTab(TabId);
// 		if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 	}
//
// 	TSharedRef<SDockTab> SpawnTab(const FSpawnTabArgs&)
// 	{
// 		TSharedRef<SDockTab> NewTab = SNew(SDockTab)
// 			.TabRole(ETabRole::NomadTab)
// 			.Label(LOCTEXT("WindowTitle", "Simple Collision Forge"))
// 			.OnTabClosed_Lambda([this](TSharedRef<SDockTab>) { OnTabClosed(); })
// 			[
// 				BuildUI()
// 			];
// 		Tab = NewTab;
// 		return NewTab;
// 	}
//
// 	TSharedRef<SWidget> BuildUI()
// 	{
// 		USCFToolSettings* Settings = GetMutableDefault<USCFToolSettings>();
// 		SCFPresets::EnsureDefaults();
// 		RefreshPresetItems(Settings->LastPresetName);
// 		PresetNameText = Settings->LastPresetName;
//
// 		FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
// 		FDetailsViewArgs Args;
// 		Args.bAllowSearch = true;
// 		Args.bHideSelectionTip = true;
// 		Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
// 		DetailsView = PropertyModule.CreateDetailView(Args);
// 		DetailsView->SetObject(Settings);
//
// 		auto MakeButton = [this, Settings](const FString& Label, const FString& Tip, void (USCFToolSettings::*Fn)()) -> TSharedRef<SWidget>
// 		{
// 			return SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(FText::FromString(Label))
// 				.ToolTipText(FText::FromString(Tip))
// 				.OnClicked_Lambda([this, Settings, Fn, Label]()
// 				{
// 					UE_LOG(LogSCFModule, Log, TEXT("Button pressed: %s"), *Label);
// 					(Settings->*Fn)();
// 					if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 					return FReply::Handled();
// 				});
// 		};
//
// 		auto RefreshAll = [this]()
// 		{
// 			if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 			if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
// 		};
//
// 		const TSharedRef<SWidget> PresetBar =
// 			SNew(SVerticalBox)
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("PresetHdr", "Detail preset (files in Config/SimpleCollisionForge/Presets)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
// 				[
// 					SAssignNew(PresetCombo, SComboBox<TSharedPtr<FString>>)
// 					.OptionsSource(&PresetItems)
// 					.InitiallySelectedItem(SelectedPreset)
// 					.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item)
// 					{
// 						return SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : FString()));
// 					})
// 					.OnSelectionChanged_Lambda([this, Settings, RefreshAll](TSharedPtr<FString> Item, ESelectInfo::Type Info)
// 					{
// 						if (!Item.IsValid() || Info == ESelectInfo::Direct) { return; }
// 						FString Err;
// 						if (SCFPresets::Load(*Item, *Settings, Err))
// 						{
// 							SelectedPreset = Item;
// 							PresetNameText = *Item;
// 							RefreshAll();
// 							SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' applied."), **Item), true);
// 						}
// 						else
// 						{
// 							SCFEditorUtils::Toast(Err, false);
// 						}
// 					})
// 					[
// 						SNew(STextBlock).Text_Lambda([this]()
// 						{
// 							return FText::FromString(SelectedPreset.IsValid() ? *SelectedPreset : FString(TEXT("(choose a preset)")));
// 						})
// 					]
// 				]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
// 				[
// 					SNew(SEditableTextBox)
// 					.HintText(LOCTEXT("PresetNameHint", "name for 'Save preset'"))
// 					.Text_Lambda([this]() { return FText::FromString(PresetNameText); })
// 					.OnTextChanged_Lambda([this](const FText& T) { PresetNameText = T.ToString(); })
// 				]
// 				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
// 				[
// 					SNew(SButton)
// 					.Text(LOCTEXT("PresetSave", "Save preset"))
// 					.ToolTipText(LOCTEXT("PresetSaveTip", "Save the current detection / shape values under this name (overwrites a preset with the same name)."))
// 					.OnClicked_Lambda([this, Settings]()
// 					{
// 						const FString Name = SCFPresets::SanitizeName(PresetNameText);
// 						FString Err;
// 						if (SCFPresets::Save(Name, *Settings, Err))
// 						{
// 							Settings->LastPresetName = Name;
// 							RefreshPresetItems(Name);
// 							PresetNameText = Name;
// 							SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' saved."), *Name), true);
// 						}
// 						else
// 						{
// 							SCFEditorUtils::Toast(Err, false);
// 						}
// 						return FReply::Handled();
// 					})
// 				]
// 				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
// 				[
// 					SNew(SButton)
// 					.Text(LOCTEXT("PresetDelete", "Delete"))
// 					.ToolTipText(LOCTEXT("PresetDeleteTip", "Delete the selected preset file."))
// 					.OnClicked_Lambda([this, Settings]()
// 					{
// 						if (SelectedPreset.IsValid())
// 						{
// 							const FString Name = *SelectedPreset;
// 							SCFPresets::Delete(Name);
// 							Settings->LastPresetName.Reset();
// 							RefreshPresetItems(FString());
// 							SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' deleted."), *Name), true);
// 						}
// 						return FReply::Handled();
// 					})
// 				]
// 			];
//
// 		const TSharedRef<SWidget> Content =
// 			SNew(SVerticalBox)
// 			+ SVerticalBox::Slot().AutoHeight()
// 			[
// 				PresetBar
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f) // SCF_PICKMODE (this slot)
// 			[
// 				SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(LOCTEXT("PickBtn", "Pick in viewport (toggle mode)"))
// 				.ToolTipText(LOCTEXT("PickTip", "Select a Static Mesh actor in the level, then click vertices / planes directly in the viewport. Preview shows what Auto would build."))
// 				.OnClicked_Lambda([this]() { TogglePickMode(); return FReply::Handled(); })
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("AutoHdr", "Auto (whole mesh)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate"), TEXT("Detect planes on Target Mesh and add boxes."), &USCFToolSettings::GenerateAuto) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Remove generated"), TEXT("Remove boxes made by this tool (SCF_*)."), &USCFToolSettings::RemoveGeneratedBoxes) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("ChainHdr", "LOD chain / batch (separate meshes per LOD)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Find LODs by name"), TEXT("Look for Name_LOD0, Name_LOD1... next to the Target Mesh."), &USCFToolSettings::FindLODsByName) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate for LOD chain"), TEXT("Build collision for every mesh in 'LOD Meshes' (found automatically if empty)."), &USCFToolSettings::GenerateForLODChain) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on folder"), TEXT("Process 'Batch Folder' according to 'Batch Mode'."), &USCFToolSettings::RunOnFolder) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on Content Browser selection"), TEXT("Process the selected folders / meshes according to 'Batch Mode'."), &USCFToolSettings::RunOnContentBrowserSelection) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("MarkerHdr", "Markers (select the mesh actor in the level)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Spawn marker"), TEXT("Spawn a marker at the selected mesh actor."), &USCFToolSettings::SpawnMarker) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Snap to vertices"), TEXT("Move markers to the nearest mesh vertex."), &USCFToolSettings::SnapMarkersToVertices) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Delete markers"), TEXT("Delete all markers in the level."), &USCFToolSettings::DeleteAllMarkers) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Box from markers"), TEXT("3+ markers -> one box."), &USCFToolSettings::CreateBoxFromMarkers) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Planes from markers"), TEXT("Marker near a face -> that whole plane becomes box(es)."), &USCFToolSettings::CreatePlanesFromMarkers) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("ZoneHdr", "Zones (own detail settings inside a box; 'Zone from picks' is in the preview toolbar)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Add zone"), TEXT("Add a zone box around the centre of the mesh bounds; edit it in the Zones list."), &USCFToolSettings::AddZone) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Clear zones"), TEXT("Remove all zones."), &USCFToolSettings::ClearZones) ]
// 			]
// 			+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 6.f, 0.f, 0.f)
// 			[
// 				DetailsView.ToSharedRef()
// 			];
//
// 		// own 3D preview (left) + settings and buttons (right)
// 		ViewportWidget = SNew(SSCFPreviewViewport);
// 		DetailsView->OnFinishedChangingProperties().AddLambda([this](const FPropertyChangedEvent&)
// 		{
// 			if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
// 		});
//
// 		auto ViewBtn = [this](const FString& Label, const FString& Tip, void (FSCFPreviewClient::*Fn)()) -> TSharedRef<SWidget>
// 		{
// 			return SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(FText::FromString(Label))
// 				.ToolTipText(FText::FromString(Tip))
// 				.OnClicked_Lambda([this, Fn]()
// 				{
// 					if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid())
// 					{
// 						(ViewportWidget->GetPreviewClient().Get()->*Fn)();
// 					}
// 					return FReply::Handled();
// 				});
// 		};
//
// 		const TSharedRef<SWidget> Left =
// 			SNew(SVerticalBox)
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create picked (Enter)"), TEXT("3+ markers -> one box; picked planes -> boxes / triangles."), &FSCFPreviewClient::CommitPicks) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create all (A)"), TEXT("Build everything shown in the preview that is not excluded (red)."), &FSCFPreviewClient::AutoAll) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Undo (Backspace)"), TEXT("Remove the last marker / picked plane."), &FSCFPreviewClient::UndoLast) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Clear (C)"), TEXT("Remove all markers and picked planes."), &FSCFPreviewClient::ClearPicks) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Preview on/off (P)"), TEXT("Show or hide the planned shapes."), &FSCFPreviewClient::TogglePreview) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Refresh (R)"), TEXT("Re-analyse the mesh with the current settings."), &FSCFPreviewClient::Rebuild) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Show collision"), TEXT("Show / hide the mesh's current collision in the preview."), &FSCFPreviewClient::ToggleCollisionView) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Focus"), TEXT("Frame the mesh."), &FSCFPreviewClient::FocusMesh) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Front"), TEXT("Look at the mesh from +X."), &FSCFPreviewClient::ViewFront) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Back"), TEXT("Look from -X."), &FSCFPreviewClient::ViewBack) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Left"), TEXT("Look from -Y."), &FSCFPreviewClient::ViewLeft) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Right"), TEXT("Look from +Y."), &FSCFPreviewClient::ViewRight) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Top"), TEXT("Look from above."), &FSCFPreviewClient::ViewTop) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Bottom"), TEXT("Look from below."), &FSCFPreviewClient::ViewBottom) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Turn left"), TEXT("Orbit around the mesh by 20 degrees."), &FSCFPreviewClient::OrbitYawLeft) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Turn right"), TEXT("Orbit around the mesh by 20 degrees."), &FSCFPreviewClient::OrbitYawRight) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Tilt up"), TEXT("Orbit upwards by 15 degrees."), &FSCFPreviewClient::OrbitPitchUp) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Tilt down"), TEXT("Orbit downwards by 15 degrees."), &FSCFPreviewClient::OrbitPitchDown) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Flip 180"), TEXT("Jump to the opposite side."), &FSCFPreviewClient::OrbitFlip) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Zone from picks (Z)"), TEXT("Picked vertices -> a zone box with its own detail settings."), &FSCFPreviewClient::ZoneFromPicks) ]
// 			]
// 			+ SVerticalBox::Slot().FillHeight(1.f)
// 			[
// 				ViewportWidget.ToSharedRef()
// 			];
//
// 		// body: [preview | settings] with a draggable splitter, or only the settings when the preview is hidden.
// 		// Both parts keep a minimum width so neither can be dragged out of sight; resizing the tab keeps their proportion.
// 		BodyBox = SNew(SBox);
// 		SettingsPanel = Content;
// 		PreviewPanel = Left;
// 		RebuildBody();
//
// 		return SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().AutoWidth()
// 			[
// 				SNew(SBox)
// 				.WidthOverride(20.f)
// 				[
// 					SNew(SButton)
// 					.ContentPadding(FMargin(0.f))
// 					.HAlign(HAlign_Center)
// 					.VAlign(VAlign_Center)
// 					.ToolTipText(LOCTEXT("ToggleViewportTip", "Show / hide the 3D preview."))
// 					.OnClicked_Lambda([this]() { bViewportOpen = !bViewportOpen; RebuildBody(); return FReply::Handled(); })
// 					[
// 						SNew(STextBlock).Text_Lambda([this]() { return bViewportOpen ? FText::FromString(TEXT("<")) : FText::FromString(TEXT(">")); })
// 					]
// 				]
// 			]
// 			+ SHorizontalBox::Slot().FillWidth(1.f)
// 			[
// 				BodyBox.ToSharedRef()
// 			];
// 	}
//
// 	void RebuildBody()
// 	{
// 		if (!BodyBox.IsValid()) { return; }
// 		if (!bViewportOpen)
// 		{
// 			BodyBox->SetContent(SettingsPanel.ToSharedRef());
// 			return;
// 		}
// 		BodyBox->SetContent(
// 			SNew(SSplitter)
// 			.Orientation(Orient_Horizontal)
// 			+ SSplitter::Slot()
// 			.MinSize(320.f)
// 			.Value(TAttribute<float>::CreateLambda([this]() { return ViewportFraction; }))
// 			.OnSlotResized(SSplitter::FOnSlotResized::CreateLambda([this](float V) { ViewportFraction = FMath::Clamp(V, 0.2f, 0.8f); }))
// 			[
// 				PreviewPanel.ToSharedRef()
// 			]
// 			+ SSplitter::Slot()
// 			.MinSize(360.f)
// 			.Value(TAttribute<float>::CreateLambda([this]() { return 1.f - ViewportFraction; }))
// 			[
// 				SettingsPanel.ToSharedRef()
// 			]);
// 	}
//
// 	void RefreshPresetItems(const FString& Select)
// 	{
// 		PresetItems.Reset();
// 		SelectedPreset.Reset();
// 		for (const FString& N : SCFPresets::ListNames())
// 		{
// 			PresetItems.Add(MakeShared<FString>(N));
// 			if (N == Select) { SelectedPreset = PresetItems.Last(); }
// 		}
// 		if (PresetCombo.IsValid())
// 		{
// 			PresetCombo->RefreshOptions();
// 			if (SelectedPreset.IsValid()) { PresetCombo->SetSelectedItem(SelectedPreset, ESelectInfo::Direct); }
// 		}
// 	}
//
// 	void TogglePickMode() // SCF_PICKMODE
// 	{
// 		FEditorModeTools& Tools = GLevelEditorModeTools();
// 		if (Tools.IsModeActive(USCFPickMode::EM_ID))
// 		{
// 			Tools.DeactivateMode(USCFPickMode::EM_ID);
// 			return;
// 		}
// 		if (!SCFEditorUtils::GetSelectedMeshComponent())
// 		{
// 			SCFEditorUtils::Toast(TEXT("Select a Static Mesh actor in the level first."), false);
// 			return;
// 		}
// 		Tools.ActivateMode(USCFPickMode::EM_ID);
// 	}
//
// 	void OnTabClosed()
// 	{
// 		ViewportWidget.Reset();
// 		PresetCombo.Reset();
// 		BodyBox.Reset();
// 		SettingsPanel.Reset();
// 		PreviewPanel.Reset();
// 		DetailsView.Reset();
// 		Tab.Reset();
// 	}
//
// 	bool bViewportOpen = true;
// 	TArray<TSharedPtr<FString>> PresetItems;
// 	TSharedPtr<FString> SelectedPreset;
// 	TSharedPtr<SComboBox<TSharedPtr<FString>>> PresetCombo;
// 	FString PresetNameText;
//
// 	const FName TabId = FName(TEXT("SimpleCollisionForgeTab"));
// 	float ViewportFraction = 0.6f;
// 	TWeakPtr<SDockTab> Tab;
// 	TSharedPtr<SBox> BodyBox;
// 	TSharedPtr<SWidget> SettingsPanel;
// 	TSharedPtr<SWidget> PreviewPanel;
// 	TSharedPtr<IDetailsView> DetailsView;
// 	TSharedPtr<SSCFPreviewViewport> ViewportWidget;
// };
//
// IMPLEMENT_MODULE(FSimpleCollisionForgeModule, SimpleCollisionForge)
//
// #undef LOCTEXT_NAMESPACE


// todo : mid + new (with error) -> if (SelectedPreset.IsValid()) { PresetCombo->SetSelectedItem(SelectedPreset, ESelectInfo::Direct); } 


// #include "CoreMinimal.h"
// #include "Modules/ModuleManager.h"
//
// #include "SCFEditorUtils.h"
// #include "SCFSettings.h"
// #include "SCFPreviewViewport.h"
// #include "SCFPresets.h"
// #include "SCFPickMode.h"            // SCF_PICKMODE
// #include "EditorModeManager.h"       // SCF_PICKMODE
//
// #include "AssetRegistry/AssetData.h"
// #include "ContentBrowserMenuContexts.h"
// #include "Engine/StaticMesh.h"
// #include "Framework/Application/SlateApplication.h"
// #include "IDetailsView.h"
// #include "PropertyEditorModule.h"
// #include "ToolMenus.h"
// #include "Widgets/Input/SButton.h"
// #include "Widgets/Input/SComboBox.h"
// #include "Widgets/Input/SEditableTextBox.h"
// #include "Widgets/Layout/SBox.h"
// #include "Widgets/Layout/SSplitter.h"
// #include "Widgets/SBoxPanel.h"
// #include "Widgets/SWindow.h"
// #include "Widgets/Text/STextBlock.h"
//
// // The Static Mesh Editor toolbar button is best-effort: if this header is missing in your engine version,
// // the button is simply not compiled; the Content Browser menu and Tools menu still work.
// #if __has_include("Toolkits/AssetEditorToolkitMenuContext.h")
// 	#include "Toolkits/AssetEditorToolkit.h"
// 	#include "Toolkits/AssetEditorToolkitMenuContext.h"
// 	#define SCF_HAS_TOOLKIT_CONTEXT 1
// #else
// 	#define SCF_HAS_TOOLKIT_CONTEXT 0
// #endif
//
// DEFINE_LOG_CATEGORY_STATIC(LogSCFModule, Log, All);
//
// #define LOCTEXT_NAMESPACE "SimpleCollisionForge"
//
// class FSimpleCollisionForgeModule : public IModuleInterface
// {
// public:
// 	virtual void StartupModule() override
// 	{
// 		UE_LOG(LogSCFModule, Log, TEXT("Simple Collision Forge module loaded (build with Slate buttons)."));
// 		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FSimpleCollisionForgeModule::RegisterMenus));
// 	}
//
// 	virtual void ShutdownModule() override
// 	{
// 		if (UObjectInitialized())
// 		{
// 			UToolMenus::UnRegisterStartupCallback(this);
// 			UToolMenus::UnregisterOwner(this);
// 		}
// 		if (Window.IsValid())
// 		{
// 			Window->RequestDestroyWindow();
// 		}
// 		ViewportWidget.Reset();
// 		Window.Reset();
// 		DetailsView.Reset();
// 	}
//
// private:
// 	void RegisterMenus()
// 	{
// 		FToolMenuOwnerScoped OwnerScoped(this);
// 		UToolMenus* Menus = UToolMenus::Get();
//
// 		// Level editor: Tools menu
// 		if (UToolMenu* Tools = Menus->ExtendMenu("LevelEditor.MainMenu.Tools"))
// 		{
// 			FToolMenuSection& Section = Tools->FindOrAddSection("SimpleCollisionForge", LOCTEXT("SCFSection", "Simple Collision Forge"));
// 			Section.AddMenuEntry(
// 				"SCFOpenWindow",
// 				LOCTEXT("OpenTool", "Simple Collision Forge..."),
// 				LOCTEXT("OpenToolTip", "Build simplified box collision from a mesh's planes or from vertex markers."),
// 				FSlateIcon(),
// 				FUIAction(FExecuteAction::CreateRaw(this, &FSimpleCollisionForgeModule::OpenWindow, (UStaticMesh*)nullptr)));
// 		}
//
// 		// Content Browser: right click on a Static Mesh
// 		if (UToolMenu* CB = Menus->ExtendMenu("ContentBrowser.AssetContextMenu.StaticMesh"))
// 		{
// 			FToolMenuSection& Section = CB->FindOrAddSection("GetAssetActions");
// 			Section.AddDynamicEntry("SCFContextEntries", FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& InSection)
// 			{
// 				const UContentBrowserAssetContextMenuContext* Ctx = InSection.FindContext<UContentBrowserAssetContextMenuContext>();
// 				if (!Ctx) { return; }
// 				TArray<FAssetData> Selected = Ctx->SelectedAssets;
// 				if (Selected.Num() == 0) { return; }
//
// 				InSection.AddMenuEntry(
// 					"SCFQuickGenerate",
// 					LOCTEXT("QuickGen", "Simple Collision Forge: Generate (current settings)"),
// 					LOCTEXT("QuickGenTip", "Detect planes and add thin box collision using the settings from the tool window."),
// 					FSlateIcon(),
// 					FUIAction(FExecuteAction::CreateLambda([Selected]()
// 					{
// 						const USCFToolSettings* S = GetDefault<USCFToolSettings>();
// 						for (const FAssetData& AD : Selected)
// 						{
// 							if (UStaticMesh* Mesh = Cast<UStaticMesh>(AD.GetAsset()))
// 							{
// 								const FSCFResult R = SCFEditorUtils::GenerateAuto(Mesh, *S);
// 								SCFEditorUtils::Toast(R.Message, R.bOk);
// 							}
// 						}
// 					})));
//
// 				InSection.AddMenuEntry(
// 					"SCFOpenFromBrowser",
// 					LOCTEXT("OpenFromCB", "Simple Collision Forge: Open tool"),
// 					LOCTEXT("OpenFromCBTip", "Open the tool window with this mesh as target."),
// 					FSlateIcon(),
// 					FUIAction(FExecuteAction::CreateLambda([this, Selected]()
// 					{
// 						UStaticMesh* Mesh = Cast<UStaticMesh>(Selected[0].GetAsset());
// 						OpenWindow(Mesh);
// 					})));
// 			}));
// 		}
//
// #if SCF_HAS_TOOLKIT_CONTEXT
// 		// Static Mesh Editor toolbar (menu name taken from the engine; if it differs in your version no button appears).
// 		if (UToolMenu* TB = Menus->ExtendMenu("AssetEditor.StaticMeshEditor.ToolBar"))
// 		{
// 			FToolMenuSection& Section = TB->FindOrAddSection("SimpleCollisionForge");
// 			Section.AddDynamicEntry("SCFToolbarButton", FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& InSection)
// 			{
// 				UAssetEditorToolkitMenuContext* Ctx = InSection.FindContext<UAssetEditorToolkitMenuContext>();
// 				if (!Ctx || !Ctx->Toolkit.IsValid()) { return; }
// 				UStaticMesh* Mesh = nullptr;
// 				if (const TArray<UObject*>* Objs = Ctx->Toolkit.Pin()->GetObjectsCurrentlyBeingEdited())
// 				{
// 					for (UObject* O : *Objs)
// 					{
// 						Mesh = Cast<UStaticMesh>(O);
// 						if (Mesh) { break; }
// 					}
// 				}
// 				if (!Mesh) { return; }
// 				TWeakObjectPtr<UStaticMesh> WeakMesh(Mesh);
// 				InSection.AddEntry(FToolMenuEntry::InitToolBarButton(
// 					"SCFOpenFromMeshEditor",
// 					FUIAction(FExecuteAction::CreateLambda([this, WeakMesh]() { OpenWindow(WeakMesh.Get()); })),
// 					LOCTEXT("MeshEditorBtn", "Simple Collision Forge"),
// 					LOCTEXT("MeshEditorBtnTip", "Generate simplified box collision for this mesh."),
// 					FSlateIcon()));
// 			}));
// 		}
// #endif
// 	}
//
// 	void OpenWindow(UStaticMesh* Mesh)
// 	{
// 		USCFToolSettings* Settings = GetMutableDefault<USCFToolSettings>();
// 		if (Mesh)
// 		{
// 			Settings->TargetMesh = Mesh;
// 		}
//
// 		if (Window.IsValid())
// 		{
// 			if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 			Window->BringToFront();
// 			return;
// 		}
//
// 		SCFPresets::EnsureDefaults();
// 		RefreshPresetItems(Settings->LastPresetName);
// 		PresetNameText = Settings->LastPresetName;
//
// 		FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
// 		FDetailsViewArgs Args;
// 		Args.bAllowSearch = true;
// 		Args.bHideSelectionTip = true;
// 		Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
// 		DetailsView = PropertyModule.CreateDetailView(Args);
// 		DetailsView->SetObject(Settings);
//
// 		auto MakeButton = [this, Settings](const FString& Label, const FString& Tip, void (USCFToolSettings::*Fn)()) -> TSharedRef<SWidget>
// 		{
// 			return SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(FText::FromString(Label))
// 				.ToolTipText(FText::FromString(Tip))
// 				.OnClicked_Lambda([this, Settings, Fn, Label]()
// 				{
// 					UE_LOG(LogSCFModule, Log, TEXT("Button pressed: %s"), *Label);
// 					(Settings->*Fn)();
// 					if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 					return FReply::Handled();
// 				});
// 		};
//
// 		auto RefreshAll = [this]()
// 		{
// 			if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 			if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
// 		};
//
// 		const TSharedRef<SWidget> PresetBar =
// 			SNew(SVerticalBox)
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("PresetHdr", "Detail preset (files in Config/SimpleCollisionForge/Presets)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
// 				[
// 					SAssignNew(PresetCombo, SComboBox<TSharedPtr<FString>>)
// 					.OptionsSource(&PresetItems)
// 					.InitiallySelectedItem(SelectedPreset)
// 					.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item)
// 					{
// 						return SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : FString()));
// 					})
// 					.OnSelectionChanged_Lambda([this, Settings, RefreshAll](TSharedPtr<FString> Item, ESelectInfo::Type Info)
// 					{
// 						if (!Item.IsValid() || Info == ESelectInfo::Direct) { return; }
// 						FString Err;
// 						if (SCFPresets::Load(*Item, *Settings, Err))
// 						{
// 							SelectedPreset = Item;
// 							PresetNameText = *Item;
// 							RefreshAll();
// 							SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' applied."), **Item), true);
// 						}
// 						else
// 						{
// 							SCFEditorUtils::Toast(Err, false);
// 						}
// 					})
// 					[
// 						SNew(STextBlock).Text_Lambda([this]()
// 						{
// 							return FText::FromString(SelectedPreset.IsValid() ? *SelectedPreset : FString(TEXT("(choose a preset)")));
// 						})
// 					]
// 				]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
// 				[
// 					SNew(SEditableTextBox)
// 					.HintText(LOCTEXT("PresetNameHint", "name for 'Save preset'"))
// 					.Text_Lambda([this]() { return FText::FromString(PresetNameText); })
// 					.OnTextChanged_Lambda([this](const FText& T) { PresetNameText = T.ToString(); })
// 				]
// 				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
// 				[
// 					SNew(SButton)
// 					.Text(LOCTEXT("PresetSave", "Save preset"))
// 					.ToolTipText(LOCTEXT("PresetSaveTip", "Save the current detection / shape values under this name (overwrites a preset with the same name)."))
// 					.OnClicked_Lambda([this, Settings]()
// 					{
// 						const FString Name = SCFPresets::SanitizeName(PresetNameText);
// 						FString Err;
// 						if (SCFPresets::Save(Name, *Settings, Err))
// 						{
// 							Settings->LastPresetName = Name;
// 							RefreshPresetItems(Name);
// 							PresetNameText = Name;
// 							SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' saved."), *Name), true);
// 						}
// 						else
// 						{
// 							SCFEditorUtils::Toast(Err, false);
// 						}
// 						return FReply::Handled();
// 					})
// 				]
// 				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
// 				[
// 					SNew(SButton)
// 					.Text(LOCTEXT("PresetDelete", "Delete"))
// 					.ToolTipText(LOCTEXT("PresetDeleteTip", "Delete the selected preset file."))
// 					.OnClicked_Lambda([this, Settings]()
// 					{
// 						if (SelectedPreset.IsValid())
// 						{
// 							const FString Name = *SelectedPreset;
// 							SCFPresets::Delete(Name);
// 							Settings->LastPresetName.Reset();
// 							RefreshPresetItems(FString());
// 							SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' deleted."), *Name), true);
// 						}
// 						return FReply::Handled();
// 					})
// 				]
// 			];
//
// 		const TSharedRef<SWidget> Content =
// 			SNew(SVerticalBox)
// 			+ SVerticalBox::Slot().AutoHeight()
// 			[
// 				PresetBar
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f) // SCF_PICKMODE (this slot)
// 			[
// 				SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(LOCTEXT("PickBtn", "Pick in viewport (toggle mode)"))
// 				.ToolTipText(LOCTEXT("PickTip", "Select a Static Mesh actor in the level, then click vertices / planes directly in the viewport. Preview shows what Auto would build."))
// 				.OnClicked_Lambda([this]() { TogglePickMode(); return FReply::Handled(); })
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("AutoHdr", "Auto (whole mesh)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate"), TEXT("Detect planes on Target Mesh and add boxes."), &USCFToolSettings::GenerateAuto) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Remove generated"), TEXT("Remove boxes made by this tool (SCF_*)."), &USCFToolSettings::RemoveGeneratedBoxes) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("ChainHdr", "LOD chain / batch (separate meshes per LOD)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Find LODs by name"), TEXT("Look for Name_LOD0, Name_LOD1... next to the Target Mesh."), &USCFToolSettings::FindLODsByName) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate for LOD chain"), TEXT("Build collision for every mesh in 'LOD Meshes' (found automatically if empty)."), &USCFToolSettings::GenerateForLODChain) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on folder"), TEXT("Process 'Batch Folder' according to 'Batch Mode'."), &USCFToolSettings::RunOnFolder) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on Content Browser selection"), TEXT("Process the selected folders / meshes according to 'Batch Mode'."), &USCFToolSettings::RunOnContentBrowserSelection) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("MarkerHdr", "Markers (select the mesh actor in the level)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Spawn marker"), TEXT("Spawn a marker at the selected mesh actor."), &USCFToolSettings::SpawnMarker) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Snap to vertices"), TEXT("Move markers to the nearest mesh vertex."), &USCFToolSettings::SnapMarkersToVertices) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Delete markers"), TEXT("Delete all markers in the level."), &USCFToolSettings::DeleteAllMarkers) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Box from markers"), TEXT("3+ markers -> one box."), &USCFToolSettings::CreateBoxFromMarkers) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Planes from markers"), TEXT("Marker near a face -> that whole plane becomes box(es)."), &USCFToolSettings::CreatePlanesFromMarkers) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("ZoneHdr", "Zones (own detail settings inside a box; 'Zone from picks' is in the preview toolbar)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Add zone"), TEXT("Add a zone box around the centre of the mesh bounds; edit it in the Zones list."), &USCFToolSettings::AddZone) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Clear zones"), TEXT("Remove all zones."), &USCFToolSettings::ClearZones) ]
// 			]
// 			+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 6.f, 0.f, 0.f)
// 			[
// 				DetailsView.ToSharedRef()
// 			];
//
// 		// own 3D preview (left) + settings and buttons (right)
// 		ViewportWidget = SNew(SSCFPreviewViewport);
// 		DetailsView->OnFinishedChangingProperties().AddLambda([this](const FPropertyChangedEvent&)
// 		{
// 			if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
// 		});
//
// 		auto ViewBtn = [this](const FString& Label, const FString& Tip, void (FSCFPreviewClient::*Fn)()) -> TSharedRef<SWidget>
// 		{
// 			return SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(FText::FromString(Label))
// 				.ToolTipText(FText::FromString(Tip))
// 				.OnClicked_Lambda([this, Fn]()
// 				{
// 					if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid())
// 					{
// 						(ViewportWidget->GetPreviewClient().Get()->*Fn)();
// 					}
// 					return FReply::Handled();
// 				});
// 		};
//
// 		const TSharedRef<SWidget> Left =
// 			SNew(SVerticalBox)
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create picked (Enter)"), TEXT("3+ markers -> one box; picked planes -> boxes / triangles."), &FSCFPreviewClient::CommitPicks) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create all (A)"), TEXT("Build everything shown in the preview that is not excluded (red)."), &FSCFPreviewClient::AutoAll) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Undo (Backspace)"), TEXT("Remove the last marker / picked plane."), &FSCFPreviewClient::UndoLast) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Clear (C)"), TEXT("Remove all markers and picked planes."), &FSCFPreviewClient::ClearPicks) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Preview on/off (P)"), TEXT("Show or hide the planned shapes."), &FSCFPreviewClient::TogglePreview) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Refresh (R)"), TEXT("Re-analyse the mesh with the current settings."), &FSCFPreviewClient::Rebuild) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Show collision"), TEXT("Show / hide the mesh's current collision in the preview."), &FSCFPreviewClient::ToggleCollisionView) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Focus"), TEXT("Frame the mesh."), &FSCFPreviewClient::FocusMesh) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Front"), TEXT("Look at the mesh from +X."), &FSCFPreviewClient::ViewFront) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Back"), TEXT("Look from -X."), &FSCFPreviewClient::ViewBack) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Left"), TEXT("Look from -Y."), &FSCFPreviewClient::ViewLeft) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Right"), TEXT("Look from +Y."), &FSCFPreviewClient::ViewRight) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Top"), TEXT("Look from above."), &FSCFPreviewClient::ViewTop) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Bottom"), TEXT("Look from below."), &FSCFPreviewClient::ViewBottom) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Turn left"), TEXT("Orbit around the mesh by 20 degrees."), &FSCFPreviewClient::OrbitYawLeft) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Turn right"), TEXT("Orbit around the mesh by 20 degrees."), &FSCFPreviewClient::OrbitYawRight) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Tilt up"), TEXT("Orbit upwards by 15 degrees."), &FSCFPreviewClient::OrbitPitchUp) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Tilt down"), TEXT("Orbit downwards by 15 degrees."), &FSCFPreviewClient::OrbitPitchDown) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Flip 180"), TEXT("Jump to the opposite side."), &FSCFPreviewClient::OrbitFlip) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Zone from picks (Z)"), TEXT("Picked vertices -> a zone box with its own detail settings."), &FSCFPreviewClient::ZoneFromPicks) ]
// 			]
// 			+ SVerticalBox::Slot().FillHeight(1.f)
// 			[
// 				ViewportWidget.ToSharedRef()
// 			];
//
// 		Window = SNew(SWindow)
// 			.Title(LOCTEXT("WindowTitle", "Simple Collision Forge"))
// 			.ClientSize(FVector2D(1400.0, 850.0))
// 			.SupportsMaximize(true)
// 			.SupportsMinimize(true)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(0.6f)
// 				[
// 					SNew(SBox)
// 					.Visibility_Lambda([this]() { return bViewportOpen ? EVisibility::Visible : EVisibility::Collapsed; })
// 					[
// 						Left
// 					]
// 				]
// 				+ SHorizontalBox::Slot().AutoWidth()
// 				[
// 					SNew(SBox)
// 					.WidthOverride(20.f)
// 					[
// 						SNew(SButton)
// 						.ContentPadding(FMargin(0.f))
// 						.HAlign(HAlign_Center)
// 						.VAlign(VAlign_Center)
// 						.ToolTipText(LOCTEXT("ToggleViewportTip", "Show / hide the 3D preview."))
// 						.OnClicked_Lambda([this]() { bViewportOpen = !bViewportOpen; return FReply::Handled(); })
// 						[
// 							SNew(STextBlock).Text_Lambda([this]() { return bViewportOpen ? FText::FromString(TEXT("<")) : FText::FromString(TEXT(">")); })
// 						]
// 					]
// 				]
// 				+ SHorizontalBox::Slot().FillWidth(0.4f)
// 				[
// 					Content
// 				]
// 			];
// 		Window->SetOnWindowClosed(FOnWindowClosed::CreateRaw(this, &FSimpleCollisionForgeModule::OnWindowClosed));
// 		FSlateApplication::Get().AddWindow(Window.ToSharedRef());
// 	}
//
// 	void RefreshPresetItems(const FString& Select)
// 	{
// 		PresetItems.Reset();
// 		SelectedPreset.Reset();
// 		for (const FString& N : SCFPresets::ListNames())
// 		{
// 			PresetItems.Add(MakeShared<FString>(N));
// 			if (N == Select) { SelectedPreset = PresetItems.Last(); }
// 		}
// 		if (PresetCombo.IsValid())
// 		{
// 			PresetCombo->RefreshOptions();
// 			if (SelectedPreset.IsValid()) { PresetCombo->SetSelectedItem(SelectedPreset, ESelectInfo::Direct); }
// 		}
// 	}
//
// 	void TogglePickMode() // SCF_PICKMODE
// 	{
// 		FEditorModeTools& Tools = GLevelEditorModeTools();
// 		if (Tools.IsModeActive(USCFPickMode::EM_ID))
// 		{
// 			Tools.DeactivateMode(USCFPickMode::EM_ID);
// 			return;
// 		}
// 		if (!SCFEditorUtils::GetSelectedMeshComponent())
// 		{
// 			SCFEditorUtils::Toast(TEXT("Select a Static Mesh actor in the level first."), false);
// 			return;
// 		}
// 		Tools.ActivateMode(USCFPickMode::EM_ID);
// 	}
//
// 	void OnWindowClosed(const TSharedRef<SWindow>&)
// 	{
// 		ViewportWidget.Reset();
// 		PresetCombo.Reset();
// 		Window.Reset();
// 		DetailsView.Reset();
// 	}
//
// 	bool bViewportOpen = true;
// 	TArray<TSharedPtr<FString>> PresetItems;
// 	TSharedPtr<FString> SelectedPreset;
// 	TSharedPtr<SComboBox<TSharedPtr<FString>>> PresetCombo;
// 	FString PresetNameText;
//
// 	TSharedPtr<SWindow> Window;
// 	TSharedPtr<IDetailsView> DetailsView;
// 	TSharedPtr<SSCFPreviewViewport> ViewportWidget;
// };
//
// IMPLEMENT_MODULE(FSimpleCollisionForgeModule, SimpleCollisionForge)
//
// #undef LOCTEXT_NAMESPACE

// todo : old 

// #include "CoreMinimal.h"
// #include "Modules/ModuleManager.h"
//
// #include "SCFEditorUtils.h"
// #include "SCFSettings.h"
// #include "SCFPreviewViewport.h"
// #include "SCFPickMode.h"            // SCF_PICKMODE
// #include "EditorModeManager.h"       // SCF_PICKMODE
//
// #include "AssetRegistry/AssetData.h"
// #include "ContentBrowserMenuContexts.h"
// #include "Engine/StaticMesh.h"
// #include "Framework/Application/SlateApplication.h"
// #include "IDetailsView.h"
// #include "PropertyEditorModule.h"
// #include "ToolMenus.h"
// #include "Widgets/Input/SButton.h"
// #include "Widgets/Layout/SBox.h"
// #include "Widgets/Layout/SSplitter.h"
// #include "Widgets/SBoxPanel.h"
// #include "Widgets/SWindow.h"
// #include "Widgets/Text/STextBlock.h"
//
// // The Static Mesh Editor toolbar button is best-effort: if this header is missing in your engine version,
// // the button is simply not compiled; the Content Browser menu and Tools menu still work.
// #if __has_include("Toolkits/AssetEditorToolkitMenuContext.h")
// 	#include "Toolkits/AssetEditorToolkit.h"
// 	#include "Toolkits/AssetEditorToolkitMenuContext.h"
// 	#define SCF_HAS_TOOLKIT_CONTEXT 1
// #else
// 	#define SCF_HAS_TOOLKIT_CONTEXT 0
// #endif
//
// DEFINE_LOG_CATEGORY_STATIC(LogSCFModule, Log, All);
//
// #define LOCTEXT_NAMESPACE "SimpleCollisionForge"
//
// class FSimpleCollisionForgeModule : public IModuleInterface
// {
// public:
// 	virtual void StartupModule() override
// 	{
// 		UE_LOG(LogSCFModule, Log, TEXT("Simple Collision Forge module loaded (build with Slate buttons)."));
// 		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FSimpleCollisionForgeModule::RegisterMenus));
// 	}
//
// 	virtual void ShutdownModule() override
// 	{
// 		if (UObjectInitialized())
// 		{
// 			UToolMenus::UnRegisterStartupCallback(this);
// 			UToolMenus::UnregisterOwner(this);
// 		}
// 		if (Window.IsValid())
// 		{
// 			Window->RequestDestroyWindow();
// 		}
// 		ViewportWidget.Reset();
// 		Window.Reset();
// 		DetailsView.Reset();
// 	}
//
// private:
// 	void RegisterMenus()
// 	{
// 		FToolMenuOwnerScoped OwnerScoped(this);
// 		UToolMenus* Menus = UToolMenus::Get();
//
// 		// Level editor: Tools menu
// 		if (UToolMenu* Tools = Menus->ExtendMenu("LevelEditor.MainMenu.Tools"))
// 		{
// 			FToolMenuSection& Section = Tools->FindOrAddSection("SimpleCollisionForge", LOCTEXT("SCFSection", "Simple Collision Forge"));
// 			Section.AddMenuEntry(
// 				"SCFOpenWindow",
// 				LOCTEXT("OpenTool", "Simple Collision Forge..."),
// 				LOCTEXT("OpenToolTip", "Build simplified box collision from a mesh's planes or from vertex markers."),
// 				FSlateIcon(),
// 				FUIAction(FExecuteAction::CreateRaw(this, &FSimpleCollisionForgeModule::OpenWindow, (UStaticMesh*)nullptr)));
// 		}
//
// 		// Content Browser: right click on a Static Mesh
// 		if (UToolMenu* CB = Menus->ExtendMenu("ContentBrowser.AssetContextMenu.StaticMesh"))
// 		{
// 			FToolMenuSection& Section = CB->FindOrAddSection("GetAssetActions");
// 			Section.AddDynamicEntry("SCFContextEntries", FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& InSection)
// 			{
// 				const UContentBrowserAssetContextMenuContext* Ctx = InSection.FindContext<UContentBrowserAssetContextMenuContext>();
// 				if (!Ctx) { return; }
// 				TArray<FAssetData> Selected = Ctx->SelectedAssets;
// 				if (Selected.Num() == 0) { return; }
//
// 				InSection.AddMenuEntry(
// 					"SCFQuickGenerate",
// 					LOCTEXT("QuickGen", "Simple Collision Forge: Generate (current settings)"),
// 					LOCTEXT("QuickGenTip", "Detect planes and add thin box collision using the settings from the tool window."),
// 					FSlateIcon(),
// 					FUIAction(FExecuteAction::CreateLambda([Selected]()
// 					{
// 						const USCFToolSettings* S = GetDefault<USCFToolSettings>();
// 						for (const FAssetData& AD : Selected)
// 						{
// 							if (UStaticMesh* Mesh = Cast<UStaticMesh>(AD.GetAsset()))
// 							{
// 								const FSCFResult R = SCFEditorUtils::GenerateAuto(Mesh, *S);
// 								SCFEditorUtils::Toast(R.Message, R.bOk);
// 							}
// 						}
// 					})));
//
// 				InSection.AddMenuEntry(
// 					"SCFOpenFromBrowser",
// 					LOCTEXT("OpenFromCB", "Simple Collision Forge: Open tool"),
// 					LOCTEXT("OpenFromCBTip", "Open the tool window with this mesh as target."),
// 					FSlateIcon(),
// 					FUIAction(FExecuteAction::CreateLambda([this, Selected]()
// 					{
// 						UStaticMesh* Mesh = Cast<UStaticMesh>(Selected[0].GetAsset());
// 						OpenWindow(Mesh);
// 					})));
// 			}));
// 		}
//
// #if SCF_HAS_TOOLKIT_CONTEXT
// 		// Static Mesh Editor toolbar (menu name taken from the engine; if it differs in your version no button appears).
// 		if (UToolMenu* TB = Menus->ExtendMenu("AssetEditor.StaticMeshEditor.ToolBar"))
// 		{
// 			FToolMenuSection& Section = TB->FindOrAddSection("SimpleCollisionForge");
// 			Section.AddDynamicEntry("SCFToolbarButton", FNewToolMenuSectionDelegate::CreateLambda([this](FToolMenuSection& InSection)
// 			{
// 				UAssetEditorToolkitMenuContext* Ctx = InSection.FindContext<UAssetEditorToolkitMenuContext>();
// 				if (!Ctx || !Ctx->Toolkit.IsValid()) { return; }
// 				UStaticMesh* Mesh = nullptr;
// 				if (const TArray<UObject*>* Objs = Ctx->Toolkit.Pin()->GetObjectsCurrentlyBeingEdited())
// 				{
// 					for (UObject* O : *Objs)
// 					{
// 						Mesh = Cast<UStaticMesh>(O);
// 						if (Mesh) { break; }
// 					}
// 				}
// 				if (!Mesh) { return; }
// 				TWeakObjectPtr<UStaticMesh> WeakMesh(Mesh);
// 				InSection.AddEntry(FToolMenuEntry::InitToolBarButton(
// 					"SCFOpenFromMeshEditor",
// 					FUIAction(FExecuteAction::CreateLambda([this, WeakMesh]() { OpenWindow(WeakMesh.Get()); })),
// 					LOCTEXT("MeshEditorBtn", "Simple Collision Forge"),
// 					LOCTEXT("MeshEditorBtnTip", "Generate simplified box collision for this mesh."),
// 					FSlateIcon()));
// 			}));
// 		}
// #endif
// 	}
//
// 	void OpenWindow(UStaticMesh* Mesh)
// 	{
// 		USCFToolSettings* Settings = GetMutableDefault<USCFToolSettings>();
// 		if (Mesh)
// 		{
// 			Settings->TargetMesh = Mesh;
// 		}
//
// 		if (Window.IsValid())
// 		{
// 			if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 			Window->BringToFront();
// 			return;
// 		}
//
// 		FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
// 		FDetailsViewArgs Args;
// 		Args.bAllowSearch = true;
// 		Args.bHideSelectionTip = true;
// 		Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
// 		DetailsView = PropertyModule.CreateDetailView(Args);
// 		DetailsView->SetObject(Settings);
//
// 		auto MakeButton = [this, Settings](const FString& Label, const FString& Tip, void (USCFToolSettings::*Fn)()) -> TSharedRef<SWidget>
// 		{
// 			return SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(FText::FromString(Label))
// 				.ToolTipText(FText::FromString(Tip))
// 				.OnClicked_Lambda([this, Settings, Fn, Label]()
// 				{
// 					UE_LOG(LogSCFModule, Log, TEXT("Button pressed: %s"), *Label);
// 					(Settings->*Fn)();
// 					if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 					return FReply::Handled();
// 				});
// 		};
//
// 		const TSharedRef<SWidget> Content =
// 			SNew(SVerticalBox)
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f) // SCF_PICKMODE (this slot)
// 			[
// 				SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(LOCTEXT("PickBtn", "Pick in viewport (toggle mode)"))
// 				.ToolTipText(LOCTEXT("PickTip", "Select a Static Mesh actor in the level, then click vertices / planes directly in the viewport. Preview shows what Auto would build."))
// 				.OnClicked_Lambda([this]() { TogglePickMode(); return FReply::Handled(); })
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("AutoHdr", "Auto (whole mesh)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate"), TEXT("Detect planes on Target Mesh and add boxes."), &USCFToolSettings::GenerateAuto) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Remove generated"), TEXT("Remove boxes made by this tool (SCF_*)."), &USCFToolSettings::RemoveGeneratedBoxes) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("ChainHdr", "LOD chain / batch (separate meshes per LOD)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Find LODs by name"), TEXT("Look for Name_LOD0, Name_LOD1... next to the Target Mesh."), &USCFToolSettings::FindLODsByName) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate for LOD chain"), TEXT("Build collision for every mesh in 'LOD Meshes' (found automatically if empty)."), &USCFToolSettings::GenerateForLODChain) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on folder"), TEXT("Process 'Batch Folder' according to 'Batch Mode'."), &USCFToolSettings::RunOnFolder) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on Content Browser selection"), TEXT("Process the selected folders / meshes according to 'Batch Mode'."), &USCFToolSettings::RunOnContentBrowserSelection) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 			[
// 				SNew(STextBlock).Text(LOCTEXT("MarkerHdr", "Markers (select the mesh actor in the level)"))
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Spawn marker"), TEXT("Spawn a marker at the selected mesh actor."), &USCFToolSettings::SpawnMarker) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Snap to vertices"), TEXT("Move markers to the nearest mesh vertex."), &USCFToolSettings::SnapMarkersToVertices) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Delete markers"), TEXT("Delete all markers in the level."), &USCFToolSettings::DeleteAllMarkers) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Box from markers"), TEXT("3+ markers -> one box."), &USCFToolSettings::CreateBoxFromMarkers) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Planes from markers"), TEXT("Marker near a face -> that whole plane becomes box(es)."), &USCFToolSettings::CreatePlanesFromMarkers) ]
// 			]
// 			+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 6.f, 0.f, 0.f)
// 			[
// 				DetailsView.ToSharedRef()
// 			];
//
// 		// own 3D preview (left) + settings and buttons (right)
// 		ViewportWidget = SNew(SSCFPreviewViewport);
// 		DetailsView->OnFinishedChangingProperties().AddLambda([this](const FPropertyChangedEvent&)
// 		{
// 			if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
// 		});
//
// 		auto ViewBtn = [this](const FString& Label, const FString& Tip, void (FSCFPreviewClient::*Fn)()) -> TSharedRef<SWidget>
// 		{
// 			return SNew(SButton)
// 				.HAlign(HAlign_Center)
// 				.Text(FText::FromString(Label))
// 				.ToolTipText(FText::FromString(Tip))
// 				.OnClicked_Lambda([this, Fn]()
// 				{
// 					if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid())
// 					{
// 						(ViewportWidget->GetPreviewClient().Get()->*Fn)();
// 					}
// 					return FReply::Handled();
// 				});
// 		};
//
// 		const TSharedRef<SWidget> Left =
// 			SNew(SVerticalBox)
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create picked (Enter)"), TEXT("3+ markers -> one box; picked planes -> boxes / triangles."), &FSCFPreviewClient::CommitPicks) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create all (A)"), TEXT("Build everything shown in the preview that is not excluded (red)."), &FSCFPreviewClient::AutoAll) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Undo (Backspace)"), TEXT("Remove the last marker / picked plane."), &FSCFPreviewClient::UndoLast) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Clear (C)"), TEXT("Remove all markers and picked planes."), &FSCFPreviewClient::ClearPicks) ]
// 			]
// 			+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
// 			[
// 				SNew(SHorizontalBox)
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Preview on/off (P)"), TEXT("Show or hide the planned shapes."), &FSCFPreviewClient::TogglePreview) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Refresh (R)"), TEXT("Re-analyse the mesh with the current settings."), &FSCFPreviewClient::Rebuild) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Show collision"), TEXT("Show / hide the mesh's current collision in the preview."), &FSCFPreviewClient::ToggleCollisionView) ]
// 				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Focus"), TEXT("Frame the mesh."), &FSCFPreviewClient::FocusMesh) ]
// 			]
// 			+ SVerticalBox::Slot().FillHeight(1.f)
// 			[
// 				ViewportWidget.ToSharedRef()
// 			];
//
// 		Window = SNew(SWindow)
// 			.Title(LOCTEXT("WindowTitle", "Simple Collision Forge"))
// 			.ClientSize(FVector2D(1400.0, 850.0))
// 			.SupportsMaximize(true)
// 			.SupportsMinimize(true)
// 			[
// 				SNew(SSplitter)
// 				.Orientation(Orient_Horizontal)
// 				+ SSplitter::Slot().Value(0.62f)[ Left ]
// 				+ SSplitter::Slot().Value(0.38f)[ Content ]
// 			];
// 		Window->SetOnWindowClosed(FOnWindowClosed::CreateRaw(this, &FSimpleCollisionForgeModule::OnWindowClosed));
// 		FSlateApplication::Get().AddWindow(Window.ToSharedRef());
// 	}
//
// 	void TogglePickMode() // SCF_PICKMODE
// 	{
// 		FEditorModeTools& Tools = GLevelEditorModeTools();
// 		if (Tools.IsModeActive(USCFPickMode::EM_ID))
// 		{
// 			Tools.DeactivateMode(USCFPickMode::EM_ID);
// 			return;
// 		}
// 		if (!SCFEditorUtils::GetSelectedMeshComponent())
// 		{
// 			SCFEditorUtils::Toast(TEXT("Select a Static Mesh actor in the level first."), false);
// 			return;
// 		}
// 		Tools.ActivateMode(USCFPickMode::EM_ID);
// 	}
//
// 	void OnWindowClosed(const TSharedRef<SWindow>&)
// 	{
// 		ViewportWidget.Reset();
// 		Window.Reset();
// 		DetailsView.Reset();
// 	}
//
// 	TSharedPtr<SWindow> Window;
// 	TSharedPtr<IDetailsView> DetailsView;
// 	TSharedPtr<SSCFPreviewViewport> ViewportWidget;
// };
//
// IMPLEMENT_MODULE(FSimpleCollisionForgeModule, SimpleCollisionForge)
//
// #undef LOCTEXT_NAMESPACE