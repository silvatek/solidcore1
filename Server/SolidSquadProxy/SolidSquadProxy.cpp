#include "SolidSquadProxy.h"
#include "SolidSquadProxyBuildId.h"

#include <httplib.h>

#include <rpc.h>

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace
{
	bool RecordId(const std::string& Id)
	{
		if (Id.size() != 36)
		{
			return false;
		}
		for (size_t Index = 0; Index < Id.size(); ++Index)
		{
			const char Character = Id[Index];
			const bool Hex = (Character >= '0' && Character <= '9')
				|| (Character >= 'a' && Character <= 'f');
			const bool Dash = Character == '-'
				&& (Index == 8 || Index == 13 || Index == 18 || Index == 23);
			if (!Hex && !Dash)
			{
				return false;
			}
		}
		return true;
	}

	std::string LoadRecord(const char* Folder, const std::string& Id)
	{
		if (!RecordId(Id))
		{
			return {};
		}
		const std::filesystem::path File =
			std::filesystem::current_path() / Folder / (Id + ".json");
		std::ifstream In(File, std::ios::binary);
		if (!In)
		{
			return {};
		}
		return std::string(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	}

	std::string NewRecordId()
	{
		UUID Id;
		const RPC_STATUS Created = UuidCreate(&Id);
		if (Created != RPC_S_OK && Created != RPC_S_UUID_LOCAL_ONLY)
		{
			return {};
		}
		RPC_CSTR Text = nullptr;
		if (UuidToStringA(&Id, &Text) != RPC_S_OK || Text == nullptr)
		{
			return {};
		}
		std::string Result(reinterpret_cast<char*>(Text));
		RpcStringFreeA(&Text);
		for (char& Character : Result)
		{
			Character = static_cast<char>(std::tolower(static_cast<unsigned char>(Character)));
		}
		return Result;
	}

	std::string NewSquadJson(const std::string& Id)
	{
		return std::string("{\"id\":\"") + Id
			+ "\",\"selectedCompanionIndices\":[],\"activeAssignedSlot\":0}";
	}

	std::string NewCompanyJson(const std::string& Id)
	{
		return std::string("{\"id\":\"") + Id + "\"}";
	}

	bool SaveRecord(const char* Folder, const std::string& Id, const std::string& Json)
	{
		const std::filesystem::path Directory = std::filesystem::current_path() / Folder;
		std::error_code Error;
		std::filesystem::create_directories(Directory, Error);
		if (Error)
		{
			return false;
		}
		std::ofstream Out(Directory / (Id + ".json"), std::ios::binary);
		if (!Out)
		{
			return false;
		}
		Out << Json;
		return static_cast<bool>(Out);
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

	Server->Get("/squads/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = LoadRecord("squads", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"squad not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Get("/build", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::string Body = std::string("{\"id\":\"") + SQUAD_PROXY_BUILD_ID
			+ "\",\"note\":\"" + SQUAD_PROXY_BUILD_NOTE + "\"}";
		Response.set_content(Body, "application/json");
	});

	Server->Post("/squads", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::string Id = NewRecordId();
		const std::string Json = NewSquadJson(Id);
		if (Id.empty() || !SaveRecord("squads", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the squad\"}", "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
	});

	Server->Get("/companies/:id", [](const httplib::Request& Request, httplib::Response& Response)
	{
		const auto Found = Request.path_params.find("id");
		const std::string Id = Found == Request.path_params.end() ? std::string() : Found->second;
		const std::string Json = LoadRecord("companies", Id);
		if (Json.empty())
		{
			Response.status = 404;
			Response.set_content("{\"error\":\"company not found\"}", "application/json");
			return;
		}
		Response.set_content(Json, "application/json");
	});

	Server->Post("/companies", [](const httplib::Request&, httplib::Response& Response)
	{
		const std::string Id = NewRecordId();
		const std::string Json = NewCompanyJson(Id);
		if (Id.empty() || !SaveRecord("companies", Id, Json))
		{
			Response.status = 500;
			Response.set_content("{\"error\":\"could not save the company\"}", "application/json");
			return;
		}
		Response.status = 201;
		Response.set_content(Json, "application/json");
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
