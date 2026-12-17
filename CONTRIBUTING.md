# Contributing to SofraLink

Project rules live in [`CLAUDE.md`](CLAUDE.md) and requirements in [`docs/PRODUCT_SPEC.md`](docs/PRODUCT_SPEC.md).
Developer setup is in [`README.md`](README.md).

## Branches
- `main`: stable milestones only. Never push to it directly.
- `dev`: integration branch.
- `feature/<topic>`: one branch per change, opened as a Pull Request into `dev`.

```bash
git switch dev
git pull origin dev
git switch -c feature/<topic>
```

## Pull Requests
- Code, comments, commit messages and docs are in English.
- Add or keep tests for every service and API route; build and tests must pass.
- Update `docs/api-contract.md` when an endpoint changes.
- Describe what changed, how you tested it, and what is left.

## Safety and data
Never commit secrets (`.env` is git-ignored; document new keys in `.env.example`) or real personal data.
Charity names must be real and verified; contact details are never invented.
