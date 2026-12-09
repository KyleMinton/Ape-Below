#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"

// Small helpers for logging where code is running (server, client, standalone).
namespace ABNetDebug
{
	inline FString NetModeToString(const UWorld* World)
	{
		if (!World)
		{
			return TEXT("NoWorld");
		}
		switch (World->GetNetMode())
		{
		case NM_Standalone:      return TEXT("Standalone");
		case NM_DedicatedServer: return TEXT("DedicatedServer");
		case NM_ListenServer:    return TEXT("ListenServer");
		case NM_Client:          return TEXT("Client");
		default:                 return TEXT("Unknown");
		}
	}

	inline FString RoleToString(ENetRole Role)
	{
		switch (Role)
		{
		case ROLE_Authority:       return TEXT("Authority");
		case ROLE_AutonomousProxy: return TEXT("AutonomousProxy");
		case ROLE_SimulatedProxy:  return TEXT("SimulatedProxy");
		case ROLE_None:            return TEXT("None");
		default:                   return TEXT("Unknown");
		}
	}
}
