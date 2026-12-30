#pragma once

#include <httplib.h>

// GET /openapi.json (the API description) and GET /docs (Swagger UI).
void register_docs(httplib::Server& server);
