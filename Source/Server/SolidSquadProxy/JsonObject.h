#pragma once

#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace JsonApi
{
	/**
	 * Load and parse outcome for one JSON object.
	 * Ready means the fields can be read and written.
	 */
	enum class JsonObjectStatus
	{
		Ready,
		Missing,
		Unparseable,
		Failed,
		Conflict
	};

	struct JsonObject;

	enum class JsonFieldKind
	{
		String,
		Bool,
		Number,
		Null,
		Object,
		List
	};

	/**
	 * One JSON value. A field can be a scalar, a nested object, or a list of fields.
	 */
	struct JsonField
	{
		JsonFieldKind Kind = JsonFieldKind::Null;
		std::string String;
		bool Bool = false;
		std::string Number;
		std::unique_ptr<JsonObject> Object;
		std::vector<JsonField> List;

		JsonField() = default;
		JsonField(const JsonField& Other);
		JsonField& operator=(const JsonField& Other);
		JsonField(JsonField&& Other) noexcept = default;
		JsonField& operator=(JsonField&& Other) noexcept = default;
		~JsonField() = default;

		static JsonField FromString(const std::string& Value);
		static JsonField FromBool(bool Value);
		static JsonField FromNumber(double Value);
		static JsonField FromNumber(const std::string& Value);
		static JsonField FromNull();
		static JsonField FromObject(const JsonObject& Value);
		static JsonField FromList(const std::vector<JsonField>& Items = {});
	};

	/**
	 * One JSON value at the root. Parse fills an object or an array, callers assign fields, and Text writes it out.
	 */
	struct JsonObject
	{
		bool Valid = false;
		JsonObjectStatus Status = JsonObjectStatus::Unparseable;
		bool Parse(const std::string& Text);
		bool Has(const char* Key) const;
		const JsonField* GetField(const char* Key) const;
		JsonField* GetField(const char* Key);
		std::string GetString(const char* Key) const;
		bool GetNumber(const char* Key, double& Out) const;
		bool GetObject(const char* Key, JsonObject& Out) const;
		std::vector<std::string> Names() const;
		void SetString(const char* Key, const std::string& Value);
		void SetBool(const char* Key, bool Value);
		void SetNumber(const char* Key, double Value);
		bool AddStringItem(const char* FieldName, const std::string& Value);
		void Remove(const char* Key);
		bool Patch(const JsonObject& Other);
		bool RequireAll(std::initializer_list<const char*> FieldNames) const;
		bool RejectApartFrom(std::initializer_list<const char*> FieldNames) const;
		bool RequireOnly(std::initializer_list<const char*> FieldNames) const;
		bool RequireOnlyAnyOf(std::initializer_list<const char*> FieldNames) const;
		bool RequireValue(
			const char* Key,
			std::initializer_list<const char*> Allowed,
			bool AllowMissing = false) const;
		bool IsValidPPN(const char* FieldName, bool AllowEmpty = false) const;
		bool RequireIntegerValue(const char* FieldName) const;
		bool RequireIdValue(const char* FieldName) const;
		std::string Text() const;
		static JsonObject FromList(const std::vector<JsonField>& Items = {});

	private:
		void MarkReady();
		JsonFieldKind Root = JsonFieldKind::Object;
		std::map<std::string, JsonField> Fields;
		std::vector<JsonField> Items;
	};
}
