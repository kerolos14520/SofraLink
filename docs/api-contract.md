# HTTP API Contract — v1.0

Base URL during local development: `http://localhost:8080`. The frontend uses this C++ API only; it must never read `data/runtime/*.json` directly.

| Method | Route | Purpose |
|---|---|---|
| GET | `/api/health` | Health check |
| GET | `/api/donations` | List donations |
| POST | `/api/donations` | Create donation |
| GET | `/api/donations/{id}` | Get one donation |
| PUT | `/api/donations/{id}` | Update donation |
| POST | `/api/donations/{id}/cancel` | Cancel donation |
| GET | `/api/requests` | List requests |
| POST | `/api/requests` | Create request |
| GET | `/api/requests/{id}` | Get one request |
| PUT | `/api/requests/{id}` | Update request |
| POST | `/api/requests/{id}/cancel` | Cancel request |
| POST | `/api/matches/run` | Generate proposed matches |
| GET | `/api/matches` | List saved matches |
| GET | `/api/reports/summary` | Dashboard summary |

## JSON conventions
- Use exact model field names in lowerCamelCase.
- Serialize enum values as UPPER_SNAKE_CASE strings.
- Use `application/json` request/response bodies.
- Match generation returns `Proposed` matches and must not mutate input records or reserve quantities.
- Do not describe a proposed match as a completed handover or delivery.

## Response shape (recommended common envelope)
Success: `{ "success": true, "data": {}, "message": "OK" }`.
Validation failure: `{ "success": false, "errors": ["..." ] }`.
Server failure: `{ "success": false, "message": "Internal server error" }`.

Use appropriate HTTP codes: 200, 201, 400, 404, 422, and 500. Member 1 owns final API implementation and must keep the routes above unchanged unless the team contract is formally updated.

## Implementation notes (v1.1 — behaviour of the C++ server)

### Running
`SofraLink [--port 8080] [--host 127.0.0.1] [--data data/runtime] [--frontend frontend]`.
If a `frontend/` folder exists it is served at `/`, so the pages and the API share one origin
(`http://localhost:8080/`). CORS is also enabled (`Access-Control-Allow-Origin: *`) for local development.

### Request rules
- `POST`/`PUT` requests must send a body (use `{}` when there is nothing to send, e.g. `POST /api/matches/run`
  and the `/cancel` routes). Browser `fetch(url, {method: "POST"})` already sends `Content-Length: 0`.
- Unknown JSON keys are ignored. A key of the wrong type, or an unknown status string, returns `400`.
- On `POST` the server controls `id`, `createdAt` and the starting state: a donation always starts as
  `SUBMITTED` with `availableQuantity = totalQuantity`; a request always starts as `PENDING` with
  `remainingQuantity = requestedQuantity`.
- `PUT` is a partial update: only the keys you send change.

### Status codes
`200` OK · `201` created · `400` malformed JSON / wrong field type · `404` unknown id or route ·
`422` validation or business-rule failure (`errors` array) · `500` server error · `501` report service not wired yet.

### Changing status (no extra routes needed)
Send `"status"` in a `PUT` body.
- **Donation** (forward only): `SUBMITTED → UNDER_REVIEW | ACCEPTED | REJECTED`, `UNDER_REVIEW → ACCEPTED | REJECTED`,
  `ACCEPTED → RECEIVED → AGGREGATED → PACKED → HANDED_OVER → DELIVERED`. Cancelling uses `POST /cancel`.
  A rejected status change (422) leaves the donation completely unchanged.
- **Request:** `PENDING → APPROVED | REJECTED | CANCELLED`, `APPROVED | PARTIALLY_FULFILLED → CANCELLED`.
  `PARTIALLY_FULFILLED` and `FULFILLED` are set only by quantity allocation, never by `PUT`.
- Matching only considers donations in `RECEIVED` and requests in `APPROVED` / `PARTIALLY_FULFILLED`.

