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
