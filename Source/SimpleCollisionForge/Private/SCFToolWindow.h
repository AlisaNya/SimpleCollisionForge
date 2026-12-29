// todo : new3 

#pragma once

#include "CoreMinimal.h"

class IDetailsView;
class SBox;
class SDockTab;
class SSCFPreviewViewport;
class UStaticMesh;
// struct FSpawnTabArgs;
class FSpawnTabArgs;
template <typename T> class SComboBox;

/**
 * The tool's UI: one dockable editor tab holding the 3D preview (left, collapsible) and the settings / buttons (right).
 * The module only registers the tab and the menu entries; everything the window shows and does lives here.
 */
class FSCFToolWindow
{
public:
	/** Registers the dockable tab (module startup / shutdown). */
	static void Register();
	static void Unregister();

	/** Opens (or focuses) the tab; a non-null Mesh becomes the Target Mesh. */
	static void Open(UStaticMesh* Mesh);

private:
	TSharedRef<SDockTab> SpawnTab(const FSpawnTabArgs& Args);
	TSharedRef<SWidget> BuildUI();
	void RebuildBody();
	void RefreshPresetItems(const FString& Select);
	void TogglePickMode();
	void OnTabClosed();

	const FName TabId = FName(TEXT("SimpleCollisionForgeTab"));

	bool bViewportOpen = true;
	float ViewportFraction = 0.6f;

	TArray<TSharedPtr<FString>> PresetItems;
	TSharedPtr<FString> SelectedPreset;
	TSharedPtr<SComboBox<TSharedPtr<FString>>> PresetCombo;
	FString PresetNameText;

	TWeakPtr<SDockTab> Tab;
	TSharedPtr<SBox> BodyBox;
	TSharedPtr<SWidget> SettingsPanel;
	TSharedPtr<SWidget> PreviewPanel;
	TSharedPtr<IDetailsView> DetailsView;
	TSharedPtr<SSCFPreviewViewport> ViewportWidget;
};

// todo : all other 

// #pragma once
//
// #include "CoreMinimal.h"
//
// class IDetailsView;
// class SBox;
// class SDockTab;
// class SSCFPreviewViewport;
// class UStaticMesh;
// struct FSpawnTabArgs;
// template <typename T> class SComboBox;
//
// /**
//  * The tool's UI: one dockable editor tab holding the 3D preview (left, collapsible) and the settings / buttons (right).
//  * The module only registers the tab and the menu entries; everything the window shows and does lives here.
//  */
// class FSCFToolWindow
// {
// public:
// 	/** Registers the nomad tab spawner (call from StartupModule). */
// 	void RegisterTab();
// 	void UnregisterTab();
//
// 	/** Opens (or focuses) the tab; a non-null Mesh becomes the Target Mesh. */
// 	void Open(UStaticMesh* Mesh);
//
// private:
// 	TSharedRef<SDockTab> SpawnTab(const FSpawnTabArgs& Args);
// 	TSharedRef<SWidget> BuildUI();
// 	void RebuildBody();
// 	void RefreshPresetItems(const FString& Select);
// 	void TogglePickMode();
// 	void OnTabClosed();
//
// 	const FName TabId = FName(TEXT("SimpleCollisionForgeTab"));
//
// 	bool bViewportOpen = true;
// 	float ViewportFraction = 0.6f;
//
// 	TArray<TSharedPtr<FString>> PresetItems;
// 	TSharedPtr<FString> SelectedPreset;
// 	TSharedPtr<SComboBox<TSharedPtr<FString>>> PresetCombo;
// 	FString PresetNameText;
//
// 	TWeakPtr<SDockTab> Tab;
// 	TSharedPtr<SBox> BodyBox;
// 	TSharedPtr<SWidget> SettingsPanel;
// 	TSharedPtr<SWidget> PreviewPanel;
// 	TSharedPtr<IDetailsView> DetailsView;
// 	TSharedPtr<SSCFPreviewViewport> ViewportWidget;
// };