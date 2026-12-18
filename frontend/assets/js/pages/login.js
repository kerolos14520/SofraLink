import { me, send } from "../api.js";
import { onSubmit, passwordToggle } from "../form.js";
import { initI18n, t } from "../i18n.js";
import { mountPreferences } from "../prefs.js";

await initI18n();
mountPreferences(document.getElementById("tools"));
passwordToggle(document.getElementById("password"), document.getElementById("password-toggle"));

// The role cards only change the help text; the account decides the role.
const help = document.getElementById("intent-help");
for (const radio of document.querySelectorAll('input[name="intent"]')) {
  radio.addEventListener("change", () => {
    help.dataset.i18n = `login.help.${radio.value.toLowerCase()}`;
    help.textContent = t(help.dataset.i18n);
  });
}

onSubmit(document.getElementById("login-form"), async ({ phone, password }) => {
  await send("POST", "/api/auth/login", { phone, password });
  location.assign("/"); // the server picks the page for this account
});

me().catch(() => {}); // fetch the CSRF token early; errors show up on submit
