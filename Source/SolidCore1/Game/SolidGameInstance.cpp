#include "SolidGameInstance.h"
#include "SolidGameState.h"
#include "SolidSessionSave.h"
#include "SolidCore1.h"
#include "Company/SolidCompany.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"

static const TCHAR* SolidWorldTimeSessionSlot = TEXT("SolidWorldTime");

namespace
{
	FString RecordIdFromJson(const FString& Body)
	{
		const FString Key = TEXT("\"id\":\"");
		const int32 Start = Body.Find(Key);
		if (Start == INDEX_NONE)
		{
			return FString();
		}
		const int32 Value = Start + Key.Len();
		const int32 End = Body.Find(TEXT("\""), ESearchCase::CaseSensitive, ESearchDir::FromStart, Value);
		if (End == INDEX_NONE)
		{
			return FString();
		}
		return Body.Mid(Value, End - Value);
	}
}

void USolidGameInstance::OnStart()
{
	Super::OnStart();
	BeginWorldSession();
	RequestWorld();
}

void USolidGameInstance::RequestSquad()
{
	const USolidGameState* Play = GetConfiguration();
	if (!Play || Play->CompanyId.IsEmpty())
	{
		UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
		return;
	}

	const FString Body = FString::Printf(
		TEXT("{\"companyId\":\"%s\",\"selectedCompanionIndices\":[],\"activeAssignedSlot\":0}"),
		*Play->CompanyId);
	TWeakObjectPtr<USolidGameState> State = GetConfiguration();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TEXT("http://127.0.0.1:8080/squads"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[State](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 201)
			{
				UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
				return;
			}

			const FString Id = RecordIdFromJson(Response->GetContentAsString());
			if (Id.IsEmpty())
			{
				UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
				return;
			}

			UE_LOG(LogSolid, Warning, TEXT("Squad %s"), *Id);
			if (USolidGameState* Play = State.Get())
			{
				Play->SquadId = Id;
			}
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
	}
}

void USolidGameInstance::RequestCompany()
{
	const USolidGameState* Play = GetConfiguration();
	if (!Play || Play->WorldId.IsEmpty())
	{
		UE_LOG(LogSolid, Warning, TEXT("Company request failed"));
		return;
	}

	const FString Body = FString::Printf(TEXT("{\"worldId\":\"%s\"}"), *Play->WorldId);
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TWeakObjectPtr<USolidGameState> State = GetConfiguration();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TEXT("http://127.0.0.1:8080/companies"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance, State](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 201)
			{
				UE_LOG(LogSolid, Warning, TEXT("Company request failed"));
				return;
			}

			const FString Id = RecordIdFromJson(Response->GetContentAsString());
			if (Id.IsEmpty())
			{
				UE_LOG(LogSolid, Warning, TEXT("Company request failed"));
				return;
			}

			UE_LOG(LogSolid, Warning, TEXT("Company %s"), *Id);
			if (USolidGameState* Play = State.Get())
			{
				Play->CompanyId = Id;
			}
			if (USolidGameInstance* Game = Instance.Get())
			{
				Game->RequestSquad();
			}
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Company request failed"));
	}
}

void USolidGameInstance::RequestWorld()
{
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TWeakObjectPtr<USolidGameState> State = GetConfiguration();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TEXT("http://127.0.0.1:8080/worlds"));
	Request->SetVerb(TEXT("POST"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance, State](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 201)
			{
				UE_LOG(LogSolid, Warning, TEXT("World request failed"));
				return;
			}

			const FString Id = RecordIdFromJson(Response->GetContentAsString());
			if (Id.IsEmpty())
			{
				UE_LOG(LogSolid, Warning, TEXT("World request failed"));
				return;
			}

			UE_LOG(LogSolid, Warning, TEXT("World %s"), *Id);
			if (USolidGameState* Play = State.Get())
			{
				Play->WorldId = Id;
			}
			if (USolidGameInstance* Game = Instance.Get())
			{
				Game->RequestCompany();
			}
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("World request failed"));
	}
}

USolidCompany* USolidGameInstance::GetCompany()
{
	if (!Company)
	{
		Company = NewObject<USolidCompany>(this, TEXT("Company"));
		Company->InitializeDefaultBattlePlans();
		Company->InitializeDefaultCharacterMeshes();
		Company->InitializeDefaultCompanions();
		Company->InitializeStartingStronghold();
	}
	return Company;
}

USolidGameState* USolidGameInstance::GetConfiguration()
{
	if (!GameState)
	{
		GameState = NewObject<USolidGameState>(this, TEXT("GameState"));
	}
	return GameState;
}

void USolidGameInstance::BeginWorldSession()
{
	int32 Completed = 0;
	if (const USolidSessionSave* Loaded = Cast<USolidSessionSave>(UGameplayStatics::LoadGameFromSlot(SolidWorldTimeSessionSlot, 0)))
	{
		Completed = Loaded->SessionNumber;
	}

	WorldTime.Begin(Completed, FPlatformTime::Seconds());

	USolidSessionSave* Save = NewObject<USolidSessionSave>(this);
	Save->SessionNumber = WorldTime.GetSessionNumber();
	if (!UGameplayStatics::SaveGameToSlot(Save, SolidWorldTimeSessionSlot, 0))
	{
		UE_LOG(LogSolid, Warning, TEXT("World time session %d was not saved."), WorldTime.GetSessionNumber());
	}
	else
	{
		UE_LOG(LogSolid, Warning, TEXT("World time session %d, %s."), WorldTime.GetSessionNumber(),
			*WorldTime.Format(WorldTime.Stamp(FPlatformTime::Seconds())));
	}
}

void USolidGameInstance::Capture(const FSolidTravelSession& InSession)
{
	Session = InSession;
	bHasSession = true;
}

void USolidGameInstance::StoreExplorationFog(const TArray<float>& Fog)
{
	ExplorationFog = Fog;
	bHasExplorationFog = Fog.Num() > 0;
}

void USolidGameInstance::ClearStrongholdExit()
{
	Session.bExitStronghold = false;
}

void USolidGameInstance::ClearLairMouthSpawn()
{
	Session.bReturnToLairMouth = false;
}
