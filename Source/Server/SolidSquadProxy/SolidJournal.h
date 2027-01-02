#pragma once

namespace httplib
{
class Request;
class Response;
class Server;
}

/**
 * Journal records the squad proxy stores.
 * This class registers and handles the journal routes.
 */
class SolidJournal
{
public:
	static void Register(httplib::Server& Server);
	static void List(const httplib::Request& Request, httplib::Response& Response);
	static void Create(const httplib::Request& Request, httplib::Response& Response);
};
