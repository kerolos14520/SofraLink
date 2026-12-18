// Inline errors linked to their fields, plus a focused summary at the top of the form.
import { el, icon } from "./dom.js";
import { formatNumber, t } from "./i18n.js";
import { ApiError } from "./api.js";

const current = new WeakMap(); // form -> last errors, to re-translate on language change

function message(error, retryAfter) {
  const specific = `error.${error.field}.${error.code}`;
  const text = t(specific);
  return text !== specific ? text : t(`error.${error.code}`, { minutes: formatNumber(Math.ceil(retryAfter / 60)) });
}

function clear(form) {
  form.querySelector(".error-summary").hidden = true;
  for (const node of form.querySelectorAll(".field-error")) node.remove();
  for (const control of form.querySelectorAll("[aria-invalid]")) {
    control.removeAttribute("aria-invalid");
    const describedBy = (control.getAttribute("aria-describedby") ?? "")
      .split(" ").filter((id) => id && !id.endsWith("-error"));
    if (describedBy.length) control.setAttribute("aria-describedby", describedBy.join(" "));
    else control.removeAttribute("aria-describedby");
  }
}

function render(form, { errors, retryAfter, aliases }, focus) {
  clear(form);
  const summary = form.querySelector(".error-summary");
  const list = el("ul");
  const reported = new Set();
  for (const error of errors) {
    const name = aliases[error.field] ?? error.field;
    if (name && reported.has(name)) continue; // one message per visible field
    reported.add(name);
    const text = message(error, retryAfter);
    const control = name ? form.querySelector(`[name="${CSS.escape(name)}"]`) : null;
    if (!control || control.closest("[hidden]")) {
      list.append(el("li", {}, text));
      continue;
    }
    const id = `${control.id}-error`;
    // The summary names each field, so that two "required" lines can be told apart.
    const label = form.querySelector(`label[for="${control.id}"]`)?.textContent;
    control.setAttribute("aria-invalid", "true");
    control.setAttribute("aria-describedby", `${control.getAttribute("aria-describedby") ?? ""} ${id}`.trim());
    control.closest(".field, fieldset").append(el("p", { class: "field-error", id }, icon("circle-alert"), text));
    const link = el("a", { href: `#${control.id}` }, label ? `${label}: ${text}` : text);
    link.addEventListener("click", (event) => {
      event.preventDefault();
      control.focus();
    });
    list.append(el("li", {}, link));
  }
  summary.replaceChildren(el("h2", {}, icon("circle-alert"), t("form.problem")), list);
  summary.hidden = false;
  if (focus) summary.focus();
}

export function showErrors(form, errors, { retryAfter = 0, aliases = {} } = {}) {
  const state = { errors, retryAfter, aliases };
  current.set(form, state);
  render(form, state, true);
}

// Submits once at a time and turns API errors into form errors.
export function onSubmit(form, action, aliases = () => ({})) {
  form.noValidate = true;
  let busy = false;
  form.addEventListener("submit", async (event) => {
    event.preventDefault();
    if (busy) return;
    busy = true;
    const button = form.querySelector('[type="submit"]');
    button.setAttribute("aria-disabled", "true");
    current.delete(form);
    clear(form);
    try {
      await action(Object.fromEntries(new FormData(form)));
    } catch (error) {
      if (!(error instanceof ApiError)) throw error;
      showErrors(form, error.errors, { retryAfter: error.retryAfter, aliases: aliases() });
    } finally {
      busy = false;
      button.removeAttribute("aria-disabled");
    }
  });
  document.addEventListener("localechange", () => {
    if (current.has(form)) render(form, current.get(form), false);
  });
}

// "Show password" toggle; the button names its own state.
export function passwordToggle(input, button) {
  const update = () => {
    const shown = input.type === "text";
    button.setAttribute("aria-label", t(shown ? "password.hide" : "password.show"));
    button.setAttribute("aria-pressed", String(shown));
    button.replaceChildren(icon(shown ? "eye-off" : "eye"));
  };
  button.addEventListener("click", () => {
    input.type = input.type === "password" ? "text" : "password";
    update();
  });
  document.addEventListener("localechange", update);
  update();
}
