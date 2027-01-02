#include "SolidCompany.h"
#include "JsonApi.h"
#include "JsonStore.h"
#include "SolidStronghold.h"
#include "SolidWorld.h"

#include <httplib.h>

#include <mutex>
#include <string>
#include <vector>

namespace
{
	JsonApi::JsonObject CompanyList()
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

void SolidCompany::Register(httplib::Server& Server)
{
	Server.Get("/companies", List);
	Server.Get("/companies/:id", Get);
	Server.Post("/companies", Create);
	Server.Post("/companies/:id/companions", AddCompanion);
	Server.Patch("/companies/:id", Patch);
	Server.Post("/companies/:id/squadstatus", ApplySquad);
}

void SolidCompany::List(const httplib::Request&, httplib::Response& Response)
{
	const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
	JsonApi::JsonResponse(Response, CompanyList());
}

void SolidCompany::Get(const httplib::Request& Request, httplib::Response& Response)
{
	JsonApi::GetRecord(Request, Response, "companies");
}

void SolidCompany::Create(const httplib::Request& Request, httplib::Response& Response)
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
		JsonApi::ErrorResponse(Response, 400, "company json is invalid");
		return;
	}
	if (!SolidWorld::Exists(Body.GetString("worldId")))
	{
		JsonApi::ErrorResponse(Response, 400, "world not found");
		return;
	}
	if (!SolidStronghold::Exists(Body.GetString("strongholdId")))
	{
		JsonApi::ErrorResponse(Response, 400, "stronghold not found");
		return;
	}
	if (!Body.Has("companyName"))
	{
		Body.SetString("companyName", "");
	}
	JsonApi::SaveCreated(Response, { "companies" }, Body);
}

void SolidCompany::AddCompanion(const httplib::Request& Request, httplib::Response& Response)
{
	const std::string Id = JsonApi::PathParam(Request, "id");
	JsonApi::JsonObject Body;
	if (!Body.Parse(Request.body)
		|| !Body.RequireOnly({ "name" })
		|| !Body.RequireValue("name", { "Sam", "Alex", "Max", "Morgan", "Quinn" }))
	{
		JsonApi::ErrorResponse(Response, 400, "companion json is invalid");
		return;
	}
	const std::string CompanionName = Body.GetString("name");
	JsonApi::JsonObject Company = JsonStore::LoadObject({ "companies", Id });
	if (Company.Status != JsonApi::JsonObjectStatus::Ready)
	{
		JsonApi::SetErrorResponse(Response, Company, "companies", Id);
		return;
	}
	if (!Company.AddStringItem("companions", CompanionName))
	{
		JsonApi::ErrorResponse(Response, 500, "could not save the company");
		return;
	}
	if (!JsonStore::SaveObject({ "companies", Id }, Company))
	{
		JsonApi::SetErrorResponse(Response, Company, "companies", Id);
		return;
	}
	JsonApi::JsonResponse(Response, Company);
}

void SolidCompany::Patch(const httplib::Request& Request, httplib::Response& Response)
{
	const std::string Id = JsonApi::PathParam(Request, "id");
	JsonApi::JsonObject Body;
	if (!Body.Parse(Request.body)
		|| !Body.RequireOnlyAnyOf({ "playerTitle", "captainLocation", "companyName" })
		|| !Body.RequireValue("playerTitle", { "Outcast", "Orphan", "Vagrant", "Ranger", "Captain" }, true)
		|| !Body.RequireValue("captainLocation", { "Stronghold", "World", "Lair" }, true)
		|| (Body.Has("companyName") && !Body.IsValidPPN("companyName")))
	{
		JsonApi::ErrorResponse(Response, 400, "company patch is invalid");
		return;
	}
	JsonApi::JsonObject Stored = JsonApi::PatchRecord("companies", Id, Body);
	if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
	{
		JsonApi::SetErrorResponse(Response, Stored, "companies", Id);
		return;
	}
	JsonApi::JsonResponse(Response, Stored);
}

void SolidCompany::ApplySquad(const httplib::Request& Request, httplib::Response& Response)
{
	const std::string CompanyId = JsonApi::PathParam(Request, "id");
	JsonApi::JsonObject Body;
	if (!Body.Parse(Request.body)
		|| !Body.RequireOnly({ "squadId", "status" })
		|| !Body.RequireIdValue("squadId")
		|| !Body.RequireValue("status", { "active", "disbanded" }))
	{
		JsonApi::ErrorResponse(Response, 400, "squad status json is invalid");
		return;
	}
	if (!Exists(CompanyId))
	{
		JsonApi::ErrorResponse(Response, 404, "company not found");
		return;
	}
	JsonApi::JsonObject Squad;
	Squad.SetString("companyId", CompanyId);
	Squad.SetString("id", Body.GetString("squadId"));
	Squad.SetString("status", Body.GetString("status"));
	if (!ApplySquadRecord(Squad, Response))
	{
		return;
	}
	const JsonApi::JsonObject Company = JsonStore::LoadObject({ "companies", CompanyId });
	if (Company.Status != JsonApi::JsonObjectStatus::Ready)
	{
		JsonApi::SetErrorResponse(Response, Company, "companies", CompanyId);
		return;
	}
	JsonApi::JsonResponse(Response, Company);
}

bool SolidCompany::Exists(const std::string& Id)
{
	return JsonStore::RecordExists({ "companies", Id });
}

bool SolidCompany::ApplySquadRecord(const JsonApi::JsonObject& Squad, httplib::Response& Response)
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
	const JsonApi::JsonObject Company = JsonApi::PatchRecord("companies", CompanyId, CompanyPatch);
	if (Company.Status != JsonApi::JsonObjectStatus::Ready)
	{
		JsonApi::SetErrorResponse(Response, Company, "companies", CompanyId);
		return false;
	}
	return true;
}
