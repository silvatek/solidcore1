#pragma once

#include "JsonObject.h"
#include "JsonStore.h"

#include <cstddef>
#include <string>
#include <vector>

namespace httplib
{
	class Request;
	class Response;
}

/**
 * JSON helpers shared by every data entity the API stores.
 * Parsing, field reads, and field writes live here so entity code can stay on the records themselves.
 */
namespace JsonApi
{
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
	JsonObject RecordArray(const std::vector<std::string>& Records);
	std::string PathParam(const httplib::Request& Request, const char* Name);
	void JsonResponse(
		httplib::Response& Response,
		const JsonObject& Object,
		int Status = 200);
	void JsonResponse(
		httplib::Response& Response,
		const std::string& Json,
		int Status = 200);
	void ErrorResponse(
		httplib::Response& Response,
		int Status,
		const std::string& ApiMessage,
		const char* LogMessage = nullptr);
	void SetErrorResponse(
		httplib::Response& Response,
		const JsonObject& Object,
		const char* Folder,
		const std::string& Id);
	JsonObject PatchRecord(
		const char* Folder,
		const std::string& Id,
		const JsonObject& Body);
	void GetRecord(
		const httplib::Request& Request,
		httplib::Response& Response,
		const char* Folder);
	JsonObject SaveCreated(
		httplib::Response& Response,
		JsonStore::ObjectPath Path,
		JsonObject Object);
}
