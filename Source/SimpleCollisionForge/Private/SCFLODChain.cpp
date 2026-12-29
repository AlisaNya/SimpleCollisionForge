// Copyright 2026 UnrealEssence. All Rights Reserved.

#include "SCFLODChain.h"

#include "SCFSettings.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Misc/MessageDialog.h"
#include "Misc/PackageName.h"

DEFINE_LOG_CATEGORY_STATIC(LogSCFChain, Log, All);

namespace
{
	FString FolderOf(const UObject* Obj)
	{
		return FPackageName::GetLongPackagePath(Obj->GetOutermost()->GetName());
	}

	int32 TriangleCount(UStaticMesh* Mesh)
	{
		const FStaticMeshRenderData* RD = Mesh ? Mesh->GetRenderData() : nullptr;
		if (!RD || RD->LODResources.Num() == 0) { return 0; }
		return RD->LODResources[0].GetNumTriangles();
	}

	/** Content Browser reports virtual paths such as /All/Game/Props; convert to a package path. */
	FString NormalizeFolder(FString Path)
	{
		Path.TrimStartAndEndInline();
		if (Path.StartsWith(TEXT("/All/"))) { Path.RightChopInline(4); }
		while (Path.Len() > 1 && Path.EndsWith(TEXT("/"))) { Path.LeftChopInline(1); }
		return Path;
	}
}

namespace SCFLODChain
{
	bool ParseLODName(const FString& Name, FString& OutBase, int32& OutLOD)
	{
		int32 Pos = INDEX_NONE;
		if (!Name.FindLastChar(TEXT('_'), Pos) || Pos <= 0) { return false; }
		const FString Tail = Name.Mid(Pos + 1);
		if (Tail.Len() < 4 || !Tail.Left(3).Equals(TEXT("LOD"), ESearchCase::IgnoreCase)) { return false; }
		const FString Digits = Tail.Mid(3);
		if (!Digits.IsNumeric() || Digits.Contains(TEXT("."))|| Digits.Contains(TEXT("-"))) { return false; }
		OutBase = Name.Left(Pos);
		OutLOD = FCString::Atoi(*Digits);
		return OutLOD >= 0 && OutLOD < 64;
	}