### Matches
`POST /api/matches/run` returns the new `PROPOSED` matches and stores them. A new run replaces the previous
proposals (non-proposed matches are kept) and `matchId` values are never reused. Running the engine does not
change any donation or request.

### Donor-chosen organization (contract v1.2)
`POST /api/donations` and `PUT /api/donations/{id}` accept an optional `"targetOrganization"` (string, trimmed by the
server). Empty or missing = any organization. Matching only offers such a donation to requests whose `organizationName`
equals it (case-insensitive). The matching `explanation` then ends with "The donor chose this organization."

## Authentication (v2)

Same origin only (no CORS). Responses carry `Cache-Control: no-store` and a strict CSP.

### Session and CSRF
1. Call `GET /api/auth/me` first. It returns `{user, csrfToken}` and sets the `sofra_sid` cookie
   (`HttpOnly`, `SameSite=Lax`, `Secure` on https) when there is no session.
2. Send `X-CSRF-Token: <csrfToken>` on every `POST`. The browser's `Origin` / `Sec-Fetch-Site` must be same-origin.
3. Signup and login replace the session: use the new `csrfToken` from their response.

Sessions expire after 2 hours idle or 7 days.

| Method | Route | Body | Success |
|---|---|---|---|
| GET | `/api/auth/me` | | 200 `{user: User or null, csrfToken}` |
| POST | `/api/auth/signup` | see below | 201 `{user, csrfToken}` |
| POST | `/api/auth/login` | `{phone, password}` | 200 `{user, csrfToken}` |
| POST | `/api/auth/logout` | `{}` | 200, cookie cleared |
| POST | `/api/auth/otp/send` | `{}` (signed in) | 200 |
| POST | `/api/auth/otp/verify` | `{code}` (signed in) | 200 `{phoneVerified: true}` |

Signup fields:

| Field | Rule |
|---|---|
| `phone` | Egyptian mobile (`010…`, `+2010…`, Arabic digits accepted); stored as `+201XXXXXXXXX` |
| `password` | 10–128 characters, not a common password, not containing the phone number |
| `displayName` | 2–60 characters |
| `role` | `DONOR` or `CHARITY` (admins are created from the command line only) |
| `locale` | optional `ar` (default) or `en` |
| `donorType` | donors only: `INDIVIDUAL` or `RESTAURANT` |
| `restaurantName`, `address` | required for restaurants (2–80, 5–200 characters); `address` optional otherwise |
| `city`, `governorateId` | optional (2–60 characters; 1–27) |

`User`: `{id, phone, displayName, role, locale, theme, phoneVerified, donor?: {type, restaurantName,
governorateId, city, address}}`.

### Errors
`{ "success": false, "errors": [{ "field": "phone", "code": "invalid" }], "message": "..." }` (`field` is omitted
for errors that are not about one field).

| Status | Codes |
|---|---|
| 400 | `bad_json` |
| 401 | `invalid_credentials` (same for unknown phone and wrong password), `unauthenticated` |
| 403 | `csrf`, `origin`, `suspended` |
| 409 | `phone`: `taken` |
| 413 | `too_large` (body over 64 KB) |
| 422 | field codes `required`, `invalid`, `too_short`, `too_long`, `too_common`, `contains_phone` |
| 429 | `rate_limited`, with `Retry-After` (seconds) |
| 503 | `sms_unavailable` (no SMS driver yet other than `mock`) |

### Limits
- Login: 5 attempts per 15 minutes per phone and 20 per IP; every 5th consecutive failure locks the phone for
  15, 30, then 60 minutes.
- Signup: 10 per hour per IP.
- Codes: 3 sends per hour per phone, 10 per day per IP; 5 attempts per code, valid for 10 minutes.
- With `SMS_DRIVER=mock` the code is printed in the server terminal.

### Temporary exception
The prototype routes above (`/api/donations`, `/api/requests`, `/api/matches`, `/api/reports`) still have no
authentication, no CSRF check and open CORS, until they are replaced.
