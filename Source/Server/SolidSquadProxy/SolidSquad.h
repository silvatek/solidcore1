#pragma once

namespace httplib
{
class Request;
class Response;
class Server;
}

/**
 * Squad records the squad proxy stores.
 * This class registers and handles the squad routes.
 */
class SolidSquad
{
public:
	static void Register(httplib::Server& Server);
	static void Get(const httplib::Request& Request, httplib::Response& Response);
	static void Create(const httplib::Request& Request, httplib::Response& Response);
	static void Patch(const httplib::Request& Request, httplib::Response& Response);
};
