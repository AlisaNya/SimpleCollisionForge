// todo : new3 

#include "SCFToolWindow.h"

#include "SCFEditorUtils.h"
#include "SCFSettings.h"
#include "SCFPreviewViewport.h"
#include "SCFPresets.h"
#include "SCFPickMode.h"
#include "EditorModeManager.h"

#include "Engine/StaticMesh.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "IDetailsView.h"
#include "PropertyEditorModule.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogSCFWindow, Log, All);

#define LOCTEXT_NAMESPACE "SimpleCollisionForge"

namespace
{
	TUniquePtr<FSCFToolWindow> GInstance;
}

void FSCFToolWindow::Register()
{
	GInstance = MakeUnique<FSCFToolWindow>();
	FSCFToolWindow* Self = GInstance.Get();
	// a nomad tab: can be docked next to any other editor tab or left floating
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(Self->TabId, FOnSpawnTab::CreateRaw(Self, &FSCFToolWindow::SpawnTab))
		.SetDisplayName(LOCTEXT("WindowTitle", "Simple Collision Forge"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);
}

void FSCFToolWindow::Unregister()
{
	if (!GInstance.IsValid()) { return; }
	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(GInstance->TabId);
	}
	if (TSharedPtr<SDockTab> T = GInstance->Tab.Pin()) { T->RequestCloseTab(); }
	GInstance->OnTabClosed();
	GInstance.Reset();
}

void FSCFToolWindow::Open(UStaticMesh* Mesh)
{
	if (!GInstance.IsValid()) { return; }
	USCFToolSettings* Settings = GetMutableDefault<USCFToolSettings>();
	if (Mesh)
	{
		Settings->TargetMesh = Mesh;
	}
	FGlobalTabmanager::Get()->TryInvokeTab(GInstance->TabId);
	if (GInstance->DetailsView.IsValid()) { GInstance->DetailsView->ForceRefresh(); }
}

TSharedRef<SDockTab> FSCFToolWindow::SpawnTab(const FSpawnTabArgs&)
{
	TSharedRef<SDockTab> NewTab = SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		.Label(LOCTEXT("WindowTitle", "Simple Collision Forge"))
		.OnTabClosed_Lambda([this](TSharedRef<SDockTab>) { OnTabClosed(); })
		[
			BuildUI()
		];
	Tab = NewTab;
	return NewTab;
}

