#pragma once

#include <cstddef>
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
	 * One JSON object. Parse fills the fields, and callers read them by name.
	 */
	struct JsonObject
	{
		bool Valid = false;
		bool Parse(const std::string& Text);
		bool Has(const char* Key) const;
		bool GetString(const char* Key, std::string& Out) const;
		std::vector<std::string> Names() const;

	private:
		std::set<std::string> Keys;
		std::map<std::string, std::string> Strings;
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
