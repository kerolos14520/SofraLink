// Translations. Elements declare data-i18n="key" (text) or data-i18n-attr="attribute:key;...".
const root = document.documentElement;
const sources = ["/assets/i18n"];
let messages = {};

export const locale = () => root.lang;

export function t(key, values = {}) {
  const text = messages[key] ?? key;
  return text.replace(/\{(\w+)\}/g, (match, name) => values[name] ?? match);
}

export const has = (key) => key in messages;

export function translate(scope = document) {
  const elements = [...scope.querySelectorAll("[data-i18n], [data-i18n-attr]")];
  for (const element of elements) {
    if (element.dataset.i18n) element.textContent = t(element.dataset.i18n);
    for (const pair of (element.dataset.i18nAttr ?? "").split(";").filter(Boolean)) {
      const [attribute, key] = pair.split(":");
      element.setAttribute(attribute, t(key));
    }
  }
}

async function load() {
  const parts = await Promise.all(sources.map(async (folder) => {
    const response = await fetch(`${folder}/${locale()}.json`);
    if (!response.ok) throw new Error(`Missing dictionary ${folder}`);
    return response.json();
  }));
  messages = Object.assign({}, ...parts);
  translate();
  document.dispatchEvent(new CustomEvent("localechange"));
}

// `extra` adds dictionary folders (the admin area keeps its strings to itself).
export async function initI18n(extra = []) {
  sources.push(...extra);
  try {
    await load();
  } finally {
    root.classList.remove("i18n-loading");
  }
}

export async function setLocale(value) {
  root.lang = value;
  root.dir = value === "en" ? "ltr" : "rtl";
  try { localStorage.setItem("sofra.locale", value); } catch { /* not remembered */ }
  await load();
}

const intlLocale = () => (locale() === "en" ? "en-GB" : "ar-EG");
export const formatNumber = (number) => new Intl.NumberFormat(intlLocale()).format(number);
export const formatTime = (unixSeconds) =>
  new Intl.DateTimeFormat(intlLocale(), { hour: "numeric", minute: "2-digit" }).format(unixSeconds * 1000);
