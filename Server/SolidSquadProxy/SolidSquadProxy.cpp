#include "SolidSquadProxy.h"
#include "SolidSquadProxyBuildId.h"

#include <httplib.h>

#include <iostream>
#include <string>

namespace
{
	std::string SquadJson(const SolidSquadState& State)
	{
		std::string Body = "{\"selectedCompanionIndices\":[";
		for (size_t Index = 0; Index < State.SelectedCompanionIndices.size(); ++Index)
		{
			if (Index > 0)
			{
				Body += ',';
			}
			Body += std::to_string(State.SelectedCompanionIndices[Index]);
		}
		Body += "],\"activeAssignedSlot\":";
		Body += std::to_string(State.ActiveAssignedSlot);
		Body += '}';
		return Body;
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

	Server->Get("/squad", [this](const httplib::Request&, httplib::Response& Response)
	{
		Response.set_content(SquadJson(Squad), "application/json");
	});

	Server->Get("/build", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::string Body = std::string("{\"id\":\"") + SQUAD_PROXY_BUILD_ID
			+ "\",\"note\":\"" + SQUAD_PROXY_BUILD_NOTE + "\"}";
		Response.set_content(Body, "application/json");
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
