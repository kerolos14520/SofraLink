// Runs before first paint (classic script in <head>): language, direction and theme.
(() => {
  const root = document.documentElement;
  const read = (key) => {
    try { return localStorage.getItem(key); } catch { return null; }
  };
  const write = (key, value) => {
    try { localStorage.setItem(key, value); } catch { /* private mode: nothing to remember */ }
  };

  // For a signed-in user the server has already written the saved preferences into <html>.
  const fromAccount = root.dataset.prefs === "account";
  const locale = (fromAccount ? root.lang : read("sofra.locale")) === "en" ? "en" : "ar";
  let theme = fromAccount ? root.dataset.theme : read("sofra.theme");
  if (theme !== "light" && theme !== "dark") theme = "system";

  root.lang = locale;
  root.dir = locale === "en" ? "ltr" : "rtl";
  root.dataset.theme = theme;
  if (fromAccount) {
    write("sofra.locale", locale);
    write("sofra.theme", theme);
  }

  // Hide the untranslated page; show it anyway if the scripts never arrive.
  root.classList.add("i18n-loading");
  setTimeout(() => root.classList.remove("i18n-loading"), 3000);
})();
