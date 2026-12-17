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
	void CompanionNamesFromJson(const FString& Body, TArray<FString>& OutNames)
	{
		OutNames.Reset();
		const FString Key = TEXT("\"companions\":");
		int32 At = Body.Find(Key);
		if (At == INDEX_NONE)
		{
			return;
		}
		At += Key.Len();
		while (At < Body.Len() && FChar::IsWhitespace(Body[At]))
		{
			++At;
		}
		if (At >= Body.Len() || Body[At] != TEXT('['))
		{
			return;
		}
		++At;
		while (At < Body.Len())
		{
			while (At < Body.Len() && (FChar::IsWhitespace(Body[At]) || Body[At] == TEXT(',')))
			{
				++At;
			}
			if (At >= Body.Len() || Body[At] == TEXT(']'))
			{
				return;
			}
			if (Body[At] != TEXT('"'))
			{
				return;
			}
			++At;
			const int32 End = Body.Find(TEXT("\""), ESearchCase::CaseSensitive, ESearchDir::FromStart, At);
			if (End == INDEX_NONE)
			{
				return;
			}
			OutNames.Add(Body.Mid(At, End - At));
			At = End + 1;
		}
	}

	void SkipJsonSpace(const FString& Body, int32& At)
	{
		while (At < Body.Len() && FChar::IsWhitespace(Body[At]))
		{
			++At;
		}
	}

	bool ParseJsonString(const FString& Body, int32& At, FString& Out)
	{
		SkipJsonSpace(Body, At);
		if (At >= Body.Len() || Body[At] != TEXT('"'))
		{
			return false;
		}
		++At;
		Out.Reset();
		while (At < Body.Len())
		{
			const TCHAR Character = Body[At++];
			if (Character == TEXT('"'))
			{
				return true;
			}
			if (Character == TEXT('\\') && At < Body.Len())
			{
				const TCHAR Escaped = Body[At++];
				if (Escaped == TEXT('n'))
				{
					Out.AppendChar(TEXT('\n'));
				}
				else if (Escaped == TEXT('r'))
				{
					Out.AppendChar(TEXT('\r'));
				}
				else
				{
					Out.AppendChar(Escaped);
				}
				continue;
			}
			Out.AppendChar(Character);
		}
		return false;
	}

	bool ParseJsonNumber(const FString& Body, int32& At, int32& Out)
	{
		SkipJsonSpace(Body, At);
		if (At >= Body.Len())
		{
			return false;
		}
		int32 Sign = 1;
		if (Body[At] == TEXT('-'))
		{
			Sign = -1;
			++At;
		}
		if (At >= Body.Len() || !FChar::IsDigit(Body[At]))
		{
			return false;
		}
		int32 Value = 0;
		while (At < Body.Len() && FChar::IsDigit(Body[At]))
		{
			Value = Value * 10 + (Body[At] - TEXT('0'));
			++At;
		}
		Out = Value * Sign;
		return true;
	}

	void JournalEntriesFromJson(const FString& Body, TArray<FJournalEntry>& OutEntries)
	{
		OutEntries.Reset();
		int32 At = 0;
		SkipJsonSpace(Body, At);
		if (At >= Body.Len() || Body[At] != TEXT('['))
		{
			return;
		}
		++At;
		while (At < Body.Len())
		{
			SkipJsonSpace(Body, At);
			if (At >= Body.Len() || Body[At] == TEXT(']'))
			{
				return;
			}
			if (Body[At] != TEXT('{'))
			{
				return;
			}
			++At;
			FJournalEntry Entry;
			while (At < Body.Len())
			{
				SkipJsonSpace(Body, At);
				if (At < Body.Len() && Body[At] == TEXT('}'))
				{
					++At;
					break;
				}
				FString Key;
				if (!ParseJsonString(Body, At, Key))
				{
					return;
				}
				SkipJsonSpace(Body, At);
				if (At >= Body.Len() || Body[At] != TEXT(':'))
				{
					return;
				}
				++At;
				SkipJsonSpace(Body, At);
				if (At < Body.Len() && Body[At] == TEXT('"'))
				{
					FString Value;
					if (!ParseJsonString(Body, At, Value))
					{
						return;
					}
					if (Key == TEXT("type"))
					{
						if (Value == TEXT("Stronghold"))
						{
							Entry.Type = EJournalType::Stronghold;
						}
						else if (Value == TEXT("Lair"))
						{
							Entry.Type = EJournalType::Lair;
						}
						else
						{
							Entry.Type = EJournalType::Event;
						}
					}
					else if (Key == TEXT("text"))
					{
						Entry.Text = Value;
					}
				}
				else
				{
					int32 Value = 0;
					if (!ParseJsonNumber(Body, At, Value))
					{
						return;
					}
					if (Key == TEXT("year"))
					{
						Entry.Year = Value;
					}
					else if (Key == TEXT("day"))
					{
						Entry.Day = Value;
					}
					else if (Key == TEXT("minuteOfSession"))
					{
						Entry.MinuteOfSession = Value;
					}
					else if (Key == TEXT("eventIndex"))
					{
						Entry.EventIndex = Value;
					}
				}
				SkipJsonSpace(Body, At);
				if (At < Body.Len() && Body[At] == TEXT(','))
				{
					++At;
					continue;
				}
				if (At < Body.Len() && Body[At] == TEXT('}'))
				{
					++At;
					break;
				}
				return;
			}
			OutEntries.Add(Entry);
			SkipJsonSpace(Body, At);
			if (At < Body.Len() && Body[At] == TEXT(','))
			{
				++At;
			}
		}
	}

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
	if (!Play || Play->WorldId.IsEmpty() || Play->StrongholdId.IsEmpty())
	{
		UE_LOG(LogSolid, Warning, TEXT("Company request failed"));
		return;
	}

	const FString Body = FString::Printf(
		TEXT("{\"worldId\":\"%s\",\"strongholdId\":\"%s\",\"companions\":[],\"playerTitle\":\"Outcast\"}"),
		*Play->WorldId,
		*Play->StrongholdId);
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

