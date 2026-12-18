#include "SolidGameInstance.h"
#include "SolidGameMode.h"
#include "SolidGameState.h"
#include "SolidSessionSave.h"
#include "SolidCore1.h"
#include "Company/SolidCompany.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"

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

	FString JsonStringField(const FString& Body, const TCHAR* Key)
	{
		const FString Pattern = FString::Printf(TEXT("\"%s\":\""), Key);
		const int32 Start = Body.Find(Pattern);
		if (Start == INDEX_NONE)
		{
			return FString();
		}
		const int32 Value = Start + Pattern.Len();
		const int32 End = Body.Find(TEXT("\""), ESearchCase::CaseSensitive, ESearchDir::FromStart, Value);
		if (End == INDEX_NONE)
		{
			return FString();
		}
		return Body.Mid(Value, End - Value);
	}

	void CompanyChoicesFromJson(const FString& Body, TArray<FSolidCompanyChoice>& OutChoices)
	{
		OutChoices.Reset();
		int32 Depth = 0;
		int32 Start = INDEX_NONE;
		for (int32 At = 0; At < Body.Len(); ++At)
		{
			if (Body[At] == TEXT('{'))
			{
				if (Depth == 0)
				{
					Start = At;
				}
				++Depth;
			}
			else if (Body[At] == TEXT('}') && Depth > 0)
			{
				--Depth;
				if (Depth == 0 && Start != INDEX_NONE)
				{
					const FString Object = Body.Mid(Start, At - Start + 1);
					FSolidCompanyChoice Choice;
					Choice.Id = JsonStringField(Object, TEXT("id"));
					Choice.WorldId = JsonStringField(Object, TEXT("worldId"));
					Choice.StrongholdId = JsonStringField(Object, TEXT("strongholdId"));
					Choice.CompanyName = JsonStringField(Object, TEXT("companyName"));
					Choice.PlayerTitle = JsonStringField(Object, TEXT("playerTitle"));
					Choice.CaptainLocation = JsonStringField(Object, TEXT("captainLocation"));
					Choice.Modified = JsonStringField(Object, TEXT("modified"));
					if (!Choice.Id.IsEmpty())
					{
						OutChoices.Add(Choice);
					}
					Start = INDEX_NONE;
				}
			}
		}
		OutChoices.Sort([](const FSolidCompanyChoice& Left, const FSolidCompanyChoice& Right)
		{
			return Left.Modified > Right.Modified;
		});
		if (OutChoices.Num() > 6)
		{
			OutChoices.SetNum(6);
		}
	}

	bool SquadLocationFromJson(const FString& Body, FVector& Out)
	{
		const int32 Location = Body.Find(TEXT("\"location\":"));
		if (Location == INDEX_NONE)
		{
			return false;
		}
		const FString Object = Body.Mid(Location);
		auto Read = [&Object](const TCHAR* Key, double& Value) -> bool
		{
			const FString Pattern = FString::Printf(TEXT("\"%s\":"), Key);
			const int32 At = Object.Find(Pattern);
			if (At == INDEX_NONE)
			{
				return false;
			}
			Value = FCString::Atod(*Object.Mid(At + Pattern.Len()));
			return true;
		};
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
		if (!Read(TEXT("x"), X) || !Read(TEXT("y"), Y) || !Read(TEXT("z"), Z))
		{
			return false;
		}
		Out = FVector(X, Y, Z);
		return true;
	}

	FVector CaptainActorLocation(const USolidGameInstance& Game)
	{
		if (const UWorld* World = Game.GetWorld())
		{
			if (const APlayerController* Controller = World->GetFirstPlayerController())
			{
				if (const APawn* Pawn = Controller->GetPawn())
				{
					return Pawn->GetActorLocation();
				}
			}
		}
		return FVector::ZeroVector;
	}

	FString WithoutRecordId(const FString& Body)
	{
		const FString Key = TEXT("\"id\":\"");
		const int32 Start = Body.Find(Key);
		if (Start == INDEX_NONE)
		{
			return Body;
		}
		const int32 Value = Start + Key.Len();
		const int32 End = Body.Find(TEXT("\""), ESearchCase::CaseSensitive, ESearchDir::FromStart, Value);
		if (End == INDEX_NONE)
		{
			return FString();
		}
		int32 After = End + 1;
		if (After < Body.Len() && Body[After] == TEXT(','))
		{
			++After;
		}
		FString Result = Body;
		Result.RemoveAt(Start, After - Start, EAllowShrinking::No);
		return Result;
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

bool USolidGameInstance::LaunchCompanyId(const TCHAR* CommandLine, FString& OutId)
{
	OutId.Reset();
	if (!CommandLine)
	{
		return false;
	}
	return FParse::Value(CommandLine, TEXT("Company="), OutId) && !OutId.IsEmpty();
}

void USolidGameInstance::OnStart()
{
	Super::OnStart();
	BeginWorldSession();
	FString CompanyId;
	if (!GIsAutomationTesting && LaunchCompanyId(FCommandLine::Get(), CompanyId))
	{
		bAwaitingSquadPlace = true;
		bHasSquadPlace = false;
		RequestExistingCompany(CompanyId);
		return;
	}
	FString AutoplayName;
	if (GIsAutomationTesting || FSolidAutoPlaythrough::LaunchName(FCommandLine::Get(), AutoplayName))
	{
		RequestWorld();
		return;
	}
	bCompanyChoiceOpen = true;
	RequestCompanyList();
}

int32 USolidGameInstance::CompanyChoiceCount() const
{
	return CompanyChoiceCountFor(CompanyChoices.Num());
}

const TCHAR* USolidGameInstance::CompanyColumnTitle(const int32 Index)
{
	switch (Index)
	{
	case 0: return TEXT("Name");
	case 1: return TEXT("Title");
	case 2: return TEXT("Location");
	default: return TEXT("Modified");
	}
}

bool USolidGameInstance::IsStartNewCompanyChoice(const int32 Index) const
{
	return Index == StartNewCompanyChoice(CompanyChoices.Num());
}

bool USolidGameInstance::IsQuitCompanyChoice(const int32 Index) const
{
	return Index == QuitCompanyChoice(CompanyChoices.Num());
}

FSolidCompanyListRow USolidGameInstance::CompanyChoiceRow(const int32 Index) const
{
	FSolidCompanyListRow Row;
	if (IsStartNewCompanyChoice(Index))
	{
		Row.bAction = true;
		Row.Action = TEXT("Start new company");
		return Row;
	}
	if (!CompanyChoices.IsValidIndex(Index))
	{
		Row.bAction = true;
		Row.Action = TEXT("Quit");
		return Row;
	}
	const FSolidCompanyChoice& Choice = CompanyChoices[Index];
	Row.CompanyName = Choice.CompanyName;
	Row.PlayerTitle = Choice.PlayerTitle;
	Row.CaptainLocation = Choice.CaptainLocation;
	Row.Modified = Choice.Modified;
	return Row;
}

void USolidGameInstance::ConfirmCompanyChoice(const int32 Index)
{
	if (!bCompanyChoiceOpen || Index < 0 || Index >= CompanyChoiceCount())
	{
		return;
	}
	if (IsQuitCompanyChoice(Index))
	{
		return;
	}
	if (IsStartNewCompanyChoice(Index))
	{
		StartNewCompany();
		return;
	}
	const FSolidCompanyChoice Choice = CompanyChoices[Index];
	bCompanyChoiceOpen = false;
	bAwaitingSquadPlace = true;
	bHasSquadPlace = false;
	RequestExistingWorld(Choice.WorldId, Choice.Id);
}

void USolidGameInstance::StartNewCompany()
{
	if (!bCompanyChoiceOpen)
	{
		return;
	}
	bCompanyChoiceOpen = false;
	RequestWorld();
}

void USolidGameInstance::RequestExistingWorld(const FString& WorldId, const FString& CompanyId)
{
	if (WorldId.IsEmpty() || CompanyId.IsEmpty())
	{
		bAwaitingSquadPlace = false;
		UE_LOG(LogSolid, Warning, TEXT("World request failed"));
		return;
	}

	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/worlds/%s"), *WorldId);
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TWeakObjectPtr<USolidGameState> State = GetConfiguration();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance, State, CompanyId](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			USolidGameInstance* Game = Instance.Get();
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("World request failed"));
				if (Game)
				{
					Game->bAwaitingSquadPlace = false;
				}
				return;
			}
			const FString Id = RecordIdFromJson(Response->GetContentAsString());
			if (Id.IsEmpty())
			{
				UE_LOG(LogSolid, Warning, TEXT("World request failed"));
				if (Game)
				{
					Game->bAwaitingSquadPlace = false;
				}
				return;
			}
			UE_LOG(LogSolid, Warning, TEXT("World %s"), *Id);
			if (USolidGameState* Play = State.Get())
			{
				Play->WorldId = Id;
			}
			if (Game)
			{
				Game->RequestExistingCompany(CompanyId);
			}
		});

	if (!Request->ProcessRequest())
	{
		bAwaitingSquadPlace = false;
		UE_LOG(LogSolid, Warning, TEXT("World request failed"));
	}
}

