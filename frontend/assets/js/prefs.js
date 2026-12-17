/* Theme (light / dark) and language buttons in the page header.
 * Loaded in <head> so the saved theme is applied before the page is drawn (no flash). */
(function (global) {
  'use strict';

  const KEY = 'sofralink.theme';
  const root = global.document.documentElement;

  function savedTheme() {
    try {
      const saved = global.localStorage.getItem(KEY);
      if (saved === 'light' || saved === 'dark') return saved;
    } catch (e) { /* ignore */ }
    return global.matchMedia && global.matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light';
  }

  function setTheme(theme, remember) {
    root.setAttribute('data-theme', theme);
    if (remember) {
      try { global.localStorage.setItem(KEY, theme); } catch (e) { /* ignore */ }
    }
    refresh();
  }

  let langButton = null;
  let themeButton = null;

  function refresh() {
    const i18n = global.SofraI18n;
    if (langButton) {
      langButton.textContent = i18n.t('prefs.language');
      langButton.setAttribute('aria-label', i18n.t('prefs.languageLabel'));
      langButton.setAttribute('lang', i18n.lang === 'ar' ? 'en' : 'ar');
    }
    if (themeButton) {
      const dark = root.getAttribute('data-theme') === 'dark';
      themeButton.textContent = dark ? i18n.t('prefs.light') : i18n.t('prefs.dark');
      themeButton.setAttribute('aria-pressed', dark ? 'true' : 'false');
    }
  }

  function build() {
    const holder = global.document.getElementById('prefs');
    if (!holder) return;
    langButton = global.document.createElement('button');
    langButton.type = 'button';
    langButton.className = 'pref-btn';
    langButton.id = 'lang-toggle';
    langButton.addEventListener('click', () => global.SofraI18n.setLang(global.SofraI18n.lang === 'ar' ? 'en' : 'ar'));
    themeButton = global.document.createElement('button');
    themeButton.type = 'button';
    themeButton.className = 'pref-btn';
    themeButton.id = 'theme-toggle';
    themeButton.addEventListener('click', () => setTheme(root.getAttribute('data-theme') === 'dark' ? 'light' : 'dark', true));
    holder.append(langButton, themeButton);
    refresh();
  }

  root.setAttribute('data-theme', savedTheme());
  global.SofraI18n.onChange(refresh);
  global.document.addEventListener('DOMContentLoaded', build);
})(window);
