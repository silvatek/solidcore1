#include "SolidJournal.h"
#include "JsonApi.h"
#include "JsonStore.h"
#include "SolidCompany.h"

#include <httplib.h>

#include <mutex>
#include <string>

namespace
{
	JsonApi::JsonObject JournalList(const std::string& CompanyId)
	{
		return JsonApi::RecordArray(JsonStore::ListRecords({ "journals", {}, CompanyId }));
	}
}

void SolidJournal::Register(httplib::Server& Server)
{
	Server.Get("/journals/:companyId", List);
	Server.Post("/journals/:companyId", Create);
}

void SolidJournal::List(const httplib::Request& Request, httplib::Response& Response)
{
	const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
	const std::string CompanyId = JsonApi::PathParam(Request, "companyId");
	if (!SolidCompany::Exists(CompanyId))
	{
		JsonApi::ErrorResponse(Response, 404, "company not found");
		return;
	}
	JsonApi::JsonResponse(Response, JournalList(CompanyId));
}

void SolidJournal::Create(const httplib::Request& Request, httplib::Response& Response)
{
	const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
	const std::string CompanyId = JsonApi::PathParam(Request, "companyId");
	if (!SolidCompany::Exists(CompanyId))
	{
		JsonApi::ErrorResponse(Response, 404, "company not found");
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
		JsonApi::ErrorResponse(Response, 400, "journal entry is invalid");
		return;
	}
	JsonApi::SaveCreated(Response, { "journals", {}, CompanyId }, Body);
}