void USolidGameInstance::RequestExistingCompany(const FString& CompanyId)
{
	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/companies/%s"), *CompanyId);
	TWeakObjectPtr<USolidGameState> State = GetConfiguration();
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance, State](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			USolidGameInstance* Game = Instance.Get();
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Company request failed"));
				if (Game)
				{
					Game->bAwaitingSquadPlace = false;
				}
				return;
			}
			const FString Body = Response->GetContentAsString();
			const FString Id = JsonStringField(Body, TEXT("id"));
			const FString StrongholdId = JsonStringField(Body, TEXT("strongholdId"));
			if (Id.IsEmpty() || StrongholdId.IsEmpty())
			{
				UE_LOG(LogSolid, Warning, TEXT("Company request failed"));
				if (Game)
				{
					Game->bAwaitingSquadPlace = false;
				}
				return;
			}
			UE_LOG(LogSolid, Warning, TEXT("Company %s"), *Id);
			if (Game)
			{
				Game->CaptainLocation = JsonStringField(Body, TEXT("captainLocation"));
			}
			USolidGameState* Play = State.Get();
			const FString WorldId = JsonStringField(Body, TEXT("worldId"));
			const bool bWorldLoaded = Play && !Play->WorldId.IsEmpty();
			if (Play)
			{
				Play->CompanyId = Id;
				Play->StrongholdId = StrongholdId;
			}
			const FString SquadId = JsonStringField(Body, TEXT("squadId"));
			if (Game && !bWorldLoaded)
			{
				Game->RequestWorldForCompany(WorldId, SquadId);
				return;
			}
			if (Game)
			{
				Game->OpenSquad(SquadId);
			}
		});

	if (!Request->ProcessRequest())
	{
		bAwaitingSquadPlace = false;
		UE_LOG(LogSolid, Warning, TEXT("Company request failed"));
	}
}

