// Copyright 2026 UnrealEssence. All Rights Reserved.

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
