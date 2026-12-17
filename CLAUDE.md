# SofraLink

Food-donation platform (Egypt). University project, delivered as a ZIP.
Goal: production-grade quality, as if shipping tomorrow. Not a prototype.

## How to work with me (Kerolos)
- Reply in Egyptian Arabic by default; code, comments, commit messages, and docs in English.
- Be action-oriented. Plan first for any non-trivial task (short plan, wait for my OK), then implement.
- Be concise: no long explanations, no restating my request, no repeating code you didn't change.
- If I'm wrong or a better option exists, say so briefly with the reason. Don't just agree.
- Don't read whole large files; grep/view ranges. Don't read docs/team-tasks/*.pdf or .git.
- Big spec lives in docs/PRODUCT_SPEC.md: read only the sections relevant to the current task.
- Finish each task with: what changed, how to run/test it, what's left. Max ~10 lines.

## Stack (decided)
- Backend: C++17, cpp-httplib, nlohmann/json, CMake. PostgreSQL via libpqxx (replaces JSON files).
  Backend is temporary (university requirement); keep layers clean so it can be rewritten later:
  HTTP handlers -> services -> repositories -> DB. No business logic in handlers.
- Frontend: modern HTML/CSS/JS, served as static files by the C++ server. Latest stable tooling,
  no heavy dependencies. Built output must run without Node on the grader's machine.
- No Docker for now. Setup must work via scripts (scripts/setup.*, scripts/run.*) and a README.

## Non-negotiables
- Two roles chosen at signup/login: DONOR (individual or restaurant) and CHARITY. Each gets its own UI.
- Admin (the owner) has a separate dashboard incl. the matching page. Donors/charities never see it.
- Auth: salted password hashing (argon2/bcrypt), secure sessions, CSRF protection, input validation,
  parameterized SQL only, rate limiting on login/SMS. No secrets in git (use .env + .env.example).
- SMS for the donation-request lifecycle (submitted -> accepted -> picked up -> completed/rejected)
  through a provider interface with a console/mock driver and one real driver (config-selected).
- i18n Arabic (RTL) + English, dark/light mode, persisted per user.
- Accessibility: WCAG 2.2 AA (contrast, keyboard nav, focus, ARIA, screen reader, reduced motion,
  color-blind-safe palette and never color-only meaning, scalable text, large touch targets).
- Ultra-simple donor UX + guided "show me how" overlay tour (highlight element -> "click here",
  with a concrete example). No video.
- Real Egyptian charity names only; never invent contact details. Verify via web search first.

## Workflow
- Git: feature branch -> PR to dev. Never push to main.
- Build: `cmake -S . -B build && cmake --build build` ; tests: `ctest --test-dir build`.
- Add/keep tests for every service and API route. Run build + tests before saying "done".
- Update docs/api-contract.md when an endpoint changes.
## Dev environment
- WSL2 Ubuntu. Use apt, bash, cmake+ninja. Never use MSYS2/pacman/PowerShell for development.
- I install system packages myself (sudo). If something is missing, tell me the apt command.
- The Windows release (MSYS2) is built only in the final phase (packaging), not now.
- Project lives at ~/SofraLink (WSL filesystem), not /mnt/d.