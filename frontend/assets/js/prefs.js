// Language button and theme selector in the header; saved to the account when signed in.
import { send } from "./api.js";
import { el, icon } from "./dom.js";
import { locale, setLocale, t } from "./i18n.js";

const root = document.documentElement;

export function mountPreferences(container, { signedIn = false } = {}) {
  const language = el("button", { type: "button", class: "btn btn-quiet" });
  const label = el("span");
  language.append(icon("languages"), label);

  const theme = el("select", { class: "select", id: "theme-select" });
  for (const value of ["system", "light", "dark"]) theme.append(el("option", { value }));
  theme.value = root.dataset.theme;
  const themeLabel = el("label", { class: "visually-hidden", for: "theme-select" });
  const themeWrap = el("span", { class: "select-wrap" }, icon("monitor"), themeLabel, theme);

  const refresh = () => {
    // The button names the other language, in that language.
    const other = locale() === "en" ? "ar" : "en";
    label.textContent = other === "en" ? "English" : "العربية";
    label.lang = other;
    themeLabel.textContent = t("prefs.theme");
    for (const option of theme.options) option.textContent = t(`prefs.theme.${option.value}`);
    themeWrap.querySelector("use").setAttribute("href",
      `/assets/icons/sprite.svg#${{ system: "monitor", light: "sun", dark: "moon" }[theme.value]}`);
  };

  const save = async (changes) => {
    if (!signedIn) return;
    try {
      await send("PATCH", "/api/me/preferences", changes);
    } catch (error) {
      if (error.status === 401) location.assign("/login");
      // Otherwise the choice still applies in this browser.
    }
  };

  language.addEventListener("click", async () => {
    const next = locale() === "en" ? "ar" : "en";
    await setLocale(next);
    save({ locale: next });
  });
  theme.addEventListener("change", () => {
    root.dataset.theme = theme.value;
    try { localStorage.setItem("sofra.theme", theme.value); } catch { /* not remembered */ }
    refresh();
    save({ theme: theme.value });
  });

  document.addEventListener("localechange", refresh);
  refresh();
  container.append(language, themeWrap);
}
