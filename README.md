# SofraLink

**Smart Humanitarian Food Donation Management & Traceability System**

SofraLink is an academic C++17 prototype for organizing humanitarian food donations, validating donation information against sample acceptance rules, managing donation and request records, prioritizing eligible donations, and maintaining traceability up to documented handover to an authorized humanitarian organization.

> **Prototype boundary:** This repository uses simulated data only. It does not transport aid across borders, distribute food inside Palestine, certify food safety, or claim an official partnership with any humanitarian organization.

## Main features planned

- Register and manage packaged, sealed, non-perishable food donations.
- Manage receiving-organization food requests.
- Validate required fields, quantities, packaging flags, and dates.
- Search and filter donations and requests.
- Prioritize eligible donations by expiry date and request urgency.
- Generate proposed donation/request matches without over-allocating quantities.
- Track donation and match statuses.
- Persist records using local JSON files.
- Generate summary reports.
- Provide a lightweight web interface backed by a C++ HTTP API.

## Technology

- C++17, CMake, Ninja
- cpp-httplib and nlohmann/json (downloaded by CMake at pinned versions)
- PostgreSQL via libpqxx, libsodium, OpenSSL (accounts and sessions are in PostgreSQL; donations and requests are still JSON files)
- HTML, CSS, vanilla JavaScript

## Developer setup (Ubuntu / WSL2)

```bash
sudo apt update
sudo apt install cmake ninja-build g++ git pkg-config postgresql libpq-dev libpqxx-dev libsodium-dev libssl-dev
```

Create a database role and a test database (you are asked to choose a password):

```bash
sudo service postgresql start
sudo -u postgres createuser --pwprompt sofralink
sudo -u postgres createdb --owner=sofralink sofralink_test
sudo -u postgres createdb --owner=sofralink sofralink
```

## Build, test and run

The first configure needs internet access to download the CMake dependencies.

```bash
cmake -S . -B build -G Ninja
cmake --build build
export TEST_DATABASE_URL=postgresql://sofralink:YOUR_PASSWORD@localhost:5432/sofralink_test  # optional
ctest --test-dir build --output-on-failure
```

Without `TEST_DATABASE_URL` the database tests are reported as skipped. Each run uses a temporary schema
that is dropped afterwards.

Settings come from command line flags, then environment variables, then `.env` (read from the current
directory). To change the defaults, `cp .env.example .env` and edit it.

The server needs `DATABASE_URL` in `.env`:

```bash
cp .env.example .env
# set DATABASE_URL=postgresql://sofralink:YOUR_PASSWORD@localhost:5432/sofralink
./build/SofraLink --migrate
./build/SofraLink --create-admin --phone 01012345678 --name "Your name"
```

Run the server from the project root (it applies new migrations and serves the website from `frontend/`):

```bash
./build/SofraLink
```

Then open **http://localhost:8080/** in a browser.

| Option | Default | Meaning |
|---|---|---|
| `--port N` | `8080` | HTTP port |
| `--host H` | `127.0.0.1` | bind address |
| `--data DIR` | `data/runtime` | where `donations.json`, `requests.json`, `matches.json` are saved |
| `--frontend DIR` | `frontend` (if present) | folder served at `/` |
| `--migrate` | | apply database migrations and exit |
| `--create-admin --phone P --name N` | | add an administrator (password prompted, or `SOFRALINK_ADMIN_PASSWORD`) |

Donation and request data is saved after every successful change and loaded again at start-up. A corrupted data file stops the server
with a clear message instead of being overwritten. `data/runtime/` is not committed; `data/sample/` holds example files.

### Typical demo scenario
1. **Donations** page: click *Add donation*. Optionally choose one specific organization in **Donate to** (otherwise the
   system matches automatically), tick the confirmation that the food is sealed and non-perishable, and save.
   Then use the row buttons: *Accept*, then *Confirm received*.
2. **Requests** page: choose an organization from the list (or *Other...*), add the request, then click *Approve*.
3. **Matching** page: click *Run matching* to see the proposed matches and, under *Show reason*, why each one was proposed.
   A donation made for one organization is only offered to that organization. Nothing is reserved or delivered.
4. **Dashboard**: totals, available food, pending requests and matches update from the API.

The page header has a language button (English / العربية, the whole page switches to right-to-left) and a light/dark
mode button; both choices are remembered by the browser. The organizations in the lists are simulated sample
organizations defined in `frontend/assets/js/catalog.js`.

## Important documents

- `CLAUDE.md`: stack, non-negotiables and workflow.
- `docs/PRODUCT_SPEC.md`: product requirements.
- `docs/api-contract.md`: routes used by the frontend.
- `AGENTS.md`: instructions for AI coding tools.
- `CONTRIBUTING.md`: Git workflow.
- `docs/legacy/`: documents of the old academic prototype.