void USolidGameInstance::AddCompanyCompanion(const FString& Name)
{
	const USolidGameState* Play = GetConfiguration();
	if (!Play || Play->CompanyId.IsEmpty() || Name.IsEmpty())
	{
		return;
	}

	const FString Body = FString::Printf(TEXT("{\"name\":\"%s\"}"), *Name);
	const FString Url = FString::Printf(
		TEXT("http://127.0.0.1:8080/companies/%s/companions"),
		*Play->CompanyId);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Name](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Company companion request failed"));
				return;
			}
			UE_LOG(LogSolid, Warning, TEXT("Company companion %s"), *Name);
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Company companion request failed"));
	}
}

void USolidGameInstance::RequestCompanyCompanions()
{
	USolidGameState* Play = GetConfiguration();
	if (!Play || Play->CompanyId.IsEmpty())
	{
		return;
	}

	Play->bAvailableCompanionsFromProxy = true;
	Play->AvailableCompanions.Reset();
	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/companies/%s"), *Play->CompanyId);
	TWeakObjectPtr<USolidGameState> State = Play;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[State](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			USolidGameState* PlayState = State.Get();
			if (!PlayState)
			{
				return;
			}
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Company companions request failed"));
				return;
			}

			CompanionNamesFromJson(Response->GetContentAsString(), PlayState->AvailableCompanions);
			UE_LOG(
				LogSolid,
				Warning,
				TEXT("Company companions %s"),
				*FString::Join(PlayState->AvailableCompanions, TEXT(", ")));
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Company companions request failed"));
	}
}

void USolidGameInstance::PatchCompany(const FString& Body)
{
	const USolidGameState* Play = GetConfiguration();
	if (!Play || Play->CompanyId.IsEmpty() || Body.IsEmpty())
	{
		return;
	}

	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/companies/%s"), *Play->CompanyId);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("PATCH"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Body](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Company patch failed %s"), *Body);
				return;
			}
			UE_LOG(LogSolid, Warning, TEXT("Company patch %s"), *Body);
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Company patch failed %s"), *Body);
	}
}

void USolidGameInstance::RequestStronghold()
{
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TWeakObjectPtr<USolidGameState> State = GetConfiguration();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TEXT("http://127.0.0.1:8080/strongholds"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(TEXT("{\"name\":\"The Cave\",\"type\":\"Dungeon\",\"size\":\"Meagre\"}"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance, State](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 201)
			{
				UE_LOG(LogSolid, Warning, TEXT("Stronghold request failed"));
				return;
			}

			const FString Id = RecordIdFromJson(Response->GetContentAsString());
			if (Id.IsEmpty())
			{
				UE_LOG(LogSolid, Warning, TEXT("Stronghold request failed"));
				return;
			}

			UE_LOG(LogSolid, Warning, TEXT("Stronghold %s"), *Id);
			if (USolidGameState* Play = State.Get())
			{
				Play->StrongholdId = Id;
			}
			if (USolidGameInstance* Game = Instance.Get())
			{
				Game->RequestCompany();
			}
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Stronghold request failed"));
	}
}

void USolidGameInstance::PatchStronghold(const FString& Body)
{
	const USolidGameState* Play = GetConfiguration();
	if (!Play || Play->StrongholdId.IsEmpty() || Body.IsEmpty())
	{
		return;
	}

	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/strongholds/%s"), *Play->StrongholdId);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("PATCH"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Body](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Stronghold patch failed %s"), *Body);
				return;
			}
			UE_LOG(LogSolid, Warning, TEXT("Stronghold patch %s"), *Body);
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Stronghold patch failed %s"), *Body);
	}
}

void USolidGameInstance::PostJournalEntry(const FString& Body)
{
	const USolidGameState* Play = GetConfiguration();
	if (!Play || Play->CompanyId.IsEmpty() || Body.IsEmpty())
	{
		return;
	}

	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/journals/%s"), *Play->CompanyId);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Body](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 201)
			{
				UE_LOG(LogSolid, Warning, TEXT("Journal entry failed %s"), *Body);
				return;
			}
			UE_LOG(LogSolid, Warning, TEXT("Journal entry %s"), *Body);
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Journal entry failed %s"), *Body);
	}
}

void USolidGameInstance::RequestJournal()
{
	USolidGameState* Play = GetConfiguration();
	if (!Play || Play->CompanyId.IsEmpty())
	{
		return;
	}

	Play->bJournalFromProxy = true;
	Play->JournalEntries.Reset();
	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/journals/%s"), *Play->CompanyId);
	TWeakObjectPtr<USolidGameState> State = Play;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[State](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			USolidGameState* PlayState = State.Get();
			if (!PlayState)
			{
				return;
			}
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Journal request failed"));
				return;
			}

			JournalEntriesFromJson(Response->GetContentAsString(), PlayState->JournalEntries);
			UE_LOG(LogSolid, Warning, TEXT("Journal entries %d"), PlayState->JournalEntries.Num());
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Journal request failed"));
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
				Game->RequestStronghold();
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
