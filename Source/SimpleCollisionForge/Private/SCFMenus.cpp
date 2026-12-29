// Copyright 2026 UnrealEssence. All Rights Reserved.

#include "SCFMenus.h"

#include "SCFEditorUtils.h"
#include "SCFSettings.h"
#include "SCFToolWindow.h"

#include "AssetRegistry/AssetData.h"
#include "ContentBrowserMenuContexts.h"
#include "Engine/StaticMesh.h"
#include "ToolMenus.h"

// The Static Mesh Editor toolbar button is best-effort: if this header is missing in your engine version,
// the button is simply not compiled; the Content Browser menu and Tools menu still work.
#if __has_include("Toolkits/AssetEditorToolkitMenuContext.h")
	#include "Toolkits/AssetEditorToolkit.h"
	#include "Toolkits/AssetEditorToolkitMenuContext.h"
	#define SCF_HAS_TOOLKIT_CONTEXT 1
#else
	#define SCF_HAS_TOOLKIT_CONTEXT 0
#endif

#define LOCTEXT_NAMESPACE "SimpleCollisionForge"

namespace
{
	const FName OwnerName(TEXT("SimpleCollisionForge"));
	FDelegateHandle GStartupHandle;
}

void FSCFMenus::Register()
{
	GStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&FSCFMenus::BuildMenus));
}

void FSCFMenus::Unregister()
{
	if (UObjectInitialized())
	{
		UToolMenus::UnRegisterStartupCallback(GStartupHandle);
		UToolMenus::UnregisterOwner(OwnerName);
	}
	GStartupHandle.Reset();
}

void FSCFMenus::BuildMenus()
{
	FToolMenuOwnerScoped OwnerScoped(OwnerName);
	UToolMenus* Menus = UToolMenus::Get();

	// Level editor: Tools menu
	if (UToolMenu* Tools = Menus->ExtendMenu("LevelEditor.MainMenu.Tools"))
	{
		FToolMenuSection& Section = Tools->FindOrAddSection("SimpleCollisionForge", LOCTEXT("SCFSection", "Simple Collision Forge"));
		Section.AddMenuEntry(
			"SCFOpenWindow",
			LOCTEXT("OpenTool", "Simple Collision Forge..."),
			LOCTEXT("OpenToolTip", "Build simplified box collision from a mesh's planes or from vertex markers."),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateStatic(&FSCFToolWindow::Open, (UStaticMesh*)nullptr)));
	}

	// Content Browser: right click on a Static Mesh
	if (UToolMenu* CB = Menus->ExtendMenu("ContentBrowser.AssetContextMenu.StaticMesh"))
	{
		FToolMenuSection& Section = CB->FindOrAddSection("GetAssetActions");
		Section.AddDynamicEntry("SCFContextEntries", FNewToolMenuSectionDelegate::CreateLambda([](FToolMenuSection& InSection)
		{
			const UContentBrowserAssetContextMenuContext* Ctx = InSection.FindContext<UContentBrowserAssetContextMenuContext>();
			if (!Ctx) { return; }
			TArray<FAssetData> Selected = Ctx->SelectedAssets;
			if (Selected.Num() == 0) { return; }

			InSection.AddMenuEntry(
				"SCFQuickGenerate",
				LOCTEXT("QuickGen", "Simple Collision Forge: Generate (current settings)"),
				LOCTEXT("QuickGenTip", "Detect planes and add thin box collision using the settings from the tool window."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateLambda([Selected]()
				{
					const USCFToolSettings* S = GetDefault<USCFToolSettings>();
					for (const FAssetData& AD : Selected)
					{
						if (UStaticMesh* Mesh = Cast<UStaticMesh>(AD.GetAsset()))
						{
							const FSCFResult R = SCFEditorUtils::GenerateAuto(Mesh, *S);
							SCFEditorUtils::Toast(R.Message, R.bOk);
						}
					}
				})));

			InSection.AddMenuEntry(
				"SCFOpenFromBrowser",
				LOCTEXT("OpenFromCB", "Simple Collision Forge: Open tool"),
				LOCTEXT("OpenFromCBTip", "Open the tool window with this mesh as target."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateLambda([Selected]()
				{
					UStaticMesh* Mesh = Cast<UStaticMesh>(Selected[0].GetAsset());
					FSCFToolWindow::Open(Mesh);
				})));
		}));
	}

#if SCF_HAS_TOOLKIT_CONTEXT
	// Static Mesh Editor toolbar (menu name taken from the engine; if it differs in your version no button appears).
	if (UToolMenu* TB = Menus->ExtendMenu("AssetEditor.StaticMeshEditor.ToolBar"))
	{
		FToolMenuSection& Section = TB->FindOrAddSection("SimpleCollisionForge");
		Section.AddDynamicEntry("SCFToolbarButton", FNewToolMenuSectionDelegate::CreateLambda([](FToolMenuSection& InSection)
		{
			UAssetEditorToolkitMenuContext* Ctx = InSection.FindContext<UAssetEditorToolkitMenuContext>();
			if (!Ctx || !Ctx->Toolkit.IsValid()) { return; }
			UStaticMesh* Mesh = nullptr;
			if (const TArray<UObject*>* Objs = Ctx->Toolkit.Pin()->GetObjectsCurrentlyBeingEdited())
			{
				for (UObject* O : *Objs)
				{
					Mesh = Cast<UStaticMesh>(O);
					if (Mesh) { break; }
				}
			}
			if (!Mesh) { return; }
			TWeakObjectPtr<UStaticMesh> WeakMesh(Mesh);
			InSection.AddEntry(FToolMenuEntry::InitToolBarButton(
				"SCFOpenFromMeshEditor",
				FUIAction(FExecuteAction::CreateLambda([WeakMesh]() { FSCFToolWindow::Open(WeakMesh.Get()); })),
				LOCTEXT("MeshEditorBtn", "Simple Collision Forge"),
				LOCTEXT("MeshEditorBtnTip", "Generate simplified box collision for this mesh."),
				FSlateIcon()));
		}));
	}
#endif
}


#undef LOCTEXT_NAMESPACE