	void GetMeshesInFolder(const FString& PackagePath, TArray<UStaticMesh*>& Out)
	{
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*PackagePath), Assets, /*bRecursive=*/false);
		const FTopLevelAssetPath MeshClass = UStaticMesh::StaticClass()->GetClassPathName();
		for (const FAssetData& AD : Assets)
		{
			if (AD.AssetClassPath != MeshClass) { continue; }
			if (UStaticMesh* M = Cast<UStaticMesh>(AD.GetAsset())) { Out.AddUnique(M); }
		}
	}

	void FindChainByName(UStaticMesh* Mesh, TArray<UStaticMesh*>& OutByLOD)
	{
		OutByLOD.Reset();
		if (!Mesh) { return; }

		FString Base;
		int32 Dummy = 0;
		if (!ParseLODName(Mesh->GetName(), Base, Dummy)) { Base = Mesh->GetName(); }

		TArray<UStaticMesh*> Siblings;
		GetMeshesInFolder(FolderOf(Mesh), Siblings);

		for (UStaticMesh* M : Siblings)
		{
			FString B;
			int32 L = 0;
			if (ParseLODName(M->GetName(), B, L) && B.Equals(Base, ESearchCase::IgnoreCase))
			{
				if (OutByLOD.Num() <= L) { OutByLOD.SetNumZeroed(L + 1); }
				OutByLOD[L] = M;
			}
		}
		// the un-suffixed mesh (SM_Tree) counts as LOD0 when no explicit _LOD0 exists
		if (Mesh->GetName().Equals(Base, ESearchCase::IgnoreCase) && OutByLOD.Num() > 0 && !OutByLOD[0])
		{
			OutByLOD[0] = Mesh;
		}
		if (OutByLOD.Num() == 0) { OutByLOD.Add(Mesh); }
		UE_LOG(LogSCFChain, Log, TEXT("LOD chain of %s: %d slot(s) by name '%s_LODn'"), *Mesh->GetName(), OutByLOD.Num(), *Base);
	}

	FSCFResult GenerateForMeshes(const TArray<UStaticMesh*>& Meshes, const USCFToolSettings& S)
	{
		FSCFResult Total;
		int32 Ok = 0, Tried = 0;
		for (UStaticMesh* M : Meshes)
		{
			if (!M) { continue; }
			++Tried;
			const FSCFResult R = SCFEditorUtils::GenerateAuto(M, S);
			UE_LOG(LogSCFChain, Log, TEXT("%s: %s"), *M->GetName(), *R.Message);
			if (R.bOk) { ++Ok; Total.Boxes += R.Boxes; Total.Planes += R.Planes; }
		}
		Total.bOk = Ok > 0;
		Total.Message = FString::Printf(TEXT("Collision built for %d of %d mesh(es), %d shape(s) in total. Details: LogSCF / LogSCFChain."), Ok, Tried, Total.Boxes);
		return Total;
	}

	void GetContentBrowserSelection(TArray<FString>& OutFolders, TArray<UStaticMesh*>& OutMeshes)
	{
		FContentBrowserModule& CB = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
		TArray<FAssetData> Assets;
		CB.Get().GetSelectedAssets(Assets);
		for (const FAssetData& AD : Assets)
		{
			if (UStaticMesh* M = Cast<UStaticMesh>(AD.GetAsset())) { OutMeshes.AddUnique(M); }
		}
		TArray<FString> Folders;
		CB.Get().GetSelectedFolders(Folders);
		for (const FString& F : Folders) { OutFolders.AddUnique(NormalizeFolder(F)); }
	}

	namespace
	{
		/** Returns true if the chain was set up (and renamed when requested). */
		bool PrepareChain(TArray<UStaticMesh*>& Meshes, USCFToolSettings& S, FString& OutNote)
		{
			// most detailed first
			Meshes.StableSort([](UStaticMesh& A, UStaticMesh& B) { return TriangleCount(&A) > TriangleCount(&B); });

			S.LODMeshes.Reset();
			for (UStaticMesh* M : Meshes) { S.LODMeshes.Add(M); }

			if (S.BatchMode != ESCFBatchMode::FolderIsLODChain_Rename)
			{
				OutNote = TEXT("Meshes ordered by triangle count and put into 'LOD Meshes' (no rename).");
				return true;
			}

			FString Base;
			int32 Dummy = 0;
			if (!ParseLODName(Meshes[0]->GetName(), Base, Dummy)) { Base = Meshes[0]->GetName(); }
			const FString Folder = FolderOf(Meshes[0]);

			IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
			TArray<FAssetRenameData> Renames;
			FString Preview;
			for (int32 i = 0; i < Meshes.Num(); ++i)
			{
				const FString NewName = FString::Printf(TEXT("%s_LOD%d"), *Base, i);
				if (Meshes[i]->GetName() == NewName) { continue; }
				const FSoftObjectPath Target(Folder / NewName + TEXT(".") + NewName);
				if (AR.GetAssetByObjectPath(Target).IsValid())
				{
					OutNote = FString::Printf(TEXT("Rename cancelled: an asset named %s already exists in %s."), *NewName, *Folder);
					return false;
				}
				Renames.Emplace(Meshes[i], Folder, NewName);
				Preview += FString::Printf(TEXT("\n%s  ->  %s  (%d tris)"), *Meshes[i]->GetName(), *NewName, TriangleCount(Meshes[i]));
			}
			if (Renames.Num() == 0)
			{
				OutNote = TEXT("Names already follow Name_LODn.");
				return true;
			}

			const FText Msg = FText::FromString(FString::Printf(TEXT("Rename %d mesh(es) in %s?\nOrdered by triangle count (most detailed = LOD0). Redirectors are fixed by the editor.%s"), Renames.Num(), *Folder, *Preview));
			if (FMessageDialog::Open(EAppMsgType::YesNo, Msg) != EAppReturnType::Yes)
			{
				OutNote = TEXT("Rename declined; meshes were only put into 'LOD Meshes'.");
				return true;
			}
			FAssetToolsModule::GetModule().Get().RenameAssets(Renames);
			OutNote = FString::Printf(TEXT("Renamed %d mesh(es) to %s_LODn."), Renames.Num(), *Base);
			return true;
		}
	}

	FSCFResult RunOnFolders(const TArray<FString>& Folders, const TArray<UStaticMesh*>& LooseMeshes, USCFToolSettings& S)
	{
		FSCFResult R;
		TArray<UStaticMesh*> ToProcess;
		FString Notes;

		for (const FString& RawFolder : Folders)
		{
			const FString Folder = NormalizeFolder(RawFolder);
			if (Folder.IsEmpty() || Folder == TEXT("/")) { continue; }
			TArray<UStaticMesh*> InFolder;
			GetMeshesInFolder(Folder, InFolder);
			if (InFolder.Num() == 0)
			{
				Notes += FString::Printf(TEXT(" %s: no static meshes."), *Folder);
				continue;
			}
			if (S.BatchMode != ESCFBatchMode::ProcessEachMesh)
			{
				FString Note;
				if (PrepareChain(InFolder, S, Note)) { Notes += TEXT(" ") + Note; }
				else { Notes += TEXT(" ") + Note; continue; }
			}
			for (UStaticMesh* M : InFolder) { ToProcess.AddUnique(M); }
		}
		for (UStaticMesh* M : LooseMeshes) { ToProcess.AddUnique(M); }

		if (ToProcess.Num() == 0)
		{
			R.Message = TEXT("Nothing to process. Pick a Batch Folder, or select folders / meshes in the Content Browser.") + Notes;
			return R;
		}
		R = GenerateForMeshes(ToProcess, S);
		R.Message += Notes;
		return R;
	}
}