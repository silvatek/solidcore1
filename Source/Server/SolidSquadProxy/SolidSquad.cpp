#include "SolidSquad.h"
#include "JsonApi.h"
#include "SolidCompany.h"

#include <httplib.h>

#include <string>

void SolidSquad::Register(httplib::Server& Server)
{
	Server.Get("/squads/:id", Get);
	Server.Post("/squads", Create);
	Server.Patch("/squads/:id", Patch);
}

void SolidSquad::Get(const httplib::Request& Request, httplib::Response& Response)
{
	JsonApi::GetRecord(Request, Response, "squads");
}

void SolidSquad::Create(const httplib::Request& Request, httplib::Response& Response)
{
	JsonApi::JsonObject Body;
	if (!Body.Parse(Request.body)
		|| !Body.RejectApartFrom({ "companyId", "selectedCompanionIndices", "activeAssignedSlot", "location" })
		|| !Body.RequireAll({ "companyId" })
		|| !Body.RequireIdValue("companyId"))
	{
		JsonApi::ErrorResponse(Response, 400, "squad json is invalid");
		return;
	}
	if (!SolidCompany::Exists(Body.GetString("companyId")))
	{
		JsonApi::ErrorResponse(Response, 400, "company not found");
		return;
	}
	Body.SetString("status", "active");
	const JsonApi::JsonObject Created = JsonApi::SaveCreated(Response, { "squads" }, Body);
	if (Created.Status != JsonApi::JsonObjectStatus::Ready)
	{
		return;
	}
	SolidCompany::ApplySquadRecord(Created, Response);
}

void SolidSquad::Patch(const httplib::Request& Request, httplib::Response& Response)
{
	const std::string Id = JsonApi::PathParam(Request, "id");
	JsonApi::JsonObject Body;
	if (!Body.Parse(Request.body)
		|| !Body.RequireOnly({ "status" })
		|| !Body.RequireValue("status", { "active", "disbanded" }))
	{
		JsonApi::ErrorResponse(Response, 400, "squad patch is invalid");
		return;
	}
	JsonApi::JsonObject Stored = JsonApi::PatchRecord("squads", Id, Body);
	if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
	{
		JsonApi::SetErrorResponse(Response, Stored, "squads", Id);
		return;
	}
	if (!SolidCompany::ApplySquadRecord(Stored, Response))
	{
		return;
	}
	JsonApi::JsonResponse(Response, Stored);
}
