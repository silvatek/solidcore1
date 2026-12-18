#include "SolidSquadProxy.h"

#include <iostream>
#include <string>

namespace
{
	int PortFromArgs(int Argc, char** Argv)
	{
		if (Argc < 2)
		{
			return 8080;
		}

		try
		{
			return std::stoi(Argv[1]);
		}
		catch (const std::exception&)
		{
			return -1;
		}
	}
}

int main(int Argc, char** Argv)
{
	const int Port = PortFromArgs(Argc, Argv);
	if (Port < 1 || Port > 65535)
	{
		std::cerr << "Port must be from 1 to 65535." << std::endl;
		return 1;
	}

	SolidSquadProxy Proxy(Port);
	return Proxy.Listen();
}