TSharedRef<SWidget> FSCFToolWindow::BuildUI()
{
	USCFToolSettings* Settings = GetMutableDefault<USCFToolSettings>();
	SCFPresets::EnsureDefaults();
	RefreshPresetItems(Settings->LastPresetName);
	PresetNameText = Settings->LastPresetName;

	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs Args;
	Args.bAllowSearch = true;
	Args.bHideSelectionTip = true;
	Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	DetailsView = PropertyModule.CreateDetailView(Args);
	DetailsView->SetObject(Settings);

	auto MakeButton = [this, Settings](const FString& Label, const FString& Tip, void (USCFToolSettings::*Fn)()) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.HAlign(HAlign_Center)
			.Text(FText::FromString(Label))
			.ToolTipText(FText::FromString(Tip))
			.OnClicked_Lambda([this, Settings, Fn, Label]()
			{
				UE_LOG(LogSCFWindow, Log, TEXT("Button pressed: %s"), *Label);
				(Settings->*Fn)();
				if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
				return FReply::Handled();
			});
	};

	auto RefreshAll = [this]()
	{
		if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
		if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
	};

	const TSharedRef<SWidget> PresetBar =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
		[
			SNew(STextBlock).Text(LOCTEXT("PresetHdr", "Detail preset (files in Config/SimpleCollisionForge/Presets)"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
			[
				SAssignNew(PresetCombo, SComboBox<TSharedPtr<FString>>)
				.OptionsSource(&PresetItems)
				.InitiallySelectedItem(SelectedPreset)
				.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item)
				{
					return SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : FString()));
				})
				.OnSelectionChanged_Lambda([this, Settings, RefreshAll](TSharedPtr<FString> Item, ESelectInfo::Type Info)
				{
					if (!Item.IsValid() || Info == ESelectInfo::Direct) { return; }
					FString Err;
					if (SCFPresets::Load(*Item, *Settings, Err))
					{
						SelectedPreset = Item;
						PresetNameText = *Item;
						RefreshAll();
						SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' applied."), **Item), true);
					}
					else
					{
						SCFEditorUtils::Toast(Err, false);
					}
				})
				[
					SNew(STextBlock).Text_Lambda([this]()
					{
						return FText::FromString(SelectedPreset.IsValid() ? *SelectedPreset : FString(TEXT("(choose a preset)")));
					})
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
			[
				SNew(SEditableTextBox)
				.HintText(LOCTEXT("PresetNameHint", "name for 'Save preset'"))
				.Text_Lambda([this]() { return FText::FromString(PresetNameText); })
				.OnTextChanged_Lambda([this](const FText& T) { PresetNameText = T.ToString(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("PresetSave", "Save preset"))
				.ToolTipText(LOCTEXT("PresetSaveTip", "Save the current detection / shape values under this name (overwrites a preset with the same name)."))
				.OnClicked_Lambda([this, Settings]()
				{
					const FString Name = SCFPresets::SanitizeName(PresetNameText);
					FString Err;
					if (SCFPresets::Save(Name, *Settings, Err))
					{
						Settings->LastPresetName = Name;
						RefreshPresetItems(Name);
						PresetNameText = Name;
						SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' saved."), *Name), true);
					}
					else
					{
						SCFEditorUtils::Toast(Err, false);
					}
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("PresetDelete", "Delete"))
				.ToolTipText(LOCTEXT("PresetDeleteTip", "Delete the selected preset file."))
				.OnClicked_Lambda([this, Settings]()
				{
					if (SelectedPreset.IsValid())
					{
						const FString Name = *SelectedPreset;
						SCFPresets::Delete(Name);
						Settings->LastPresetName.Reset();
						RefreshPresetItems(FString());
						SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' deleted."), *Name), true);
					}
					return FReply::Handled();
				})
			]
		];

	const TSharedRef<SWidget> Content =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			PresetBar
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f) // SCF_PICKMODE (this slot)
		[
			SNew(SButton)
			.HAlign(HAlign_Center)
			.Text(LOCTEXT("PickBtn", "Pick in viewport (toggle mode)"))
			.ToolTipText(LOCTEXT("PickTip", "Select a Static Mesh actor in the level, then click vertices / planes directly in the viewport. Preview shows what Auto would build."))
			.OnClicked_Lambda([this]() { TogglePickMode(); return FReply::Handled(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
		[
			SNew(STextBlock).Text(LOCTEXT("AutoHdr", "Auto (whole mesh)"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate"), TEXT("Detect planes on Target Mesh and add boxes."), &USCFToolSettings::GenerateAuto) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Remove generated"), TEXT("Remove boxes made by this tool (SCF_*)."), &USCFToolSettings::RemoveGeneratedBoxes) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
		[
			SNew(STextBlock).Text(LOCTEXT("ChainHdr", "LOD chain / batch (separate meshes per LOD)"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Find LODs by name"), TEXT("Look for Name_LOD0, Name_LOD1... next to the Target Mesh."), &USCFToolSettings::FindLODsByName) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate for LOD chain"), TEXT("Build collision for every mesh in 'LOD Meshes' (found automatically if empty)."), &USCFToolSettings::GenerateForLODChain) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on folder"), TEXT("Process 'Batch Folder' according to 'Batch Mode'."), &USCFToolSettings::RunOnFolder) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on Content Browser selection"), TEXT("Process the selected folders / meshes according to 'Batch Mode'."), &USCFToolSettings::RunOnContentBrowserSelection) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
		[
			SNew(STextBlock).Text(LOCTEXT("MarkerHdr", "Markers (select the mesh actor in the level)"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Spawn marker"), TEXT("Spawn a marker at the selected mesh actor."), &USCFToolSettings::SpawnMarker) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Snap to vertices"), TEXT("Move markers to the nearest mesh vertex."), &USCFToolSettings::SnapMarkersToVertices) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Delete markers"), TEXT("Delete all markers in the level."), &USCFToolSettings::DeleteAllMarkers) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Box from markers"), TEXT("3+ markers -> one box."), &USCFToolSettings::CreateBoxFromMarkers) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Planes from markers"), TEXT("Marker near a face -> that whole plane becomes box(es)."), &USCFToolSettings::CreatePlanesFromMarkers) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
		[
			SNew(STextBlock).Text(LOCTEXT("ZoneHdr", "Zones (own detail settings inside a box; 'Zone from picks' is in the preview toolbar)"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Add zone"), TEXT("Add a zone box around the centre of the mesh bounds; edit it in the Zones list."), &USCFToolSettings::AddZone) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Clear zones"), TEXT("Remove all zones."), &USCFToolSettings::ClearZones) ]
		]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 6.f, 0.f, 0.f)
		[
			DetailsView.ToSharedRef()
		];

	// own 3D preview (left) + settings and buttons (right)
	ViewportWidget = SNew(SSCFPreviewViewport);
	DetailsView->OnFinishedChangingProperties().AddLambda([this](const FPropertyChangedEvent&)
	{
		if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
	});

	auto ViewBtn = [this](const FString& Label, const FString& Tip, void (FSCFPreviewClient::*Fn)()) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.HAlign(HAlign_Center)
			.Text(FText::FromString(Label))
			.ToolTipText(FText::FromString(Tip))
			.OnClicked_Lambda([this, Fn]()
			{
				if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid())
				{
					(ViewportWidget->GetPreviewClient().Get()->*Fn)();
				}
				return FReply::Handled();
			});
	};

	const TSharedRef<SWidget> Left =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create picked (Enter)"), TEXT("3+ markers -> one box; picked planes -> boxes / triangles."), &FSCFPreviewClient::CommitPicks) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create all (A)"), TEXT("Build everything shown in the preview that is not excluded (red)."), &FSCFPreviewClient::AutoAll) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Undo (Backspace)"), TEXT("Remove the last marker / picked plane."), &FSCFPreviewClient::UndoLast) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Clear (C)"), TEXT("Remove all markers and picked planes."), &FSCFPreviewClient::ClearPicks) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Preview on/off (P)"), TEXT("Show or hide the planned shapes."), &FSCFPreviewClient::TogglePreview) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Refresh (R)"), TEXT("Re-analyse the mesh with the current settings."), &FSCFPreviewClient::Rebuild) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Show collision"), TEXT("Show / hide the mesh's current collision in the preview."), &FSCFPreviewClient::ToggleCollisionView) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Focus"), TEXT("Frame the mesh."), &FSCFPreviewClient::FocusMesh) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Front"), TEXT("Look at the mesh from +X."), &FSCFPreviewClient::ViewFront) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Back"), TEXT("Look from -X."), &FSCFPreviewClient::ViewBack) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Left"), TEXT("Look from -Y."), &FSCFPreviewClient::ViewLeft) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Right"), TEXT("Look from +Y."), &FSCFPreviewClient::ViewRight) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Top"), TEXT("Look from above."), &FSCFPreviewClient::ViewTop) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Bottom"), TEXT("Look from below."), &FSCFPreviewClient::ViewBottom) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Turn left"), TEXT("Orbit around the mesh by 20 degrees."), &FSCFPreviewClient::OrbitYawLeft) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Turn right"), TEXT("Orbit around the mesh by 20 degrees."), &FSCFPreviewClient::OrbitYawRight) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Tilt up"), TEXT("Orbit upwards by 15 degrees."), &FSCFPreviewClient::OrbitPitchUp) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Tilt down"), TEXT("Orbit downwards by 15 degrees."), &FSCFPreviewClient::OrbitPitchDown) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Flip 180"), TEXT("Jump to the opposite side."), &FSCFPreviewClient::OrbitFlip) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Zone from picks (Z)"), TEXT("Picked vertices -> a zone box with its own detail settings."), &FSCFPreviewClient::ZoneFromPicks) ]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			ViewportWidget.ToSharedRef()
		];

	// body: [preview | settings] with a draggable splitter, or only the settings when the preview is hidden.
	// Both parts keep a minimum width so neither can be dragged out of sight; resizing the tab keeps their proportion.
	BodyBox = SNew(SBox);
	SettingsPanel = Content;
	PreviewPanel = Left;
	RebuildBody();

	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox)
			.WidthOverride(20.f)
			[
				SNew(SButton)
				.ContentPadding(FMargin(0.f))
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.ToolTipText(LOCTEXT("ToggleViewportTip", "Show / hide the 3D preview."))
				.OnClicked_Lambda([this]() { bViewportOpen = !bViewportOpen; RebuildBody(); return FReply::Handled(); })
				[
					SNew(STextBlock).Text_Lambda([this]() { return bViewportOpen ? FText::FromString(TEXT("<")) : FText::FromString(TEXT(">")); })
				]
			]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			BodyBox.ToSharedRef()
		];
}

