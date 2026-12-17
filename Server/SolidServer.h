#pragma once

#include <memory>

namespace httplib
{
class Server;
}

class SolidServer
{
public:
	explicit SolidServer(int InPort);
	~SolidServer();

	int Listen();

private:
	int Port = 0;
	std::unique_ptr<httplib::Server> Server;
};
