# SofraLink — Product Specification

Status: **Draft v0.1** (2026-12-18) · Owner: Kerolos Mansour
Source of requirements: `CLAUDE.md`. This document supersedes `docs/legacy/project-charter.md`, `docs/legacy/project-scope.md`,
`docs/legacy/shared-interface-contract.md` and `docs/legacy/accepted-food-rules.md` (old academic prototype scope).
Endpoint-level details live in `docs/api-contract.md` and are updated phase by phase.

---

## 1. Vision and scope

SofraLink connects people and restaurants in Egypt who have surplus food with verified Egyptian charities that can
collect and distribute it, quickly and safely, with every step tracked and confirmed by SMS.

**In scope (v1)**
- Donor accounts (individual or restaurant), charity accounts, and one owner/admin.
- Donations of packaged food and of cooked/fresh food (see §4.2 for the rules for each).
- Routing: the donor may choose a charity; otherwise the admin assigns one from the matching page.
- Lifecycle tracking with SMS at every step for the donor and the charity.
- Arabic (RTL, default) and English, light/dark theme, WCAG 2.2 AA, a guided "Show me how" tour.
- Runs locally from a ZIP: prebuilt Windows release plus source code and setup scripts.

**Out of scope (v1)**
- Money donations and payments.
- Maps, GPS, route planning and delivery drivers/volunteers. The charity collects the food itself.
- Photo uploads, email notifications, native mobile apps.
- Food-safety certification. SofraLink checks what the donor declares against app rules and does not certify anything.
- Any claim of partnership with a listed charity (§12).

---

## 2. Roles and permissions

| Capability | Donor (individual) | Donor (restaurant) | Charity member | Admin |
|---|:-:|:-:|:-:|:-:|
| Sign up publicly | ✔ | ✔ | ✔ (pending verification) | ✘ (created with the `--create-admin` CLI only) |
| Create / cancel own donations | ✔ | ✔ | ✘ | ✘ |
| Choose a target charity | ✔ | ✔ | — | — |
| See donations assigned to own charity | ✘ | ✘ | ✔ (once verified) | ✔ (all) |
| Accept / reject / mark picked up / complete | ✘ | ✘ | ✔ (own charity) | ✘ (admin can only reject a donation as invalid, or reassign it) |
| Publish charity needs | ✘ | ✘ | ✔ | ✔ |
| Matching page, assign donations | ✘ | ✘ | ✘ | ✔ |
| Verify charities, suspend users | ✘ | ✘ | ✘ | ✔ |
| SMS inbox (mock driver) | own | own | own | all |
| Preferences (language, theme) | ✔ | ✔ | ✔ | ✔ |

- Restaurant donors also enter a restaurant name and their usual pickup address. Everything else is the same as for individuals.
- Every permission is enforced **on the server** for each request (role and ownership). Hiding UI is only a convenience.
- Admin pages and admin JS/CSS are only served to an admin session. Other roles get `404`, so the admin area is not even revealed.

---

## 3. User journeys

### 3.1 Sign up and login
1. `/signup` shows two large cards: **"I want to donate food"** and **"I represent a charity"**.
   Donor → choose *Individual* or *Restaurant*.
2. Fields: name (restaurant name or charity), Egyptian mobile number, password (shown/hidden toggle, paste allowed),
   governorate, city/area. For a charity: pick the organization from the verified list, or "My charity is not listed" (name + official website).
3. An SMS one-time code is sent to the phone → `/verify` (6 digits, `autocomplete="one-time-code"`, valid 10 min,
   resend after 60 s). In mock mode a "Demo SMS inbox" panel on this page shows the message.
4. Donor: logged in → `/donor`. Charity: logged in to a **"Pending verification"** page until the admin approves.
5. `/login`: phone + password. The role comes from the account, and the user lands on their own UI.
   The role cards on the login page only pre-select the help text; they never grant a role.

### 3.2 Donor: donate food (target: under 1 minute)
`/donor` has one primary button, **"Donate food"**, and below it "My donations" with a status timeline.

Wizard `/donor/new` (3 steps + review):
1. **What?** Type (Cooked meal / Fresh food (bread, fruit, vegetables) / Packaged food), category, quantity + unit,
   short description. Optional allergens.
2. **When and where?** For cooked/fresh: ready at + pickup before. For packaged: expiry date. Pickup address
   (pre-filled from the profile), pickup notes. Safety confirmations matching the type (§4.2).
3. **Who receives it?** Default: **"Let SofraLink choose the best charity"**. Or pick a verified charity that serves
   the pickup governorate and accepts this food type.
4. **Review** → Submit. Nothing is sent before Submit. Confirmation screen + SMS.

