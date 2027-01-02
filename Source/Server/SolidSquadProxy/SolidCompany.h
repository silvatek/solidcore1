#pragma once

#include "JsonObject.h"

#include <string>

namespace httplib
{
class Request;
class Response;
class Server;
}

/**
 * Company records the squad proxy stores.
 * This class registers and handles the company routes.
 */
class SolidCompany
{
public:
	static void Register(httplib::Server& Server);
	static void List(const httplib::Request& Request, httplib::Response& Response);
	static void Get(const httplib::Request& Request, httplib::Response& Response);
	static void Create(const httplib::Request& Request, httplib::Response& Response);
	static void AddCompanion(const httplib::Request& Request, httplib::Response& Response);
	static void Patch(const httplib::Request& Request, httplib::Response& Response);
	static void ApplySquad(const httplib::Request& Request, httplib::Response& Response);
	static bool Exists(const std::string& Id);
	static bool ApplySquadRecord(const JsonApi::JsonObject& Squad, httplib::Response& Response);
};
