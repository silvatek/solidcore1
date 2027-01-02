#include "SolidSquadProxy.h"
#include "JsonApi.h"
#include "JsonObject.h"
#include "SolidCompany.h"
#include "SolidJournal.h"
#include "SolidSquad.h"
#include "SolidSquadProxyBuildId.h"
#include "SolidStronghold.h"
#include "SolidWorld.h"

#include <httplib.h>

#include <iostream>

SolidSquadProxy::SolidSquadProxy(int InPort)
	: Port(InPort)
	, Server(std::make_unique<httplib::Server>())
{
	Server->Get("/health", [](const httplib::Request&, httplib::Response& Response)
	{
		JsonApi::JsonObject Body;
		Body.SetBool("ok", true);
		JsonApi::JsonResponse(Response, Body);
	});

	Server->Get("/build", [](const httplib::Request&, httplib::Response& Response)
	{
		JsonApi::JsonObject Body;
		Body.SetString("id", SQUAD_PROXY_BUILD_ID);
		Body.SetString("note", SQUAD_PROXY_BUILD_NOTE);
		JsonApi::JsonResponse(Response, Body);
	});

	SolidSquad::Register(*Server);
	SolidCompany::Register(*Server);
	SolidStronghold::Register(*Server);
	SolidJournal::Register(*Server);
	SolidWorld::Register(*Server);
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