### 3.3 Charity
`/charity` inbox with tabs **New · Accepted · Picked up · Done**, each card showing type, quantity, pickup deadline
(countdown), area and donor first name. Donor phone and full address are shown **only after the charity accepts**.
Actions: *Accept* (choose the pickup time inside the donor's window) · *Reject* (reason required) · *Mark picked up* · *Mark completed*.
`/charity/needs`: publish needs (category, quantity, unit, urgency 1–5, needed by). The matching page uses them.

### 3.4 Admin
`/admin`: today's numbers (new, unassigned, at risk of expiring, completed this week), charities waiting for verification.
`/admin/matching`: unassigned donations, most urgent first, each with up to 3 ranked charity proposals and the reasons → *Assign*.
`/admin/charities`, `/admin/users`, `/admin/donations` (search, filter, history), `/admin/sms` (all messages).

---

## 4. Donations

### 4.1 Lifecycle

```text
                 donor picked charity
 SUBMITTED ─────────────────────────────► ASSIGNED ──accept──► ACCEPTED ──► PICKED_UP ──► COMPLETED
     ▲   └── admin assigns (matching) ──►    │
     └──────── charity rejects ─────────────┘
 SUBMITTED | ASSIGNED | ACCEPTED ── donor cancels ──► CANCELLED
 SUBMITTED | ASSIGNED ── admin rejects (invalid/unsafe) ──► REJECTED
 any non-terminal before PICKED_UP ── deadline passes ──► EXPIRED   (system job)
```

| From → To | Actor | Required data | SMS |
|---|---|---|---|
| (new) → SUBMITTED | donor | valid donation | donor: *received* |
| SUBMITTED → ASSIGNED | system (donor's choice) or admin | charity id | charity: *new donation* |
| ASSIGNED → ACCEPTED | charity member | pickup time within the window | donor: *accepted + pickup time + charity name* |
| ASSIGNED → SUBMITTED | charity member (reject) | reason | donor: *finding another charity* |
| ACCEPTED → PICKED_UP | charity member | — | donor: *picked up, thank you* |
| PICKED_UP → COMPLETED | charity member | optional note (e.g. meals served) | donor: *completed* |
| SUBMITTED/ASSIGNED → REJECTED | admin | reason | donor: *rejected + reason* |
| SUBMITTED/ASSIGNED/ACCEPTED → CANCELLED | donor (owner) | optional reason | charity (if assigned): *cancelled* |
| → EXPIRED | system | — | donor (+ charity if assigned): *expired* |

- Terminal states: COMPLETED, REJECTED, CANCELLED, EXPIRED.
- A charity that rejected a donation is never proposed for it again.
- Every transition writes a `donation_events` row (from, to, actor, reason, time) in the same DB transaction as the
  status change. Concurrent actions use optimistic locking (`version` column), and the loser gets `409`.
- The state machine lives in `DonationService`. HTTP handlers only translate requests and responses.

### 4.2 Food types and acceptance rules (app defaults, configurable, not official)
| Type | Time fields | Donor confirms |
|---|---|---|
| COOKED | `readyAt`, `pickupBefore`. The window must end 30 min to 12 h from now and `pickupBefore > readyAt` | prepared today and stored hot (above 60 °C) or chilled (below 5 °C); in closed food-grade containers; not leftovers from customers' plates |
| FRESH (bread, fruit, vegetables, dairy) | `pickupBefore` (≤ 48 h) | edible quality, not spoiled; dairy kept chilled |
| PACKAGED | `expiryDate` ≥ today + 2 days | original, unopened packaging; label readable; not expired |

- Quantity: a positive integer with a unit from {`meals`, `portions`, `kg`, `pieces`, `boxes`, `liters`}. COOKED requires
  `meals` or `portions`.
- Not accepted: alcohol, opened or partly used items, food from customers' plates, items without a readable expiry date (packaged).
- The UI shows these rules in plain language next to the confirmations. Server-side validation is authoritative.

### 4.3 Donation fields
`id, donorId, foodType, category, description, quantity, unit, allergens[], readyAt?, pickupBefore?, expiryDate?,
pickupGovernorate, pickupCity, pickupAddress, pickupNotes, targetCharityId?, assignedCharityId?, pickupAt?,
status, version, createdAt, updatedAt`.
"Deadline" means `pickupBefore` for COOKED/FRESH and `expiryDate` 23:59 Africa/Cairo for PACKAGED.

---

## 5. Matching (admin)

Ported from the existing `MatchingEngine` (deterministic, never mutates its input, never over-allocates, explains every proposal).

**Candidates**: donations in SUBMITTED. **Charities**: VERIFIED, active, have at least one approved member.

**Hard filters**: the charity serves the pickup governorate; it accepts the food type; it has not rejected this donation;
the donation's deadline is still reachable (≥ 30 min left).

**Score** (higher is better; weights live in config):
1. Open need for the same category/unit (urgency 1–5 and how close `neededBy` is).
2. Same city as the pickup (otherwise same governorate).
3. Load balance: fewer donations currently ASSIGNED/ACCEPTED.
4. Tie-break: lower charity id (deterministic).

**Ordering**: donations with the nearest deadline first. Each donation shows its top 3 charities, each with a
plain-language explanation ("Serves Giza · needs 50 meals (urgency 4) · 2 active pickups").

**Assignment** is always an explicit admin action (single or "assign all top picks" with a confirmation). Proposals
are computed on request and not stored. Only assignments are stored (as events).

---

## 6. Data model (PostgreSQL ≥ 15)

| Table | Key columns / constraints |
|---|---|
| `schema_migrations` | version PK, applied_at |
| `governorates` | id, name_ar, name_en (the 27 Egyptian governorates) |
| `users` | id, phone (E.164, unique), password_hash, role (`DONOR`/`CHARITY`/`ADMIN`), display_name, locale (`ar`/`en`), theme (`light`/`dark`/`system`), phone_verified_at, status (`ACTIVE`/`SUSPENDED`), failed_logins, locked_until, created_at, updated_at |
| `donor_profiles` | user_id PK/FK, donor_type (`INDIVIDUAL`/`RESTAURANT`), restaurant_name?, governorate_id, city, address |
| `charities` | id, name_ar, name_en, official_website, verification_status (`LISTED`/`PENDING`/`VERIFIED`/`SUSPENDED`), accepted_food_types[], source_note (where the name was verified), created_at |
| `charity_service_areas` | charity_id, governorate_id (PK both) |
| `charity_members` | user_id PK, charity_id FK, status (`PENDING`/`APPROVED`/`REJECTED`), approved_by, approved_at |
| `charity_needs` | id, charity_id, category, quantity, unit, urgency 1–5, needed_by, status, created_at |
| `donations` | §4.3. CHECK constraints for quantity > 0 and the time-field rules per type. Indexes on (status, deadline), donor_id, assigned_charity_id |
| `donation_events` | id, donation_id, from_status, to_status, actor_user_id?, reason?, created_at |
| `sessions` | id, token_hash (SHA-256, unique), user_id?, kind (`PRE_AUTH`/`AUTH`), csrf_token, created_at, last_seen_at, expires_at, ip, user_agent |
| `otp_codes` | id, phone, purpose (`SIGNUP`/`PASSWORD_RESET`), code_hash, expires_at, attempts, consumed_at |
| `sms_messages` | id, to_phone, user_id?, donation_id?, template, locale, body, driver, status (`QUEUED`/`SENT`/`FAILED`), attempts, provider_message_id?, last_error?, created_at, sent_at |
| `rate_limit_buckets` | key, window_start, count (PK key+window) |
| `tour_progress` | user_id, tour_id, version, completed_at |
| `audit_log` | id, actor_user_id, action, target_type, target_id, details jsonb, ip, created_at |

All timestamps are `timestamptz`, stored in UTC and shown in Africa/Cairo. Every query is parameterized (libpqxx
`exec_params` / prepared statements). Repositories are the only code that writes SQL.

---

## 7. Security requirements

| Area | Requirement |
|---|---|
| Passwords | Argon2id with a salt (libsodium `crypto_pwhash_str`, MODERATE limits, tuned to about 250 ms). 10–128 characters, rejected if on a common-password list. Rehash on login when the parameters change. |
| Sessions | 256-bit random token in cookie `sofra_sid` (`HttpOnly`, `SameSite=Lax`, `Path=/`, `Secure` when `APP_BASE_URL` is https). Only the SHA-256 of the token is stored. Rotated on login and on privilege change. Expires after 2 h idle and 7 days absolute. Logout deletes it on the server. |
| CSRF | Synchronizer token per session, returned by `GET /api/auth/me` and required as `X-CSRF-Token` on every POST/PUT/PATCH/DELETE. The `Origin` (or `Sec-Fetch-Site`) must also be same-origin. |
| Rate limiting | Login: 5 per 15 min per phone, 20 per 15 min per IP, then a growing lockout. OTP send: 3/hour per phone, 10/day per IP. OTP verify: 5 attempts per code. `429` + `Retry-After`. |
| Validation | Strict DTO parsing (types, lengths, enums, Egyptian mobile `^\+201[0125]\d{8}$` after normalization). Unknown fields are ignored. Body max 64 KB. Errors return `422` with field codes. |
| SQL | Parameterized only. A dedicated DB role without superuser rights. Migrations run as that role. |
| Headers | `Content-Security-Policy: default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'`, `X-Content-Type-Options: nosniff`, `Referrer-Policy: same-origin`, `Permissions-Policy` (no camera, mic or geolocation), `Cache-Control: no-store` on `/api`. No CORS: same origin only. |
| Frontend | No inline scripts or styles, no `innerHTML` with data (use `textContent` / DOM APIs), no third-party CDNs. |
| Auth UX | Generic error "Phone number or password is incorrect". Same response time whether or not the phone exists. Pasting and password managers work. |
| Secrets | `.env` (git-ignored) + committed `.env.example`. Config is validated at startup, and the server refuses to start with clear messages. Passwords, OTPs, tokens and full phone numbers never appear in logs (phones masked `+20 10•••••123`). |
| Audit | Every admin action, verification, suspension, assignment and login failure goes to `audit_log`. |

---

## 8. SMS

- Interface `SmsProvider::send(to, body) → {ok, providerMessageId, error}`. Drivers are selected by `SMS_DRIVER`:
  - `mock` (default): marks the message SENT and stores it. Visible in the in-app **SMS inbox** (admin: all, user: own;
    during signup the pre-auth session sees messages to its own phone). A "Demo mode: SMS not really sent" banner is shown.
  - `twilio`: HTTPS POST to the Twilio Messages API (cpp-httplib + OpenSSL). Uses `TWILIO_ACCOUNT_SID`,
    `TWILIO_AUTH_TOKEN`, `TWILIO_FROM`.
  - Later: a local Egyptian provider behind the same interface.
- **Outbox**: services insert into `sms_messages` in the same transaction as the state change. A worker thread sends
  them with retry (3 attempts, exponential backoff). Failed messages are visible to the admin. Sending never blocks or
  rolls back the business action.
- Templates are keyed (`donation.accepted`, …) in AR and EN, chosen by the recipient's locale. Each is at most 140
  characters in Arabic (2 UCS-2 segments) and includes the donation number. Example (AR):
  «سفرة لينك: تم قبول تبرعك رقم 123 من جمعية X. الاستلام 4:30 م.»
- Recipients of the charity messages: all APPROVED members of the assigned charity.

---

## 9. Internationalization and themes

- Arabic is the default (`lang="ar" dir="rtl"`). English is the alternative. Every string comes from the AR/EN
  dictionaries, and the build checks that every key exists in both.
- Layout uses CSS logical properties only. Icons that indicate direction are mirrored in RTL.
  Numbers and dates are formatted with `Intl` (`ar-EG`/`en-GB`). Phone numbers are always shown as LTR-isolated Latin digits.
- Theme: `light` / `dark` / `system`. Before login it is stored in `localStorage`. After login it is stored in
  `users.locale` / `users.theme` (the server value wins at login) and applied before first paint to avoid a flash.
- Server messages (validation errors, SMS) are translated through codes, never by matching on English text.

---

## 10. Accessibility (WCAG 2.2 AA): acceptance checklist

- Contrast: text ≥ 4.5:1 (large ≥ 3:1), UI components and focus ring ≥ 3:1, in both themes.
- Statuses use a color-blind-safe palette (Okabe–Ito based) **plus an icon plus a text label**. Color never carries meaning alone.
- Full keyboard operation, logical order, visible focus (2.4.7) that is never hidden behind sticky headers (2.4.11). Skip link and landmarks.
- Targets ≥ 44×44 px (beyond the 24 px required by 2.5.8). Works at 320 px width (reflow) and 200 % zoom, and respects text-spacing overrides.
- Forms: visible labels, `autocomplete` attributes, inline errors linked with `aria-describedby` + `aria-invalid`, an error
  summary that receives focus on submit, no information asked twice (3.3.7), accessible authentication (3.3.8: paste
  and password managers allowed).
- Status updates through `role="status"` / `aria-live` (4.1.3). Dialogs trap focus and return it on close. `Esc` closes them.
- `prefers-reduced-motion` turns off non-essential animation. No time limits except the OTP (with resend) and session
  expiry (warning 2 min before, with "stay signed in").
- Tested with axe-core (automated, dev only), keyboard-only runs, and NVDA + Firefox in Arabic and English.

---

## 11. Guided tour ("Show me how")

- In-house overlay, no library. A dimmed backdrop with the highlighted element cut out; a tooltip next to it with
  step text, **Back · Next · Skip**, and "step 2 of 5".
- Every step names the action and gives a concrete example. Donor tour:
  1. Highlight **Donate food**: "Click here to start. Example: 20 meals of koshari from your restaurant."
  2. Type cards: "Choose *Cooked meal*." The **Fill the example for me** button fills the demo values. They are marked
     as an example and are easy to clear.
  3. Time fields: "Ready at 2:00 PM, pickup before 6:00 PM. Charities need time to come."
  4. Charity step: "Leave *Let SofraLink choose* if you are not sure."
  5. Review: "Nothing is sent until you press **Submit**." Then **My donations**: "Follow each step here. You will also get an SMS."
- Charity tour: inbox tabs → Accept with a pickup time → Mark picked up → Needs page. Admin tour: matching page → proposals → Assign.
- Starts automatically on the first login for each role (can be dismissed). It can be restarted any time from the help
  button ("?" in the header). Progress is stored in `tour_progress` (versioned, so changed tours show again).
- Accessibility: focus moves to the tooltip, which is announced (`role="dialog"`, labelled). The element can be
  activated through the tooltip. Arrows and Esc work. Placement respects RTL and the viewport. Reduced motion disables
  animated transitions.

---

## 12. Charity data policy

- Only **real Egyptian charities**. Each name is confirmed by web search against an official source (the charity's
  own website or an official registry) before it is added to the seed. `source_note` records where it was confirmed.
- Only the AR/EN name, official website and service governorates are stored. **No phone numbers, emails or addresses**
  are added unless they come from the charity's official source, and even then they are not required.
  Nothing is ever invented.
- Seeded charities start as `LISTED` (shown as "not yet on SofraLink", cannot receive donations). They become
  `VERIFIED` only when a real member signs up and the admin approves.
- The UI states: "Listing a charity does not mean it partners with SofraLink." SMS is only sent to registered users,
  never to seeded organizations.

---

## 13. Non-functional requirements

- **Architecture**: HTTP handlers → services → repositories → PostgreSQL. No business logic in handlers. libpqxx
  connection pool (default 8). No global mutex.
- **Performance**: p95 < 300 ms for API calls on a laptop with 10k donations. Pages are usable within 1 s on a mid-range phone.
- **Frontend**: vanilla HTML/CSS/ES modules with no build step, no CDN, self-hosted SVG icons and fonts. Node is used
  only for optional dev checks (lint, axe, Playwright).
- **Reliability**: graceful shutdown (finish in-flight requests, stop the SMS worker), `GET /api/health` checks the DB,
  and a deadline job runs every minute for EXPIRED.
- **Operations**: structured logs to stdout plus a rotating file. `scripts/backup.*` wraps `pg_dump`.
- **Browsers**: the last 2 versions of Chrome, Edge, Firefox and Safari, plus Android Chrome and iOS Safari.
- **Delivery (ZIP)**: `release/windows/` (prebuilt `SofraLink.exe` + all DLLs), source code, `scripts/setup.{ps1,sh}`,
  `scripts/run.{ps1,sh}`, README. The exe provides `--init-db`, `--migrate`, `--seed`, `--create-admin`, so `psql`
  is not required. The setup scripts run on a fresh machine (checked by CI on windows-latest and ubuntu-latest) and stop
  with a clear, actionable message on any failure.
- **Quality gates**: unit tests for every service, API tests for every route (including forbidden-role and invalid-input
  cases), migrations tested on an empty DB, and the build + tests run in CI.

---

## 14. Decisions and open questions

**Decided**
| # | Decision |
|---|---|
| D1 | Packaged + cooked/fresh food, with the type-specific rules in §4.2 |
| D2 | The donor may choose a charity. Otherwise the admin assigns from the matching page. A charity rejection returns the donation to the pool |
| D3 | The setup scripts install the dependencies. The ZIP also ships a prebuilt Windows release. CI proves setup works from scratch |
| D4 | SMS: the mock driver with an in-app inbox is the default. Twilio is opt-in through `.env`. A local provider comes later |
| D5 | Login = Egyptian mobile + password. The phone is verified by OTP at signup. Admin is created by CLI only |
| D6 | libsodium (Argon2id, random bytes, constant-time compare) for cryptography. libpqxx for PostgreSQL. OpenSSL for HTTPS to Twilio |

**Open (non-blocking, default in brackets)**
- Who confirms COMPLETED, charity only or the donor too? [charity only]
- Password reset by SMS OTP in v1? [yes, same OTP flow]
- Data retention for completed donations and SMS logs? [keep 1 year, admin export]
- Public landing page with aggregate impact numbers? [yes, anonymous totals only]
