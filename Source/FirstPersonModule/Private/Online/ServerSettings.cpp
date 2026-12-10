// Copyright Modfest Studios
#include "Online/ServerSettings.h"

//=========================
//======CONFIGURATION======
//=========================
FName UServerSettings::GetOnlineProvider() const
{
	return OnlineProvider;
}

float UServerSettings::GetOperationTimeoutSeconds() const
{
	return OperationTimeoutSeconds;
}

FSoftObjectPath UServerSettings::GetReturnMap() const
{
	return ReturnMap;
}

FServerSearchSettings UServerSettings::GetDefaultSearchSettings() const
{
	return DefaultSearchSettings;
}

float UServerSettings::GetStaleAfterSeconds() const
{
	return StaleAfterSeconds;
}

float UServerSettings::GetExpireAfterSeconds() const
{
	return ExpireAfterSeconds;
}