void FSCFToolWindow::RebuildBody()
{
	if (!BodyBox.IsValid()) { return; }
	if (!bViewportOpen)
	{
		BodyBox->SetContent(SettingsPanel.ToSharedRef());
		return;
	}
	BodyBox->SetContent(
		SNew(SSplitter)
		.Orientation(Orient_Horizontal)
		+ SSplitter::Slot()
		.MinSize(320.f)
		.Value(TAttribute<float>::CreateLambda([this]() { return ViewportFraction; }))
		.OnSlotResized(SSplitter::FOnSlotResized::CreateLambda([this](float V) { ViewportFraction = FMath::Clamp(V, 0.2f, 0.8f); }))
		[
			PreviewPanel.ToSharedRef()
		]
		+ SSplitter::Slot()
		.MinSize(360.f)
		.Value(TAttribute<float>::CreateLambda([this]() { return 1.f - ViewportFraction; }))
		[
			SettingsPanel.ToSharedRef()
		]);
}

void FSCFToolWindow::RefreshPresetItems(const FString& Select)
{
	PresetItems.Reset();
	SelectedPreset.Reset();
	for (const FString& N : SCFPresets::ListNames())
	{
		PresetItems.Add(MakeShared<FString>(N));
		if (N == Select) { SelectedPreset = PresetItems.Last(); }
	}
	if (PresetCombo.IsValid())
	{
		PresetCombo->RefreshOptions();
		// if (SelectedPreset.IsValid()) { PresetCombo->SetSelectedItem(SelectedPreset, ESelectInfo::Direct); } // TODO : ERROR  
		if (SelectedPreset.IsValid()) { PresetCombo->SetSelectedItem(SelectedPreset); } // todo : bug fix ?
	}
}

