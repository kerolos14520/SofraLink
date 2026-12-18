# Frontend

Plain HTML, CSS and ES modules served by the C++ server. No build step, no framework, nothing from a CDN.
The CSP forbids inline scripts and styles.

| Path | Purpose |
|---|---|
| `pages/*.html` | One file per page; served only through the server's routes, which check the role |
| `assets/css/` | `tokens.css` (colours, type, spacing), `base.css`, `components.css` |
| `assets/js/boot.js` | Language, direction and theme before first paint |
| `assets/js/{api,i18n,form,prefs,shell,dom}.js` | Shared modules |
| `assets/js/pages/` | One module per page |
| `assets/i18n/{ar,en}.json` | Every visible string |
| `assets/fonts/` | Readex Pro and IBM Plex Sans Arabic (OFL) |
| `assets/icons/sprite.svg` | Icons from Lucide (ISC) |
| `admin-assets/` | Admin script, styles and strings; served to administrators only |

Rules:

- Add every string to both languages and use `data-i18n="key"` or `t("key")`. `frontend_tests` checks this.
- Set text with `textContent` or `el()`, never `innerHTML`.
- Use CSS logical properties (`inline-start`, not `left`). Controls are at least 44 px.
- Colour never carries meaning on its own: pair it with an icon and text.
- A new page keeps the exact tag `<html lang="ar" dir="rtl">`; the server rewrites it with saved preferences.
