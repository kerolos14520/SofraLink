import { ApiError, me, send } from "../api.js";
import { el } from "../dom.js";
import { onSubmit, passwordToggle } from "../form.js";
import { initI18n, locale, t } from "../i18n.js";
import { mountPreferences } from "../prefs.js";

await initI18n();
mountPreferences(document.getElementById("tools"));
passwordToggle(document.getElementById("password"), document.getElementById("password-toggle"));

const form = document.getElementById("signup-form");

const governorate = document.getElementById("governorateId");
governorate.append(el("option", { value: "" }));
for (let id = 1; id <= 27; id += 1) governorate.append(el("option", { value: id }));
const nameGovernorates = () => {
  governorate.options[0].textContent = t("field.governorate.choose");
  for (let id = 1; id <= 27; id += 1) governorate.options[id].textContent = t(`gov.${id}`);
};
document.addEventListener("localechange", nameGovernorates);
nameGovernorates();

const chosen = (name) => form.querySelector(`input[name="${name}"]:checked`)?.value;

// Shows only the fields that apply to the chosen kind of account.
function update() {
  const role = chosen("role");
  const kind = role === "CHARITY" ? "CHARITY" : chosen("donorType");
  for (const section of form.querySelectorAll("[data-for]")) {
    section.hidden = !role || (section.dataset.for !== role && section.dataset.for !== kind);
  }
  document.getElementById("details").hidden = !role;
}
form.addEventListener("change", (event) => {
  if (["role", "donorType"].includes(event.target.name)) update();
});
update();

onSubmit(form, async (values) => {
  const role = values.role;
  if (!role) {
    // Nothing else is on screen yet, so nothing else is worth reporting.
    throw new ApiError(422, [{ field: "role", code: "required" }]);
  }
  const account = {
    role,
    phone: values.phone,
    password: values.password,
    city: values.city,
    governorateId: values.governorateId ? Number(values.governorateId) : null,
    locale: locale(),
    theme: document.documentElement.dataset.theme,
  };
  if (role === "CHARITY") {
    Object.assign(account, { charityName: values.charityName, charityWebsite: values.charityWebsite });
  } else if (values.donorType === "RESTAURANT") {
    // A restaurant is shown under its own name; it is not asked for twice.
    Object.assign(account, {
      donorType: "RESTAURANT", restaurantName: values.restaurantName,
      displayName: values.restaurantName, address: values.address,
    });
  } else {
    Object.assign(account, { donorType: "INDIVIDUAL", displayName: values.displayName });
  }
  await send("POST", "/api/auth/signup", account);
  sessionStorage.setItem("sofra.codeSentAt", String(Math.floor(Date.now() / 1000)));
  location.assign("/");
}, () => (chosen("role") === "DONOR" && chosen("donorType") === "RESTAURANT"
  ? { displayName: "restaurantName" } : {}));

me().catch(() => {});
