// todo : new 

#include "SCFPresets.h"

#include "SCFSettings.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UnrealType.h"

namespace
{
	// Tuning properties stored in a preset. Target mesh, LOD chain, markers, zones and output options are NOT part of a preset.
	const TCHAR* GPresetProps[] = {
		TEXT("SourceLOD"), TEXT("LODMatchTolerance"), TEXT("LODMinCoverage"),
		TEXT("DetailLimit"), TEXT("DetailDensity"),
		TEXT("AngleTolerance"), TEXT("PlaneTolerance"), TEXT("MinPlaneArea"), TEXT("bMergeCoplanarPatches"), TEXT("bSkipDownFacingPlanes"),
		TEXT("Thickness"), TEXT("ThicknessMode"), TEXT("SingleBoxFillRatio"), TEXT("MinOpeningSize"), TEXT("MinBoxSize"),
		TEXT("MaxBoxesPerPlane"), TEXT("MaxPlanes"), TEXT("MaxTotalBoxes"),
		TEXT("ShapeMode"), TEXT("bMergeTrianglesToBoxes"), TEXT("MaxShapesPerPlane"),
		TEXT("bSplitLargeShapes"), TEXT("MaxShapeSize"), TEXT("MaxHullVertices")
	};

	const TCHAR* GExt = TEXT(".scfpreset");

	// Default presets, in detail order (also the order in the drop-down).
	struct FDefault { const TCHAR* Name; const TCHAR* Body; };
	const FDefault GDefaults[] = {
		{ TEXT("1 Very rough"),
			TEXT("AngleTolerance=12\nPlaneTolerance=4\nMinPlaneArea=6000\nSingleBoxFillRatio=0.8\nMinOpeningSize=40\nMinBoxSize=40\n")
			TEXT("MaxBoxesPerPlane=4\nMaxPlanes=24\nMaxTotalBoxes=64\nShapeMode=BoxesOnly\nMaxShapesPerPlane=4\nMaxHullVertices=5\nDetailLimit=ByCount\n") },
		{ TEXT("2 Rough"),
			TEXT("AngleTolerance=8\nPlaneTolerance=2\nMinPlaneArea=2500\nSingleBoxFillRatio=0.85\nMinOpeningSize=20\nMinBoxSize=20\n")
			TEXT("MaxBoxesPerPlane=6\nMaxPlanes=64\nMaxTotalBoxes=128\nShapeMode=Triangles\nMaxShapesPerPlane=8\nMaxHullVertices=6\nDetailLimit=ByCount\n") },
		{ TEXT("3 Balanced"),
			TEXT("AngleTolerance=3\nPlaneTolerance=1\nMinPlaneArea=400\nSingleBoxFillRatio=0.92\nMinOpeningSize=8\nMinBoxSize=8\n")
			TEXT("MaxBoxesPerPlane=12\nMaxPlanes=64\nMaxTotalBoxes=256\nShapeMode=Triangles\nMaxShapesPerPlane=32\nMaxHullVertices=8\nDetailLimit=ByCount\n") },
		{ TEXT("4 Precise"),
			TEXT("AngleTolerance=1.5\nPlaneTolerance=0.3\nMinPlaneArea=50\nSingleBoxFillRatio=0.97\nMinOpeningSize=3\nMinBoxSize=3\n")
			TEXT("MaxBoxesPerPlane=24\nMaxPlanes=128\nMaxTotalBoxes=512\nShapeMode=Triangles\nMaxShapesPerPlane=48\nMaxHullVertices=10\nDetailLimit=ByCount\n") },
		{ TEXT("5 Very precise"),
			TEXT("AngleTolerance=0.8\nPlaneTolerance=0.15\nMinPlaneArea=10\nSingleBoxFillRatio=0.985\nMinOpeningSize=1.5\nMinBoxSize=1.5\n")
			TEXT("MaxBoxesPerPlane=64\nMaxPlanes=512\nMaxTotalBoxes=2048\nShapeMode=Triangles\nMaxShapesPerPlane=128\nMaxHullVertices=14\nDetailLimit=ByCount\n") },
	};

	FString PathFor(const FString& Name)
	{
		return FPaths::Combine(SCFPresets::GetFolder(), Name + GExt);
	}
}

