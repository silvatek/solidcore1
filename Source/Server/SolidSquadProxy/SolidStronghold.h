#pragma once

namespace httplib
{
class Request;
class Response;
class Server;
}

#include <string>

/**
 * Stronghold records the squad proxy stores.
 * This class registers and handles the stronghold routes.
 */
class SolidStronghold
{
public:
	static void Register(httplib::Server& Server);
	static void Get(const httplib::Request& Request, httplib::Response& Response);
	static void Create(const httplib::Request& Request, httplib::Response& Response);
	static void Patch(const httplib::Request& Request, httplib::Response& Response);
	static bool Exists(const std::string& Id);
};
