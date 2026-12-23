#pragma once

#include "JsonObject.h"

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

/**
 * JSON file store shared by every data entity the API keeps.
 * Records live under Saved/GameData and are read and written by id.
 * A nested record uses a parent id and an item id.
 * Listing returns the JSON text of every record file in a folder, or under one parent.
 */
namespace JsonStore
{
	bool RecordId(const std::string& Id);
	std::string NewRecordId();
	std::filesystem::path RecordDirectory(const char* Folder);
	std::filesystem::path RecordDirectory(const char* Folder, const std::string& ParentId);
	std::string LoadRecord(const char* Folder, const std::string& Id);
	std::string LoadRecord(const char* Folder, const std::string& ParentId, const std::string& Id);
	JsonApi::JsonObject LoadObject(const char* Folder, const std::string& Id);
	JsonApi::JsonObject LoadObject(const char* Folder, const std::string& ParentId, const std::string& Id);
	bool SaveRecord(const char* Folder, const std::string& Id, const std::string& Json);
	bool SaveRecord(const char* Folder, const std::string& ParentId, const std::string& Id, const std::string& Json);
	bool SaveObject(const char* Folder, const std::string& Id, JsonApi::JsonObject& Object);
	bool SaveObject(const char* Folder, const std::string& ParentId, const std::string& Id, JsonApi::JsonObject& Object);
	std::vector<std::string> ListRecords(const char* Folder);
	std::vector<std::string> ListRecords(const char* Folder, const std::string& ParentId);
	std::string ReadFile(const std::filesystem::path& File);
	std::mutex& RecordsMutex();
}
