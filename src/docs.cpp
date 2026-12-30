#include "docs.hpp"

#include "openapi_json.hpp"

namespace {

// The CDN files are pinned to one version and checked against their hashes, so
// a changed file on the CDN cannot run on a page where people paste tokens.
constexpr const char* kSwaggerPage = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Auth API docs</title>
  <link rel="stylesheet" href="https://unpkg.com/swagger-ui-dist@5.36.0/swagger-ui.css"
        integrity="sha384-z/AtSaOHGn5MJ5auAHXUypohywlIWLBZo1jeGmhdpVIbCnFhxAH92cwdV41oyINc" crossorigin="anonymous">
</head>
<body>
  <div id="swagger-ui"></div>
  <script src="https://unpkg.com/swagger-ui-dist@5.36.0/swagger-ui-bundle.js"
          integrity="sha384-fUpRgC19yPykTqzdrUbdAg8NTiu16NEKf9U12J+IJWCg8/1mEI8f2+PEIz60Wyd+" crossorigin="anonymous"></script>
  <script>
    window.ui = SwaggerUIBundle({ url: "/openapi.json", dom_id: "#swagger-ui" });
  </script>
</body>
</html>
)HTML";

}  // namespace

void register_docs(httplib::Server& server) {
    server.Get("/openapi.json", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(kOpenApiJson, "application/json");
    });
    server.Get("/docs", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(kSwaggerPage, "text/html; charset=utf-8");
    });
}
