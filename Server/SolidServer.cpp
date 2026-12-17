#include "SolidServer.h"

#include <httplib.h>

#include <iostream>

SolidServer::SolidServer(int InPort)
	: Port(InPort)
	, Server(std::make_unique<httplib::Server>())
{
	Server->Get("/health", [](const httplib::Request&, httplib::Response& Response)
	{
		Response.set_content("{\"ok\":true}", "application/json");
	});
}

SolidServer::~SolidServer() = default;

int SolidServer::Listen()
{
	if (!Server->bind_to_port("127.0.0.1", Port))
	{
		std::cerr << "Could not listen on 127.0.0.1:" << Port << std::endl;
		return 1;
	}

	std::cout << "Listening on 127.0.0.1:" << Port << std::endl;
	return Server->listen_after_bind() ? 0 : 1;
}
