#include "SolidWorld.h"
#include "JsonApi.h"
#include "JsonStore.h"

#include <httplib.h>

#include <mutex>

void SolidWorld::Register(httplib::Server& Server)
{
	Server.Get("/worlds/:id", Get);
	Server.Post("/worlds", Create);
}

void SolidWorld::Get(const httplib::Request& Request, httplib::Response& Response)
{
	JsonApi::GetRecord(Request, Response, "worlds");
}

void SolidWorld::Create(const httplib::Request&, httplib::Response& Response)
{
	const std::lock_guard<std::mutex> Lock(JsonStore::RecordsMutex());
	JsonApi::JsonObject Body;
	JsonApi::SaveCreated(Response, { "worlds" }, Body);
}

bool SolidWorld::Exists(const std::string& Id)
{
	return JsonStore::RecordExists({ "worlds", Id });
}
