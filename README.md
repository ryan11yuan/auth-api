# Auth API

A small REST API in C++20 with sign-up, login, logout and protected routes.
[Supabase](https://supabase.com) stores the users and issues the tokens; this
server decides which routes need one.

Supabase has no C++ SDK, so the server calls the
[Auth REST API](https://supabase.com/docs/reference/api) directly over HTTPS
(see [src/supabase_auth_client.cpp](src/supabase_auth_client.cpp)).

## The trust triangle

- **Client** sends an email and password once, gets an access token (a JWT),
  and sends that token with every protected request.
- **This server** never stores passwords and never trusts a token by itself. For
  every protected request it asks Supabase whose token it is.
- **Supabase** checks passwords, signs tokens, and confirms or rejects them.

```
 Client  ── Bearer token ──▶  This server  ── "whose token is this?" ──▶  Supabase
         ◀── 200 or 401 ────               ◀── user, or an error ──────
```

## Set up Supabase

1. Create a project at [supabase.com/dashboard](https://supabase.com/dashboard).
2. Under **Project Settings → API**, copy the **Project URL** and the **anon**
   key. Newer projects call it the *publishable* key; either works. Do not use
   the `service_role` or secret key.
3. For local testing, turn **off** "Confirm email" under **Authentication →
   Providers → Email**. While it is on, a new user cannot log in until they
   click the link in the email.

## Configure

```bash
cp .env.example .env
```

Then fill in `.env`:

| Variable       | Required | Meaning                                                        |
|----------------|----------|----------------------------------------------------------------|
| `SUPABASE_URL` | yes      | Project URL, `https://<ref>.supabase.co`, with no path after it |
| `SUPABASE_KEY` | yes      | The anon (publishable) key                                     |
| `PORT`         | no       | Default `3000`                                                 |
| `HOST`         | no       | Address to listen on. Default `127.0.0.1`; `0.0.0.0` in Docker |

Real environment variables override `.env`. The file is in `.gitignore`; never
commit it. Write values without quotes, because `docker run --env-file` would
keep the quotes as part of the value.

## Run

You need a C++20 compiler, CMake 3.20+ and OpenSSL 3
(`sudo apt install g++ cmake make libssl-dev`). The other libraries are
downloaded by CMake.

```bash
./run.sh
```

When it prints `Server running and connected to Supabase`, the API is at
<http://localhost:3000> and the Swagger UI at <http://localhost:3000/docs>. If
Supabase cannot be reached or refuses the key, the server says why and exits.

With Docker (the image build also runs the tests):

```bash
docker build -t auth-api .
docker run --rm --env-file .env -p 3000:3000 auth-api
```

## Test

```bash
cmake -S . -B build && cmake --build build -j && ctest --test-dir build --output-on-failure
```

The tests use a fake auth provider and need no Supabase project.

## API reference

| Method | Path                   | Auth required | Status codes       |
|--------|------------------------|---------------|--------------------|
| POST   | `/auth/signup`         | no            | 201, 400, 502      |
| POST   | `/auth/login`          | no            | 200, 400, 401, 502 |
| POST   | `/auth/logout`         | yes           | 204, 401, 502      |
| GET    | `/public/info`         | no            | 200                |
| GET    | `/protected/profile`   | yes           | 200, 401, 502      |
| GET    | `/protected/dashboard` | yes           | 200, 401, 502      |
| GET    | `/docs`                | no            | 200                |
| GET    | `/openapi.json`        | no            | 200                |

Protected routes expect `Authorization: Bearer <access_token>`. Errors are
always `{"error": "<message>"}`:

- **400**: the body is not JSON, the email or password is missing, or Supabase
  refused the signup (its own message is passed on).
- **401**: `Access token required` (no usable header), `Invalid or expired
  token`, or `Invalid login credentials`.
- **502**: `Auth provider unavailable`. Supabase is unreachable, failing or
  rate limiting the server.

## Example

```bash
API=http://localhost:3000
BODY='{"email":"you@example.com","password":"a-long-password"}'  # use an address you own

# Sign up: 201
curl -i $API/auth/signup -H 'Content-Type: application/json' -d "$BODY"

# Log in: 200, and keep the access token
TOKEN=$(curl -s $API/auth/login -H 'Content-Type: application/json' -d "$BODY" \
  | python3 -c 'import json,sys; print(json.load(sys.stdin)["access_token"])')

# Profile with the token: 200
curl -i $API/protected/profile -H "Authorization: Bearer $TOKEN"

# Profile with a changed token: 401
curl -i $API/protected/profile -H "Authorization: Bearer x$TOKEN"

# Log out: 204
curl -i -X POST $API/auth/logout -H "Authorization: Bearer $TOKEN"
```

## Swagger UI

Open `/docs`, run **POST /auth/login**, copy the `access_token`, click
**Authorize** and paste it. "Try it out" then works on the protected routes.

<!-- Placeholder: save a screenshot of /docs with the Authorize dialog open as docs/swagger-auth.png -->
![Swagger UI with the Authorize dialog](docs/swagger-auth.png)
