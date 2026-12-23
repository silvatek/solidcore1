#include "JsonApi.h"

#include <cctype>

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
}