namespace SCFPresets
{
	FString GetFolder()
	{
		return FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("SimpleCollisionForge"), TEXT("Presets"));
	}

	FString SanitizeName(const FString& Raw)
	{
		FString Out;
		for (const TCHAR C : Raw)
		{
			if (FChar::IsAlnum(C) || C == TEXT(' ') || C == TEXT('-') || C == TEXT('_') || C == TEXT('.')) { Out.AppendChar(C); }
		}
		return Out.TrimStartAndEnd();
	}

	void EnsureDefaults()
	{
		IFileManager& FM = IFileManager::Get();
		if (FM.DirectoryExists(*GetFolder())) { return; }
		FM.MakeDirectory(*GetFolder(), true);
		for (const FDefault& D : GDefaults)
		{
			FFileHelper::SaveStringToFile(FString(D.Body), *PathFor(D.Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		}
	}

	TArray<FString> ListNames()
	{
		EnsureDefaults();
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *FPaths::Combine(GetFolder(), FString(TEXT("*")) + GExt), true, false);
		TArray<FString> Names;
		for (const FString& F : Files) { Names.Add(FPaths::GetBaseFilename(F)); }
		Names.Sort();   // the defaults start with 1..5, so they stay in detail order
		return Names;
	}

	bool Load(const FString& Name, USCFToolSettings& Settings, FString& OutError)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *PathFor(Name)))
		{
			OutError = FString::Printf(TEXT("Cannot read preset '%s'."), *Name);
			return false;
		}
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		int32 Applied = 0;
		for (const FString& Line : Lines)
		{
			FString Key, Value;
			if (!Line.Split(TEXT("="), &Key, &Value)) { continue; }
			Key.TrimStartAndEndInline();
			Value.TrimStartAndEndInline();
			bool bAllowed = false;
			for (const TCHAR* P : GPresetProps) { if (Key == P) { bAllowed = true; break; } }
			if (!bAllowed) { continue; }
			FProperty* Prop = USCFToolSettings::StaticClass()->FindPropertyByName(*Key);
			if (!Prop) { continue; }
			void* Ptr = Prop->ContainerPtrToValuePtr<void>(&Settings);
			if (Prop->ImportText_Direct(*Value, Ptr, &Settings, PPF_None)) { ++Applied; }
		}
		if (Applied == 0)
		{
			OutError = FString::Printf(TEXT("Preset '%s' contains no known values."), *Name);
			return false;
		}
		Settings.LastPresetName = Name;
		return true;
	}

	bool Save(const FString& Name, const USCFToolSettings& Settings, FString& OutError)
	{
		if (Name.IsEmpty())
		{
			OutError = TEXT("Enter a preset name first.");
			return false;
		}
		IFileManager::Get().MakeDirectory(*GetFolder(), true);
		FString Text;
		for (const TCHAR* P : GPresetProps)
		{
			FProperty* Prop = USCFToolSettings::StaticClass()->FindPropertyByName(P);
			if (!Prop) { continue; }
			const void* Ptr = Prop->ContainerPtrToValuePtr<void>(&Settings);
			FString Value;
			Prop->ExportText_Direct(Value, Ptr, Ptr, const_cast<USCFToolSettings*>(&Settings), PPF_None);
			Text += FString::Printf(TEXT("%s=%s\n"), P, *Value);
		}
		if (!FFileHelper::SaveStringToFile(Text, *PathFor(Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			OutError = FString::Printf(TEXT("Cannot write %s"), *PathFor(Name));
			return false;
		}
		return true;
	}

	bool Delete(const FString& Name)
	{
		return IFileManager::Get().Delete(*PathFor(Name));
	}
}

// todo : mid 

// #include "SCFPresets.h"
//
// #include "SCFSettings.h"
//
// #include "HAL/FileManager.h"
// #include "Misc/FileHelper.h"
// #include "Misc/Paths.h"
// #include "UObject/UnrealType.h"
//
// namespace
// {
// 	// Tuning properties stored in a preset. Target mesh, LOD chain, markers, zones and output options are NOT part of a preset.
// 	const TCHAR* GPresetProps[] = {
// 		TEXT("SourceLOD"), TEXT("LODMatchTolerance"), TEXT("LODMinCoverage"),
// 		TEXT("DetailLimit"), TEXT("DetailSize"),
// 		TEXT("AngleTolerance"), TEXT("PlaneTolerance"), TEXT("MinPlaneArea"), TEXT("bMergeCoplanarPatches"), TEXT("bSkipDownFacingPlanes"),
// 		TEXT("Thickness"), TEXT("ThicknessMode"), TEXT("SingleBoxFillRatio"), TEXT("MinOpeningSize"), TEXT("MinBoxSize"),
// 		TEXT("MaxBoxesPerPlane"), TEXT("MaxPlanes"), TEXT("MaxTotalBoxes"),
// 		TEXT("ShapeMode"), TEXT("bMergeTrianglesToBoxes"), TEXT("MaxShapesPerPlane"),
// 		TEXT("bSplitLargeShapes"), TEXT("MaxShapeSize"), TEXT("MaxHullVertices")
// 	};
//
// 	const TCHAR* GExt = TEXT(".scfpreset");
//
// 	// Default presets, in detail order (also the order in the drop-down).
// 	struct FDefault { const TCHAR* Name; const TCHAR* Body; };
// 	const FDefault GDefaults[] = {
// 		{ TEXT("1 Very rough"),
// 			TEXT("AngleTolerance=12\nPlaneTolerance=4\nMinPlaneArea=6000\nSingleBoxFillRatio=0.8\nMinOpeningSize=40\nMinBoxSize=40\n")
// 			TEXT("MaxBoxesPerPlane=4\nMaxPlanes=24\nMaxTotalBoxes=64\nShapeMode=BoxesOnly\nMaxShapesPerPlane=4\nMaxHullVertices=5\nDetailLimit=ByCount\n") },
// 		{ TEXT("2 Rough"),
// 			TEXT("AngleTolerance=8\nPlaneTolerance=2\nMinPlaneArea=2500\nSingleBoxFillRatio=0.85\nMinOpeningSize=20\nMinBoxSize=20\n")
// 			TEXT("MaxBoxesPerPlane=6\nMaxPlanes=64\nMaxTotalBoxes=128\nShapeMode=Triangles\nMaxShapesPerPlane=8\nMaxHullVertices=6\nDetailLimit=ByCount\n") },
// 		{ TEXT("3 Balanced"),
// 			TEXT("AngleTolerance=3\nPlaneTolerance=1\nMinPlaneArea=400\nSingleBoxFillRatio=0.92\nMinOpeningSize=8\nMinBoxSize=8\n")
// 			TEXT("MaxBoxesPerPlane=12\nMaxPlanes=64\nMaxTotalBoxes=256\nShapeMode=Triangles\nMaxShapesPerPlane=32\nMaxHullVertices=8\nDetailLimit=ByCount\n") },
// 		{ TEXT("4 Precise"),
// 			TEXT("AngleTolerance=1.5\nPlaneTolerance=0.3\nMinPlaneArea=50\nSingleBoxFillRatio=0.97\nMinOpeningSize=3\nMinBoxSize=3\n")
// 			TEXT("MaxBoxesPerPlane=24\nMaxPlanes=128\nMaxTotalBoxes=512\nShapeMode=Triangles\nMaxShapesPerPlane=48\nMaxHullVertices=10\nDetailLimit=ByCount\n") },
// 		{ TEXT("5 Very precise"),
// 			TEXT("AngleTolerance=0.8\nPlaneTolerance=0.15\nMinPlaneArea=10\nSingleBoxFillRatio=0.985\nMinOpeningSize=1.5\nMinBoxSize=1.5\n")
// 			TEXT("MaxBoxesPerPlane=64\nMaxPlanes=512\nMaxTotalBoxes=2048\nShapeMode=Triangles\nMaxShapesPerPlane=128\nMaxHullVertices=14\nDetailLimit=ByCount\n") },
// 	};
//
// 	FString PathFor(const FString& Name)
// 	{
// 		return FPaths::Combine(SCFPresets::GetFolder(), Name + GExt);
// 	}
// }
//
// namespace SCFPresets
// {
// 	FString GetFolder()
// 	{
// 		return FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("SimpleCollisionForge"), TEXT("Presets"));
// 	}
//
// 	FString SanitizeName(const FString& Raw)
// 	{
// 		FString Out;
// 		for (const TCHAR C : Raw)
// 		{
// 			if (FChar::IsAlnum(C) || C == TEXT(' ') || C == TEXT('-') || C == TEXT('_') || C == TEXT('.')) { Out.AppendChar(C); }
// 		}
// 		return Out.TrimStartAndEnd();
// 	}
//
// 	void EnsureDefaults()
// 	{
// 		IFileManager& FM = IFileManager::Get();
// 		if (FM.DirectoryExists(*GetFolder())) { return; }
// 		FM.MakeDirectory(*GetFolder(), true);
// 		for (const FDefault& D : GDefaults)
// 		{
// 			FFileHelper::SaveStringToFile(FString(D.Body), *PathFor(D.Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
// 		}
// 	}
//
// 	TArray<FString> ListNames()
// 	{
// 		EnsureDefaults();
// 		TArray<FString> Files;
// 		IFileManager::Get().FindFiles(Files, *FPaths::Combine(GetFolder(), FString(TEXT("*")) + GExt), true, false);
// 		TArray<FString> Names;
// 		for (const FString& F : Files) { Names.Add(FPaths::GetBaseFilename(F)); }
// 		Names.Sort();   // the defaults start with 1..5, so they stay in detail order
// 		return Names;
// 	}
//
// 	bool Load(const FString& Name, USCFToolSettings& Settings, FString& OutError)
// 	{
// 		FString Text;
// 		if (!FFileHelper::LoadFileToString(Text, *PathFor(Name)))
// 		{
// 			OutError = FString::Printf(TEXT("Cannot read preset '%s'."), *Name);
// 			return false;
// 		}
// 		TArray<FString> Lines;
// 		Text.ParseIntoArrayLines(Lines);
// 		int32 Applied = 0;
// 		for (const FString& Line : Lines)
// 		{
// 			FString Key, Value;
// 			if (!Line.Split(TEXT("="), &Key, &Value)) { continue; }
// 			Key.TrimStartAndEndInline();
// 			Value.TrimStartAndEndInline();
// 			bool bAllowed = false;
// 			for (const TCHAR* P : GPresetProps) { if (Key == P) { bAllowed = true; break; } }
// 			if (!bAllowed) { continue; }
// 			FProperty* Prop = USCFToolSettings::StaticClass()->FindPropertyByName(*Key);
// 			if (!Prop) { continue; }
// 			void* Ptr = Prop->ContainerPtrToValuePtr<void>(&Settings);
// 			if (Prop->ImportText_Direct(*Value, Ptr, &Settings, PPF_None)) { ++Applied; }
// 		}
// 		if (Applied == 0)
// 		{
// 			OutError = FString::Printf(TEXT("Preset '%s' contains no known values."), *Name);
// 			return false;
// 		}
// 		Settings.LastPresetName = Name;
// 		return true;
// 	}
//
// 	bool Save(const FString& Name, const USCFToolSettings& Settings, FString& OutError)
// 	{
// 		if (Name.IsEmpty())
// 		{
// 			OutError = TEXT("Enter a preset name first.");
// 			return false;
// 		}
// 		IFileManager::Get().MakeDirectory(*GetFolder(), true);
// 		FString Text;
// 		for (const TCHAR* P : GPresetProps)
// 		{
// 			FProperty* Prop = USCFToolSettings::StaticClass()->FindPropertyByName(P);
// 			if (!Prop) { continue; }
// 			const void* Ptr = Prop->ContainerPtrToValuePtr<void>(&Settings);
// 			FString Value;
// 			Prop->ExportText_Direct(Value, Ptr, Ptr, const_cast<USCFToolSettings*>(&Settings), PPF_None);
// 			Text += FString::Printf(TEXT("%s=%s\n"), P, *Value);
// 		}
// 		if (!FFileHelper::SaveStringToFile(Text, *PathFor(Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
// 		{
// 			OutError = FString::Printf(TEXT("Cannot write %s"), *PathFor(Name));
// 			return false;
// 		}
// 		return true;
// 	}
//
// 	bool Delete(const FString& Name)
// 	{
// 		return IFileManager::Get().Delete(*PathFor(Name));
// 	}
// }