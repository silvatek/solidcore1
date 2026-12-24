#include "JsonObject.h"

#include "JsonApi.h"
#include "JsonStore.h"

#include <cstdio>
#include <cstdlib>

namespace JsonApi
{
	namespace
	{
		void AppendEscaped(std::string& Out, const std::string& Value)
		{
			Out += "\"";
			for (const char Character : Value)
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
		}

		std::string FieldText(const JsonField& Field)
		{
			if (Field.Kind == JsonFieldKind::String)
			{
				std::string Out;
				AppendEscaped(Out, Field.String);
				return Out;
			}
			if (Field.Kind == JsonFieldKind::Bool)
			{
				return Field.Bool ? "true" : "false";
			}
			if (Field.Kind == JsonFieldKind::Number)
			{
				return Field.Number;
			}
			if (Field.Kind == JsonFieldKind::Object && Field.Object)
			{
				return Field.Object->Text();
			}
			if (Field.Kind == JsonFieldKind::List)
			{
				std::string Out = "[";
				for (size_t Index = 0; Index < Field.List.size(); ++Index)
				{
					if (Index > 0)
					{
						Out += ",";
					}
					Out += FieldText(Field.List[Index]);
				}
				Out += "]";
				return Out;
			}
			return "null";
		}

		bool ParseField(const std::string& Text, size_t& At, JsonField& Out);

