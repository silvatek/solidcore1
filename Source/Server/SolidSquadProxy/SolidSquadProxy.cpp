#include "SolidSquadProxy.h"
#include "JsonApi.h"
#include "JsonObject.h"
#include "JsonStore.h"
#include "SolidSquadProxyBuildId.h"

#include <httplib.h>

#include <cstdint>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <random>
#include <string>
#include <vector>

namespace
{
	std::string NewErrorId()
	{
		std::random_device Device;
		std::mt19937 Generator(Device());
		std::uniform_int_distribution<std::uint32_t> Dist;
		char Buffer[9];
		std::snprintf(Buffer, sizeof(Buffer), "%08x", Dist(Generator));
		return Buffer;
	}

	std::string ErrorJson(const std::string& ApiMessage, const std::string& ErrorId)
	{
		JsonApi::JsonObject Body;
		Body.SetString("error", ApiMessage);
		Body.SetString("errorId", ErrorId);
		return Body.Text();
	}

	void ErrorResponse(
		httplib::Response& Response,
		int Status,
		const std::string& ApiMessage,
		const char* LogMessage = nullptr)
	{
		const std::string ErrorId = NewErrorId();
		const std::string Logged =
			(LogMessage == nullptr || LogMessage[0] == '\0') ? ApiMessage : std::string(LogMessage);
		std::cerr << ErrorId << " " << Logged << std::endl;
		Response.status = Status;
		Response.set_content(ErrorJson(ApiMessage, ErrorId), "application/json");
	}

	std::string PathParam(const httplib::Request& Request, const char* Name)
	{
		const auto Found = Request.path_params.find(Name);
		if (Found == Request.path_params.end())
		{
			return {};
		}
		return Found->second;
	}

	void SetErrorResponse(
		httplib::Response& Response,
		const JsonApi::JsonObject& Object,
		const char* Folder,
		const std::string& Id)
	{
		if (Object.Status == JsonApi::JsonObjectStatus::Missing)
		{
			ErrorResponse(Response, 404, std::string(Folder) + "/" + Id + " not found");
			return;
		}
		if (Object.Status == JsonApi::JsonObjectStatus::Conflict)
		{
			ErrorResponse(Response, 409, std::string(Folder) + "/" + Id + " changed");
			return;
		}
		if (Object.Status == JsonApi::JsonObjectStatus::Failed)
		{
			ErrorResponse(Response, 500, std::string("could not save ") + Folder + "/" + Id);
			return;
		}
		ErrorResponse(Response, 500, std::string("could not read ") + Folder + "/" + Id);
	}

	JsonApi::JsonObject PatchRecord(
		const char* Folder,
		const std::string& Id,
		const JsonApi::JsonObject& Body)
	{
		JsonApi::JsonObject Stored = JsonStore::LoadObject({ Folder, Id });
		if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
		{
			return Stored;
		}
		if (!Stored.Patch(Body))
		{
			Stored.Valid = false;
			Stored.Status = JsonApi::JsonObjectStatus::Failed;
			return Stored;
		}
		if (!JsonStore::SaveObject({ Folder, Id }, Stored)
			&& Stored.Status != JsonApi::JsonObjectStatus::Conflict
			&& Stored.Status != JsonApi::JsonObjectStatus::Missing)
		{
			Stored.Valid = false;
			Stored.Status = JsonApi::JsonObjectStatus::Failed;
		}
		return Stored;
	}

