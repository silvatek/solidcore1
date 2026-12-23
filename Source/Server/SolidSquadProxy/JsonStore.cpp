#include "JsonStore.h"
#include "JsonApi.h"

#include <rpc.h>

#include <cctype>
#include <fstream>
#include <iterator>

namespace
{
	bool WriteJsonFile(const std::filesystem::path& Directory, const std::string& Id, const std::string& Json)
	{
		std::error_code Error;
		std::filesystem::create_directories(Directory, Error);
		if (Error)
		{
			return false;
		}
		std::ofstream Out(
			Directory / (Id + ".json"),
			std::ios::binary | std::ios::out | std::ios::trunc);
		if (!Out)
		{
			return false;
		}
		Out << Json;
		return static_cast<bool>(Out);
	}

	std::vector<std::string> ListJsonFiles(const std::filesystem::path& Directory)
	{
		std::vector<std::string> Records;
		std::error_code Error;
		if (!std::filesystem::exists(Directory, Error))
		{
			return Records;
		}
		for (const std::filesystem::directory_entry& File : std::filesystem::directory_iterator(Directory, Error))
		{
			if (Error || !File.is_regular_file() || File.path().extension() != ".json")
			{
				continue;
			}
			const std::string Json = JsonStore::ReadFile(File.path());
			if (Json.empty())
			{
				continue;
			}
			Records.push_back(Json);
		}
		return Records;
	}

	JsonApi::JsonObject ObjectFromText(const std::string& Json)
	{
		JsonApi::JsonObject Object;
		if (Json.empty())
		{
			Object.Status = JsonApi::JsonObjectStatus::Missing;
			return Object;
		}
		Object.Parse(Json);
		return Object;
	}

	bool StampObject(JsonApi::JsonObject& Object)
	{
		if (!Object.Valid)
		{
			return false;
		}
		const std::string Now = JsonApi::TimestampNow();
		if (!Object.Has("created"))
		{
			Object.SetString("created", Now);
		}
		Object.SetString("modified", Now);
		return true;
	}

	bool CheckModified(const JsonStore::ObjectPath& Path, JsonApi::JsonObject& Object)
	{
		JsonApi::JsonObject Current = JsonStore::LoadObject(Path);
		if (Current.Status != JsonApi::JsonObjectStatus::Ready)
		{
			Object.Valid = false;
			Object.Status = Current.Status == JsonApi::JsonObjectStatus::Missing
				? JsonApi::JsonObjectStatus::Missing
				: JsonApi::JsonObjectStatus::Failed;
			return false;
		}
		if (Current.GetString("modified") != Object.GetString("modified"))
		{
			Object.Valid = false;
			Object.Status = JsonApi::JsonObjectStatus::Conflict;
			return false;
		}
		return true;
	}
}

namespace JsonStore
{
	bool RecordId(const std::string& Id)
	{
		if (Id.size() != 36)
		{
			return false;
		}
		for (size_t Index = 0; Index < Id.size(); ++Index)
		{
			const char Character = Id[Index];
			const bool Hex = (Character >= '0' && Character <= '9')
				|| (Character >= 'a' && Character <= 'f');
			const bool Dash = Character == '-'
				&& (Index == 8 || Index == 13 || Index == 18 || Index == 23);
			if (!Hex && !Dash)
			{
				return false;
			}
		}
		return true;
	}

	std::string NewRecordId()
	{
		UUID Id;
		const RPC_STATUS Created = UuidCreate(&Id);
		if (Created != RPC_S_OK && Created != RPC_S_UUID_LOCAL_ONLY)
		{
			return {};
		}
		RPC_CSTR Text = nullptr;
		if (UuidToStringA(&Id, &Text) != RPC_S_OK || Text == nullptr)
		{
			return {};
		}
		std::string Result(reinterpret_cast<char*>(Text));
		RpcStringFreeA(&Text);
		for (char& Character : Result)
		{
			Character = static_cast<char>(std::tolower(static_cast<unsigned char>(Character)));
		}
		return Result;
	}

	std::string ReadFile(const std::filesystem::path& File)
	{
		std::ifstream In(File, std::ios::binary);
		if (!In)
		{
			return {};
		}
		return std::string(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	}

	std::filesystem::path RecordDirectory(const ObjectPath& Path)
	{
		std::filesystem::path Directory =
			std::filesystem::current_path() / "Saved" / "GameData" / Path.Folder;
		if (!Path.ParentId.empty())
		{
			Directory /= Path.ParentId;
		}
		return Directory;
	}

	std::string LoadRecord(const ObjectPath& Path)
	{
		if (!RecordId(Path.Id) || (!Path.ParentId.empty() && !RecordId(Path.ParentId)))
		{
			return {};
		}
		return ReadFile(RecordDirectory(Path) / (Path.Id + ".json"));
	}

	bool RecordExists(const ObjectPath& Path)
	{
		return !LoadRecord(Path).empty();
	}

	JsonApi::JsonObject LoadObject(const ObjectPath& Path)
	{
		return ObjectFromText(LoadRecord(Path));
	}

	bool SaveRecord(const ObjectPath& Path, const std::string& Json)
	{
		if (!Path.ParentId.empty() && (!RecordId(Path.ParentId) || !RecordId(Path.Id)))
		{
			return false;
		}
		return WriteJsonFile(RecordDirectory(Path), Path.Id, Json);
	}

	bool SaveObject(const ObjectPath& Path, JsonApi::JsonObject& Object)
	{
		const std::lock_guard<std::mutex> Lock(RecordsMutex());
		if (!Object.Valid || !CheckModified(Path, Object) || !StampObject(Object))
		{
			return false;
		}
		return SaveRecord(Path, Object.Text());
	}

	std::vector<std::string> ListRecords(const ObjectPath& Path)
	{
		if (!Path.ParentId.empty() && !RecordId(Path.ParentId))
		{
			return {};
		}
		return ListJsonFiles(RecordDirectory(Path));
	}

	std::mutex& RecordsMutex()
	{
		static std::mutex Mutex;
		return Mutex;
	}
}
