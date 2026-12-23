#include "SolidSquadProxy.h"
#include "JsonApi.h"
#include "JsonStore.h"
#include "SolidSquadProxyBuildId.h"

#include <httplib.h>

#include <cctype>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

namespace
{
	std::string NewWorldJson(const std::string& Id)
	{
		const std::string Now = JsonApi::TimestampNow();
		return std::string("{\"id\":\"") + Id
			+ "\",\"created\":\"" + Now
			+ "\",\"modified\":\"" + Now + "\"}";
	}

	void PostChild(
		const httplib::Request& Request,
		httplib::Response& Response,
		const char* ParentKey,
		const char* ParentFolder,
		const char* ChildFolder,
		const char* Invalid,
		const char* HasId,
		const char* Required,
		const char* Missing,
		const char* SaveFailed,
		const char* SecondKey = nullptr,
		const char* SecondFolder = nullptr,
		const char* SecondRequired = nullptr,
		const char* SecondMissing = nullptr)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body))
		{
			Response.status = 400;
			Response.set_content(std::string("{\"error\":\"") + Invalid + "\"}", "application/json");
			return;
		}
		if (Body.Has("id"))
		{
			Response.status = 400;
			Response.set_content(std::string("{\"error\":\"") + HasId + "\"}", "application/json");
			return;
		}
		std::string ParentId;
		if (!Body.GetString(ParentKey, ParentId) || ParentId.empty())
		{
			Response.status = 400;
			Response.set_content(std::string("{\"error\":\"") + Required + "\"}", "application/json");
			return;
		}
		if (JsonStore::LoadRecord(ParentFolder, ParentId).empty())
		{
			Response.status = 404;
			Response.set_content(std::string("{\"error\":\"") + Missing + "\"}", "application/json");
			return;
		}
		if (SecondKey)
		{
			std::string SecondId;
			if (!Body.GetString(SecondKey, SecondId) || SecondId.empty())
			{
				Response.status = 400;
				Response.set_content(std::string("{\"error\":\"") + SecondRequired + "\"}", "application/json");
				return;
			}
			if (JsonStore::LoadRecord(SecondFolder, SecondId).empty())
			{
				Response.status = 404;
				Response.set_content(std::string("{\"error\":\"") + SecondMissing + "\"}", "application/json");
				return;
			}
		}

		const std::string Id = JsonStore::NewRecordId();
		const std::string Now = JsonApi::TimestampNow();
		std::string Json = JsonApi::SetStringField(JsonApi::JsonWithId(Request.body, Id), "created", Now);
		Json = JsonApi::SetStringField(Json, "modified", Now);
		if (std::string(ChildFolder) == "squads")
		{
			Json = JsonApi::SetStringField(Json, "status", "active");
		}
		if (std::string(ChildFolder) == "companies")
		{
			std::string CompanyName;
			if (!JsonApi::FindStringField(Json, "companyName", CompanyName))
			{
				Json = JsonApi::SetStringField(Json, "companyName", "");
			}
		}
		if (Id.empty() || Json.empty() || !JsonStore::SaveRecord(ChildFolder, Id, Json))
		{
			Response.status = 500;
			Response.set_content(std::string("{\"error\":\"") + SaveFailed + "\"}", "application/json");
			return;
		}
		if (std::string(ChildFolder) == "squads")
		{
			std::string Company = JsonStore::LoadRecord("companies", ParentId);
			Company = JsonApi::SetStringField(Company, "squadId", Id);
			Company = JsonApi::SetStringField(Company, "modified", Now);
			if (Company.empty() || !JsonStore::SaveRecord("companies", ParentId, Company))
			{
				Response.status = 500;
				Response.set_content(std::string("{\"error\":\"") + SaveFailed + "\"}", "application/json");
				return;
			}
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	}

	bool CompanionName(const std::string& Name)
	{
		if (Name.empty())
		{
			return false;
		}
		for (const char Character : Name)
		{
			const bool Letter = (Character >= 'A' && Character <= 'Z')
				|| (Character >= 'a' && Character <= 'z');
			if (!Letter && Character != ' ' && Character != '-')
			{
				return false;
			}
		}
		return true;
	}

	std::string WithCompanion(const std::string& Json, const std::string& Name)
	{
		const std::string Quoted = std::string("\"") + Name + "\"";
		const std::string Key = "\"companions\":";
		const size_t Found = Json.find(Key);
		if (Found == std::string::npos)
		{
			const size_t End = Json.rfind('}');
			if (End == std::string::npos)
			{
				return {};
			}
			return Json.substr(0, End) + ",\"companions\":[" + Quoted + "]}";
		}

		size_t At = Found + Key.size();
		while (At < Json.size() && std::isspace(static_cast<unsigned char>(Json[At])))
		{
			++At;
		}
		if (At >= Json.size() || Json[At] != '[')
		{
			return {};
		}
		const size_t Close = Json.find(']', At);
		if (Close == std::string::npos)
		{
			return {};
		}
		const std::string Inside = Json.substr(At + 1, Close - (At + 1));
		if (Inside.find(Quoted) != std::string::npos)
		{
			return Json;
		}
		bool Any = false;
		for (const char Character : Inside)
		{
			if (!std::isspace(static_cast<unsigned char>(Character)))
			{
				Any = true;
				break;
			}
		}
		const std::string Insert = Any ? std::string(",") + Quoted : Quoted;
		return Json.substr(0, Close) + Insert + Json.substr(Close);
	}

	struct CompanyPatch
	{
		bool Valid = false;
		bool HasTitle = false;
		bool HasCaptainLocation = false;
		std::string Title;
		std::string CaptainLocation;
	};

	CompanyPatch ReadCompanyPatch(const std::string& Text)
	{
		CompanyPatch Patch;
		JsonApi::JsonObject Body;
		if (!Body.Parse(Text))
		{
			return Patch;
		}
		for (const std::string& Key : Body.Names())
		{
			if (Key != "playerTitle" && Key != "captainLocation")
			{
				return Patch;
			}
		}
		Patch.HasTitle = Body.Has("playerTitle");
		Patch.HasCaptainLocation = Body.Has("captainLocation");
		if (Patch.HasTitle && !Body.GetString("playerTitle", Patch.Title))
		{
			return Patch;
		}
		if (Patch.HasCaptainLocation && !Body.GetString("captainLocation", Patch.CaptainLocation))
		{
			return Patch;
		}
		if (!Patch.HasTitle && !Patch.HasCaptainLocation)
		{
			return Patch;
		}
		static const char* Titles[] = { "Outcast", "Orphan", "Vagrant", "Ranger", "Captain" };
		if (Patch.HasTitle && !JsonApi::OneOf(Patch.Title, Titles, 5))
		{
			return Patch;
		}
		static const char* Places[] = { "Stronghold", "World", "Lair" };
		if (Patch.HasCaptainLocation && !JsonApi::OneOf(Patch.CaptainLocation, Places, 3))
		{
			return Patch;
		}
		Patch.Valid = true;
		return Patch;
	}

	struct StrongholdFields
	{
		bool Valid = false;
		bool HasId = false;
		bool HasName = false;
		bool HasType = false;
		bool HasSize = false;
		std::string Name;
		std::string Type;
		std::string Size;
	};

	bool StrongholdSizeName(const std::string& Value)
	{
		static const char* Sizes[] = {
			"Meagre", "Humble", "Average", "Impressive", "Grand", "Stately", "Imperious" };
		return JsonApi::OneOf(Value, Sizes, 7);
	}

	bool StrongholdTypeName(const std::string& Value)
	{
		static const char* Types[] = { "Dungeon", "Fortress", "Tower" };
		return JsonApi::OneOf(Value, Types, 3);
	}

	StrongholdFields ReadStrongholdFields(const std::string& Text)
	{
		StrongholdFields Fields;
		JsonApi::JsonObject Body;
		if (!Body.Parse(Text))
		{
			return Fields;
		}
		for (const std::string& Key : Body.Names())
		{
			if (Key != "id" && Key != "name" && Key != "type" && Key != "size")
			{
				return Fields;
			}
		}
		Fields.HasId = Body.Has("id");
		Fields.HasName = Body.Has("name");
		Fields.HasType = Body.Has("type");
		Fields.HasSize = Body.Has("size");
		if (Fields.HasName && !Body.GetString("name", Fields.Name))
		{
			return Fields;
		}
		if (Fields.HasType && !Body.GetString("type", Fields.Type))
		{
			return Fields;
		}
		if (Fields.HasSize && !Body.GetString("size", Fields.Size))
		{
			return Fields;
		}
		Fields.Valid = true;
		return Fields;
	}

	bool StrongholdValues(const StrongholdFields& Fields)
	{
		if (Fields.HasName && !CompanionName(Fields.Name))
		{
			return false;
		}
		if (Fields.HasType && !StrongholdTypeName(Fields.Type))
		{
			return false;
		}
		if (Fields.HasSize && !StrongholdSizeName(Fields.Size))
		{
			return false;
		}
		return true;
	}

	std::string JournalList(const std::string& CompanyId)
	{
		return JsonApi::RecordArray(JsonStore::ListRecords("journals", CompanyId));
	}

	std::string CompanyList()
	{
		std::vector<std::string> Records;
		for (const std::string& Stored : JsonStore::ListRecords("companies"))
		{
			const std::string Json = JsonApi::OmitListFields(Stored);
			if (!Json.empty())
			{
				Records.push_back(Json);
			}
		}
		return JsonApi::RecordArray(Records);
	}

	struct SquadPatch
	{
		bool Valid = false;
		std::string Status;
	};

	SquadPatch ReadSquadPatch(const std::string& Text)
	{
		SquadPatch Patch;
		JsonApi::JsonObject Body;
		if (!Body.Parse(Text) || Body.Names().size() != 1 || !Body.GetString("status", Patch.Status))
		{
			return Patch;
		}
		static const char* Statuses[] = { "active", "disbanded" };
		if (!JsonApi::OneOf(Patch.Status, Statuses, 2))
		{
			return Patch;
		}
		Patch.Valid = true;
		return Patch;
	}

}