	bool UpdateCompanySquad(
		const JsonApi::JsonObject& Squad,
		httplib::Response& Response)
	{
		const std::string CompanyId = Squad.GetString("companyId");
		const std::string SquadId = Squad.GetString("id");
		if (CompanyId.empty())
		{
			return true;
		}
		JsonApi::JsonObject CompanyPatch;
		if (Squad.GetString("status") == "disbanded")
		{
			JsonApi::JsonObject Company = JsonStore::LoadObject({ "companies", CompanyId });
			if (Company.Status != JsonApi::JsonObjectStatus::Ready
				|| Company.GetString("squadId") != SquadId)
			{
				return true;
			}
			CompanyPatch.SetString("squadId", "");
		}
		else
		{
			CompanyPatch.SetString("squadId", SquadId);
		}
		const JsonApi::JsonObject Company = PatchRecord("companies", CompanyId, CompanyPatch);
		if (Company.Status != JsonApi::JsonObjectStatus::Ready)
		{
			SetErrorResponse(Response, Company, "companies", CompanyId);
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
		const std::string Id = PathParam(Request, "id");
		const std::string Json = JsonStore::LoadRecord({ Folder, Id });
		if (Json.empty())
		{
			ErrorResponse(Response, 404, std::string(Folder) + "/" + Id + " not found");
			return;
		}
		Response.set_content(Json, "application/json");
	}

	JsonApi::JsonObject SaveCreated(
		httplib::Response& Response,
		JsonStore::ObjectPath Path,
		JsonApi::JsonObject Object)
	{
		const std::string Id = JsonStore::NewRecordId();
		const std::string Now = JsonApi::TimestampNow();
		Object.SetString("id", Id);
		Object.SetString("created", Now);
		Object.SetString("modified", Now);
		Path.Id = Id;
		if (!Object.Valid || !JsonStore::SaveRecord(Path, Object.Text()))
		{
			Object.Valid = false;
			Object.Status = JsonApi::JsonObjectStatus::Failed;
			ErrorResponse(Response, 500, "Failed create in " + Path.Folder);
			return Object;
		}
		Response.status = 201;
		Response.set_content(Object.Text(), "application/json");
		return Object;
	}

	std::string JournalList(const std::string& CompanyId)
	{
		return JsonApi::RecordArray(JsonStore::ListRecords({ "journals", {}, CompanyId }));
	}

	std::string CompanyList()
	{
		std::vector<std::string> Records;
		for (const std::string& Stored : JsonStore::ListRecords({ "companies" }))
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
		const std::string Id = PathParam(Request, "id");
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RequireOnly({ "status" })
			|| !Body.RequireValue("status", { "active", "disbanded" }))
		{
			ErrorResponse(Response, 400, "squad patch is invalid");
			return;
		}
		JsonApi::JsonObject Stored = PatchRecord("squads", Id, Body);
		if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
		{
			SetErrorResponse(Response, Stored, "squads", Id);
			return;
		}
		if (!UpdateCompanySquad(Stored, Response))
		{
			return;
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
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RejectApartFrom({ "companyId", "selectedCompanionIndices", "activeAssignedSlot", "location" })
			|| !Body.RequireAll({ "companyId" })
			|| !Body.RequireIdValue("companyId"))
		{
			ErrorResponse(Response, 400, "squad json is invalid");
			return;
		}
		if (!JsonStore::RecordExists({ "companies", Body.GetString("companyId") }))
		{
			ErrorResponse(Response, 400, "company not found");
			return;
		}
		Body.SetString("status", "active");
		const JsonApi::JsonObject Created = SaveCreated(Response, { "squads" }, Body);
		if (Created.Status != JsonApi::JsonObjectStatus::Ready)
		{
			return;
		}
		UpdateCompanySquad(Created, Response);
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
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RejectApartFrom({ "worldId", "strongholdId", "companions", "playerTitle", "captainLocation", "companyName" })
			|| !Body.RequireAll({ "worldId", "strongholdId" })
			|| !Body.RequireIdValue("worldId")
			|| !Body.RequireIdValue("strongholdId")
			|| !Body.RequireValue("playerTitle", { "Outcast", "Orphan", "Vagrant", "Ranger", "Captain" }, true)
			|| !Body.RequireValue("captainLocation", { "Stronghold", "World", "Lair" }, true)
			|| (Body.Has("companyName") && !Body.IsValidPPN("companyName", true)))
		{
			ErrorResponse(Response, 400, "company json is invalid");
			return;
		}
		if (!JsonStore::RecordExists({ "worlds", Body.GetString("worldId") }))
		{
			ErrorResponse(Response, 400, "world not found");
			return;
		}
		if (!JsonStore::RecordExists({ "strongholds", Body.GetString("strongholdId") }))
		{
			ErrorResponse(Response, 400, "stronghold not found");
			return;
		}
		if (!Body.Has("companyName"))
		{
			Body.SetString("companyName", "");
		}
		SaveCreated(Response, { "companies" }, Body);
	});

	Server->Post("/companies/:id/companions", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::string Id = PathParam(Request, "id");
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RequireOnly({ "name" })
			|| !Body.RequireValue("name", { "Sam", "Alex", "Max", "Morgan", "Quinn" }))
		{
			ErrorResponse(Response, 400, "companion json is invalid");
			return;
		}
		const std::string CompanionName = Body.GetString("name");
		JsonApi::JsonObject Company = JsonStore::LoadObject({ "companies", Id });
		if (Company.Status != JsonApi::JsonObjectStatus::Ready)
		{
			SetErrorResponse(Response, Company, "companies", Id);
			return;
		}
		if (!Company.AddStringItem("companions", CompanionName))
		{
			ErrorResponse(Response, 500, "could not save the company");
			return;
		}
		if (!JsonStore::SaveObject({ "companies", Id }, Company))
		{
			SetErrorResponse(Response, Company, "companies", Id);
			return;
		}
		Response.status = 200;
		Response.set_content(Company.Text(), "application/json");
	});

	Server->Patch("/companies/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::string Id = PathParam(Request, "id");
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RequireOnlyAnyOf({ "playerTitle", "captainLocation", "companyName" })
			|| !Body.RequireValue("playerTitle", { "Outcast", "Orphan", "Vagrant", "Ranger", "Captain" }, true)
			|| !Body.RequireValue("captainLocation", { "Stronghold", "World", "Lair" }, true)
			|| (Body.Has("companyName") && !Body.IsValidPPN("companyName")))
		{
			ErrorResponse(Response, 400, "company patch is invalid");
			return;
		}
		JsonApi::JsonObject Stored = PatchRecord("companies", Id, Body);
		if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
		{
			SetErrorResponse(Response, Stored, "companies", Id);
			return;
		}
		Response.status = 200;
		Response.set_content(Stored.Text(), "application/json");
	});

	Server->Get("/strongholds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		GetRecord(Request, Response, "strongholds");
	});

	Server->Post("/strongholds", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RequireOnly({ "name", "type", "size" })
			|| !Body.RequireValue("type", { "Dungeon", "Fortress", "Tower" })
			|| !Body.RequireValue(
				"size",
				{ "Meagre", "Humble", "Average", "Impressive", "Grand", "Stately", "Imperious" })
			|| !Body.IsValidPPN("name"))
		{
			ErrorResponse(Response, 400, "stronghold json is invalid");
			return;
		}
		SaveCreated(Response, { "strongholds" }, Body);
	});

	Server->Patch("/strongholds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::string Id = PathParam(Request, "id");
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RequireOnlyAnyOf({ "name", "type", "size" })
			|| !Body.RequireValue("type", { "Dungeon", "Fortress", "Tower" }, true)
			|| !Body.RequireValue(
				"size",
				{ "Meagre", "Humble", "Average", "Impressive", "Grand", "Stately", "Imperious" },
				true)
			|| (Body.Has("name") && !Body.IsValidPPN("name")))
		{
			ErrorResponse(Response, 400, "stronghold patch is invalid");
			return;
		}
		JsonApi::JsonObject Stored = PatchRecord("strongholds", Id, Body);
		if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
		{
			SetErrorResponse(Response, Stored, "strongholds", Id);
			return;
		}
		Response.status = 200;
		Response.set_content(Stored.Text(), "application/json");
	});

	Server->Get("/journals/:companyId", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const std::string CompanyId = PathParam(Request, "companyId");
		if (JsonStore::LoadRecord({ "companies", CompanyId }).empty())
		{
			ErrorResponse(Response, 404, "company not found");
			return;
		}
		Response.set_content(JournalList(CompanyId), "application/json");
	});

	Server->Post("/journals/:companyId", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		const std::string CompanyId = PathParam(Request, "companyId");
		if (JsonStore::LoadRecord({ "companies", CompanyId }).empty())
		{
			ErrorResponse(Response, 404, "company not found");
			return;
		}
		JsonApi::JsonObject Body;
		if (!Body.Parse(Request.body)
			|| !Body.RequireOnly({ "type", "year", "day", "minuteOfSession", "eventIndex", "text" })
			|| !Body.RequireValue("type", { "Event", "Stronghold", "Lair" })
			|| !Body.RequireIntegerValue("year")
			|| !Body.RequireIntegerValue("day")
			|| !Body.RequireIntegerValue("minuteOfSession")
			|| !Body.RequireIntegerValue("eventIndex"))
		{
			ErrorResponse(Response, 400, "journal entry is invalid");
			return;
		}
		SaveCreated(Response, { "journals", {}, CompanyId }, Body);
	});

	Server->Get("/worlds/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		GetRecord(Request, Response, "worlds");
	});

	Server->Post("/worlds", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
		JsonApi::JsonObject Body;
		SaveCreated(Response, { "worlds" }, Body);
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
