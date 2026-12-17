# Frontend

Plain HTML, CSS and vanilla JavaScript (no framework). All data comes from the C++ HTTP API (`docs/api-contract.md`);
the browser never reads `data/runtime/*.json`.

| File | Purpose |
|---|---|
| `assets/js/api.js` | The only file that calls the API (`SofraApi`) + small DOM helpers (`SofraUi`) |
| `assets/js/i18n.js` | English / Arabic texts, right-to-left switch, translation of server messages |
| `assets/js/prefs.js` | Light / dark mode and language buttons in the header |
| `assets/js/catalog.js` | Simulated sample organizations, food categories and units used by the forms |
| `assets/js/{dashboard,donations,requests,matching}.js` | One script per page |
| `assets/css/styles.css` | Styles (light + dark theme, logical properties so Arabic RTL works) |

To add a text: add a key to both languages in `i18n.js` and use `data-i18n="key"` in HTML or `SofraI18n.t("key")` in JS.
To change the main organizations or food categories: edit `catalog.js` (stored values are the English names).
