#include "SolidSquadProxy.h"
#include "SolidSquadProxyBuildId.h"

#include <httplib.h>

#include <rpc.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

namespace
{
	bool RecordId(const std::string& Id)
	{
		if (Id.size() != 36)
		{
			return false;
		}
		for (size_t Index = 0; Index < Id.size(); ++Index)
		{
			const char Character = Id[Index];
			const bool Hex = (Character >= '0' && Character <= '9')
				|| (Character >= 'a' && Character <= 'f');
			const bool Dash = Character == '-'
				&& (Index == 8 || Index == 13 || Index == 18 || Index == 23);
			if (!Hex && !Dash)
			{
				return false;
			}
		}
		return true;
	}

	std::string LoadRecord(const char* Folder, const std::string& Id)
	{
		if (!RecordId(Id))
		{
			return {};
		}
		const std::filesystem::path File =
			std::filesystem::current_path() / "Saved" / "GameData" / Folder / (Id + ".json");
		std::ifstream In(File, std::ios::binary);
		if (!In)
		{
			return {};
		}
		return std::string(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	}

	std::string NewRecordId()
	{
		UUID Id;
		const RPC_STATUS Created = UuidCreate(&Id);
		if (Created != RPC_S_OK && Created != RPC_S_UUID_LOCAL_ONLY)
		{
			return {};
		}
		RPC_CSTR Text = nullptr;
		if (UuidToStringA(&Id, &Text) != RPC_S_OK || Text == nullptr)
		{
			return {};
		}
		std::string Result(reinterpret_cast<char*>(Text));
		RpcStringFreeA(&Text);
		for (char& Character : Result)
		{
			Character = static_cast<char>(std::tolower(static_cast<unsigned char>(Character)));
		}
		return Result;
	}

	void SkipSpace(const std::string& Text, size_t& At)
	{
		while (At < Text.size() && std::isspace(static_cast<unsigned char>(Text[At])))
		{
			++At;
		}
	}

	bool ParseString(const std::string& Text, size_t& At, std::string& Out)
	{
		if (At >= Text.size() || Text[At] != '"')
		{
			return false;
		}
		++At;
		Out.clear();
		while (At < Text.size())
		{
			const char Character = Text[At++];
			if (Character == '"')
			{
				return true;
			}
			if (Character != '\\')
			{
				Out.push_back(Character);
				continue;
			}
			if (At >= Text.size())
			{
				return false;
			}
			const char Escaped = Text[At++];
			if (Escaped == '"' || Escaped == '\\' || Escaped == '/')
			{
				Out.push_back(Escaped);
			}
			else if (Escaped == 'b')
			{
				Out.push_back('\b');
			}
			else if (Escaped == 'f')
			{
				Out.push_back('\f');
			}
			else if (Escaped == 'n')
			{
				Out.push_back('\n');
			}
			else if (Escaped == 'r')
			{
				Out.push_back('\r');
			}
			else if (Escaped == 't')
			{
				Out.push_back('\t');
			}
			else
			{
				return false;
			}
		}
		return false;
	}

	bool SkipString(const std::string& Text, size_t& At)
	{
		std::string Ignored;
		return ParseString(Text, At, Ignored);
	}

	bool SkipLiteral(const std::string& Text, size_t& At, const char* Literal)
	{
		const size_t Length = std::char_traits<char>::length(Literal);
		if (Text.compare(At, Length, Literal) != 0)
		{
			return false;
		}
		At += Length;
		return true;
	}

	bool SkipNumber(const std::string& Text, size_t& At)
	{
		if (At < Text.size() && Text[At] == '-')
		{
			++At;
		}
		if (At >= Text.size() || Text[At] < '0' || Text[At] > '9')
		{
			return false;
		}
		while (At < Text.size() && Text[At] >= '0' && Text[At] <= '9')
		{
			++At;
		}
		if (At < Text.size() && Text[At] == '.')
		{
			++At;
			if (At >= Text.size() || Text[At] < '0' || Text[At] > '9')
			{
				return false;
			}
			while (At < Text.size() && Text[At] >= '0' && Text[At] <= '9')
			{
				++At;
			}
		}
		if (At < Text.size() && (Text[At] == 'e' || Text[At] == 'E'))
		{
			++At;
			if (At < Text.size() && (Text[At] == '+' || Text[At] == '-'))
			{
				++At;
			}
			if (At >= Text.size() || Text[At] < '0' || Text[At] > '9')
			{
				return false;
			}
			while (At < Text.size() && Text[At] >= '0' && Text[At] <= '9')
			{
				++At;
			}
		}
		return true;
	}

	bool SkipValue(const std::string& Text, size_t& At);

	bool SkipObject(const std::string& Text, size_t& At)
	{
		++At;
		SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == '}')
		{
			++At;
			return true;
		}
		while (At < Text.size())
		{
			if (!SkipString(Text, At))
			{
				return false;
			}
			SkipSpace(Text, At);
			if (At >= Text.size() || Text[At] != ':')
			{
				return false;
			}
			++At;
			if (!SkipValue(Text, At))
			{
				return false;
			}
			SkipSpace(Text, At);
			if (At >= Text.size())
			{
				return false;
			}
			if (Text[At] == '}')
			{
				++At;
				return true;
			}
			if (Text[At] != ',')
			{
				return false;
			}
			++At;
			SkipSpace(Text, At);
		}
		return false;
	}

