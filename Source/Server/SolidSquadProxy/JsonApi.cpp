#include "JsonApi.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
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

	bool JsonObject::Parse(const std::string& Text)
	{
		Valid = false;
		Keys.clear();
		Strings.clear();
		Bools.clear();
		Values.clear();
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
			++At;
			SkipSpace(Text, At);
			Valid = At == Text.size();
			return Valid;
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
			ClearValue(Key);
			Keys.insert(Key);
			if (At < Text.size() && Text[At] == '"')
			{
				std::string Value;
				if (!ParseString(Text, At, Value))
				{
					return false;
				}
				Strings[Key] = Value;
			}
			else if (At < Text.size() && (Text[At] == 't' || Text[At] == 'f'))
			{
				const bool TrueValue = Text[At] == 't';
				if (!SkipValue(Text, At))
				{
					return false;
				}
				Bools[Key] = TrueValue;
			}
			else
			{
				const size_t ValueStart = At;
				if (!SkipValue(Text, At))
				{
					return false;
				}
				Values[Key] = Text.substr(ValueStart, At - ValueStart);
			}
			SkipSpace(Text, At);
			if (At >= Text.size())
			{
				return false;
			}
			if (Text[At] == '}')
			{
				++At;
				SkipSpace(Text, At);
				Valid = At == Text.size();
				return Valid;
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

	bool JsonObject::Has(const char* Key) const
	{
		return Keys.find(Key) != Keys.end();
	}

	std::string JsonObject::GetString(const char* Key) const
	{
		const auto Found = Strings.find(Key);
		if (Found == Strings.end())
		{
			return {};
		}
		return Found->second;
	}

	bool JsonObject::GetNumber(const char* Key, double& Out) const
	{
		const auto Found = Values.find(Key);
		if (Found == Values.end() || Found->second.empty())
		{
			return false;
		}
		char* End = nullptr;
		const double Value = std::strtod(Found->second.c_str(), &End);
		if (End == Found->second.c_str() || *End != '\0')
		{
			return false;
		}
		Out = Value;
		return true;
	}

	bool JsonObject::GetObject(const char* Key, JsonObject& Out) const
	{
		const auto Found = Values.find(Key);
		if (Found == Values.end())
		{
			return false;
		}
		return Out.Parse(Found->second);
	}

	void JsonObject::ClearValue(const std::string& Key)
	{
		Strings.erase(Key);
		Bools.erase(Key);
		Values.erase(Key);
	}

	std::vector<std::string> JsonObject::Names() const
	{
		return std::vector<std::string>(Keys.begin(), Keys.end());
	}

	void JsonObject::SetString(const char* Key, const std::string& Value)
	{
		ClearValue(Key);
		Keys.insert(Key);
		Strings[Key] = Value;
		Valid = true;
	}

	void JsonObject::SetBool(const char* Key, bool Value)
	{
		ClearValue(Key);
		Keys.insert(Key);
		Bools[Key] = Value;
		Valid = true;
	}

	void JsonObject::SetNumber(const char* Key, double Value)
	{
		ClearValue(Key);
		Keys.insert(Key);
		char Buffer[64];
		std::snprintf(Buffer, sizeof(Buffer), "%.17g", Value);
		Values[Key] = Buffer;
		Valid = true;
	}

	bool JsonObject::Patch(const JsonObject& Other)
	{
		if (!Valid || !Other.Valid)
		{
			return false;
		}
		for (const std::string& Key : Other.Keys)
		{
			ClearValue(Key);
			Keys.insert(Key);
			const auto StringValue = Other.Strings.find(Key);
			if (StringValue != Other.Strings.end())
			{
				Strings[Key] = StringValue->second;
				continue;
			}
			const auto BoolValue = Other.Bools.find(Key);
			if (BoolValue != Other.Bools.end())
			{
				Bools[Key] = BoolValue->second;
				continue;
			}
			const auto RawValue = Other.Values.find(Key);
			if (RawValue != Other.Values.end())
			{
				Values[Key] = RawValue->second;
			}
		}
		return true;
	}

	bool JsonObject::RequireAll(std::initializer_list<const char*> FieldNames) const
	{
		if (!Valid)
		{
			return false;
		}
		for (const char* Name : FieldNames)
		{
			if (!Has(Name))
			{
				return false;
			}
		}
		return true;
	}

	bool JsonObject::RejectApartFrom(std::initializer_list<const char*> FieldNames) const
	{
		if (!Valid)
		{
			return false;
		}
		std::set<std::string> Allowed;
		for (const char* Name : FieldNames)
		{
			Allowed.insert(Name);
		}
		for (const std::string& Key : Keys)
		{
			if (Allowed.find(Key) == Allowed.end())
			{
				return false;
			}
		}
		return true;
	}

	bool JsonObject::RequireOnly(std::initializer_list<const char*> FieldNames) const
	{
		return RequireAll(FieldNames) && RejectApartFrom(FieldNames);
	}

	bool JsonObject::RequireValue(
		const char* Key,
		std::initializer_list<const char*> Allowed,
		bool AllowMissing) const
	{
		if (!Valid)
		{
			return false;
		}
		if (!Has(Key))
		{
			return AllowMissing;
		}
		const std::string Value = GetString(Key);
		for (const char* Candidate : Allowed)
		{
			if (Value == Candidate)
			{
				return true;
			}
		}
		return false;
	}

	std::string JsonObject::Text() const
	{
		std::string Out = "{";
		bool Any = false;
		for (const std::string& Key : Keys)
		{
			if (Any)
			{
				Out += ",";
			}
			Any = true;
			Out += "\"";
			for (const char Character : Key)
			{
				if (Character == '"' || Character == '\\')
				{
					Out += "\\";
				}
				Out += Character;
			}
			Out += "\":";
			const auto StringValue = Strings.find(Key);
			if (StringValue != Strings.end())
			{
				Out += "\"";
				for (const char Character : StringValue->second)
				{
					if (Character == '"' || Character == '\\')
					{
						Out += "\\";
					}
					else if (Character == '\n')
					{
						Out += "\\n";
					}
					else if (Character == '\r')
					{
						Out += "\\r";
					}
					else if (Character == '\t')
					{
						Out += "\\t";
					}
					else
					{
						Out += Character;
					}
				}
				Out += "\"";
				continue;
			}
			const auto BoolValue = Bools.find(Key);
			if (BoolValue != Bools.end())
			{
				Out += BoolValue->second ? "true" : "false";
				continue;
			}
			const auto RawValue = Values.find(Key);
			if (RawValue != Values.end())
			{
				Out += RawValue->second;
			}
		}
		Out += "}";
		return Out;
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

	std::string RecordArray(const std::vector<std::string>& Records)
	{
		std::vector<std::pair<std::string, std::string>> Entries;
		for (const std::string& Json : Records)
		{
			std::string Id;
			FindStringField(Json, "id", Id);
			std::string Created;
			FindStringField(Json, "created", Created);
			Entries.emplace_back(Created + Id, Json);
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
}
