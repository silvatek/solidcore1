#include "JsonApi.h"
#include "JsonStore.h"

#include <httplib.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <mutex>
#include <random>
#include <utility>

namespace
{
	bool SkipString(const std::string& Text, size_t& At)
	{
		std::string Ignored;
		return JsonApi::ParseString(Text, At, Ignored);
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

	bool SkipObject(const std::string& Text, size_t& At)
	{
		++At;
		JsonApi::SkipSpace(Text, At);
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
			JsonApi::SkipSpace(Text, At);
			if (At >= Text.size() || Text[At] != ':')
			{
				return false;
			}
			++At;
			if (!JsonApi::SkipValue(Text, At))
			{
				return false;
			}
			JsonApi::SkipSpace(Text, At);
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
			JsonApi::SkipSpace(Text, At);
		}
		return false;
	}

	bool SkipArray(const std::string& Text, size_t& At)
	{
		++At;
		JsonApi::SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == ']')
		{
			++At;
			return true;
		}
		while (At < Text.size())
		{
			if (!JsonApi::SkipValue(Text, At))
			{
				return false;
			}
			JsonApi::SkipSpace(Text, At);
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
			JsonApi::SkipSpace(Text, At);
		}
		return false;
	}
}

namespace JsonApi
{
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

	bool OneOf(const std::string& Value, const char* const* Allowed, size_t Count)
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

	JsonObject RecordArray(const std::vector<std::string>& Records)
	{
		std::vector<std::pair<std::string, JsonObject>> Entries;
		for (const std::string& Json : Records)
		{
			JsonObject Record;
			if (!Record.Parse(Json))
			{
				continue;
			}
			Entries.emplace_back(Record.GetString("created") + Record.GetString("id"), Record);
		}
		std::sort(
			Entries.begin(),
			Entries.end(),
			[](const std::pair<std::string, JsonObject>& Left, const std::pair<std::string, JsonObject>& Right)
			{
				return Left.first < Right.first;
			});
		std::vector<JsonField> Items;
		for (const auto& Entry : Entries)
		{
			Items.push_back(JsonField::FromObject(Entry.second));
		}
		return JsonObject::FromList(Items);
	}

	std::string NewErrorId()
	{
		std::random_device Device;
		std::mt19937 Generator(Device());
		std::uniform_int_distribution<std::uint32_t> Dist;
		char Buffer[9];
		std::snprintf(Buffer, sizeof(Buffer), "%08x", Dist(Generator));
		return Buffer;
	}

	std::string ErrorJson(const std::string& ApiMessage, const std::string& ErrorId)
	{
		JsonObject Body;
		Body.SetString("error", ApiMessage);
		Body.SetString("errorId", ErrorId);
		return Body.Text();
	}

	std::string PathParam(const httplib::Request& Request, const char* Name)
	{
		const auto Found = Request.path_params.find(Name);
		if (Found == Request.path_params.end())
		{
			return {};
		}
		return Found->second;
	}

	void JsonResponse(httplib::Response& Response, const JsonObject& Object, int Status)
	{
		JsonResponse(Response, Object.Text(), Status);
	}

	void JsonResponse(httplib::Response& Response, const std::string& Json, int Status)
	{
		Response.status = Status;
		Response.set_content(Json, "application/json");
	}

	void ErrorResponse(
		httplib::Response& Response,
		int Status,
		const std::string& ApiMessage,
		const char* LogMessage)
	{
		const std::string ErrorId = NewErrorId();
		const std::string Logged =
			(LogMessage == nullptr || LogMessage[0] == '\0') ? ApiMessage : std::string(LogMessage);
		std::cerr << ErrorId << " " << Logged << std::endl;
		Response.status = Status;
		Response.set_content(ErrorJson(ApiMessage, ErrorId), "application/json");
	}

	void SetErrorResponse(
		httplib::Response& Response,
		const JsonObject& Object,
		const char* Folder,
		const std::string& Id)
	{
		if (Object.Status == JsonObjectStatus::Missing)
		{
			ErrorResponse(Response, 404, std::string(Folder) + "/" + Id + " not found");
			return;
		}
		if (Object.Status == JsonObjectStatus::Conflict)
		{
			ErrorResponse(Response, 409, std::string(Folder) + "/" + Id + " changed");
			return;
		}
		if (Object.Status == JsonObjectStatus::Failed)
		{
			ErrorResponse(Response, 500, std::string("could not save ") + Folder + "/" + Id);
			return;
		}
		ErrorResponse(Response, 500, std::string("could not read ") + Folder + "/" + Id);
	}

	JsonObject PatchRecord(
		const char* Folder,
		const std::string& Id,
		const JsonObject& Body)
	{
		JsonObject Stored = JsonStore::LoadObject({ Folder, Id });
		if (Stored.Status != JsonObjectStatus::Ready)
		{
			return Stored;
		}
		if (!Stored.Patch(Body))
		{
			Stored.Valid = false;
			Stored.Status = JsonObjectStatus::Failed;
			return Stored;
		}
		if (!JsonStore::SaveObject({ Folder, Id }, Stored)
			&& Stored.Status != JsonObjectStatus::Conflict
			&& Stored.Status != JsonObjectStatus::Missing)
		{
			Stored.Valid = false;
			Stored.Status = JsonObjectStatus::Failed;
		}
		return Stored;
	}

	void GetRecord(
		const httplib::Request& Request,
		httplib::Response& Response,
		const char* Folder)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const std::string Id = PathParam(Request, "id");
		const JsonObject Object = JsonStore::LoadObject({ Folder, Id });
		if (Object.Status != JsonObjectStatus::Ready)
		{
			SetErrorResponse(Response, Object, Folder, Id);
			return;
		}
		JsonResponse(Response, Object);
	}

	JsonObject SaveCreated(
		httplib::Response& Response,
		JsonStore::ObjectPath Path,
		JsonObject Object)
	{
		const std::string Id = JsonStore::NewRecordId();
		const std::string Now = TimestampNow();
		Object.SetString("id", Id);
		Object.SetString("created", Now);
		Object.SetString("modified", Now);
		Path.Id = Id;
		if (!Object.Valid || !JsonStore::SaveRecord(Path, Object.Text()))
		{
			Object.Valid = false;
			Object.Status = JsonObjectStatus::Failed;
			ErrorResponse(Response, 500, "Failed create in " + Path.Folder);
			return Object;
		}
		JsonResponse(Response, Object, 201);
		return Object;
	}
}