	bool SkipArray(const std::string& Text, size_t& At)
	{
		++At;
		SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == ']')
		{
			++At;
			return true;
		}
		while (At < Text.size())
		{
			if (!SkipValue(Text, At))
			{
				return false;
			}
			SkipSpace(Text, At);
			if (At >= Text.size())
			{
				return false;
			}
			if (Text[At] == ']')
			{
				++At;
				return true;
			}
			if (Text[At] != ',')
			{
				return false;
			}
			++At;
			SkipSpace(Text, At);
		}
		return false;
	}

	bool SkipValue(const std::string& Text, size_t& At)
	{
		SkipSpace(Text, At);
		if (At >= Text.size())
		{
			return false;
		}
		const char Character = Text[At];
		if (Character == '"')
		{
			return SkipString(Text, At);
		}
		if (Character == '{')
		{
			return SkipObject(Text, At);
		}
		if (Character == '[')
		{
			return SkipArray(Text, At);
		}
		if (Character == 't')
		{
			return SkipLiteral(Text, At, "true");
		}
		if (Character == 'f')
		{
			return SkipLiteral(Text, At, "false");
		}
		if (Character == 'n')
		{
			return SkipLiteral(Text, At, "null");
		}
		return SkipNumber(Text, At);
	}

	struct ChildBody
	{
		bool Valid = false;
		bool HasId = false;
		std::string ParentId;
	};

	ChildBody ReadChildBody(const std::string& Text, const char* ParentKey)
	{
		ChildBody Body;
		size_t At = 0;
		SkipSpace(Text, At);
		if (At >= Text.size() || Text[At] != '{')
		{
			return Body;
		}
		++At;
		SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == '}')
		{
			++At;
			SkipSpace(Text, At);
			Body.Valid = At == Text.size();
			return Body;
		}
		while (At < Text.size())
		{
			std::string Key;
			if (!ParseString(Text, At, Key))
			{
				return Body;
			}
			SkipSpace(Text, At);
			if (At >= Text.size() || Text[At] != ':')
			{
				return Body;
			}
			++At;
			SkipSpace(Text, At);
			if (Key == "id")
			{
				Body.HasId = true;
				if (!SkipValue(Text, At))
				{
					return Body;
				}
			}
			else if (Key == ParentKey && At < Text.size() && Text[At] == '"')
			{
				if (!ParseString(Text, At, Body.ParentId))
				{
					return Body;
				}
			}
			else if (!SkipValue(Text, At))
			{
				return Body;
			}
			SkipSpace(Text, At);
			if (At >= Text.size())
			{
				return Body;
			}
			if (Text[At] == '}')
			{
				++At;
				SkipSpace(Text, At);
				Body.Valid = At == Text.size();
				return Body;
			}
			if (Text[At] != ',')
			{
				return Body;
			}
			++At;
			SkipSpace(Text, At);
		}
		return Body;
	}

	std::string JsonWithId(const std::string& Body, const std::string& Id)
	{
		size_t At = 0;
		SkipSpace(Body, At);
		++At;
		SkipSpace(Body, At);
		const std::string Prefix = std::string("{\"id\":\"") + Id + "\"";
		if (At < Body.size() && Body[At] == '}')
		{
			return Prefix + "}";
		}
		return Prefix + "," + Body.substr(At);
	}

	std::string TimestampNow()
	{
		using clock = std::chrono::system_clock;
		const clock::time_point Now = clock::now();
		const std::time_t Seconds = clock::to_time_t(Now);
		const auto Since = Now.time_since_epoch();
		const int Millis = static_cast<int>(
			std::chrono::duration_cast<std::chrono::milliseconds>(
				Since - std::chrono::duration_cast<std::chrono::seconds>(Since))
				.count());
		std::tm Utc{};
#if defined(_WIN32)
		gmtime_s(&Utc, &Seconds);
#else
		gmtime_r(&Seconds, &Utc);
#endif
		char Buffer[32];
		std::snprintf(
			Buffer,
			sizeof(Buffer),
			"%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
			Utc.tm_year + 1900,
			Utc.tm_mon + 1,
			Utc.tm_mday,
			Utc.tm_hour,
			Utc.tm_min,
			Utc.tm_sec,
			Millis);
		return Buffer;
	}

	std::string SetStringField(const std::string& Json, const char* Key, const std::string& Value);

	std::mutex& RecordsMutex()
	{
		static std::mutex Mutex;
		return Mutex;
	}

	std::string NewWorldJson(const std::string& Id)
	{
		const std::string Now = TimestampNow();
		return std::string("{\"id\":\"") + Id
			+ "\",\"created\":\"" + Now
			+ "\",\"modified\":\"" + Now + "\"}";
	}

	bool SaveRecord(const char* Folder, const std::string& Id, const std::string& Json);

	bool FindStringField(const std::string& Text, const char* Wanted, std::string& Out)
	{
		size_t At = 0;
		SkipSpace(Text, At);
		if (At >= Text.size() || Text[At] != '{')
		{
			return false;
		}
		++At;
		SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == '}')
		{
			return false;
		}
		while (At < Text.size())
		{
			std::string Key;
			if (!ParseString(Text, At, Key))
			{
				return false;
			}
			SkipSpace(Text, At);
			if (At >= Text.size() || Text[At] != ':')
			{
				return false;
			}
			++At;
			SkipSpace(Text, At);
			if (Key == Wanted)
			{
				return At < Text.size() && Text[At] == '"' && ParseString(Text, At, Out);
			}
			if (!SkipValue(Text, At))
			{
				return false;
			}
			SkipSpace(Text, At);
			if (At >= Text.size() || Text[At] == '}')
			{
				return false;
			}
			if (Text[At] != ',')
			{
				return false;
			}
			++At;
			SkipSpace(Text, At);
		}
		return false;
	}

	void PostChild(
		const httplib::Request& Request,
		httplib::Response& Response,
		const char* ParentKey,
		const char* ParentFolder,
		const char* ChildFolder,
		const char* Invalid,
		const char* HasId,
		const char* Required,
		const char* Missing,
		const char* SaveFailed,
		const char* SecondKey = nullptr,
		const char* SecondFolder = nullptr,
		const char* SecondRequired = nullptr,
		const char* SecondMissing = nullptr)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const ChildBody Body = ReadChildBody(Request.body, ParentKey);
		if (!Body.Valid)
		{
			Response.status = 400;
			Response.set_content(std::string("{\"error\":\"") + Invalid + "\"}", "application/json");
			return;
		}
		if (Body.HasId)
		{
			Response.status = 400;
			Response.set_content(std::string("{\"error\":\"") + HasId + "\"}", "application/json");
			return;
		}
		if (Body.ParentId.empty())
		{
			Response.status = 400;
			Response.set_content(std::string("{\"error\":\"") + Required + "\"}", "application/json");
			return;
		}
		if (LoadRecord(ParentFolder, Body.ParentId).empty())
		{
			Response.status = 404;
			Response.set_content(std::string("{\"error\":\"") + Missing + "\"}", "application/json");
			return;
		}
		if (SecondKey)
		{
			std::string SecondId;
			if (!FindStringField(Request.body, SecondKey, SecondId) || SecondId.empty())
			{
				Response.status = 400;
				Response.set_content(std::string("{\"error\":\"") + SecondRequired + "\"}", "application/json");
				return;
			}
			if (LoadRecord(SecondFolder, SecondId).empty())
			{
				Response.status = 404;
				Response.set_content(std::string("{\"error\":\"") + SecondMissing + "\"}", "application/json");
				return;
			}
		}

		const std::string Id = NewRecordId();
		const std::string Now = TimestampNow();
		std::string Json = SetStringField(JsonWithId(Request.body, Id), "created", Now);
		Json = SetStringField(Json, "modified", Now);
		if (std::string(ChildFolder) == "squads")
		{
			Json = SetStringField(Json, "status", "active");
		}
		if (std::string(ChildFolder) == "companies")
		{
			std::string CompanyName;
			if (!FindStringField(Json, "companyName", CompanyName))
			{
				Json = SetStringField(Json, "companyName", "");
			}
		}
		if (Id.empty() || Json.empty() || !SaveRecord(ChildFolder, Id, Json))
		{
			Response.status = 500;
			Response.set_content(std::string("{\"error\":\"") + SaveFailed + "\"}", "application/json");
			return;
		}
		if (std::string(ChildFolder) == "squads")
		{
			std::string Company = LoadRecord("companies", Body.ParentId);
			Company = SetStringField(Company, "squadId", Id);
			Company = SetStringField(Company, "modified", Now);
			if (Company.empty() || !SaveRecord("companies", Body.ParentId, Company))
			{
				Response.status = 500;
				Response.set_content(std::string("{\"error\":\"") + SaveFailed + "\"}", "application/json");
				return;
			}
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	}

	bool SaveRecord(const char* Folder, const std::string& Id, const std::string& Json)
	{
		const std::filesystem::path Directory =
			std::filesystem::current_path() / "Saved" / "GameData" / Folder;
		std::error_code Error;
		std::filesystem::create_directories(Directory, Error);
		if (Error)
		{
			return false;
		}
		std::ofstream Out(
			Directory / (Id + ".json"),
			std::ios::binary | std::ios::out | std::ios::trunc);
		if (!Out)
		{
			return false;
		}
		Out << Json;
		return static_cast<bool>(Out);
	}

	bool CompanionName(const std::string& Name)
	{
		if (Name.empty())
		{
			return false;
		}
		for (const char Character : Name)
		{
			const bool Letter = (Character >= 'A' && Character <= 'Z')
				|| (Character >= 'a' && Character <= 'z');
			if (!Letter && Character != ' ' && Character != '-')
			{
				return false;
			}
		}
		return true;
	}

	std::string WithCompanion(const std::string& Json, const std::string& Name)
	{
		const std::string Quoted = std::string("\"") + Name + "\"";
		const std::string Key = "\"companions\":";
		const size_t Found = Json.find(Key);
		if (Found == std::string::npos)
		{
			const size_t End = Json.rfind('}');
			if (End == std::string::npos)
			{
				return {};
			}
			return Json.substr(0, End) + ",\"companions\":[" + Quoted + "]}";
		}

		size_t At = Found + Key.size();
		while (At < Json.size() && std::isspace(static_cast<unsigned char>(Json[At])))
		{
			++At;
		}
		if (At >= Json.size() || Json[At] != '[')
		{
			return {};
		}
		const size_t Close = Json.find(']', At);
		if (Close == std::string::npos)
		{
			return {};
		}
		const std::string Inside = Json.substr(At + 1, Close - (At + 1));
		if (Inside.find(Quoted) != std::string::npos)
		{
			return Json;
		}
		bool Any = false;
		for (const char Character : Inside)
		{
			if (!std::isspace(static_cast<unsigned char>(Character)))
			{
				Any = true;
				break;
			}
		}
		const std::string Insert = Any ? std::string(",") + Quoted : Quoted;
		return Json.substr(0, Close) + Insert + Json.substr(Close);
	}

	bool OneOf(const std::string& Value, const char* const* Allowed, const size_t Count)
	{
		for (size_t Index = 0; Index < Count; ++Index)
		{
			if (Value == Allowed[Index])
			{
				return true;
			}
		}
		return false;
	}

	struct CompanyPatch
	{
		bool Valid = false;
		bool HasTitle = false;
		bool HasCaptainLocation = false;
		std::string Title;
		std::string CaptainLocation;
	};

	CompanyPatch ReadCompanyPatch(const std::string& Text)
	{
		CompanyPatch Patch;
		size_t At = 0;
		SkipSpace(Text, At);
		if (At >= Text.size() || Text[At] != '{')
		{
			return Patch;
		}
		++At;
		SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == '}')
		{
			return Patch;
		}
		while (At < Text.size())
		{
			std::string Key;
			if (!ParseString(Text, At, Key))
			{
				return Patch;
			}
			SkipSpace(Text, At);
			if (At >= Text.size() || Text[At] != ':')
			{
				return Patch;
			}
			++At;
			SkipSpace(Text, At);
			std::string Value;
			if (At >= Text.size() || Text[At] != '"' || !ParseString(Text, At, Value))
			{
				return Patch;
			}
			if (Key == "playerTitle")
			{
				Patch.HasTitle = true;
				Patch.Title = Value;
			}
			else if (Key == "captainLocation")
			{
				Patch.HasCaptainLocation = true;
				Patch.CaptainLocation = Value;
			}
			else
			{
				return Patch;
			}
			SkipSpace(Text, At);
			if (At >= Text.size())
			{
				return Patch;
			}
			if (Text[At] == '}')
			{
				++At;
				SkipSpace(Text, At);
				break;
			}
			if (Text[At] != ',')
			{
				return Patch;
			}
			++At;
			SkipSpace(Text, At);
		}
		if (At != Text.size() || (!Patch.HasTitle && !Patch.HasCaptainLocation))
		{
			return Patch;
		}
		static const char* Titles[] = { "Outcast", "Orphan", "Vagrant", "Ranger", "Captain" };
		if (Patch.HasTitle && !OneOf(Patch.Title, Titles, 5))
		{
			return Patch;
		}
		static const char* Places[] = { "Stronghold", "World", "Lair" };
		if (Patch.HasCaptainLocation && !OneOf(Patch.CaptainLocation, Places, 3))
		{
			return Patch;
		}
		Patch.Valid = true;
		return Patch;
	}

	std::string SetStringField(const std::string& Json, const char* Key, const std::string& Value)
	{
		const std::string Pattern = std::string("\"") + Key + "\":\"";
		const size_t Found = Json.find(Pattern);
		if (Found == std::string::npos)
		{
			const size_t End = Json.rfind('}');
			if (End == std::string::npos)
			{
				return {};
			}
			return Json.substr(0, End) + ",\"" + Key + "\":\"" + Value + "\"}";
		}
		const size_t ValueAt = Found + Pattern.size();
		const size_t EndQuote = Json.find('"', ValueAt);
		if (EndQuote == std::string::npos)
		{
			return {};
		}
		return Json.substr(0, ValueAt) + Value + Json.substr(EndQuote);
	}

	struct StrongholdFields
	{
		bool Valid = false;
		bool HasId = false;
		bool HasName = false;
		bool HasType = false;
		bool HasSize = false;
		std::string Name;
		std::string Type;
		std::string Size;
	};

	bool StrongholdSizeName(const std::string& Value)
	{
		static const char* Sizes[] = {
			"Meagre", "Humble", "Average", "Impressive", "Grand", "Stately", "Imperious" };
		return OneOf(Value, Sizes, 7);
	}

	bool StrongholdTypeName(const std::string& Value)
	{
		static const char* Types[] = { "Dungeon", "Fortress", "Tower" };
		return OneOf(Value, Types, 3);
	}

	StrongholdFields ReadStrongholdFields(const std::string& Text)
	{
		StrongholdFields Fields;
		size_t At = 0;
		SkipSpace(Text, At);
		if (At >= Text.size() || Text[At] != '{')
		{
			return Fields;
		}
		++At;
		SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == '}')
		{
			++At;
			SkipSpace(Text, At);
			Fields.Valid = At == Text.size();
			return Fields;
		}
		while (At < Text.size())
		{
			std::string Key;
			if (!ParseString(Text, At, Key))
			{
				return Fields;
			}
			SkipSpace(Text, At);
			if (At >= Text.size() || Text[At] != ':')
			{
				return Fields;
			}
			++At;
			SkipSpace(Text, At);
			if (Key == "id")
			{
				Fields.HasId = true;
				if (!SkipValue(Text, At))
				{
					return Fields;
				}
			}
			else
			{
				std::string Value;
				if (At >= Text.size() || Text[At] != '"' || !ParseString(Text, At, Value))
				{
					return Fields;
				}
				if (Key == "name")
				{
					Fields.HasName = true;
					Fields.Name = Value;
				}
				else if (Key == "type")
				{
					Fields.HasType = true;
					Fields.Type = Value;
				}
				else if (Key == "size")
				{
					Fields.HasSize = true;
					Fields.Size = Value;
				}
				else
				{
					return Fields;
				}
			}
			SkipSpace(Text, At);
			if (At >= Text.size())
			{
				return Fields;
			}
			if (Text[At] == '}')
			{
				++At;
				SkipSpace(Text, At);
				break;
			}
			if (Text[At] != ',')
			{
				return Fields;
			}
			++At;
			SkipSpace(Text, At);
		}
		Fields.Valid = At == Text.size();
		return Fields;
	}

	bool StrongholdValues(const StrongholdFields& Fields)
	{
		if (Fields.HasName && !CompanionName(Fields.Name))
		{
			return false;
		}
		if (Fields.HasType && !StrongholdTypeName(Fields.Type))
		{
			return false;
		}
		if (Fields.HasSize && !StrongholdSizeName(Fields.Size))
		{
			return false;
		}
		return true;
	}

	std::filesystem::path JournalDirectory(const std::string& CompanyId)
	{
		return std::filesystem::current_path() / "Saved" / "GameData" / "journals" / CompanyId;
	}

	bool SaveJournalEntry(const std::string& CompanyId, const std::string& Id, const std::string& Json)
	{
		std::error_code Error;
		std::filesystem::create_directories(JournalDirectory(CompanyId), Error);
		if (Error)
		{
			return false;
		}
		std::ofstream Out(
			JournalDirectory(CompanyId) / (Id + ".json"),
			std::ios::binary | std::ios::out | std::ios::trunc);
		if (!Out)
		{
			return false;
		}
		Out << Json;
		return static_cast<bool>(Out);
	}

	std::string ReadFile(const std::filesystem::path& File)
	{
		std::ifstream In(File, std::ios::binary);
		if (!In)
		{
			return {};
		}
		return std::string(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	}

	std::string JournalList(const std::string& CompanyId)
	{
		std::vector<std::pair<std::string, std::string>> Entries;
		std::error_code Error;
		const std::filesystem::path Directory = JournalDirectory(CompanyId);
		if (std::filesystem::exists(Directory, Error))
		{
			for (const std::filesystem::directory_entry& File : std::filesystem::directory_iterator(Directory, Error))
			{
				if (Error || !File.is_regular_file() || File.path().extension() != ".json")
				{
					continue;
				}
				const std::string Json = ReadFile(File.path());
				if (Json.empty())
				{
					continue;
				}
				const std::string Pattern = "\"created\":\"";
				const size_t Found = Json.find(Pattern);
				std::string Key = File.path().stem().string();
				if (Found != std::string::npos)
				{
					const size_t Start = Found + Pattern.size();
					const size_t End = Json.find('"', Start);
					if (End != std::string::npos)
					{
						Key = Json.substr(Start, End - Start) + Key;
					}
				}
				Entries.emplace_back(Key, Json);
			}
		}
		std::sort(Entries.begin(), Entries.end());
		std::string List = "[";
		for (size_t Index = 0; Index < Entries.size(); ++Index)
		{
			if (Index > 0)
			{
				List += ",";
			}
			List += Entries[Index].second;
		}
		List += "]";
		return List;
	}

	std::string OmitListFields(const std::string& Json)
	{
		size_t At = 0;
		SkipSpace(Json, At);
		if (At >= Json.size() || Json[At] != '{')
		{
			return {};
		}
		++At;
		std::string Out = "{";
		bool Any = false;
		while (At < Json.size())
		{
			SkipSpace(Json, At);
			if (At < Json.size() && Json[At] == '}')
			{
				++At;
				break;
			}
			const size_t KeyStart = At;
			std::string Key;
			if (!ParseString(Json, At, Key))
			{
				return {};
			}
			const size_t KeyEnd = At;
			SkipSpace(Json, At);
			if (At >= Json.size() || Json[At] != ':')
			{
				return {};
			}
			++At;
			SkipSpace(Json, At);
			const size_t ValueStart = At;
			const bool List = At < Json.size() && Json[At] == '[';
			if (!SkipValue(Json, At))
			{
				return {};
			}
			if (!List)
			{
				if (Any)
				{
					Out += ",";
				}
				Any = true;
				Out += Json.substr(KeyStart, KeyEnd - KeyStart);
				Out += ":";
				Out += Json.substr(ValueStart, At - ValueStart);
			}
			SkipSpace(Json, At);
			if (At < Json.size() && Json[At] == ',')
			{
				++At;
				continue;
			}
			if (At < Json.size() && Json[At] == '}')
			{
				++At;
				break;
			}
			return {};
		}
		SkipSpace(Json, At);
		if (At != Json.size())
		{
			return {};
		}
		Out += "}";
		return Out;
	}

	std::string CompanyList()
	{
		std::vector<std::pair<std::string, std::string>> Entries;
		std::error_code Error;
		const std::filesystem::path Directory =
			std::filesystem::current_path() / "Saved" / "GameData" / "companies";
		if (std::filesystem::exists(Directory, Error))
		{
			for (const std::filesystem::directory_entry& File : std::filesystem::directory_iterator(Directory, Error))
			{
				if (Error || !File.is_regular_file() || File.path().extension() != ".json")
				{
					continue;
				}
				const std::string Json = OmitListFields(ReadFile(File.path()));
				if (Json.empty())
				{
					continue;
				}
				const std::string Pattern = "\"created\":\"";
				const size_t Found = Json.find(Pattern);
				std::string Key = File.path().stem().string();
				if (Found != std::string::npos)
				{
					const size_t Start = Found + Pattern.size();
					const size_t End = Json.find('"', Start);
					if (End != std::string::npos)
					{
						Key = Json.substr(Start, End - Start) + Key;
					}
				}
				Entries.emplace_back(Key, Json);
			}
		}
		std::sort(Entries.begin(), Entries.end());
		std::string List = "[";
		for (size_t Index = 0; Index < Entries.size(); ++Index)
		{
			if (Index > 0)
			{
				List += ",";
			}
			List += Entries[Index].second;
		}
		List += "]";
		return List;
	}

	std::string RemoveStringField(const std::string& Json, const char* Key)
	{
		const std::string Pattern = std::string("\"") + Key + "\":\"";
		const size_t Found = Json.find(Pattern);
		if (Found == std::string::npos)
		{
			return Json;
		}
		const size_t ValueAt = Found + Pattern.size();
		const size_t EndQuote = Json.find('"', ValueAt);
		if (EndQuote == std::string::npos)
		{
			return {};
		}
		size_t Start = Found;
		size_t End = EndQuote + 1;
		if (Start > 0 && Json[Start - 1] == ',')
		{
			--Start;
		}
		else if (End < Json.size() && Json[End] == ',')
		{
			++End;
		}
		return Json.substr(0, Start) + Json.substr(End);
	}

	struct SquadPatch
	{
		bool Valid = false;
		std::string Status;
	};

	SquadPatch ReadSquadPatch(const std::string& Text)
	{
		SquadPatch Patch;
		size_t At = 0;
		SkipSpace(Text, At);
		if (At >= Text.size() || Text[At] != '{')
		{
			return Patch;
		}
		++At;
		SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == '}')
		{
			return Patch;
		}
		bool HasStatus = false;
		while (At < Text.size())
		{
			std::string Key;
			if (!ParseString(Text, At, Key))
			{
				return Patch;
			}
			SkipSpace(Text, At);
			if (At >= Text.size() || Text[At] != ':')
			{
				return Patch;
			}
			++At;
			SkipSpace(Text, At);
			std::string Value;
			if (At >= Text.size() || Text[At] != '"' || !ParseString(Text, At, Value))
			{
				return Patch;
			}
			if (Key != "status" || HasStatus)
			{
				return Patch;
			}
			HasStatus = true;
			Patch.Status = Value;
			SkipSpace(Text, At);
			if (At >= Text.size())
			{
				return Patch;
			}
			if (Text[At] == '}')
			{
				++At;
				SkipSpace(Text, At);
				break;
			}
			if (Text[At] != ',')
			{
				return Patch;
			}
			++At;
			SkipSpace(Text, At);
		}
		static const char* Statuses[] = { "active", "disbanded" };
		if (At != Text.size() || !HasStatus || !OneOf(Patch.Status, Statuses, 2))
		{
			return Patch;
		}
		Patch.Valid = true;
		return Patch;
	}

}