SolidSquadProxy::SolidSquadProxy(int InPort)
	: Port(InPort)
	, Server(std::make_unique<httplib::Server>())
{
	Server->Get("/health", [](const httplib::Request&, httplib::Response& Response)
	{
		Response.set_content("{\"ok\":true}", "application/json");
	});

	Server->Get("/squads/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = JsonStore::LoadRecord("squads", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"squad not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Patch("/squads/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = JsonStore::LoadRecord("squads", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"squad not found\"}", "application/json");
			return;
		}
		const SquadPatch Patch = ReadSquadPatch(Request.body);
		if (!Patch.Valid)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"squad patch is invalid\"}", "application/json");
			return;
		}
		std::string CompanyId;
		JsonApi::FindStringField(Json, "companyId", CompanyId);
		const std::string Now = JsonApi::TimestampNow();
		std::string Updated = JsonApi::SetStringField(Json, "status", Patch.Status);
		Updated = JsonApi::SetStringField(Updated, "modified", Now);
		if (Updated.empty() || !JsonStore::SaveRecord("squads", Id, Updated))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not disband the squad\"}", "application/json");
			return;
		}
		if (!CompanyId.empty())
		{
			std::string Company = JsonStore::LoadRecord("companies", CompanyId);
			std::string SquadId;
			if (Patch.Status == "disbanded"
				&& !Company.empty()
				&& JsonApi::FindStringField(Company, "squadId", SquadId)
				&& SquadId == Id)
			{
				Company = JsonApi::RemoveStringField(Company, "squadId");
				Company = JsonApi::SetStringField(Company, "modified", Now);
				if (Company.empty() || !JsonStore::SaveRecord("companies", CompanyId, Company))
				{
					Response.status = 500;
					Response.set_content("{\"error\":\"could not disband the squad\"}", "application/json");
					return;
				}
			}
		}
		Response.status = 200;
		Response.set_content(Updated, "application/json");
	});

	Server->Get("/build", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::string Body = std::string("{\"id\":\"") + SQUAD_PROXY_BUILD_ID
			+ "\",\"note\":\"" + SQUAD_PROXY_BUILD_NOTE + "\"}";
		Response.set_content(Body, "application/json");
	});

	Server->Post("/squads", [](const httplib::Request& Request, httplib::Response& Response)
	{
		PostChild(
			Request,
			Response,
			"companyId",
			"companies",
			"squads",
			"squad json is invalid",
			"squad already has an id",
			"company id is required",
			"company not found",
			"could not save the squad");
	});

	Server->Get("/companies", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		Response.set_content(CompanyList(), "application/json");
	});

	Server->Get("/companies/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = JsonStore::LoadRecord("companies", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Post("/companies", [](const httplib::Request& Request, httplib::Response& Response)
	{
		PostChild(
			Request,
			Response,
			"worldId",
			"worlds",
			"companies",
			"company json is invalid",
			"company already has an id",
			"world id is required",
			"world not found",
			"could not save the company",
			"strongholdId",
			"strongholds",
			"stronghold id is required",
			"stronghold not found");
	});

	Server->Post("/companies/:id/companions", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Existing = JsonStore::LoadRecord("companies", Id);
		if (Existing.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		JsonApi::JsonObject Body;
		std::string Name;
		if (!Body.Parse(Request.body))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"companion json is invalid\"}", "application/json");
			return;
		}
		if (!Body.GetString("name", Name) || !CompanionName(Name))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"companion name is required\"}", "application/json");
			return;
		}
		std::string Json = WithCompanion(Existing, Name);
		if (Json != Existing)
		{
			Json = JsonApi::SetStringField(Json, "modified", JsonApi::TimestampNow());
		}
		if (Json.empty() || !JsonStore::SaveRecord("companies", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the company\"}", "application/json");
			return;
		}
		Response.status = 200;
		Response.set_content(Json, "application/json");
	});

	Server->Patch("/companies/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		std::string Json = JsonStore::LoadRecord("companies", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		const CompanyPatch Patch = ReadCompanyPatch(Request.body);
		if (!Patch.Valid)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"company patch is invalid\"}", "application/json");
			return;
		}
		if (Patch.HasTitle)
		{
			Json = JsonApi::SetStringField(Json, "playerTitle", Patch.Title);
		}
		if (Patch.HasCaptainLocation)
		{
			Json = JsonApi::SetStringField(Json, "captainLocation", Patch.CaptainLocation);
		}
		Json = JsonApi::SetStringField(Json, "modified", JsonApi::TimestampNow());
		if (Json.empty() || !JsonStore::SaveRecord("companies", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the company\"}", "application/json");
			return;
		}
		Response.status = 200;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/strongholds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = JsonStore::LoadRecord("strongholds", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"stronghold not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Post("/strongholds", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const StrongholdFields Fields = ReadStrongholdFields(Request.body);
		if (!Fields.Valid)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"stronghold json is invalid\"}", "application/json");
			return;
		}
		if (Fields.HasId)
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"stronghold already has an id\"}", "application/json");
			return;
		}
		if (!Fields.HasName || !Fields.HasType || !Fields.HasSize || !StrongholdValues(Fields))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"stronghold json is invalid\"}", "application/json");
			return;
		}
		const std::string Id = JsonStore::NewRecordId();
		const std::string Now = JsonApi::TimestampNow();
		const std::string Json = std::string("{\"id\":\"") + Id
			+ "\",\"name\":\"" + Fields.Name
			+ "\",\"type\":\"" + Fields.Type
			+ "\",\"size\":\"" + Fields.Size
			+ "\",\"created\":\"" + Now
			+ "\",\"modified\":\"" + Now + "\"}";
		if (Id.empty() || !JsonStore::SaveRecord("strongholds", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the stronghold\"}", "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	});

	Server->Patch("/strongholds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		std::string Json = JsonStore::LoadRecord("strongholds", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"stronghold not found\"}", "application/json");
			return;
		}
		const StrongholdFields Fields = ReadStrongholdFields(Request.body);
		if (!Fields.Valid || Fields.HasId || (!Fields.HasName && !Fields.HasType && !Fields.HasSize) || !StrongholdValues(Fields))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"stronghold patch is invalid\"}", "application/json");
			return;
		}
		if (Fields.HasName)
		{
			Json = JsonApi::SetStringField(Json, "name", Fields.Name);
		}
		if (Fields.HasType)
		{
			Json = JsonApi::SetStringField(Json, "type", Fields.Type);
		}
		if (Fields.HasSize)
		{
			Json = JsonApi::SetStringField(Json, "size", Fields.Size);
		}
		Json = JsonApi::SetStringField(Json, "modified", JsonApi::TimestampNow());
		if (Json.empty() || !JsonStore::SaveRecord("strongholds", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the stronghold\"}", "application/json");
			return;
		}
		Response.status = 200;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/journals/:companyId", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("companyId");
		const std::string CompanyId = Found == Request.path_params.end() ? std::string() : Found->second;
		if (JsonStore::LoadRecord("companies", CompanyId).empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		Response.set_content(JournalList(CompanyId), "application/json");
	});

	Server->Post("/journals/:companyId", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("companyId");
		const std::string CompanyId = Found == Request.path_params.end() ? std::string() : Found->second;
		if (JsonStore::LoadRecord("companies", CompanyId).empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"journal entry is invalid\"}", "application/json");
			return;
		}
		if (Body.Has("id"))
		{
			Response.status = 400;
			Response.set_content("{\"error\":\"journal entry already has an id\"}", "application/json");
			return;
		}
		const std::string Id = JsonStore::NewRecordId();
		const std::string Now = JsonApi::TimestampNow();
		std::string Json = JsonApi::SetStringField(JsonApi::JsonWithId(Request.body, Id), "created", Now);
		Json = JsonApi::SetStringField(Json, "modified", Now);
		if (Id.empty() || Json.empty() || !JsonStore::SaveRecord("journals", CompanyId, Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the journal entry\"}", "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/worlds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = JsonStore::LoadRecord("worlds", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"world not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Post("/worlds", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const std::string Id = JsonStore::NewRecordId();
		const std::string Json = NewWorldJson(Id);
		if (Id.empty() || !JsonStore::SaveRecord("worlds", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the world\"}", "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	});
}

SolidSquadProxy::~SolidSquadProxy() = default;

int SolidSquadProxy::Listen()
{
	if (!Server->bind_to_port("127.0.0.1", Port))
	{
		std::cerr << "Could not listen on 127.0.0.1:" << Port << std::endl;
		return 1;
	}

	std::cout << "Listening on 127.0.0.1:" << Port << std::endl;
	return Server->listen_after_bind() ? 0 : 1;
}
