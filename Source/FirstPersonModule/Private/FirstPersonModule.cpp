// Copyright (c) 2022 Pocket Sized Animations

#include "FirstPersonModule.h"
#include "Utilities/BuildInfoLibrary.h"

DEFINE_LOG_CATEGORY_STATIC(LogFirstPersonBuild, Log, All);
//#include "Logging.h"

#include "Modules/ModuleManager.h"

#define LOCTEXT_NAMESPACE "FFirstPersonModule"

void FFirstPersonModule::StartupModule()
{
	UBuildInfoLibrary::GetBuildInfo();
	UE_LOG(LogFirstPersonBuild, Display, TEXT("%s"), *UBuildInfoLibrary::GetBuildDisplayText().ToString());
}

void FFirstPersonModule::ShutdownModule()
{
	
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FFirstPersonModule, FirstPersonModule);