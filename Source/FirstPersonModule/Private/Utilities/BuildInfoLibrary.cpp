#include "Utilities/BuildInfoLibrary.h"

#include "Misc/ConfigCacheIni.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"

//=================
//======BUILD======
//=================
FFirstPersonBuildInfo UBuildInfoLibrary::GetBuildInfo()
{
	// StartupModule primes this cache before another build can replace the file.
	static const FFirstPersonBuildInfo BuildInfo = []()
	{
		FFirstPersonBuildInfo Info;
#if defined(FIRST_PERSON_BUILD_INFO_PATH)
		const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT(FIRST_PERSON_BUILD_INFO_PATH));
		FConfigFile Config;
		Config.Read(Path);
		const TCHAR* Section = TEXT("BuildInfo");
		Config.GetString(Section, TEXT("BuildId"), Info.BuildId);
		Config.GetString(Section, TEXT("BuildUtc"), Info.BuildUtc);
		Config.GetString(Section, TEXT("Target"), Info.Target);
		Config.GetString(Section, TEXT("Configuration"), Info.Configuration);
		Config.GetString(Section, TEXT("Platform"), Info.Platform);

		FDateTime Timestamp;
		Info.bIsValid = FDateTime::ParseIso8601(*Info.BuildUtc, Timestamp)
			&& Info.BuildId == Timestamp.ToString(TEXT("%Y%m%d-%H%M%S-%s"))
			&& Info.Target == TEXT(FIRST_PERSON_BUILD_TARGET)
			&& Info.Configuration == TEXT(FIRST_PERSON_BUILD_CONFIGURATION)
			&& Info.Platform == TEXT(FIRST_PERSON_BUILD_PLATFORM);
		if (!Info.bIsValid)
		{
			Info = FFirstPersonBuildInfo();
		}
#endif
		return Info;
	}();
	return BuildInfo;
}

FString UBuildInfoLibrary::GetBuildId()
{
	return GetBuildInfo().BuildId;
}

FText UBuildInfoLibrary::GetBuildDisplayText()
{
	const FFirstPersonBuildInfo Info = GetBuildInfo();
	return Info.bIsValid
		? FText::Format(NSLOCTEXT("FirstPersonBuild", "BuildTimestamp", "Build {0} UTC"), FText::FromString(Info.BuildId))
		: NSLOCTEXT("FirstPersonBuild", "Unstamped", "Build unavailable (unstamped)");
}

//===================
//======PROJECT======
//===================
FString UBuildInfoLibrary::GetProjectVersion()
{
	FString ProjectVersion;
	if (GConfig)
	{
		GConfig->GetString(
			TEXT("/Script/EngineSettings.GeneralProjectSettings"),
			TEXT("ProjectVersion"),
			ProjectVersion,
			GGameIni);
	}
	return ProjectVersion;
}
