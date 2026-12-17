#pragma once

#include "SolidSquadState.h"

#include <memory>

namespace httplib
{
class Server;
}

class SolidSquadProxy
{
public:
	explicit SolidSquadProxy(int InPort);
	~SolidSquadProxy();

	int Listen();

private:
	int Port = 0;
	std::unique_ptr<httplib::Server> Server;
	SolidSquadState Squad;
};
