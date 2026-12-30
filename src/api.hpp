#pragma once

#include <httplib.h>

#include "auth_client.hpp"

// Adds all routes and the JSON error handlers to the server. `auth` must
// outlive the server.
void register_routes(httplib::Server& server, const AuthClient& auth);
