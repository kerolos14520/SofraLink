# SofraLink

A food-donation platform for Egypt: people and restaurants with surplus food reach Egyptian charities that can
collect and share it. University project; requirements are in `docs/PRODUCT_SPEC.md`.

SofraLink claims no partnership with any charity and does not certify food safety.

## What works now

- Sign-up and sign-in for donors (individual or restaurant) and charities, with phone verification (demo SMS inbox).
- A separate page per role: donor, charity and admin. Admin pages are only served to an admin session.
- Arabic (right to left, default) and English, light / dark / system theme, saved with the account.

Donations, charity verification and matching are not built yet.

## Technology

- C++17, CMake, Ninja
- cpp-httplib and nlohmann/json (downloaded by CMake at pinned versions)
- PostgreSQL via libpqxx, libsodium, OpenSSL
- Plain HTML, CSS and ES modules; no build step, no CDN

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

Without `TEST_DATABASE_URL` the database tests are reported as skipped. Each run uses a temporary schema that is
dropped afterwards.

The server needs `DATABASE_URL` in `.env`:

```bash
cp .env.example .env
# set DATABASE_URL=postgresql://sofralink:YOUR_PASSWORD@localhost:5432/sofralink
./build/SofraLink --migrate
./build/SofraLink --create-admin --phone 01012345678 --name "Your name"
./build/SofraLink
```

Run it from the project root, then open **http://localhost:8080/**. New migrations are applied at start-up.
Settings come from command line flags, then environment variables, then `.env`.

| Option | Default | Meaning |
|---|---|---|
| `--port N` | `8080` | HTTP port |
| `--host H` | `127.0.0.1` | bind address |
| `--frontend DIR` | `frontend` | web pages and assets |
| `--migrate` | | apply database migrations and exit |
| `--create-admin --phone P --name N` | | add an administrator (password prompted, or `SOFRALINK_ADMIN_PASSWORD`) |

With `SMS_DRIVER=mock` (default) no real messages are sent: verification codes appear on the verification page
and in the server terminal.

## Important documents

- `CLAUDE.md`: stack, non-negotiables and workflow.
- `docs/PRODUCT_SPEC.md`: product requirements.
- `docs/api-contract.md`: pages and API routes.
- `frontend/README.md`: how the frontend is organized.
- `AGENTS.md`: instructions for AI coding tools.
- `CONTRIBUTING.md`: Git workflow.
- `docs/legacy/`: documents of the old academic prototype.
