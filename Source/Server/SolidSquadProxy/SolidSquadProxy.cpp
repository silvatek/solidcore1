#include "SolidSquadProxy.h"
#include "JsonApi.h"
#include "JsonObject.h"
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
	std::string ErrorJson(const std::string& Message)
	{
		JsonApi::JsonObject Body;
		Body.SetString("error", Message);
		return Body.Text();
	}

	void SetErrorResponse(
		httplib::Response& Response,
		const JsonApi::JsonObject& Object,
		const char* Folder,
		const std::string& Id)
	{
		if (Object.Status == JsonApi::JsonObjectStatus::Missing)
		{
			Response.status = 404;
			Response.set_content(ErrorJson(std::string(Folder) + "/" + Id + " not found"), "application/json");
			return;
		}
		Response.status = 500;
		if (Object.Status == JsonApi::JsonObjectStatus::Failed)
		{
			Response.set_content(ErrorJson(std::string("could not save ") + Folder + "/" + Id), "application/json");
			return;
		}
		Response.set_content(ErrorJson(std::string("could not read ") + Folder + "/" + Id), "application/json");
	}

	JsonApi::JsonObject PatchRecord(
		const char* Folder,
		const std::string& Id,
		const JsonApi::JsonObject& Body)
	{
		JsonApi::JsonObject Stored = JsonStore::LoadObject(Folder, Id);
		if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
		{
			return Stored;
		}
		if (!Stored.Patch(Body) || !JsonStore::SaveObject(Folder, Id, Stored))
		{
			Stored.Valid = false;
			Stored.Status = JsonApi::JsonObjectStatus::Failed;
		}
		return Stored;
	}

	bool ClearCompanySquad(
		const JsonApi::JsonObject& Squad,
		httplib::Response& Response)
	{
		const std::string CompanyId = Squad.GetString("companyId");
		const std::string SquadId = Squad.GetString("id");
		if (CompanyId.empty())
		{
			return true;
		}
		JsonApi::JsonObject Company = JsonStore::LoadObject("companies", CompanyId);
		if (Company.Status != JsonApi::JsonObjectStatus::Ready
			|| Company.GetString("squadId") != SquadId)
		{
			return true;
		}
		Company.Remove("squadId");
		if (!JsonStore::SaveObject("companies", CompanyId, Company))
		{
			Response.status = 500;
			Response.set_content(ErrorJson("could not save the squad"), "application/json");
			return false;
		}
		return true;
	}

	void GetRecord(
		const httplib::Request& Request,
		httplib::Response& Response,
		const char* Folder)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = JsonStore::LoadRecord(Folder, Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content(ErrorJson(std::string(Folder) + "/" + Id + " not found"), "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	}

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
			Response.set_content(ErrorJson(Invalid), "application/json");
			return;
		}
		if (Body.Has("id"))
		{
			Response.status = 400;
			Response.set_content(ErrorJson(HasId), "application/json");
			return;
		}
		const std::string ParentId = Body.GetString(ParentKey);
		if (ParentId.empty())
		{
			Response.status = 400;
			Response.set_content(ErrorJson(Required), "application/json");
			return;
		}
		if (JsonStore::LoadRecord(ParentFolder, ParentId).empty())
		{
			Response.status = 404;
			Response.set_content(ErrorJson(Missing), "application/json");
			return;
		}
		if (SecondKey)
		{
			const std::string SecondId = Body.GetString(SecondKey);
			if (SecondId.empty())
			{
				Response.status = 400;
				Response.set_content(ErrorJson(SecondRequired), "application/json");
				return;
			}
			if (JsonStore::LoadRecord(SecondFolder, SecondId).empty())
			{
				Response.status = 404;
				Response.set_content(ErrorJson(SecondMissing), "application/json");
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
			Response.set_content(ErrorJson(SaveFailed), "application/json");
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
				Response.set_content(ErrorJson(SaveFailed), "application/json");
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
		if (!Body.Parse(Text)
			|| !Body.RejectApartFrom({ "playerTitle", "captainLocation" })
			|| !Body.RequireValue("playerTitle", { "Outcast", "Orphan", "Vagrant", "Ranger", "Captain" }, true)
			|| !Body.RequireValue("captainLocation", { "Stronghold", "World", "Lair" }, true))
		{
			return Patch;
		}
		Patch.HasTitle = Body.Has("playerTitle");
		Patch.HasCaptainLocation = Body.Has("captainLocation");
		if (Patch.HasTitle)
		{
			Patch.Title = Body.GetString("playerTitle");
		}
		if (Patch.HasCaptainLocation)
		{
			Patch.CaptainLocation = Body.GetString("captainLocation");
		}
		if (!Patch.HasTitle && !Patch.HasCaptainLocation)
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
		if (!Body.Parse(Text)
			|| !Body.RejectApartFrom({ "id", "name", "type", "size" })
			|| !Body.RequireValue("type", { "Dungeon", "Fortress", "Tower" }, true)
			|| !Body.RequireValue(
				"size",
				{ "Meagre", "Humble", "Average", "Impressive", "Grand", "Stately", "Imperious" },
				true))
		{
			return Fields;
		}
		Fields.HasId = Body.Has("id");
		Fields.HasName = Body.Has("name");
		Fields.HasType = Body.Has("type");
		Fields.HasSize = Body.Has("size");
		if (Fields.HasName)
		{
			Fields.Name = Body.GetString("name");
		}
		if (Fields.HasType)
		{
			Fields.Type = Body.GetString("type");
		}
		if (Fields.HasSize)
		{
			Fields.Size = Body.GetString("size");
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

}

SolidSquadProxy::SolidSquadProxy(int InPort)
	: Port(InPort)
	, Server(std::make_unique<httplib::Server>())
{
	Server->Get("/health", [](const httplib::Request&, httplib::Response& Response)
	{
		JsonApi::JsonObject Body;
		Body.SetBool("ok", true);
		Response.set_content(Body.Text(), "application/json");
	});

	Server->Get("/squads/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		GetRecord(Request, Response, "squads");
	});

	Server->Patch("/squads/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RequireOnly({ "status" })
			|| !Body.RequireValue("status", { "active", "disbanded" }))
		{
			Response.status = 400;
			Response.set_content(ErrorJson("squad patch is invalid"), "application/json");
			return;
		}
		JsonApi::JsonObject Stored = PatchRecord("squads", Id, Body);
		if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
		{
			SetErrorResponse(Response, Stored, "squads", Id);
			return;
		}
		if (Stored.GetString("status") == "disbanded")
		{
			if (!ClearCompanySquad(Stored, Response))
			{
				return;
			}
		}
		Response.status = 200;
		Response.set_content(Stored.Text(), "application/json");
	});

	Server->Get("/build", [](const httplib::Request&, httplib::Response& Response)
	{
		JsonApi::JsonObject Body;
		Body.SetString("id", SQUAD_PROXY_BUILD_ID);
		Body.SetString("note", SQUAD_PROXY_BUILD_NOTE);
		Response.set_content(Body.Text(), "application/json");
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
		GetRecord(Request, Response, "companies");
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
			Response.set_content(ErrorJson("company not found"), "application/json");
			return;
		}
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body))
		{
			Response.status = 400;
			Response.set_content(ErrorJson("companion json is invalid"), "application/json");
			return;
		}
		const std::string Name = Body.GetString("name");
		if (!CompanionName(Name))
		{
			Response.status = 400;
			Response.set_content(ErrorJson("companion name is required"), "application/json");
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
			Response.set_content(ErrorJson("could not save the company"), "application/json");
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
			Response.set_content(ErrorJson("company not found"), "application/json");
			return;
		}
		const CompanyPatch Patch = ReadCompanyPatch(Request.body);
		if (!Patch.Valid)
		{
			Response.status = 400;
			Response.set_content(ErrorJson("company patch is invalid"), "application/json");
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
			Response.set_content(ErrorJson("could not save the company"), "application/json");
			return;
		}
		Response.status = 200;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/strongholds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		GetRecord(Request, Response, "strongholds");
	});

	Server->Post("/strongholds", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const StrongholdFields Fields = ReadStrongholdFields(Request.body);
		if (!Fields.Valid)
		{
			Response.status = 400;
			Response.set_content(ErrorJson("stronghold json is invalid"), "application/json");
			return;
		}
		if (Fields.HasId)
		{
			Response.status = 400;
			Response.set_content(ErrorJson("stronghold already has an id"), "application/json");
			return;
		}
		if (!Fields.HasName || !Fields.HasType || !Fields.HasSize || !StrongholdValues(Fields))
		{
			Response.status = 400;
			Response.set_content(ErrorJson("stronghold json is invalid"), "application/json");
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
			Response.set_content(ErrorJson("could not save the stronghold"), "application/json");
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
			Response.set_content(ErrorJson("stronghold not found"), "application/json");
			return;
		}
		const StrongholdFields Fields = ReadStrongholdFields(Request.body);
		if (!Fields.Valid || Fields.HasId || (!Fields.HasName && !Fields.HasType && !Fields.HasSize) || !StrongholdValues(Fields))
		{
			Response.status = 400;
			Response.set_content(ErrorJson("stronghold patch is invalid"), "application/json");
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
			Response.set_content(ErrorJson("could not save the stronghold"), "application/json");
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
			Response.set_content(ErrorJson("company not found"), "application/json");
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
			Response.set_content(ErrorJson("company not found"), "application/json");
			return;
		}
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body))
		{
			Response.status = 400;
			Response.set_content(ErrorJson("journal entry is invalid"), "application/json");
			return;
		}
		if (Body.Has("id"))
		{
			Response.status = 400;
			Response.set_content(ErrorJson("journal entry already has an id"), "application/json");
			return;
		}
		const std::string Id = JsonStore::NewRecordId();
		const std::string Now = JsonApi::TimestampNow();
		std::string Json = JsonApi::SetStringField(JsonApi::JsonWithId(Request.body, Id), "created", Now);
		Json = JsonApi::SetStringField(Json, "modified", Now);
		if (Id.empty() || Json.empty() || !JsonStore::SaveRecord("journals", CompanyId, Id, Json))
		{
			Response.status = 500;
			Response.set_content(ErrorJson("could not save the journal entry"), "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/worlds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		GetRecord(Request, Response, "worlds");
	});

	Server->Post("/worlds", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const std::string Id = JsonStore::NewRecordId();
		const std::string Json = NewWorldJson(Id);
		if (Id.empty() || !JsonStore::SaveRecord("worlds", Id, Json))
		{
			Response.status = 500;
			Response.set_content(ErrorJson("could not save the world"), "application/json");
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