		bool ParseObjectFields(const std::string& Text, size_t& At, JsonObject& Out)
		{
			if (At >= Text.size() || Text[At] != '{')
			{
				return false;
			}
			++At;
			SkipSpace(Text, At);
			if (At < Text.size() && Text[At] == '}')
			{
				++At;
				return Out.Parse("{}");
			}
			std::string Body = "{";
			bool Any = false;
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
				JsonField Field;
				if (!ParseField(Text, At, Field))
				{
					return false;
				}
				if (Any)
				{
					Body += ",";
				}
				Any = true;
				AppendEscaped(Body, Key);
				Body += ":";
				Body += FieldText(Field);
				SkipSpace(Text, At);
				if (At >= Text.size())
				{
					return false;
				}
				if (Text[At] == '}')
				{
					++At;
					Body += "}";
					return Out.Parse(Body);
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

		bool ParseField(const std::string& Text, size_t& At, JsonField& Out)
		{
			SkipSpace(Text, At);
			if (At >= Text.size())
			{
				return false;
			}
			Out = JsonField();
			if (Text[At] == '"')
			{
				std::string Value;
				if (!ParseString(Text, At, Value))
				{
					return false;
				}
				Out = JsonField::FromString(Value);
				return true;
			}
			if (Text[At] == '{')
			{
				JsonObject Nested;
				if (!ParseObjectFields(Text, At, Nested))
				{
					return false;
				}
				Out = JsonField::FromObject(Nested);
				return true;
			}
			if (Text[At] == '[')
			{
				std::vector<JsonField> Items;
				++At;
				SkipSpace(Text, At);
				if (At < Text.size() && Text[At] == ']')
				{
					++At;
					Out = JsonField::FromList(Items);
					return true;
				}
				while (At < Text.size())
				{
					JsonField Item;
					if (!ParseField(Text, At, Item))
					{
						return false;
					}
					Items.push_back(std::move(Item));
					SkipSpace(Text, At);
					if (At >= Text.size())
					{
						return false;
					}
					if (Text[At] == ']')
					{
						++At;
						Out = JsonField::FromList(Items);
						return true;
					}
					if (Text[At] != ',')
					{
						return false;
					}
					++At;
				}
				return false;
			}
			if (Text.compare(At, 4, "true") == 0)
			{
				Out = JsonField::FromBool(true);
				At += 4;
				return true;
			}
			if (Text.compare(At, 5, "false") == 0)
			{
				Out = JsonField::FromBool(false);
				At += 5;
				return true;
			}
			if (Text.compare(At, 4, "null") == 0)
			{
				Out = JsonField::FromNull();
				At += 4;
				return true;
			}
			const size_t Start = At;
			if (!SkipValue(Text, At))
			{
				return false;
			}
			Out = JsonField::FromNumber(Text.substr(Start, At - Start));
			return true;
		}
	}

	JsonField::JsonField(const JsonField& Other)
		: Kind(Other.Kind)
		, String(Other.String)
		, Bool(Other.Bool)
		, Number(Other.Number)
		, List(Other.List)
	{
		if (Other.Object)
		{
			Object = std::make_unique<JsonObject>(*Other.Object);
		}
	}

	JsonField& JsonField::operator=(const JsonField& Other)
	{
		if (this == &Other)
		{
			return *this;
		}
		Kind = Other.Kind;
		String = Other.String;
		Bool = Other.Bool;
		Number = Other.Number;
		List = Other.List;
		if (Other.Object)
		{
			Object = std::make_unique<JsonObject>(*Other.Object);
		}
		else
		{
			Object.reset();
		}
		return *this;
	}

	JsonField JsonField::FromString(const std::string& Value)
	{
		JsonField Field;
		Field.Kind = JsonFieldKind::String;
		Field.String = Value;
		return Field;
	}

	JsonField JsonField::FromBool(bool Value)
	{
		JsonField Field;
		Field.Kind = JsonFieldKind::Bool;
		Field.Bool = Value;
		return Field;
	}

	JsonField JsonField::FromNumber(double Value)
	{
		char Buffer[64];
		std::snprintf(Buffer, sizeof(Buffer), "%.17g", Value);
		return FromNumber(std::string(Buffer));
	}

	JsonField JsonField::FromNumber(const std::string& Value)
	{
		JsonField Field;
		Field.Kind = JsonFieldKind::Number;
		Field.Number = Value;
		return Field;
	}

	JsonField JsonField::FromNull()
	{
		JsonField Field;
		Field.Kind = JsonFieldKind::Null;
		return Field;
	}

	JsonField JsonField::FromObject(const JsonObject& Value)
	{
		JsonField Field;
		Field.Kind = JsonFieldKind::Object;
		Field.Object = std::make_unique<JsonObject>(Value);
		return Field;
	}

	JsonField JsonField::FromList(const std::vector<JsonField>& Items)
	{
		JsonField Field;
		Field.Kind = JsonFieldKind::List;
		Field.List = Items;
		return Field;
	}

	void JsonObject::MarkReady()
	{
		Valid = true;
		Status = JsonObjectStatus::Ready;
	}

	JsonObject JsonObject::FromList(const std::vector<JsonField>& Items)
	{
		JsonObject Object;
		Object.Root = JsonFieldKind::List;
		Object.Items = Items;
		Object.MarkReady();
		return Object;
	}

	const JsonField* JsonObject::GetField(const char* Key) const
	{
		const auto Found = Fields.find(Key);
		if (Found == Fields.end())
		{
			return nullptr;
		}
		return &Found->second;
	}

	JsonField* JsonObject::GetField(const char* Key)
	{
		auto Found = Fields.find(Key);
		if (Found == Fields.end())
		{
			return nullptr;
		}
		return &Found->second;
	}

	bool JsonObject::Parse(const std::string& Text)
	{
		Valid = false;
		Status = JsonObjectStatus::Unparseable;
		Root = JsonFieldKind::Object;
		Fields.clear();
		Items.clear();
		size_t At = 0;
		SkipSpace(Text, At);
		if (At < Text.size() && Text[At] == '[')
		{
			JsonField Field;
			if (!ParseField(Text, At, Field) || Field.Kind != JsonFieldKind::List)
			{
				return false;
			}
			SkipSpace(Text, At);
			if (At != Text.size())
			{
				return false;
			}
			Root = JsonFieldKind::List;
			Items = std::move(Field.List);
			MarkReady();
			return true;
		}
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
			JsonField Field;
			if (!ParseField(Text, At, Field))
			{
				return false;
			}
			Fields[Key] = std::move(Field);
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
		return GetField(Key) != nullptr;
	}

	std::string JsonObject::GetString(const char* Key) const
	{
		const JsonField* Field = GetField(Key);
		if (!Field || Field->Kind != JsonFieldKind::String)
		{
			return {};
		}
		return Field->String;
	}

	bool JsonObject::GetNumber(const char* Key, double& Out) const
	{
		const JsonField* Field = GetField(Key);
		if (!Field || Field->Kind != JsonFieldKind::Number || Field->Number.empty())
		{
			return false;
		}
		char* End = nullptr;
		const double Value = std::strtod(Field->Number.c_str(), &End);
		if (End == Field->Number.c_str() || *End != '\0')
		{
			return false;
		}
		Out = Value;
		return true;
	}

	bool JsonObject::GetObject(const char* Key, JsonObject& Out) const
	{
		const JsonField* Field = GetField(Key);
		if (!Field || Field->Kind != JsonFieldKind::Object || !Field->Object)
		{
			return false;
		}
		Out = *Field->Object;
		return Out.Valid;
	}

	void JsonObject::Remove(const char* Key)
	{
		Fields.erase(Key);
	}

	std::vector<std::string> JsonObject::Names() const
	{
		std::vector<std::string> Out;
		for (const auto& Field : Fields)
		{
			Out.push_back(Field.first);
		}
		return Out;
	}

	void JsonObject::SetString(const char* Key, const std::string& Value)
	{
		Fields[Key] = JsonField::FromString(Value);
		MarkReady();
	}

	void JsonObject::SetBool(const char* Key, bool Value)
	{
		Fields[Key] = JsonField::FromBool(Value);
		MarkReady();
	}

	void JsonObject::SetNumber(const char* Key, double Value)
	{
		Fields[Key] = JsonField::FromNumber(Value);
		MarkReady();
	}

	bool JsonObject::AddStringItem(const char* FieldName, const std::string& Value)
	{
		if (!Valid)
		{
			return false;
		}
		JsonField* Field = GetField(FieldName);
		if (!Field)
		{
			Fields[FieldName] = JsonField::FromList({ JsonField::FromString(Value) });
			MarkReady();
			return true;
		}
		if (Field->Kind != JsonFieldKind::List)
		{
			return false;
		}
		for (const JsonField& Item : Field->List)
		{
			if (Item.Kind == JsonFieldKind::String && Item.String == Value)
			{
				return true;
			}
		}
		Field->List.push_back(JsonField::FromString(Value));
		MarkReady();
		return true;
	}

	bool JsonObject::Patch(const JsonObject& Other)
	{
		if (!Valid || !Other.Valid)
		{
			return false;
		}
		for (const auto& Field : Other.Fields)
		{
			Fields[Field.first] = Field.second;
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
		std::map<std::string, bool> Allowed;
		for (const char* Name : FieldNames)
		{
			Allowed[Name] = true;
		}
		for (const auto& Field : Fields)
		{
			if (Allowed.find(Field.first) == Allowed.end())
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
		const JsonField* Field = GetField(FieldName);
		if (!Valid || !Field || Field->Kind != JsonFieldKind::Number || Field->Number.empty())
		{
			return false;
		}
		const std::string& Raw = Field->Number;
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
		const JsonField* Field = GetField(FieldName);
		if (!Valid || !Field || Field->Kind != JsonFieldKind::String)
		{
			return false;
		}
		const std::string& Raw = Field->String;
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
		if (Root == JsonFieldKind::List)
		{
			return FieldText(JsonField::FromList(Items));
		}
		std::string Out = "{";
		bool Any = false;
		for (const auto& Field : Fields)
		{
			if (Any)
			{
				Out += ",";
			}
			Any = true;
			AppendEscaped(Out, Field.first);
			Out += ":";
			Out += FieldText(Field.second);
		}
		Out += "}";
		return Out;
	}
}