void USolidGameInstance::RequestWorldForCompany(const FString& WorldId, const FString& SquadId)
{
	if (WorldId.IsEmpty())
	{
		bAwaitingSquadPlace = false;
		UE_LOG(LogSolid, Warning, TEXT("World request failed"));
		return;
	}

	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/worlds/%s"), *WorldId);
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TWeakObjectPtr<USolidGameState> State = GetConfiguration();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance, State, SquadId](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			USolidGameInstance* Game = Instance.Get();
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("World request failed"));
				if (Game)
				{
					Game->bAwaitingSquadPlace = false;
				}
				return;
			}
			const FString Id = RecordIdFromJson(Response->GetContentAsString());
			if (Id.IsEmpty())
			{
				UE_LOG(LogSolid, Warning, TEXT("World request failed"));
				if (Game)
				{
					Game->bAwaitingSquadPlace = false;
				}
				return;
			}
			UE_LOG(LogSolid, Warning, TEXT("World %s"), *Id);
			if (USolidGameState* Play = State.Get())
			{
				Play->WorldId = Id;
			}
			if (!Game)
			{
				return;
			}
			Game->OpenSquad(SquadId);
		});

	if (!Request->ProcessRequest())
	{
		bAwaitingSquadPlace = false;
		UE_LOG(LogSolid, Warning, TEXT("World request failed"));
	}
}

void USolidGameInstance::RequestCompanyList()
{
	CompanyChoices.Reset();
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TEXT("http://127.0.0.1:8080/companies"));
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Company list request failed"));
				return;
			}
			if (USolidGameInstance* Game = Instance.Get())
			{
				CompanyChoicesFromJson(Response->GetContentAsString(), Game->CompanyChoices);
				UE_LOG(LogSolid, Warning, TEXT("Company list %d"), Game->CompanyChoices.Num());
			}
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Company list request failed"));
	}
}

