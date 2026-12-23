#pragma once

#include <cstddef>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <vector>

/**
 * JSON helpers shared by every data entity the API stores.
 * Parsing, field reads, and field writes live here so entity code can stay on the records themselves.
 */
namespace JsonApi
{
	/**
	 * One JSON object. Parse fills the fields, callers assign fields, and Text writes the object out.
	 */
	struct JsonObject
	{
		bool Valid = false;
		bool Parse(const std::string& Text);
		bool Has(const char* Key) const;
		std::string GetString(const char* Key) const;
		bool GetNumber(const char* Key, double& Out) const;
		bool GetObject(const char* Key, JsonObject& Out) const;
		std::vector<std::string> Names() const;
		void SetString(const char* Key, const std::string& Value);
		void SetBool(const char* Key, bool Value);
		void SetNumber(const char* Key, double Value);
		bool Patch(const JsonObject& Other);
		bool RequireAll(std::initializer_list<const char*> FieldNames) const;
		bool RejectApartFrom(std::initializer_list<const char*> FieldNames) const;
		bool RequireOnly(std::initializer_list<const char*> FieldNames) const;
		bool RequireValue(
			const char* Key,
			std::initializer_list<const char*> Allowed,
			bool AllowMissing = false) const;
		std::string Text() const;

	private:
		void ClearValue(const std::string& Key);
		std::set<std::string> Keys;
		std::map<std::string, std::string> Strings;
		std::map<std::string, bool> Bools;
		std::map<std::string, std::string> Values;
	};

	void SkipSpace(const std::string& Text, size_t& At);
	bool ParseString(const std::string& Text, size_t& At, std::string& Out);
	bool SkipValue(const std::string& Text, size_t& At);
	std::string JsonWithId(const std::string& Body, const std::string& Id);
	bool FindStringField(const std::string& Text, const char* Wanted, std::string& Out);
	std::string SetStringField(const std::string& Json, const char* Key, const std::string& Value);
	std::string RemoveStringField(const std::string& Json, const char* Key);
	std::string OmitListFields(const std::string& Json);
	std::string TimestampNow();
	bool OneOf(const std::string& Value, const char* const* Allowed, size_t Count);
	std::string RecordArray(const std::vector<std::string>& Records);
}