SolidSquadProxy::SolidSquadProxy(int InPort)
	: Port(InPort)
	, Server(std::make_unique<httplib::Server>())
{
	Server->Get("/health", [](const httplib::Request&, httplib::Response& Response)
	{
		Response.set_content("{\"ok\":true}", "application/json");
	});

	Server->Get("/squads/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = LoadRecord("squads", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"squad not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Patch("/squads/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = LoadRecord("squads", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"squad not found\"}", "application/json");
			return;
		}
		const SquadPatch Patch = ReadSquadPatch(Request.body);
		if (!Patch.Valid)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"squad patch is invalid\"}", "application/json");
			return;
		}
		std::string CompanyId;
		FindStringField(Json, "companyId", CompanyId);
		const std::string Now = TimestampNow();
		std::string Updated = SetStringField(Json, "status", Patch.Status);
		Updated = SetStringField(Updated, "modified", Now);
		if (Updated.empty() || !SaveRecord("squads", Id, Updated))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not disband the squad\"}", "application/json");
			return;
		}
		if (!CompanyId.empty())
		{
			std::string Company = LoadRecord("companies", CompanyId);
			std::string SquadId;
			if (Patch.Status == "disbanded"
				&& !Company.empty()
				&& FindStringField(Company, "squadId", SquadId)
				&& SquadId == Id)
			{
				Company = RemoveStringField(Company, "squadId");
				Company = SetStringField(Company, "modified", Now);
				if (Company.empty() || !SaveRecord("companies", CompanyId, Company))
				{
					Response.status = 500;
					Response.set_content("{\"error\":\"could not disband the squad\"}", "application/json");
					return;
				}
			}
		}
		Response.status = 200;
		Response.set_content(Updated, "application/json");
	});

	Server->Get("/build", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::string Body = std::string("{\"id\":\"") + SQUAD_PROXY_BUILD_ID
			+ "\",\"note\":\"" + SQUAD_PROXY_BUILD_NOTE + "\"}";
		Response.set_content(Body, "application/json");
	});

	Server->Post("/squads", [](const httplib::Request& Request, httplib::Response& Response)
	{
		PostChild(
			Request,
			Response,
			"companyId",
			"companies",
			"squads",
			"squad json is invalid",
			"squad already has an id",
			"company id is required",
			"company not found",
			"could not save the squad");
	});

	Server->Get("/companies", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		Response.set_content(CompanyList(), "application/json");
	});

	Server->Get("/companies/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = LoadRecord("companies", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Post("/companies", [](const httplib::Request& Request, httplib::Response& Response)
	{
		PostChild(
			Request,
			Response,
			"worldId",
			"worlds",
			"companies",
			"company json is invalid",
			"company already has an id",
			"world id is required",
			"world not found",
			"could not save the company",
			"strongholdId",
			"strongholds",
			"stronghold id is required",
			"stronghold not found");
	});

	Server->Post("/companies/:id/companions", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Existing = LoadRecord("companies", Id);
		if (Existing.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		const ChildBody Body = ReadChildBody(Request.body, "name");
		if (!Body.Valid)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"companion json is invalid\"}", "application/json");
			return;
		}
		if (!CompanionName(Body.ParentId))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"companion name is required\"}", "application/json");
			return;
		}
		std::string Json = WithCompanion(Existing, Body.ParentId);
		if (Json != Existing)
		{
			Json = SetStringField(Json, "modified", TimestampNow());
		}
		if (Json.empty() || !SaveRecord("companies", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the company\"}", "application/json");
			return;
		}
		Response.status = 200;
		Response.set_content(Json, "application/json");
	});

	Server->Patch("/companies/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		std::string Json = LoadRecord("companies", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		const CompanyPatch Patch = ReadCompanyPatch(Request.body);
		if (!Patch.Valid)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"company patch is invalid\"}", "application/json");
			return;
		}
		if (Patch.HasTitle)
		{
			Json = SetStringField(Json, "playerTitle", Patch.Title);
		}
		if (Patch.HasCaptainLocation)
		{
			Json = SetStringField(Json, "captainLocation", Patch.CaptainLocation);
		}
		Json = SetStringField(Json, "modified", TimestampNow());
		if (Json.empty() || !SaveRecord("companies", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the company\"}", "application/json");
			return;
		}
		Response.status = 200;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/strongholds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = LoadRecord("strongholds", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"stronghold not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Post("/strongholds", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const StrongholdFields Fields = ReadStrongholdFields(Request.body);
		if (!Fields.Valid)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"stronghold json is invalid\"}", "application/json");
			return;
		}
		if (Fields.HasId)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"stronghold already has an id\"}", "application/json");
			return;
		}
		if (!Fields.HasName || !Fields.HasType || !Fields.HasSize || !StrongholdValues(Fields))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"stronghold json is invalid\"}", "application/json");
			return;
		}
		const std::string Id = NewRecordId();
		const std::string Now = TimestampNow();
		const std::string Json = std::string("{\"id\":\"") + Id
			+ "\",\"name\":\"" + Fields.Name
			+ "\",\"type\":\"" + Fields.Type
			+ "\",\"size\":\"" + Fields.Size
			+ "\",\"created\":\"" + Now
			+ "\",\"modified\":\"" + Now + "\"}";
		if (Id.empty() || !SaveRecord("strongholds", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the stronghold\"}", "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	});

	Server->Patch("/strongholds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		std::string Json = LoadRecord("strongholds", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"stronghold not found\"}", "application/json");
			return;
		}
		const StrongholdFields Fields = ReadStrongholdFields(Request.body);
		if (!Fields.Valid || Fields.HasId || (!Fields.HasName && !Fields.HasType && !Fields.HasSize) || !StrongholdValues(Fields))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"stronghold patch is invalid\"}", "application/json");
			return;
		}
		if (Fields.HasName)
		{
			Json = SetStringField(Json, "name", Fields.Name);
		}
		if (Fields.HasType)
		{
			Json = SetStringField(Json, "type", Fields.Type);
		}
		if (Fields.HasSize)
		{
			Json = SetStringField(Json, "size", Fields.Size);
		}
		Json = SetStringField(Json, "modified", TimestampNow());
		if (Json.empty() || !SaveRecord("strongholds", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the stronghold\"}", "application/json");
			return;
		}
		Response.status = 200;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/journals/:companyId", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("companyId");
		const std::string CompanyId = Found == Request.path_params.end() ? std::string() : Found->second;
		if (LoadRecord("companies", CompanyId).empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		Response.set_content(JournalList(CompanyId), "application/json");
	});

	Server->Post("/journals/:companyId", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("companyId");
		const std::string CompanyId = Found == Request.path_params.end() ? std::string() : Found->second;
		if (LoadRecord("companies", CompanyId).empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		const ChildBody Body = ReadChildBody(Request.body, "text");
		if (!Body.Valid)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"journal entry is invalid\"}", "application/json");
			return;
		}
		if (Body.HasId)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"journal entry already has an id\"}", "application/json");
			return;
		}
		const std::string Id = NewRecordId();
		const std::string Now = TimestampNow();
		std::string Json = SetStringField(JsonWithId(Request.body, Id), "created", Now);
		Json = SetStringField(Json, "modified", Now);
		if (Id.empty() || Json.empty() || !SaveJournalEntry(CompanyId, Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the journal entry\"}", "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/worlds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = LoadRecord("worlds", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"world not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Post("/worlds", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		const std::string Id = NewRecordId();
		const std::string Json = NewWorldJson(Id);
		if (Id.empty() || !SaveRecord("worlds", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the world\"}", "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	});
}

SolidSquadProxy::~SolidSquadProxy() = default;

int SolidSquadProxy::Listen()
{
	if (!Server->bind_to_port("127.0.0.1", Port))
	{
		std::cerr << "Could not listen on 127.0.0.1:" << Port << std::endl;
		return 1;
	}

	std::cout << "Listening on 127.0.0.1:" << Port << std::endl;
	return Server->listen_after_bind() ? 0 : 1;
}
