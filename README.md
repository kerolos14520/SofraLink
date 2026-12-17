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

- C++17
- CMake
- HTML, CSS, vanilla JavaScript
- nlohmann/json (persistence module)
- cpp-httplib (HTTP API)
- Git and GitHub

The HTTP and JSON dependencies must be added centrally by Member 1 in CMake. Do not add competing libraries independently.

## Build, test and run

Requirements: CMake 3.16+ (3.20+ for `ctest --test-dir`), a C++17 compiler and internet access the first time
(CMake downloads nlohmann/json and cpp-httplib at pinned versions).

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cd build && ctest -C Release --output-on-failure && cd ..
```

Run the server (it also serves the website from `frontend/`):

- Linux/macOS: `./build/SofraLink`
- Windows (Visual Studio generator): `build\Release\SofraLink.exe`

Then open **http://localhost:8080/** in a browser.

| Option | Default | Meaning |
|---|---|---|
| `--port N` | `8080` | HTTP port |
| `--host H` | `127.0.0.1` | bind address |
| `--data DIR` | `data/runtime` | where `donations.json`, `requests.json`, `matches.json` are saved |
| `--frontend DIR` | `frontend` (if present) | folder served at `/` |

Data is saved after every successful change and loaded again at start-up. A corrupted data file stops the server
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

- `AGENTS.md` — instructions for AI coding tools.
- `CONTRIBUTING.md` — Git workflow and collaboration rules.
- `docs/project-scope.md` — agreed project scope and boundaries.
- `docs/architecture.md` — high-level architecture.
- `docs/shared-interface-contract.md` — fixed model names, fields, enums, and function signatures.
- `docs/api-contract.md` — routes used by the frontend.
- `docs/accepted-food-rules.md` — sample, non-official acceptance rules.
- `docs/team-tasks/` — six individual task PDFs sent to the team.

## Branch workflow

- `main`: stable milestones only.
- `dev`: shared integration branch.
- Each member uses their assigned feature branch and opens a Pull Request into `dev`.
- Do not commit directly to `main` or `dev`.

See `CONTRIBUTING.md` and each member's task PDF.