FString USolidGameInstance::SquadRecordBody(const FString& CompanyId, const FVector& Location)
{
	return FString::Printf(
		TEXT("{\"companyId\":\"%s\",\"selectedCompanionIndices\":[],\"activeAssignedSlot\":0,\"location\":{\"x\":%.3f,\"y\":%.3f,\"z\":%.3f}}"),
		*CompanyId,
		Location.X,
		Location.Y,
		Location.Z);
}

bool USolidGameInstance::SquadCoordinatesApply(const FString& InCaptainLocation)
{
	return InCaptainLocation != TEXT("Stronghold");
}

void USolidGameInstance::RecordCaptainLocation(const TCHAR* Place)
{
	CaptainLocation = Place;
	PatchCompany(FString::Printf(TEXT("{\"captainLocation\":\"%s\"}"), Place));
}

namespace
{
	bool StrongholdTypeFromName(const FString& Name, ESolidStrongholdType& Out)
	{
		if (Name == TEXT("Dungeon")) { Out = ESolidStrongholdType::Dungeon; return true; }
		if (Name == TEXT("Fortress")) { Out = ESolidStrongholdType::Fortress; return true; }
		if (Name == TEXT("Tower")) { Out = ESolidStrongholdType::Tower; return true; }
		return false;
	}

	bool StrongholdSizeFromName(const FString& Name, ESolidStrongholdSize& Out)
	{
		if (Name == TEXT("Meagre")) { Out = ESolidStrongholdSize::Meagre; return true; }
		if (Name == TEXT("Humble")) { Out = ESolidStrongholdSize::Humble; return true; }
		if (Name == TEXT("Average")) { Out = ESolidStrongholdSize::Average; return true; }
		if (Name == TEXT("Impressive")) { Out = ESolidStrongholdSize::Impressive; return true; }
		if (Name == TEXT("Grand")) { Out = ESolidStrongholdSize::Grand; return true; }
		if (Name == TEXT("Stately")) { Out = ESolidStrongholdSize::Stately; return true; }
		if (Name == TEXT("Imperious")) { Out = ESolidStrongholdSize::Imperious; return true; }
		return false;
	}
}

void USolidGameInstance::ApplyStrongholdRecord(const FString& Body)
{
	USolidCompany* Owner = GetCompany();
	if (!Owner)
	{
		return;
	}
	ESolidStrongholdType Type = ESolidStrongholdType::Dungeon;
	ESolidStrongholdSize Size = ESolidStrongholdSize::Meagre;
	if (!StrongholdTypeFromName(JsonStringField(Body, TEXT("type")), Type)
		|| !StrongholdSizeFromName(JsonStringField(Body, TEXT("size")), Size))
	{
		return;
	}
	const FSolidStronghold* Current = Owner->GetStronghold();
	const FIntPoint Cell = Current ? Current->Cell : FIntPoint::ZeroValue;
	TUniquePtr<FSolidStronghold> Next = SolidStronghold::Make(Type, Size, Cell, FVector2D::ZeroVector);
	if (!Next)
	{
		return;
	}
	const FString Name = JsonStringField(Body, TEXT("name"));
	if (!Name.IsEmpty())
	{
		Next->Name = Name;
	}
	UE_LOG(LogSolid, Warning, TEXT("Stronghold record %s"), *Next->Name);
	Owner->SetStronghold(MoveTemp(Next));
}

void USolidGameInstance::ResumeStronghold()
{
	const USolidGameState* Play = GetConfiguration();
	if (!Play || Play->StrongholdId.IsEmpty())
	{
		UE_LOG(LogSolid, Warning, TEXT("Stronghold resume failed"));
		ClearSquadPlaceWait();
		return;
	}

	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/strongholds/%s"), *Play->StrongholdId);
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			USolidGameInstance* Game = Instance.Get();
			if (!Game)
			{
				return;
			}
			if (bConnectedSuccessfully && Response.IsValid() && Response->GetResponseCode() == 200)
			{
				Game->ApplyStrongholdRecord(Response->GetContentAsString());
			}
			else
			{
				UE_LOG(LogSolid, Warning, TEXT("Stronghold resume failed"));
			}
			UWorld* World = Game->GetWorld();
			ASolidGameMode* Mode = World ? World->GetAuthGameMode<ASolidGameMode>() : nullptr;
			if (!Mode)
			{
				Game->ClearSquadPlaceWait();
				UE_LOG(LogSolid, Warning, TEXT("Stronghold resume failed"));
				return;
			}
			Mode->ResumeStrongholdVisit();
		});

	if (!Request->ProcessRequest())
	{
		ClearSquadPlaceWait();
		UE_LOG(LogSolid, Warning, TEXT("Stronghold resume failed"));
	}
}

