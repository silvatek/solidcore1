cmake_minimum_required(VERSION 3.20)

project(SolidSquadProxy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# cpp-httplib v0.71.0. Plain HTTP only, so this server has no OpenSSL or compression dependency.
set(HTTPLIB_INSTALL OFF CACHE BOOL "" FORCE)
set(HTTPLIB_REQUIRE_OPENSSL OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_REQUIRE_ZLIB OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
	httplib
	GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
	GIT_TAG v0.71.0
	GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(httplib)

add_executable(SolidSquadProxy
	Main.cpp
	JsonApi.cpp
	JsonObject.cpp
	JsonStore.cpp
	SolidCompany.cpp
	SolidJournal.cpp
	SolidSquad.cpp
	SolidSquadProxy.cpp
	SolidStronghold.cpp
	SolidWorld.cpp
)

target_include_directories(SolidSquadProxy PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(SolidSquadProxy PRIVATE httplib::httplib)
if(WIN32)
	target_link_libraries(SolidSquadProxy PRIVATE rpcrt4)
endif()
