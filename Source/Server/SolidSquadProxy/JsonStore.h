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
	struct ObjectPath
	{
		std::string Folder;
		std::string Id;
		std::string ParentId;
	};

	bool RecordId(const std::string& Id);
	std::string NewRecordId();
	std::filesystem::path RecordDirectory(const ObjectPath& Path);
	std::string LoadRecord(const ObjectPath& Path);
	bool RecordExists(const ObjectPath& Path);
	JsonApi::JsonObject LoadObject(const ObjectPath& Path);
	bool SaveRecord(const ObjectPath& Path, const std::string& Json);
	bool SaveObject(const ObjectPath& Path, JsonApi::JsonObject& Object);
	std::vector<std::string> ListRecords(const ObjectPath& Path);
	std::string ReadFile(const std::filesystem::path& File);
	std::mutex& RecordsMutex();
}