void USolidGameInstance::OpenSquad(const FString& SquadId)
{
	if (!SquadCoordinatesApply(CaptainLocation))
	{
		UE_LOG(LogSolid, Warning, TEXT("No squad: the captain is in the stronghold"));
		ResumeStronghold();
		return;
	}
	if (SquadId.IsEmpty())
	{
		bAwaitingSquadPlace = false;
		RequestSquad();
		return;
	}
	RequestSquadCopy(SquadId);
}

void USolidGameInstance::DisbandSquad()
{
	USolidGameState* Play = GetConfiguration();
	if (!Play || Play->SquadId.IsEmpty())
	{
		return;
	}

	const FString Id = Play->SquadId;
	Play->SquadId.Empty();
	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/squads/%s"), *Id);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("PATCH"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(TEXT("{\"status\":\"disbanded\"}"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Id](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Squad disband failed %s"), *Id);
				return;
			}
			UE_LOG(LogSolid, Warning, TEXT("Squad disbanded %s"), *Id);
		});

	if (!Request->ProcessRequest())
	{
		UE_LOG(LogSolid, Warning, TEXT("Squad disband failed %s"), *Id);
	}
}

void USolidGameInstance::RequestSquad()
{
	const USolidGameState* Play = GetConfiguration();
	if (!Play || Play->CompanyId.IsEmpty())
	{
		UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
		return;
	}

	PostSquad(SquadRecordBody(Play->CompanyId, CaptainActorLocation(*this)));
}

void USolidGameInstance::RequestSquadCopy(const FString& SquadId)
{
	if (SquadId.IsEmpty())
	{
		UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
		return;
	}

	bAwaitingSquadPlace = true;
	bHasSquadPlace = false;

	const FString Url = FString::Printf(TEXT("http://127.0.0.1:8080/squads/%s"), *SquadId);
	TWeakObjectPtr<USolidGameInstance> Instance = this;
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(2.0f);
	Request->OnProcessRequestComplete().BindLambda(
		[Instance](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			USolidGameInstance* Game = Instance.Get();
			if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
			{
				UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
				if (Game)
				{
					Game->bAwaitingSquadPlace = false;
				}
				return;
			}
			const FString Raw = Response->GetContentAsString();
			const FString Body = WithoutRecordId(Raw);
			if (!Game || Body.IsEmpty())
			{
				UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
				if (Game)
				{
					Game->bAwaitingSquadPlace = false;
				}
				return;
			}
			FVector Place = FVector::ZeroVector;
			if (!SquadCoordinatesApply(Game->CaptainLocation))
			{
				UE_LOG(LogSolid, Warning, TEXT("Squad coordinates unused: captain is in the stronghold"));
			}
			else if (SquadLocationFromJson(Raw, Place))
			{
				Game->SquadPlace = Place;
				Game->bHasSquadPlace = true;
				UE_LOG(LogSolid, Warning, TEXT("Squad place (%.0f, %.0f) Z=%.1f"), Place.X, Place.Y, Place.Z);
			}
			Game->bAwaitingSquadPlace = false;
			Game->PostSquad(Body);
		});

	if (!Request->ProcessRequest())
	{
		bAwaitingSquadPlace = false;
		UE_LOG(LogSolid, Warning, TEXT("Squad request failed"));
	}
}

void USolidGameInstance::PostSquad(const FString& Body)
{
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
		TEXT("{\"worldId\":\"%s\",\"strongholdId\":\"%s\",\"companions\":[],\"playerTitle\":\"Outcast\",\"captainLocation\":\"World\",\"companyName\":\"\"}"),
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
