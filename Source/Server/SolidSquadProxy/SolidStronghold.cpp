#include "SolidStronghold.h"
#include "JsonApi.h"
#include "JsonStore.h"

#include <httplib.h>

#include <mutex>
#include <string>

void SolidStronghold::Register(httplib::Server& Server)
{
	Server.Get("/strongholds/:id", Get);
	Server.Post("/strongholds", Create);
	Server.Patch("/strongholds/:id", Patch);
}

void SolidStronghold::Get(const httplib::Request& Request, httplib::Response& Response)
{
	JsonApi::GetRecord(Request, Response, "strongholds");
}

void SolidStronghold::Create(const httplib::Request& Request, httplib::Response& Response)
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
		JsonApi::ErrorResponse(Response, 400, "stronghold json is invalid");
		return;
	}
	JsonApi::SaveCreated(Response, { "strongholds" }, Body);
}

void SolidStronghold::Patch(const httplib::Request& Request, httplib::Response& Response)
{
	const std::string Id = JsonApi::PathParam(Request, "id");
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
		JsonApi::ErrorResponse(Response, 400, "stronghold patch is invalid");
		return;
	}
	JsonApi::JsonObject Stored = JsonApi::PatchRecord("strongholds", Id, Body);
	if (Stored.Status != JsonApi::JsonObjectStatus::Ready)
	{
		JsonApi::SetErrorResponse(Response, Stored, "strongholds", Id);
		return;
	}
	JsonApi::JsonResponse(Response, Stored);
}

bool SolidStronghold::Exists(const std::string& Id)
{
	return JsonStore::RecordExists({ "strongholds", Id });
}
