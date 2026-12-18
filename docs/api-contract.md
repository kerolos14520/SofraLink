# HTTP API Contract

Base URL during local development: `http://localhost:8080`. Same origin only (no CORS). Every response carries
the Content-Security-Policy of `docs/PRODUCT_SPEC.md` §7; `/api` responses are `Cache-Control: no-store`.

`GET /api/health` returns `200 {"success": true, "data": {"status": "ok", ...}}`.

Success: `{ "success": true, "data": {}, "message": "OK" }`.

## Web pages

| Path | Anonymous | Donor | Charity | Admin |
|---|---|---|---|---|
| `/` | `/login` | `/donor` | `/charity` | `/admin` |
| `/login`, `/signup` | page | own home | own home | own home |
| `/verify` | `/login` | page while unverified | page while unverified | own home |
| `/donor` | `/login` | page | own home | own home |
| `/charity` | `/login` | own home | page | own home |
| `/admin`, `/admin-assets/*` | 404 | 404 | 404 | page |

A path in a cell is a `302` redirect. An unverified donor or charity has `/verify` as home while an SMS driver
is available. `/assets/*` is public. Signed-in pages arrive with the user's language and theme already applied.

## Authentication

### Session and CSRF
1. Call `GET /api/auth/me` first. It returns `{user, csrfToken}` and sets the `sofra_sid` cookie
   (`HttpOnly`, `SameSite=Lax`, `Secure` on https) when there is no session.
2. Send `X-CSRF-Token: <csrfToken>` on every `POST` and `PATCH`. The browser's `Origin` / `Sec-Fetch-Site` must be same-origin.
3. Signup and login replace the session: use the new `csrfToken` from their response.

Sessions expire after 2 hours idle or 7 days.

| Method | Route | Body | Success |
|---|---|---|---|
| GET | `/api/auth/me` | | 200 `{user: User or null, csrfToken}` |
| POST | `/api/auth/signup` | see below | 201 `{user, csrfToken}`; sends the verification code |
| POST | `/api/auth/login` | `{phone, password}` | 200 `{user, csrfToken}` |
| POST | `/api/auth/logout` | `{}` | 200, cookie cleared |
| POST | `/api/auth/otp/send` | `{}` (signed in) | 200 |
| POST | `/api/auth/otp/verify` | `{code}` (signed in) | 200 `{phoneVerified: true}` |
| PATCH | `/api/me/preferences` | `{locale?: "ar"/"en", theme?: "light"/"dark"/"system"}` (signed in) | 200 `{user}` |
| GET | `/api/dev/sms-inbox` | (signed in; only with `SMS_DRIVER=mock`) | 200 `{messages: [{code, sentAt}]}`, newest first |

Signup fields:

| Field | Rule |
|---|---|
| `phone` | Egyptian mobile (`010…`, `+2010…`, Arabic digits accepted); stored as `+201XXXXXXXXX` |
| `password` | 10–128 characters, not a common password, not containing the phone number |
| `displayName` | 2–60 characters |
| `role` | `DONOR` or `CHARITY` (admins are created from the command line only) |
| `locale`, `theme` | optional: `ar` (default) / `en`; `system` (default) / `light` / `dark` |
| `city`, `governorateId` | required (2–60 characters; 1–27) |
| `donorType` | donors only: `INDIVIDUAL` or `RESTAURANT` |
| `restaurantName`, `address` | required for restaurants (2–80, 5–200 characters); `address` optional otherwise |
| `charityName`, `charityWebsite` | charities only, required (2–60 characters; a web address). `displayName` is not needed: the account takes the charity's name |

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
| 404 | `not_found` |
| 413 | `too_large` (body over 64 KB) |
| 500 | `server` |
| 422 | field codes `required`, `invalid`, `too_short`, `too_long`, `too_common`, `contains_phone` |
| 429 | `rate_limited`, with `Retry-After` (seconds) |
| 503 | `sms_unavailable` (no SMS driver yet other than `mock`) |

### Limits
- Login: 5 attempts per 15 minutes per phone and 20 per IP; every 5th consecutive failure locks the phone for
  15, 30, then 60 minutes.
- Signup: 10 per hour per IP.
- Codes: 3 sends per hour per phone, 10 per day per IP; 5 attempts per code, valid for 10 minutes.
- With `SMS_DRIVER=mock` the code is printed in the server terminal.
