#pragma once

#include <memory>
#include <string>

#include "sofralink/http/AuthRoutes.hpp"

namespace sofralink {

// Serves the frontend: page routes with server-side role guards, /assets/*, and /admin-assets/*
// (admin sessions only). Admin URLs answer exactly like unknown ones to everybody else.
// Returns false if `directory` has no pages/ folder. `services` must outlive the server.
bool registerWebRoutes(httplib::Server& server, const AuthServices& services, const std::string& directory);

// Fills `res` with the 404 page of a frontend directory.
void sendNotFoundPage(httplib::Response& res, const std::string& directory);

} // namespace sofralink
