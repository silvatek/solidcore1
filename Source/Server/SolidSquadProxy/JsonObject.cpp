#include "JsonObject.h"

#include "JsonApi.h"
#include "JsonStore.h"

#include <cstdio>
#include <cstdlib>

namespace JsonApi
{
	void JsonObject::MarkReady()
	{
		Valid = true;
		Status = JsonObjectStatus::Ready;
	}

	bool JsonObject::Parse(const std::string& Text)
	{
		Valid = false;
		Status = JsonObjectStatus::Unparseable;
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
			if (At == Text.size())
			{
				MarkReady();
			}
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
				if (At == Text.size())
				{
					MarkReady();
				}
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

	void JsonObject::Remove(const char* Key)
	{
		Keys.erase(Key);
		ClearValue(Key);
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
		MarkReady();
	}

	void JsonObject::SetBool(const char* Key, bool Value)
	{
		ClearValue(Key);
		Keys.insert(Key);
		Bools[Key] = Value;
		MarkReady();
	}

	void JsonObject::SetNumber(const char* Key, double Value)
	{
		ClearValue(Key);
		Keys.insert(Key);
		char Buffer[64];
		std::snprintf(Buffer, sizeof(Buffer), "%.17g", Value);
		Values[Key] = Buffer;
		MarkReady();
	}

	bool JsonObject::AddStringItem(const char* FieldName, const std::string& Value)
	{
		if (!Valid)
		{
			return false;
		}
		std::vector<std::string> Items;
		if (Has(FieldName))
		{
			if (Strings.find(FieldName) != Strings.end() || Bools.find(FieldName) != Bools.end())
			{
				return false;
			}
			const auto Found = Values.find(FieldName);
			if (Found == Values.end())
			{
				return false;
			}
			const std::string& Raw = Found->second;
			size_t At = 0;
			SkipSpace(Raw, At);
			if (At >= Raw.size() || Raw[At] != '[')
			{
				return false;
			}
			++At;
			SkipSpace(Raw, At);
			if (At < Raw.size() && Raw[At] != ']')
			{
				while (At < Raw.size())
				{
					std::string Item;
					if (!ParseString(Raw, At, Item))
					{
						return false;
					}
					Items.push_back(Item);
					SkipSpace(Raw, At);
					if (At >= Raw.size())
					{
						return false;
					}
					if (Raw[At] == ']')
					{
						break;
					}
					if (Raw[At] != ',')
					{
						return false;
					}
					++At;
					SkipSpace(Raw, At);
				}
			}
			if (At >= Raw.size() || Raw[At] != ']')
			{
				return false;
			}
			++At;
			SkipSpace(Raw, At);
			if (At != Raw.size())
			{
				return false;
			}
			for (const std::string& Item : Items)
			{
				if (Item == Value)
				{
					return true;
				}
			}
		}
		Items.push_back(Value);
		std::string Raw = "[";
		for (size_t Index = 0; Index < Items.size(); ++Index)
		{
			if (Index > 0)
			{
				Raw += ",";
			}
			Raw += "\"";
			for (const char Character : Items[Index])
			{
				if (Character == '"' || Character == '\\')
				{
					Raw += "\\";
				}
				Raw += Character;
			}
			Raw += "\"";
		}
		Raw += "]";
		ClearValue(FieldName);
		Keys.insert(FieldName);
		Values[FieldName] = Raw;
		MarkReady();
		return true;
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

	bool JsonObject::RequireOnlyAnyOf(std::initializer_list<const char*> FieldNames) const
	{
		if (!RejectApartFrom(FieldNames))
		{
			return false;
		}
		for (const char* Name : FieldNames)
		{
			if (Has(Name))
			{
				return true;
			}
		}
		return false;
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

	bool JsonObject::RequireIntegerValue(const char* FieldName) const
	{
		if (!Valid || !Has(FieldName))
		{
			return false;
		}
		const auto Found = Values.find(FieldName);
		if (Found == Values.end() || Found->second.empty())
		{
			return false;
		}
		const std::string& Raw = Found->second;
		size_t At = 0;
		if (Raw[0] == '-')
		{
			if (Raw.size() == 1)
			{
				return false;
			}
			At = 1;
		}
		for (; At < Raw.size(); ++At)
		{
			if (Raw[At] < '0' || Raw[At] > '9')
			{
				return false;
			}
		}
		return true;
	}

	bool JsonObject::RequireIdValue(const char* FieldName) const
	{
		if (!Valid || !Has(FieldName))
		{
			return false;
		}
		return JsonStore::RecordId(GetString(FieldName));
	}

	bool JsonObject::IsValidPPN(const char* FieldName, bool AllowEmpty) const
	{
		if (!Valid || !Has(FieldName) || Strings.find(FieldName) == Strings.end())
		{
			return false;
		}
		const std::string& Raw = Strings.find(FieldName)->second;
		size_t Start = 0;
		size_t End = Raw.size();
		while (Start < End && Raw[Start] == ' ')
		{
			++Start;
		}
		while (End > Start && Raw[End - 1] == ' ')
		{
			--End;
		}
		const std::string Name = Raw.substr(Start, End - Start);
		if (Name.empty())
		{
			return AllowEmpty;
		}
		if (Name.size() > 24)
		{
			return false;
		}
		for (const char Character : Name)
		{
			const bool Letter = (Character >= 'A' && Character <= 'Z')
				|| (Character >= 'a' && Character <= 'z');
			const bool Digit = Character >= '0' && Character <= '9';
			if (!Letter && !Digit && Character != ' ' && Character != '-' && Character != '\'')
			{
				return false;
			}
		}
		return true;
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
}
