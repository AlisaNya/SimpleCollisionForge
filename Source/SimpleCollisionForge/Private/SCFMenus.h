// Copyright 2026 UnrealEssence. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** Menu entries: Tools menu, Content Browser context menu, Static Mesh Editor toolbar. */
class FSCFMenus
{
public:
	static void Register();
	static void Unregister();

private:
	static void BuildMenus();
};