void FSCFToolWindow::TogglePickMode() // SCF_PICKMODE
{
	FEditorModeTools& Tools = GLevelEditorModeTools();
	if (Tools.IsModeActive(USCFPickMode::EM_ID))
	{
		Tools.DeactivateMode(USCFPickMode::EM_ID);
		return;
	}
	if (!SCFEditorUtils::GetSelectedMeshComponent())
	{
		SCFEditorUtils::Toast(TEXT("Select a Static Mesh actor in the level first."), false);
		return;
	}
	Tools.ActivateMode(USCFPickMode::EM_ID);
}

void FSCFToolWindow::OnTabClosed()
{
	ViewportWidget.Reset();
	PresetCombo.Reset();
	BodyBox.Reset();
	SettingsPanel.Reset();
	PreviewPanel.Reset();
	DetailsView.Reset();
	Tab.Reset();
}

#undef LOCTEXT_NAMESPACE

// todo : all other  

// #include "SCFToolWindow.h"
//
// #include "SCFEditorUtils.h"
// #include "SCFSettings.h"
// #include "SCFPreviewViewport.h"
// #include "SCFPresets.h"
// #include "SCFPickMode.h"
// #include "EditorModeManager.h"
//
// #include "Engine/StaticMesh.h"
// #include "Framework/Application/SlateApplication.h"
// #include "Framework/Docking/TabManager.h"
// #include "IDetailsView.h"
// #include "PropertyEditorModule.h"
// #include "Widgets/Docking/SDockTab.h"
// #include "Widgets/Input/SButton.h"
// #include "Widgets/Input/SComboBox.h"
// #include "Widgets/Input/SEditableTextBox.h"
// #include "Widgets/Layout/SBox.h"
// #include "Widgets/Layout/SSplitter.h"
// #include "Widgets/SBoxPanel.h"
// #include "Widgets/Text/STextBlock.h"
//
// DEFINE_LOG_CATEGORY_STATIC(LogSCFWindow, Log, All);
//
// #define LOCTEXT_NAMESPACE "SimpleCollisionForge"
//
// void FSCFToolWindow::RegisterTab()
// {
// 	// a nomad tab: can be docked next to any other editor tab or left floating
// 	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(TabId, FOnSpawnTab::CreateRaw(this, &FSCFToolWindow::SpawnTab))
// 		.SetDisplayName(LOCTEXT("WindowTitle", "Simple Collision Forge"))
// 		.SetMenuType(ETabSpawnerMenuType::Hidden);
// }
//
// void FSCFToolWindow::UnregisterTab()
// {
// 	if (FSlateApplication::IsInitialized())
// 	{
// 		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(TabId);
// 	}
// 	if (TSharedPtr<SDockTab> T = Tab.Pin()) { T->RequestCloseTab(); }
// 	OnTabClosed();
// }
//
// void FSCFToolWindow::Open(UStaticMesh* Mesh)
// {
// 	USCFToolSettings* Settings = GetMutableDefault<USCFToolSettings>();
// 	if (Mesh)
// 	{
// 		Settings->TargetMesh = Mesh;
// 	}
// 	FGlobalTabmanager::Get()->TryInvokeTab(TabId);
// 	if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// }
//
// TSharedRef<SDockTab> FSCFToolWindow::SpawnTab(const FSpawnTabArgs&)
// {
// 	TSharedRef<SDockTab> NewTab = SNew(SDockTab)
// 		.TabRole(ETabRole::NomadTab)
// 		.Label(LOCTEXT("WindowTitle", "Simple Collision Forge"))
// 		.OnTabClosed_Lambda([this](TSharedRef<SDockTab>) { OnTabClosed(); })
// 		[
// 			BuildUI()
// 		];
// 	Tab = NewTab;
// 	return NewTab;
// }
//
// TSharedRef<SWidget> FSCFToolWindow::BuildUI()
// {
// 	USCFToolSettings* Settings = GetMutableDefault<USCFToolSettings>();
// 	SCFPresets::EnsureDefaults();
// 	RefreshPresetItems(Settings->LastPresetName);
// 	PresetNameText = Settings->LastPresetName;
//
// 	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
// 	FDetailsViewArgs Args;
// 	Args.bAllowSearch = true;
// 	Args.bHideSelectionTip = true;
// 	Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
// 	DetailsView = PropertyModule.CreateDetailView(Args);
// 	DetailsView->SetObject(Settings);
//
// 	auto MakeButton = [this, Settings](const FString& Label, const FString& Tip, void (USCFToolSettings::*Fn)()) -> TSharedRef<SWidget>
// 	{
// 		return SNew(SButton)
// 			.HAlign(HAlign_Center)
// 			.Text(FText::FromString(Label))
// 			.ToolTipText(FText::FromString(Tip))
// 			.OnClicked_Lambda([this, Settings, Fn, Label]()
// 			{
// 				UE_LOG(LogSCFWindow, Log, TEXT("Button pressed: %s"), *Label);
// 				(Settings->*Fn)();
// 				if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 				return FReply::Handled();
// 			});
// 	};
//
// 	auto RefreshAll = [this]()
// 	{
// 		if (DetailsView.IsValid()) { DetailsView->ForceRefresh(); }
// 		if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
// 	};
//
// 	const TSharedRef<SWidget> PresetBar =
// 		SNew(SVerticalBox)
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 		[
// 			SNew(STextBlock).Text(LOCTEXT("PresetHdr", "Detail preset (files in Config/SimpleCollisionForge/Presets)"))
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
// 			[
// 				SAssignNew(PresetCombo, SComboBox<TSharedPtr<FString>>)
// 				.OptionsSource(&PresetItems)
// 				.InitiallySelectedItem(SelectedPreset)
// 				.OnGenerateWidget_Lambda([](TSharedPtr<FString> Item)
// 				{
// 					return SNew(STextBlock).Text(FText::FromString(Item.IsValid() ? *Item : FString()));
// 				})
// 				.OnSelectionChanged_Lambda([this, Settings, RefreshAll](TSharedPtr<FString> Item, ESelectInfo::Type Info)
// 				{
// 					if (!Item.IsValid() || Info == ESelectInfo::Direct) { return; }
// 					FString Err;
// 					if (SCFPresets::Load(*Item, *Settings, Err))
// 					{
// 						SelectedPreset = Item;
// 						PresetNameText = *Item;
// 						RefreshAll();
// 						SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' applied."), **Item), true);
// 					}
// 					else
// 					{
// 						SCFEditorUtils::Toast(Err, false);
// 					}
// 				})
// 				[
// 					SNew(STextBlock).Text_Lambda([this]()
// 					{
// 						return FText::FromString(SelectedPreset.IsValid() ? *SelectedPreset : FString(TEXT("(choose a preset)")));
// 					})
// 				]
// 			]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
// 			[
// 				SNew(SEditableTextBox)
// 				.HintText(LOCTEXT("PresetNameHint", "name for 'Save preset'"))
// 				.Text_Lambda([this]() { return FText::FromString(PresetNameText); })
// 				.OnTextChanged_Lambda([this](const FText& T) { PresetNameText = T.ToString(); })
// 			]
// 			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
// 			[
// 				SNew(SButton)
// 				.Text(LOCTEXT("PresetSave", "Save preset"))
// 				.ToolTipText(LOCTEXT("PresetSaveTip", "Save the current detection / shape values under this name (overwrites a preset with the same name)."))
// 				.OnClicked_Lambda([this, Settings]()
// 				{
// 					const FString Name = SCFPresets::SanitizeName(PresetNameText);
// 					FString Err;
// 					if (SCFPresets::Save(Name, *Settings, Err))
// 					{
// 						Settings->LastPresetName = Name;
// 						RefreshPresetItems(Name);
// 						PresetNameText = Name;
// 						SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' saved."), *Name), true);
// 					}
// 					else
// 					{
// 						SCFEditorUtils::Toast(Err, false);
// 					}
// 					return FReply::Handled();
// 				})
// 			]
// 			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
// 			[
// 				SNew(SButton)
// 				.Text(LOCTEXT("PresetDelete", "Delete"))
// 				.ToolTipText(LOCTEXT("PresetDeleteTip", "Delete the selected preset file."))
// 				.OnClicked_Lambda([this, Settings]()
// 				{
// 					if (SelectedPreset.IsValid())
// 					{
// 						const FString Name = *SelectedPreset;
// 						SCFPresets::Delete(Name);
// 						Settings->LastPresetName.Reset();
// 						RefreshPresetItems(FString());
// 						SCFEditorUtils::Toast(FString::Printf(TEXT("Preset '%s' deleted."), *Name), true);
// 					}
// 					return FReply::Handled();
// 				})
// 			]
// 		];
//
// 	const TSharedRef<SWidget> Content =
// 		SNew(SVerticalBox)
// 		+ SVerticalBox::Slot().AutoHeight()
// 		[
// 			PresetBar
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f) // SCF_PICKMODE (this slot)
// 		[
// 			SNew(SButton)
// 			.HAlign(HAlign_Center)
// 			.Text(LOCTEXT("PickBtn", "Pick in viewport (toggle mode)"))
// 			.ToolTipText(LOCTEXT("PickTip", "Select a Static Mesh actor in the level, then click vertices / planes directly in the viewport. Preview shows what Auto would build."))
// 			.OnClicked_Lambda([this]() { TogglePickMode(); return FReply::Handled(); })
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 		[
// 			SNew(STextBlock).Text(LOCTEXT("AutoHdr", "Auto (whole mesh)"))
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate"), TEXT("Detect planes on Target Mesh and add boxes."), &USCFToolSettings::GenerateAuto) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Remove generated"), TEXT("Remove boxes made by this tool (SCF_*)."), &USCFToolSettings::RemoveGeneratedBoxes) ]
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 		[
// 			SNew(STextBlock).Text(LOCTEXT("ChainHdr", "LOD chain / batch (separate meshes per LOD)"))
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Find LODs by name"), TEXT("Look for Name_LOD0, Name_LOD1... next to the Target Mesh."), &USCFToolSettings::FindLODsByName) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Generate for LOD chain"), TEXT("Build collision for every mesh in 'LOD Meshes' (found automatically if empty)."), &USCFToolSettings::GenerateForLODChain) ]
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on folder"), TEXT("Process 'Batch Folder' according to 'Batch Mode'."), &USCFToolSettings::RunOnFolder) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Run on Content Browser selection"), TEXT("Process the selected folders / meshes according to 'Batch Mode'."), &USCFToolSettings::RunOnContentBrowserSelection) ]
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 		[
// 			SNew(STextBlock).Text(LOCTEXT("MarkerHdr", "Markers (select the mesh actor in the level)"))
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Spawn marker"), TEXT("Spawn a marker at the selected mesh actor."), &USCFToolSettings::SpawnMarker) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Snap to vertices"), TEXT("Move markers to the nearest mesh vertex."), &USCFToolSettings::SnapMarkersToVertices) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Delete markers"), TEXT("Delete all markers in the level."), &USCFToolSettings::DeleteAllMarkers) ]
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Box from markers"), TEXT("3+ markers -> one box."), &USCFToolSettings::CreateBoxFromMarkers) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Planes from markers"), TEXT("Marker near a face -> that whole plane becomes box(es)."), &USCFToolSettings::CreatePlanesFromMarkers) ]
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 6.f, 6.f, 2.f)
// 		[
// 			SNew(STextBlock).Text(LOCTEXT("ZoneHdr", "Zones (own detail settings inside a box; 'Zone from picks' is in the preview toolbar)"))
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(6.f, 2.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Add zone"), TEXT("Add a zone box around the centre of the mesh bounds; edit it in the Zones list."), &USCFToolSettings::AddZone) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ MakeButton(TEXT("Clear zones"), TEXT("Remove all zones."), &USCFToolSettings::ClearZones) ]
// 		]
// 		+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 6.f, 0.f, 0.f)
// 		[
// 			DetailsView.ToSharedRef()
// 		];
//
// 	// own 3D preview (left) + settings and buttons (right)
// 	ViewportWidget = SNew(SSCFPreviewViewport);
// 	DetailsView->OnFinishedChangingProperties().AddLambda([this](const FPropertyChangedEvent&)
// 	{
// 		if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid()) { ViewportWidget->GetPreviewClient()->Rebuild(); }
// 	});
//
// 	auto ViewBtn = [this](const FString& Label, const FString& Tip, void (FSCFPreviewClient::*Fn)()) -> TSharedRef<SWidget>
// 	{
// 		return SNew(SButton)
// 			.HAlign(HAlign_Center)
// 			.Text(FText::FromString(Label))
// 			.ToolTipText(FText::FromString(Tip))
// 			.OnClicked_Lambda([this, Fn]()
// 			{
// 				if (ViewportWidget.IsValid() && ViewportWidget->GetPreviewClient().IsValid())
// 				{
// 					(ViewportWidget->GetPreviewClient().Get()->*Fn)();
// 				}
// 				return FReply::Handled();
// 			});
// 	};
//
// 	const TSharedRef<SWidget> Left =
// 		SNew(SVerticalBox)
// 		+ SVerticalBox::Slot().AutoHeight().Padding(4.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create picked (Enter)"), TEXT("3+ markers -> one box; picked planes -> boxes / triangles."), &FSCFPreviewClient::CommitPicks) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Create all (A)"), TEXT("Build everything shown in the preview that is not excluded (red)."), &FSCFPreviewClient::AutoAll) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Undo (Backspace)"), TEXT("Remove the last marker / picked plane."), &FSCFPreviewClient::UndoLast) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Clear (C)"), TEXT("Remove all markers and picked planes."), &FSCFPreviewClient::ClearPicks) ]
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Preview on/off (P)"), TEXT("Show or hide the planned shapes."), &FSCFPreviewClient::TogglePreview) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Refresh (R)"), TEXT("Re-analyse the mesh with the current settings."), &FSCFPreviewClient::Rebuild) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Show collision"), TEXT("Show / hide the mesh's current collision in the preview."), &FSCFPreviewClient::ToggleCollisionView) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Focus"), TEXT("Frame the mesh."), &FSCFPreviewClient::FocusMesh) ]
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 2.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Front"), TEXT("Look at the mesh from +X."), &FSCFPreviewClient::ViewFront) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Back"), TEXT("Look from -X."), &FSCFPreviewClient::ViewBack) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Left"), TEXT("Look from -Y."), &FSCFPreviewClient::ViewLeft) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Right"), TEXT("Look from +Y."), &FSCFPreviewClient::ViewRight) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Top"), TEXT("Look from above."), &FSCFPreviewClient::ViewTop) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Bottom"), TEXT("Look from below."), &FSCFPreviewClient::ViewBottom) ]
// 		]
// 		+ SVerticalBox::Slot().AutoHeight().Padding(4.f, 0.f, 4.f, 4.f)
// 		[
// 			SNew(SHorizontalBox)
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Turn left"), TEXT("Orbit around the mesh by 20 degrees."), &FSCFPreviewClient::OrbitYawLeft) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Turn right"), TEXT("Orbit around the mesh by 20 degrees."), &FSCFPreviewClient::OrbitYawRight) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Tilt up"), TEXT("Orbit upwards by 15 degrees."), &FSCFPreviewClient::OrbitPitchUp) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Tilt down"), TEXT("Orbit downwards by 15 degrees."), &FSCFPreviewClient::OrbitPitchDown) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Flip 180"), TEXT("Jump to the opposite side."), &FSCFPreviewClient::OrbitFlip) ]
// 			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[ ViewBtn(TEXT("Zone from picks (Z)"), TEXT("Picked vertices -> a zone box with its own detail settings."), &FSCFPreviewClient::ZoneFromPicks) ]
// 		]
// 		+ SVerticalBox::Slot().FillHeight(1.f)
// 		[
// 			ViewportWidget.ToSharedRef()
// 		];
//
// 	// body: [preview | settings] with a draggable splitter, or only the settings when the preview is hidden.
// 	// Both parts keep a minimum width so neither can be dragged out of sight; resizing the tab keeps their proportion.
// 	BodyBox = SNew(SBox);
// 	SettingsPanel = Content;
// 	PreviewPanel = Left;
// 	RebuildBody();
//
// 	return SNew(SHorizontalBox)
// 		+ SHorizontalBox::Slot().AutoWidth()
// 		[
// 			SNew(SBox)
// 			.WidthOverride(20.f)
// 			[
// 				SNew(SButton)
// 				.ContentPadding(FMargin(0.f))
// 				.HAlign(HAlign_Center)
// 				.VAlign(VAlign_Center)
// 				.ToolTipText(LOCTEXT("ToggleViewportTip", "Show / hide the 3D preview."))
// 				.OnClicked_Lambda([this]() { bViewportOpen = !bViewportOpen; RebuildBody(); return FReply::Handled(); })
// 				[
// 					SNew(STextBlock).Text_Lambda([this]() { return bViewportOpen ? FText::FromString(TEXT("<")) : FText::FromString(TEXT(">")); })
// 				]
// 			]
// 		]
// 		+ SHorizontalBox::Slot().FillWidth(1.f)
// 		[
// 			BodyBox.ToSharedRef()
// 		];
// }
//
// void FSCFToolWindow::RebuildBody()
// {
// 	if (!BodyBox.IsValid()) { return; }
// 	if (!bViewportOpen)
// 	{
// 		BodyBox->SetContent(SettingsPanel.ToSharedRef());
// 		return;
// 	}
// 	BodyBox->SetContent(
// 		SNew(SSplitter)
// 		.Orientation(Orient_Horizontal)
// 		+ SSplitter::Slot()
// 		.MinSize(320.f)
// 		.Value(TAttribute<float>::CreateLambda([this]() { return ViewportFraction; }))
// 		.OnSlotResized(SSplitter::FOnSlotResized::CreateLambda([this](float V) { ViewportFraction = FMath::Clamp(V, 0.2f, 0.8f); }))
// 		[
// 			PreviewPanel.ToSharedRef()
// 		]
// 		+ SSplitter::Slot()
// 		.MinSize(360.f)
// 		.Value(TAttribute<float>::CreateLambda([this]() { return 1.f - ViewportFraction; }))
// 		[
// 			SettingsPanel.ToSharedRef()
// 		]);
// }
//
// void FSCFToolWindow::RefreshPresetItems(const FString& Select)
// {
// 	PresetItems.Reset();
// 	SelectedPreset.Reset();
// 	for (const FString& N : SCFPresets::ListNames())
// 	{
// 		PresetItems.Add(MakeShared<FString>(N));
// 		if (N == Select) { SelectedPreset = PresetItems.Last(); }
// 	}
// 	if (PresetCombo.IsValid())
// 	{
// 		PresetCombo->RefreshOptions();
// 		if (SelectedPreset.IsValid()) { PresetCombo->SetSelectedItem(SelectedPreset, ESelectInfo::Direct); }
// 	}
// }
//
// void FSCFToolWindow::TogglePickMode() // SCF_PICKMODE
// {
// 	FEditorModeTools& Tools = GLevelEditorModeTools();
// 	if (Tools.IsModeActive(USCFPickMode::EM_ID))
// 	{
// 		Tools.DeactivateMode(USCFPickMode::EM_ID);
// 		return;
// 	}
// 	if (!SCFEditorUtils::GetSelectedMeshComponent())
// 	{
// 		SCFEditorUtils::Toast(TEXT("Select a Static Mesh actor in the level first."), false);
// 		return;
// 	}
// 	Tools.ActivateMode(USCFPickMode::EM_ID);
// }
//
// void FSCFToolWindow::OnTabClosed()
// {
// 	ViewportWidget.Reset();
// 	PresetCombo.Reset();
// 	BodyBox.Reset();
// 	SettingsPanel.Reset();
// 	PreviewPanel.Reset();
// 	DetailsView.Reset();
// 	Tab.Reset();
// }
//
// #undef LOCTEXT_NAMESPACE