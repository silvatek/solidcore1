#pragma once

#include <initializer_list>
#include <map>
#include <set>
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

	/**
	 * One JSON object. Parse fills the fields, callers assign fields, and Text writes the object out.
	 */
	struct JsonObject
	{
		bool Valid = false;
		JsonObjectStatus Status = JsonObjectStatus::Unparseable;
		bool Parse(const std::string& Text);
		bool Has(const char* Key) const;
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

	private:
		void ClearValue(const std::string& Key);
		void MarkReady();
		std::set<std::string> Keys;
		std::map<std::string, std::string> Strings;
		std::map<std::string, bool> Bools;
		std::map<std::string, std::string> Values;
	};
}
