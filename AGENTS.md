# AGENTS.md — SofraLink AI Coding Instructions

Read these before editing:

1. [`CLAUDE.md`](CLAUDE.md): stack, non-negotiables, workflow and dev environment. It applies to every AI tool.
2. [`docs/PRODUCT_SPEC.md`](docs/PRODUCT_SPEC.md): requirements. Read only the sections relevant to your task.
3. [`docs/api-contract.md`](docs/api-contract.md): HTTP routes. Update it when an endpoint changes.

If these disagree, `CLAUDE.md` wins, then the product spec. Files in `docs/legacy/` describe the old
academic prototype and are history only.

## Before finishing
1. Build and run the tests (commands in `README.md`), including invalid-input cases.
2. Review `git diff` and leave out unrelated files.
3. Report what changed, the commands you ran with their actual results, and what is left.
